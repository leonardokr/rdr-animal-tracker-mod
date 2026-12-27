#pragma once

#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/config.hpp"
#include "core/rdr_natives.hpp"
#include "tracker/animal_catalog.hpp"

/**
 * Single nearby animal record published to the HUD overlay sorted by distance.
 */
struct NearbyAnimalEntry {
    uint32_t actorHandle = 0;
    AnimalSpecies species = AnimalSpecies::Unknown;
    AnimalCategory category = AnimalCategory::Predators;
    float distance = 0.0f;
    const char* dirKey = "dir.n";
    bool isAlive = true;
};

/**
 * Thread-safe snapshot of currently tracked animals, live counts, and active visual settings.
 */
struct TrackerSnapshot {
    bool inWorld = false;
    bool blipsEnabled = true;
    bool showDeadAnimals = false;
    bool wildHorsesOnly = true;
    AnimalBlipStyle blipStyle = AnimalBlipStyle::Dot;
    AnimalColorMode colorMode = AnimalColorMode::Single;
    std::string customColorHex = "#22E5FF";
    int activeSpeciesCount = 0;
    int activeBlipCount = 0;
    std::array<int, AnimalCatalog::kSpeciesCount> nearbyCounts{};
    std::array<bool, AnimalCatalog::kSpeciesCount> areaSpawnable{};
    int areaSpawnableCount = 0;
    std::vector<NearbyAnimalEntry> nearbyFiltered;
};

/**
 * Coordinates live animal scanning, native minimap/world-map blip creation and cleanup,
 * and thread-safe filter and appearance updates between the game thread and overlay thread.
 */
class AnimalTracker {
public:
    AnimalTracker(RdrNatives& natives, ModConfig& cfg, HMODULE hMod);

    void onGameThreadTick();
    void requestClearAllBlips();

    TrackerSnapshot getSnapshot() const;
    AnimalCatalog::SpeciesFilter getFilterCopy() const;
    bool getShowMapBlips() const;
    bool getShowDeadAnimals() const;
    bool getWildHorsesOnly() const;
    AnimalBlipStyle getBlipStyle() const;
    AnimalColorMode getColorMode() const;
    std::string getCustomColorHex() const;

    void toggleMapBlips();
    void toggleDeadAnimals();
    void toggleWildHorsesOnly();
    void cycleBlipStyle();
    void toggleColorMode();
    void cycleCustomColorPreset();
    void toggleSpecies(AnimalSpecies sp);
    void selectOnlySpecies(AnimalSpecies sp);
    void setTabAll(int tabIdx, bool enable);
    void setSpeciesListEnabled(const std::vector<AnimalSpecies>& list, bool enable);
    void applyWildPreset();
    void persistSettings();

    /**
     * Resolves the RGB color for an animal given the current color mode and custom hex.
     */
    static BlipRgb resolveDisplayColor(
        AnimalCategory cat,
        bool isAlive,
        AnimalColorMode mode,
        const std::string& customHex);

private:
    struct ManagedBlip {
        uint32_t blipHandle = 0;
        AnimalSpecies species = AnimalSpecies::Unknown;
        bool isAlive = true;
        int32_t iconId = 0;
        uint32_t colorKey = 0;
    };

    int32_t resolveIconId(AnimalSpecies sp, bool isAlive, AnimalBlipStyle style) const;
    void clearAllBlipsOnGameThread();

    RdrNatives& m_natives;
    ModConfig& m_cfg;
    HMODULE m_hMod = nullptr;

    mutable std::mutex m_mutex;
    AnimalCatalog::SpeciesFilter m_filter;
    bool m_showMapBlips = true;
    bool m_showDeadAnimals = false;
    bool m_wildHorsesOnly = true;
    AnimalBlipStyle m_blipStyle = AnimalBlipStyle::Dot;
    AnimalColorMode m_colorMode = AnimalColorMode::Single;
    std::string m_customColorHex = "#22E5FF";
    bool m_pendingClearAll = false;
    TrackerSnapshot m_snapshot;

    std::unordered_map<uint32_t, ManagedBlip> m_managedBlips;
    std::array<bool, AnimalCatalog::kSpeciesCount> m_cachedAreaSpawnable{};
    int m_cachedAreaSpawnableCount = 0;
    uint32_t m_areaTickCounter = 0;
};
