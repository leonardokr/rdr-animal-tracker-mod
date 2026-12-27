#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>

/**
 * Wildlife category grouping for species filtering and minimap color coding.
 */
enum class AnimalCategory : int {
    Predators = 0,
    BigGame = 1,
    SmallGame = 2,
    Birds = 3,
    Horses = 4,
    Farm = 5,
    Mythical = 6,
    Count = 7
};

/**
 * Normalized species identifier covering all 194 RDR1 and Undead Nightmare animal actor enums.
 */
enum class AnimalSpecies : int {
    Unknown = -1,
    Bear = 0,
    GrizzlyBear,
    Cougar,
    Wolf,
    Coyote,
    Bobcat,
    Fox,
    Snake,
    WildBoar,
    Deer,
    Buck,
    Elk,
    Bighorn,
    Buffalo,
    Beaver,
    Rabbit,
    Jackalope,
    Armadillo,
    Raccoon,
    Skunk,
    Eagle,
    Hawk,
    Owl,
    Vulture,
    Crow,
    Duck,
    Seagull,
    Songbird,
    Bat,
    Horse,
    Mule,
    Dog,
    Cow,
    Pig,
    Sheep,
    Goat,
    Chicken,
    Chupacabra,
    Unicorn,
    ApocalypseHorse,
    UndeadAnimal,
    Count
};

/**
 * Static descriptor for a single trackable animal species.
 */
struct SpeciesInfo {
    AnimalSpecies species;
    AnimalCategory category;
    const char* key;
    const char* i18nKey;
    bool defaultWildEnabled;
};

/**
 * Normalized RGB color (0.0..1.0) used for native RDR1 SET_BLIP_COLOR and overlay badges.
 */
struct BlipRgb {
    float r;
    float g;
    float b;
};

/**
 * Pure wildlife catalog, RDR1 actor enum classifier, filter manager, and 3D bearing helpers.
 */
namespace AnimalCatalog {

inline constexpr int kSpeciesCount = static_cast<int>(AnimalSpecies::Count);
inline constexpr int kCategoryCount = static_cast<int>(AnimalCategory::Count);

/**
 * Returns the full static species table ordered by category.
 */
inline const std::array<SpeciesInfo, kSpeciesCount>& allSpecies() {
    static const std::array<SpeciesInfo, kSpeciesCount> kTable = {{
        { AnimalSpecies::Bear,            AnimalCategory::Predators, "bear",             "species.bear",             true  },
        { AnimalSpecies::GrizzlyBear,     AnimalCategory::Predators, "grizzly",          "species.grizzly",          true  },
        { AnimalSpecies::Cougar,          AnimalCategory::Predators, "cougar",           "species.cougar",           true  },
        { AnimalSpecies::Wolf,            AnimalCategory::Predators, "wolf",             "species.wolf",             true  },
        { AnimalSpecies::Coyote,          AnimalCategory::Predators, "coyote",           "species.coyote",           true  },
        { AnimalSpecies::Bobcat,          AnimalCategory::Predators, "bobcat",           "species.bobcat",           true  },
        { AnimalSpecies::Fox,             AnimalCategory::Predators, "fox",              "species.fox",              true  },
        { AnimalSpecies::Snake,           AnimalCategory::Predators, "snake",            "species.snake",            true  },
        { AnimalSpecies::WildBoar,        AnimalCategory::Predators, "boar",             "species.boar",             true  },

        { AnimalSpecies::Deer,            AnimalCategory::BigGame,   "deer",             "species.deer",             true  },
        { AnimalSpecies::Buck,            AnimalCategory::BigGame,   "buck",             "species.buck",             true  },
        { AnimalSpecies::Elk,             AnimalCategory::BigGame,   "elk",              "species.elk",              true  },
        { AnimalSpecies::Bighorn,         AnimalCategory::BigGame,   "bighorn",          "species.bighorn",          true  },
        { AnimalSpecies::Buffalo,         AnimalCategory::BigGame,   "buffalo",          "species.buffalo",          true  },

        { AnimalSpecies::Beaver,          AnimalCategory::SmallGame, "beaver",           "species.beaver",           true  },
        { AnimalSpecies::Rabbit,          AnimalCategory::SmallGame, "rabbit",           "species.rabbit",           true  },
        { AnimalSpecies::Jackalope,       AnimalCategory::SmallGame, "jackalope",        "species.jackalope",        true  },
        { AnimalSpecies::Armadillo,       AnimalCategory::SmallGame, "armadillo",        "species.armadillo",        true  },
        { AnimalSpecies::Raccoon,         AnimalCategory::SmallGame, "raccoon",          "species.raccoon",          true  },
        { AnimalSpecies::Skunk,           AnimalCategory::SmallGame, "skunk",            "species.skunk",            true  },

        { AnimalSpecies::Eagle,           AnimalCategory::Birds,     "eagle",            "species.eagle",            true  },
        { AnimalSpecies::Hawk,            AnimalCategory::Birds,     "hawk",             "species.hawk",             true  },
        { AnimalSpecies::Owl,             AnimalCategory::Birds,     "owl",              "species.owl",              true  },
        { AnimalSpecies::Vulture,         AnimalCategory::Birds,     "vulture",          "species.vulture",          true  },
        { AnimalSpecies::Crow,            AnimalCategory::Birds,     "crow",             "species.crow",             true  },
        { AnimalSpecies::Duck,            AnimalCategory::Birds,     "duck",             "species.duck",             true  },
        { AnimalSpecies::Seagull,         AnimalCategory::Birds,     "seagull",          "species.seagull",          true  },
        { AnimalSpecies::Songbird,        AnimalCategory::Birds,     "songbird",         "species.songbird",         true  },
        { AnimalSpecies::Bat,             AnimalCategory::Birds,     "bat",              "species.bat",              true  },

        { AnimalSpecies::Horse,           AnimalCategory::Horses,    "horse",            "species.horse",            false },
        { AnimalSpecies::Mule,            AnimalCategory::Horses,    "mule",             "species.mule",             false },

        { AnimalSpecies::Dog,             AnimalCategory::Farm,      "dog",              "species.dog",              false },
        { AnimalSpecies::Cow,             AnimalCategory::Farm,      "cow",              "species.cow",              false },
        { AnimalSpecies::Pig,             AnimalCategory::Farm,      "pig",              "species.pig",              false },
        { AnimalSpecies::Sheep,           AnimalCategory::Farm,      "sheep",            "species.sheep",            false },
        { AnimalSpecies::Goat,            AnimalCategory::Farm,      "goat",             "species.goat",             false },
        { AnimalSpecies::Chicken,         AnimalCategory::Farm,      "chicken",          "species.chicken",          false },

        { AnimalSpecies::Chupacabra,      AnimalCategory::Mythical,  "chupacabra",       "species.chupacabra",       true  },
        { AnimalSpecies::Unicorn,         AnimalCategory::Mythical,  "unicorn",          "species.unicorn",          true  },
        { AnimalSpecies::ApocalypseHorse, AnimalCategory::Mythical,  "apocalypse_horse", "species.apocalypse_horse", true  },
        { AnimalSpecies::UndeadAnimal,    AnimalCategory::Mythical,  "undead_animal",    "species.undead_animal",    true  },
    }};
    return kTable;
}

inline const SpeciesInfo& info(AnimalSpecies sp) {
    int idx = static_cast<int>(sp);
    if (idx < 0 || idx >= kSpeciesCount) return allSpecies()[0];
    return allSpecies()[static_cast<size_t>(idx)];
}

inline const char* categoryI18nKey(int tabIdx) {
    switch (tabIdx) {
        case 0: return "cat.all";
        case 1: return "cat.predators";
        case 2: return "cat.big_game";
        case 3: return "cat.small_game";
        case 4: return "cat.birds";
        case 5: return "cat.horses";
        case 6: return "cat.farm";
        case 7: return "cat.mythical";
        case 8: return "cat.area";
        case 9: return "cat.options";
        default: return "cat.all";
    }
}

/**
 * Built-in high-contrast single-color presets distinct from RDR1 singleplayer events.
 */
struct ColorPreset {
    const char* hex;
    const char* i18nKey;
};

inline constexpr int kColorPresetCount = 6;

inline const std::array<ColorPreset, kColorPresetCount>& colorPresets() {
    static const std::array<ColorPreset, kColorPresetCount> kPresets = {{
        { "#22E5FF", "color.cyan" },
        { "#4ADE80", "color.green" },
        { "#F472B6", "color.magenta" },
        { "#FACC15", "color.gold" },
        { "#FB923C", "color.orange" },
        { "#FFFFFF", "color.white" }
    }};
    return kPresets;
}

/**
 * Parses a #RRGGBB hex string into normalized 0..1 BlipRgb components.
 */
inline BlipRgb parseHexRgb(const std::string& hex) {
    auto hexVal = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    };
    if (hex.size() == 7 && hex[0] == '#') {
        int r1 = hexVal(hex[1]), r2 = hexVal(hex[2]);
        int g1 = hexVal(hex[3]), g2 = hexVal(hex[4]);
        int b1 = hexVal(hex[5]), b2 = hexVal(hex[6]);
        if (r1 >= 0 && r2 >= 0 && g1 >= 0 && g2 >= 0 && b1 >= 0 && b2 >= 0) {
            return {
                static_cast<float>((r1 << 4) | r2) / 255.0f,
                static_cast<float>((g1 << 4) | g2) / 255.0f,
                static_cast<float>((b1 << 4) | b2) / 255.0f
            };
        }
    }
    return { 0.133f, 0.898f, 1.0f };
}

/**
 * Returns the minimap and overlay badge color for a wildlife category (or muted gray if dead).
 */
inline BlipRgb categoryColor(AnimalCategory cat, bool isAlive) {
    if (!isAlive) return { 0.62f, 0.62f, 0.66f };
    switch (cat) {
        case AnimalCategory::Predators: return { 1.00f, 0.30f, 0.16f };
        case AnimalCategory::BigGame:   return { 0.22f, 0.88f, 0.36f };
        case AnimalCategory::SmallGame: return { 0.96f, 0.86f, 0.20f };
        case AnimalCategory::Birds:     return { 0.28f, 0.80f, 1.00f };
        case AnimalCategory::Horses:    return { 0.96f, 0.64f, 0.24f };
        case AnimalCategory::Farm:      return { 0.84f, 0.84f, 0.92f };
        case AnimalCategory::Mythical:  return { 0.98f, 0.42f, 0.92f };
        default:                        return { 1.00f, 1.00f, 1.00f };
    }
}

/**
 * Classifies an RDR1 actor enum string (e.g. "ANIMAL_NOR_Beaver01", "FLYING_ANIMAL_NOR_Eagle02",
 * "RIDEABLE_ANIMAL_Horse08") into its normalized AnimalSpecies, or Unknown for human/non-animal actors.
 */
inline AnimalSpecies classifyEnumKey(const char* enumKey) {
    if (!enumKey || enumKey[0] == '\0') return AnimalSpecies::Unknown;

    bool isAnimal = std::strncmp(enumKey, "ANIMAL_", 7) == 0;
    bool isFlying = std::strncmp(enumKey, "FLYING_ANIMAL_", 14) == 0;
    bool isRideable = std::strncmp(enumKey, "RIDEABLE_ANIMAL_", 16) == 0;
    if (!isAnimal && !isFlying && !isRideable) {
        return AnimalSpecies::Unknown;
    }

    auto has = [enumKey](const char* sub) {
        return std::strstr(enumKey, sub) != nullptr;
    };

    if (has("Chupacabra")) return AnimalSpecies::Chupacabra;
    if (has("Unicorn")) return AnimalSpecies::Unicorn;
    if (has("EVIL_Horse")) return AnimalSpecies::ApocalypseHorse;
    if (has("ZOMBIE_") || has("EVIL_Goat")) return AnimalSpecies::UndeadAnimal;

    if (isFlying) {
        if (has("Eagle")) return AnimalSpecies::Eagle;
        if (has("Hawk")) return AnimalSpecies::Hawk;
        if (has("Owl")) return AnimalSpecies::Owl;
        if (has("Vulture")) return AnimalSpecies::Vulture;
        if (has("Crow")) return AnimalSpecies::Crow;
        if (has("Duck")) return AnimalSpecies::Duck;
        if (has("Seagull")) return AnimalSpecies::Seagull;
        if (has("SongBird")) return AnimalSpecies::Songbird;
        if (has("Bat")) return AnimalSpecies::Bat;
        return AnimalSpecies::Songbird;
    }

    if (isRideable) {
        if (has("Buffalo")) return AnimalSpecies::Buffalo;
        if (has("Cow") || has("Bull")) return AnimalSpecies::Cow;
        if (has("Mule")) return AnimalSpecies::Mule;
        if (has("Horse")) return AnimalSpecies::Horse;
        return AnimalSpecies::Horse;
    }

    if (has("GrizzlyBear")) return AnimalSpecies::GrizzlyBear;
    if (has("Bear")) return AnimalSpecies::Bear;
    if (has("Cougar")) return AnimalSpecies::Cougar;
    if (has("Wolf")) return AnimalSpecies::Wolf;
    if (has("Coyote")) return AnimalSpecies::Coyote;
    if (has("BobCat")) return AnimalSpecies::Bobcat;
    if (has("Fox")) return AnimalSpecies::Fox;
    if (has("Snake")) return AnimalSpecies::Snake;
    if (has("WildBoar")) return AnimalSpecies::WildBoar;

    if (has("Buck")) return AnimalSpecies::Buck;
    if (has("Deer")) return AnimalSpecies::Deer;
    if (has("Elk")) return AnimalSpecies::Elk;
    if (has("BigHorn")) return AnimalSpecies::Bighorn;
    if (has("Buffalo")) return AnimalSpecies::Buffalo;

    if (has("Beaver")) return AnimalSpecies::Beaver;
    if (has("Rabbit")) return AnimalSpecies::Rabbit;
    if (has("Jackalope")) return AnimalSpecies::Jackalope;
    if (has("Armadillo")) return AnimalSpecies::Armadillo;
    if (has("Raccoon")) return AnimalSpecies::Raccoon;
    if (has("Skunk")) return AnimalSpecies::Skunk;

    if (has("Dog")) return AnimalSpecies::Dog;
    if (has("Pig")) return AnimalSpecies::Pig;
    if (has("Sheep")) return AnimalSpecies::Sheep;
    if (has("Goat")) return AnimalSpecies::Goat;
    if (has("Chicken") || has("Rooster")) return AnimalSpecies::Chicken;

    return AnimalSpecies::Unknown;
}

/**
 * Mutable per-species filter mask supporting category selection, single-species focus,
 * and CSV serialization for RDR.AnimalTracker.ini persistence.
 */
struct SpeciesFilter {
    std::array<bool, kSpeciesCount> enabled{};

    SpeciesFilter() {
        applyWildPreset();
    }

    void applyWildPreset() {
        for (int i = 0; i < kSpeciesCount; ++i) {
            enabled[static_cast<size_t>(i)] = allSpecies()[static_cast<size_t>(i)].defaultWildEnabled;
        }
    }

    void loadFromDisabledSet(const std::unordered_set<std::string>& disabled) {
        for (int i = 0; i < kSpeciesCount; ++i) {
            enabled[static_cast<size_t>(i)] = (disabled.find(allSpecies()[static_cast<size_t>(i)].key) == disabled.end());
        }
    }

    std::string toDisabledCsv() const {
        std::string out;
        for (int i = 0; i < kSpeciesCount; ++i) {
            if (!enabled[static_cast<size_t>(i)]) {
                if (!out.empty()) out.push_back(',');
                out += allSpecies()[static_cast<size_t>(i)].key;
            }
        }
        return out;
    }

    bool isEnabled(AnimalSpecies sp) const {
        int idx = static_cast<int>(sp);
        if (idx < 0 || idx >= kSpeciesCount) return false;
        return enabled[static_cast<size_t>(idx)];
    }

    void toggle(AnimalSpecies sp) {
        int idx = static_cast<int>(sp);
        if (idx >= 0 && idx < kSpeciesCount) {
            enabled[static_cast<size_t>(idx)] = !enabled[static_cast<size_t>(idx)];
        }
    }

    void selectOnly(AnimalSpecies sp) {
        for (int i = 0; i < kSpeciesCount; ++i) {
            enabled[static_cast<size_t>(i)] = (i == static_cast<int>(sp));
        }
    }

    void setTabAll(int tabIdx, bool value) {
        for (int i = 0; i < kSpeciesCount; ++i) {
            if (tabIdx == 0 || static_cast<int>(allSpecies()[static_cast<size_t>(i)].category) == tabIdx - 1) {
                enabled[static_cast<size_t>(i)] = value;
            }
        }
    }

    int countEnabled() const {
        int n = 0;
        for (bool b : enabled) {
            if (b) n++;
        }
        return n;
    }

    std::vector<AnimalSpecies> speciesForTab(int tabIdx) const {
        std::vector<AnimalSpecies> list;
        for (int i = 0; i < kSpeciesCount; ++i) {
            if (tabIdx == 0 || static_cast<int>(allSpecies()[static_cast<size_t>(i)].category) == tabIdx - 1) {
                list.push_back(allSpecies()[static_cast<size_t>(i)].species);
            }
        }
        return list;
    }
};

/**
 * Converts a horizontal world delta (dx, dz) in RDR1's coordinate system
 * (+X = East, -Z = North, +Z = South, -X = West) into an 8-way compass i18n key.
 */
inline const char* compassKeyFromDelta(float dx, float dz) {
    float angle = std::atan2(dx, -dz) * 57.2957795f;
    if (angle < 0.0f) angle += 360.0f;
    int sector = static_cast<int>(std::floor((angle + 22.5f) / 45.0f)) % 8;
    static const char* kKeys[8] = {
        "dir.n", "dir.ne", "dir.e", "dir.se", "dir.s", "dir.sw", "dir.w", "dir.nw"
    };
    return kKeys[sector];
}

}
