#include "tracker/animal_tracker.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace {

/**
 * Verified RDR1 native BlipIcon enum IDs (tableIndex + 297).
 */
constexpr int32_t kBlipMedicinalPlant = 409;
constexpr int32_t kBlipStar           = 415;
constexpr int32_t kBlipTarget         = 416;
constexpr int32_t kBlipWhiteDot       = 417;
constexpr int32_t kBlipWildHorse      = 418;
constexpr int32_t kBlipDeadBody       = 456;
constexpr int32_t kBlipMpKillAnimal   = 507;

uint32_t packColorKey(const BlipRgb& c) {
    auto b = [](float v) -> uint32_t {
        int iv = static_cast<int>(v * 255.0f + 0.5f);
        if (iv < 0) return 0u;
        if (iv > 255) return 255u;
        return static_cast<uint32_t>(iv);
    };
    return (b(c.r) << 16) | (b(c.g) << 8) | b(c.b);
}

}

AnimalTracker::AnimalTracker(RdrNatives& natives, ModConfig& cfg, HMODULE hMod)
    : m_natives(natives), m_cfg(cfg), m_hMod(hMod)
{
    m_filter.loadFromDisabledSet(cfg.disabledSpecies);
    m_showMapBlips = cfg.enabled && cfg.showMapBlips;
    m_showDeadAnimals = cfg.showDeadAnimals;
    m_wildHorsesOnly = cfg.wildHorsesOnly;
    m_blipStyle = cfg.blipStyle;
    m_colorMode = cfg.colorMode;
    m_customColorHex = cfg.customColorHex;
}

BlipRgb AnimalTracker::resolveDisplayColor(
    AnimalCategory cat,
    bool isAlive,
    AnimalColorMode mode,
    const std::string& customHex)
{
    if (!isAlive) {
        return { 0.62f, 0.62f, 0.66f };
    }
    if (mode == AnimalColorMode::Single) {
        return AnimalCatalog::parseHexRgb(customHex);
    }
    return AnimalCatalog::categoryColor(cat, true);
}

int32_t AnimalTracker::resolveIconId(AnimalSpecies sp, bool isAlive, AnimalBlipStyle style) const {
    if (!isAlive) {
        return (style == AnimalBlipStyle::Dot) ? kBlipWhiteDot : kBlipDeadBody;
    }
    switch (style) {
        case AnimalBlipStyle::Animal:
            if (sp == AnimalSpecies::Horse || sp == AnimalSpecies::Mule ||
                sp == AnimalSpecies::Unicorn || sp == AnimalSpecies::ApocalypseHorse) {
                return kBlipWildHorse;
            }
            return kBlipMpKillAnimal;
        case AnimalBlipStyle::Dot:
            return kBlipWhiteDot;
        case AnimalBlipStyle::Target:
            return kBlipTarget;
        case AnimalBlipStyle::Star:
            return kBlipStar;
        case AnimalBlipStyle::Plant:
            return kBlipMedicinalPlant;
        default:
            return kBlipWhiteDot;
    }
}

void AnimalTracker::clearAllBlipsOnGameThread() {
    for (const auto& kv : m_managedBlips) {
        if (kv.second.blipHandle != 0 && m_natives.isBlipValid(kv.second.blipHandle)) {
            m_natives.removeBlip(kv.second.blipHandle);
        }
    }
    m_managedBlips.clear();
}

void AnimalTracker::requestClearAllBlips() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pendingClearAll = true;
}

void AnimalTracker::onGameThreadTick() {
    AnimalCatalog::SpeciesFilter filterCopy;
    bool blipsOn = false;
    bool showDead = false;
    bool wildHorsesOnly = true;
    bool clearRequested = false;
    AnimalBlipStyle blipStyle = AnimalBlipStyle::Dot;
    AnimalColorMode colorMode = AnimalColorMode::Single;
    std::string customHex;
    float blipScale = m_cfg.blipScale;
    int maxBlips = m_cfg.maxBlips;
    float maxDist = m_cfg.maxDistance;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        filterCopy = m_filter;
        blipsOn = m_showMapBlips;
        showDead = m_showDeadAnimals;
        wildHorsesOnly = m_wildHorsesOnly;
        blipStyle = m_blipStyle;
        colorMode = m_colorMode;
        customHex = m_customColorHex;
        clearRequested = m_pendingClearAll;
        m_pendingClearAll = false;
    }

    if (clearRequested) {
        clearAllBlipsOnGameThread();
        return;
    }

    uint32_t player = m_natives.getPlayerActor(0);
    Vec3 playerPos{};
    if (player == 0 || !m_natives.isActorValid(player) || !m_natives.getPosition(player, playerPos)) {
        clearAllBlipsOnGameThread();
        m_cachedAreaSpawnable.fill(false);
        m_cachedAreaSpawnableCount = 0;
        m_areaTickCounter = 0;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_snapshot = TrackerSnapshot{};
        m_snapshot.blipsEnabled = blipsOn;
        m_snapshot.showDeadAnimals = showDead;
        m_snapshot.wildHorsesOnly = wildHorsesOnly;
        m_snapshot.blipStyle = blipStyle;
        m_snapshot.colorMode = colorMode;
        m_snapshot.customColorHex = customHex;
        m_snapshot.activeSpeciesCount = filterCopy.countEnabled();
        return;
    }

    if (m_natives.refreshEnumCacheIfNeeded()) {
        m_areaTickCounter = 0;
    }

    if ((m_areaTickCounter % 3u) == 0u) {
        m_natives.collectAreaSpawnableSpecies(player, m_cachedAreaSpawnable);
        int areaCnt = 0;
        for (bool b : m_cachedAreaSpawnable) {
            if (b) areaCnt++;
        }
        m_cachedAreaSpawnableCount = areaCnt;
    }
    m_areaTickCounter++;

    uint32_t playerMount = m_natives.getMount(player);

    std::vector<RawAnimalActor> rawActors;
    m_natives.enumerateLiveAnimals(rawActors);

    TrackerSnapshot snap;
    snap.inWorld = true;
    snap.blipsEnabled = blipsOn;
    snap.showDeadAnimals = showDead;
    snap.wildHorsesOnly = wildHorsesOnly;
    snap.blipStyle = blipStyle;
    snap.colorMode = colorMode;
    snap.customColorHex = customHex;
    snap.activeSpeciesCount = filterCopy.countEnabled();
    snap.areaSpawnable = m_cachedAreaSpawnable;
    snap.areaSpawnableCount = m_cachedAreaSpawnableCount;

    std::vector<NearbyAnimalEntry> matched;
    matched.reserve(rawActors.size());

    for (const auto& raw : rawActors) {
        if (raw.handle == player || raw.handle == playerMount) continue;
        if (!m_natives.isActorValid(raw.handle)) continue;

        bool isAlive = m_natives.isActorAlive(raw.handle);
        if (!isAlive && !showDead) continue;

        if (wildHorsesOnly && (raw.species == AnimalSpecies::Horse || raw.species == AnimalSpecies::Mule)) {
            if (m_natives.getRider(raw.handle) != 0) continue;
        }

        Vec3 pos{};
        if (!m_natives.getPosition(raw.handle, pos)) continue;

        float dx = pos.x - playerPos.x;
        float dy = pos.y - playerPos.y;
        float dz = pos.z - playerPos.z;
        float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (maxDist > 0.0f && dist > maxDist) continue;

        int spIdx = static_cast<int>(raw.species);
        if (spIdx >= 0 && spIdx < AnimalCatalog::kSpeciesCount) {
            snap.nearbyCounts[static_cast<size_t>(spIdx)]++;
        }

        if (!filterCopy.isEnabled(raw.species)) continue;

        NearbyAnimalEntry entry;
        entry.actorHandle = raw.handle;
        entry.species = raw.species;
        entry.category = AnimalCatalog::info(raw.species).category;
        entry.distance = dist;
        entry.dirKey = AnimalCatalog::compassKeyFromDelta(dx, dz);
        entry.isAlive = isAlive;
        matched.push_back(entry);
    }

    std::sort(matched.begin(), matched.end(), [](const NearbyAnimalEntry& a, const NearbyAnimalEntry& b) {
        if (a.isAlive != b.isAlive) return a.isAlive > b.isAlive;
        return a.distance < b.distance;
    });

    if (!blipsOn) {
        clearAllBlipsOnGameThread();
    } else {
        std::unordered_set<uint32_t> desiredHandles;
        size_t limit = std::min(matched.size(), static_cast<size_t>(maxBlips));
        for (size_t i = 0; i < limit; ++i) {
            desiredHandles.insert(matched[i].actorHandle);
        }

        for (auto it = m_managedBlips.begin(); it != m_managedBlips.end(); ) {
            bool keep = (desiredHandles.find(it->first) != desiredHandles.end()) &&
                        m_natives.isActorValid(it->first) &&
                        m_natives.isBlipValid(it->second.blipHandle);
            if (!keep) {
                if (it->second.blipHandle != 0 && m_natives.isBlipValid(it->second.blipHandle)) {
                    m_natives.removeBlip(it->second.blipHandle);
                }
                it = m_managedBlips.erase(it);
            } else {
                ++it;
            }
        }

        for (size_t i = 0; i < limit; ++i) {
            const auto& e = matched[i];
            int32_t desiredIcon = resolveIconId(e.species, e.isAlive, blipStyle);
            BlipRgb col = resolveDisplayColor(e.category, e.isAlive, colorMode, customHex);
            uint32_t colKey = packColorKey(col);

            auto it = m_managedBlips.find(e.actorHandle);
            if (it != m_managedBlips.end()) {
                if (it->second.isAlive != e.isAlive || it->second.iconId != desiredIcon || it->second.colorKey != colKey) {
                    if (it->second.iconId != desiredIcon) {
                        m_natives.changeBlipIcon(it->second.blipHandle, desiredIcon);
                        it->second.iconId = desiredIcon;
                    }
                    m_natives.setBlipColor(it->second.blipHandle, col.r, col.g, col.b, 1.0f);
                    m_natives.setBlipScale(it->second.blipHandle, blipScale);
                    it->second.isAlive = e.isAlive;
                    it->second.colorKey = colKey;
                }
                continue;
            }

            if (m_natives.getBlipOnActor(e.actorHandle) != 0) {
                continue;
            }

            uint32_t blip = m_natives.addBlipForActor(e.actorHandle, desiredIcon, 0.0f, 1, 0);
            if (blip != 0 && m_natives.isBlipValid(blip)) {
                m_natives.setBlipScale(blip, blipScale);
                m_natives.setBlipColor(blip, col.r, col.g, col.b, 1.0f);
                m_managedBlips[e.actorHandle] = ManagedBlip{ blip, e.species, e.isAlive, desiredIcon, colKey };
            }
        }
    }

    snap.activeBlipCount = static_cast<int>(m_managedBlips.size());
    snap.nearbyFiltered = std::move(matched);

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_snapshot = std::move(snap);
    }
}

TrackerSnapshot AnimalTracker::getSnapshot() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_snapshot;
}

AnimalCatalog::SpeciesFilter AnimalTracker::getFilterCopy() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_filter;
}

bool AnimalTracker::getShowMapBlips() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_showMapBlips;
}

bool AnimalTracker::getShowDeadAnimals() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_showDeadAnimals;
}

bool AnimalTracker::getWildHorsesOnly() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_wildHorsesOnly;
}

AnimalBlipStyle AnimalTracker::getBlipStyle() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_blipStyle;
}

AnimalColorMode AnimalTracker::getColorMode() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_colorMode;
}

std::string AnimalTracker::getCustomColorHex() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_customColorHex;
}

void AnimalTracker::toggleMapBlips() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_showMapBlips = !m_showMapBlips;
    m_cfg.showMapBlips = m_showMapBlips;
}

void AnimalTracker::toggleDeadAnimals() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_showDeadAnimals = !m_showDeadAnimals;
    m_cfg.showDeadAnimals = m_showDeadAnimals;
}

void AnimalTracker::toggleWildHorsesOnly() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_wildHorsesOnly = !m_wildHorsesOnly;
    m_cfg.wildHorsesOnly = m_wildHorsesOnly;
}

void AnimalTracker::cycleBlipStyle() {
    std::lock_guard<std::mutex> lock(m_mutex);
    int next = (static_cast<int>(m_blipStyle) + 1) % static_cast<int>(AnimalBlipStyle::Count);
    m_blipStyle = static_cast<AnimalBlipStyle>(next);
    m_cfg.blipStyle = m_blipStyle;
}

void AnimalTracker::toggleColorMode() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_colorMode = (m_colorMode == AnimalColorMode::Single) ? AnimalColorMode::Category : AnimalColorMode::Single;
    m_cfg.colorMode = m_colorMode;
}

void AnimalTracker::cycleCustomColorPreset() {
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto& presets = AnimalCatalog::colorPresets();
    int curIdx = -1;
    for (int i = 0; i < AnimalCatalog::kColorPresetCount; ++i) {
        if (m_customColorHex == presets[static_cast<size_t>(i)].hex) {
            curIdx = i;
            break;
        }
    }
    int nextIdx = (curIdx + 1) % AnimalCatalog::kColorPresetCount;
    m_customColorHex = presets[static_cast<size_t>(nextIdx)].hex;
    m_cfg.customColorHex = m_customColorHex;
}

void AnimalTracker::toggleSpecies(AnimalSpecies sp) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_filter.toggle(sp);
}

void AnimalTracker::selectOnlySpecies(AnimalSpecies sp) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_filter.selectOnly(sp);
}

void AnimalTracker::setTabAll(int tabIdx, bool enable) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_filter.setTabAll(tabIdx, enable);
}

void AnimalTracker::setSpeciesListEnabled(const std::vector<AnimalSpecies>& list, bool enable) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (AnimalSpecies sp : list) {
        int idx = static_cast<int>(sp);
        if (idx >= 0 && idx < AnimalCatalog::kSpeciesCount) {
            m_filter.enabled[static_cast<size_t>(idx)] = enable;
        }
    }
}

void AnimalTracker::applyWildPreset() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_filter.applyWildPreset();
}

void AnimalTracker::persistSettings() {
    std::string csv;
    ModConfig cfgCopy;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        csv = m_filter.toDisabledCsv();
        cfgCopy = m_cfg;
        cfgCopy.showMapBlips = m_showMapBlips;
        cfgCopy.showDeadAnimals = m_showDeadAnimals;
        cfgCopy.wildHorsesOnly = m_wildHorsesOnly;
        cfgCopy.blipStyle = m_blipStyle;
        cfgCopy.colorMode = m_colorMode;
        cfgCopy.customColorHex = m_customColorHex;
    }
    ConfigUtil::saveFilterAndToggles(m_hMod, cfgCopy, csv);
}
