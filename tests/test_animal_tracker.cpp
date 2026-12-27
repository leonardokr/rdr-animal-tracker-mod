#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

#include "core/i18n.hpp"
#include "core/theme.hpp"
#include "tracker/animal_catalog.hpp"

/**
 * Verifies classification of RDR1 wildlife, bird, rideable, farm, undead, and human actor enums.
 */
static void testAnimalClassification() {
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_Beaver01") == AnimalSpecies::Beaver);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_Cougar02") == AnimalSpecies::Cougar);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_Bear01") == AnimalSpecies::Bear);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_GrizzlyBear03") == AnimalSpecies::GrizzlyBear);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_SuperGrizzlyBear02") == AnimalSpecies::GrizzlyBear);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_MEX_Wolf01") == AnimalSpecies::Wolf);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Snake01") == AnimalSpecies::Snake);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Deer01") == AnimalSpecies::Deer);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Buck02") == AnimalSpecies::Buck);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_Elk01") == AnimalSpecies::Elk);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_BigHorn02") == AnimalSpecies::Bighorn);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_Buffalo04") == AnimalSpecies::Buffalo);
    assert(AnimalCatalog::classifyEnumKey("RIDEABLE_ANIMAL_Buffalo04") == AnimalSpecies::Buffalo);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_MEX_Armadillo02") == AnimalSpecies::Armadillo);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Raccoon01") == AnimalSpecies::Raccoon);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Skunk02") == AnimalSpecies::Skunk);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Jackalope01") == AnimalSpecies::Jackalope);
    assert(AnimalCatalog::classifyEnumKey("FLYING_ANIMAL_NOR_Eagle02") == AnimalSpecies::Eagle);
    assert(AnimalCatalog::classifyEnumKey("FLYING_ANIMAL_MEX_Eagle01") == AnimalSpecies::Eagle);
    assert(AnimalCatalog::classifyEnumKey("FLYING_ANIMAL_NOR_Owl01") == AnimalSpecies::Owl);
    assert(AnimalCatalog::classifyEnumKey("FLYING_ANIMAL_Seagull01") == AnimalSpecies::Seagull);
    assert(AnimalCatalog::classifyEnumKey("FLYING_ANIMAL_SongBird02") == AnimalSpecies::Songbird);
    assert(AnimalCatalog::classifyEnumKey("RIDEABLE_ANIMAL_Horse08") == AnimalSpecies::Horse);
    assert(AnimalCatalog::classifyEnumKey("RIDEABLE_ANIMAL_MEX_Mule04") == AnimalSpecies::Mule);
    assert(AnimalCatalog::classifyEnumKey("RIDEABLE_ANIMAL_Cow01") == AnimalSpecies::Cow);
    assert(AnimalCatalog::classifyEnumKey("RIDEABLE_ANIMAL_Bull02") == AnimalSpecies::Cow);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_NOR_HuskyDog01") == AnimalSpecies::Dog);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Rooster01") == AnimalSpecies::Chicken);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_Chupacabra") == AnimalSpecies::Chupacabra);
    assert(AnimalCatalog::classifyEnumKey("RIDEABLE_ANIMAL_Unicorn01") == AnimalSpecies::Unicorn);
    assert(AnimalCatalog::classifyEnumKey("RIDEABLE_ANIMAL_EVIL_Horse_Death") == AnimalSpecies::ApocalypseHorse);
    assert(AnimalCatalog::classifyEnumKey("ANIMAL_ZOMBIE_GrizzlyBear") == AnimalSpecies::UndeadAnimal);
    assert(AnimalCatalog::classifyEnumKey("FLYING_ANIMAL_ZOMBIE_GiantBat") == AnimalSpecies::UndeadAnimal);

    assert(AnimalCatalog::classifyEnumKey("GANG_INDIANRAIDER_Hard02") == AnimalSpecies::Unknown);
    assert(AnimalCatalog::classifyEnumKey("PLAYER_JohnMarston") == AnimalSpecies::Unknown);
    assert(AnimalCatalog::classifyEnumKey("") == AnimalSpecies::Unknown);
}

/**
 * Verifies species filter presets, single-species focus, category bulk toggles, and CSV round-trip.
 */
static void testSpeciesFilterOperations() {
    AnimalCatalog::SpeciesFilter f;
    assert(f.isEnabled(AnimalSpecies::Beaver));
    assert(f.isEnabled(AnimalSpecies::Cougar));
    assert(!f.isEnabled(AnimalSpecies::Horse));
    assert(!f.isEnabled(AnimalSpecies::Chicken));

    f.selectOnly(AnimalSpecies::Beaver);
    assert(f.countEnabled() == 1);
    assert(f.isEnabled(AnimalSpecies::Beaver));
    assert(!f.isEnabled(AnimalSpecies::Cougar));

    f.setTabAll(1, true);
    assert(f.isEnabled(AnimalSpecies::Bear));
    assert(f.isEnabled(AnimalSpecies::Cougar));
    assert(f.isEnabled(AnimalSpecies::Beaver));

    f.applyWildPreset();
    std::string csv = f.toDisabledCsv();
    assert(csv.find("horse") != std::string::npos);
    assert(csv.find("chicken") != std::string::npos);
    assert(csv.find("beaver") == std::string::npos);
}

/**
 * Verifies 8-way compass direction mapping in RDR1 world space (+X East, -Z North).
 */
static void testCompassBearing() {
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(0.0f, -100.0f), "dir.n") == 0);
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(100.0f, -100.0f), "dir.ne") == 0);
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(100.0f, 0.0f), "dir.e") == 0);
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(100.0f, 100.0f), "dir.se") == 0);
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(0.0f, 100.0f), "dir.s") == 0);
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(-100.0f, 100.0f), "dir.sw") == 0);
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(-100.0f, 0.0f), "dir.w") == 0);
    assert(std::strcmp(AnimalCatalog::compassKeyFromDelta(-100.0f, -100.0f), "dir.nw") == 0);
}

/**
 * Verifies strict JSON locale and theme loading with complete key coverage for all species.
 */
static void testI18nAndThemeLoaders() {
    std::filesystem::path root = std::filesystem::path(PROJECT_SOURCE_DIR_W);

    I18n en;
    assert(en.loadFromFile((root / L"lang" / L"en_US.json").wstring()));
    I18n pt;
    assert(pt.loadFromFile((root / L"lang" / L"pt_BR.json").wstring()));

    for (const auto& sp : AnimalCatalog::allSpecies()) {
        assert(en.get(sp.i18nKey).find(L"[MISSING:") == std::wstring::npos);
        assert(pt.get(sp.i18nKey).find(L"[MISSING:") == std::wstring::npos);
    }

    for (const auto& cp : AnimalCatalog::colorPresets()) {
        assert(en.get(cp.i18nKey).find(L"[MISSING:") == std::wstring::npos);
        assert(pt.get(cp.i18nKey).find(L"[MISSING:") == std::wstring::npos);
        BlipRgb rgb = AnimalCatalog::parseHexRgb(cp.hex);
        assert(rgb.r >= 0.0f && rgb.r <= 1.0f && rgb.g >= 0.0f && rgb.g <= 1.0f && rgb.b >= 0.0f && rgb.b <= 1.0f);
    }

    for (int t = 0; t <= 9; ++t) {
        assert(en.get(AnimalCatalog::categoryI18nKey(t)).find(L"[MISSING:") == std::wstring::npos);
        assert(pt.get(AnimalCatalog::categoryI18nKey(t)).find(L"[MISSING:") == std::wstring::npos);
    }

    assert(en.get("hud.area_spawns_title").find(L"[MISSING:") == std::wstring::npos);
    assert(pt.get("hud.area_spawns_title").find(L"[MISSING:") == std::wstring::npos);
    assert(en.get("menu.area_empty").find(L"[MISSING:") == std::wstring::npos);
    assert(pt.get("menu.area_empty").find(L"[MISSING:") == std::wstring::npos);

    BlipRgb cyan = AnimalCatalog::parseHexRgb("#22E5FF");
    assert(cyan.b > 0.99f && cyan.g > 0.85f && cyan.r < 0.20f);

    Theme neutral;
    assert(neutral.loadFromFile((root / L"themes" / L"neutral.json").wstring()));
    Theme saloon;
    assert(saloon.loadFromFile((root / L"themes" / L"saloon.json").wstring()));
}

int main() {
    testAnimalClassification();
    testSpeciesFilterOperations();
    testCompassBearing();
    testI18nAndThemeLoaders();
    std::cout << "All 4 Animal Tracker unit test suites PASSED!" << std::endl;
    return 0;
}
