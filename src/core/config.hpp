#pragma once

#include <windows.h>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_set>

/**
 * Corner anchor position for the nearby animal HUD overlay.
 */
enum class OverlayAnchor {
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight
};

/**
 * Native minimap blip icon style for tracked animals.
 */
enum class AnimalBlipStyle : int {
    Dot = 0,
    Animal = 1,
    Target = 2,
    Star = 3,
    Plant = 4,
    Count = 5
};

/**
 * Color mode for animal map blips: one unified custom color or color-coded by category.
 */
enum class AnimalColorMode : int {
    Single = 0,
    Category = 1
};

/**
 * Runtime configuration loaded from and persisted to RDR.AnimalTracker.ini.
 */
struct ModConfig {
    bool enabled = true;
    bool showMapBlips = true;
    bool showNearbyHud = true;
    bool showDeadAnimals = false;
    bool wildHorsesOnly = true;

    std::string language = "en_US";
    std::string theme = "neutral";

    AnimalBlipStyle blipStyle = AnimalBlipStyle::Dot;
    AnimalColorMode colorMode = AnimalColorMode::Single;
    std::string customColorHex = "#22E5FF";
    float blipScale = 0.80f;
    int maxBlips = 32;
    float maxDistance = 0.0f;

    int menuKey = VK_F7;
    int hudKey = VK_F8;
    int toggleBlipsKey = VK_F9;

    OverlayAnchor anchor = OverlayAnchor::TopLeft;
    float scale = 1.0f;
    int marginX = 24;
    int marginY = 24;
    int maxHudRows = 6;

    std::unordered_set<std::string> disabledSpecies;
};

/**
 * Utilities for locating, reading, creating, and saving RDR.AnimalTracker.ini.
 */
namespace ConfigUtil {

inline std::wstring getDllDirectory(HMODULE hMod) {
    wchar_t buf[MAX_PATH] = {};
    DWORD n = GetModuleFileNameW(hMod, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L".";
    std::wstring path(buf, n);
    size_t pos = path.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : path.substr(0, pos);
}

inline std::wstring getIniPath(HMODULE hMod) {
    return getDllDirectory(hMod) + L"\\RDR.AnimalTracker.ini";
}

inline std::wstring getLocaleFilePath(HMODULE hMod, const std::string& langCode) {
    std::wstring wcode(langCode.begin(), langCode.end());
    return getDllDirectory(hMod) + L"\\RDR.AnimalTracker\\lang\\" + wcode + L".json";
}

inline std::wstring getThemeFilePath(HMODULE hMod, const std::string& themeName) {
    std::wstring wname(themeName.begin(), themeName.end());
    return getDllDirectory(hMod) + L"\\RDR.AnimalTracker\\themes\\" + wname + L".json";
}

inline std::string toLowerTrim(const std::string& in) {
    size_t a = 0;
    while (a < in.size() && std::isspace(static_cast<unsigned char>(in[a]))) a++;
    size_t b = in.size();
    while (b > a && std::isspace(static_cast<unsigned char>(in[b - 1]))) b--;
    std::string out = in.substr(a, b - a);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

inline std::string sanitizeName(const std::string& in, const char* fallback) {
    std::string out;
    for (char c : in) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') {
            out.push_back(c);
        }
    }
    return out.empty() ? std::string(fallback) : out;
}

inline const char* blipStyleToString(AnimalBlipStyle style) {
    switch (style) {
        case AnimalBlipStyle::Dot:    return "dot";
        case AnimalBlipStyle::Animal: return "animal";
        case AnimalBlipStyle::Target: return "target";
        case AnimalBlipStyle::Star:   return "star";
        case AnimalBlipStyle::Plant:  return "plant";
        default:                      return "dot";
    }
}

inline AnimalBlipStyle parseBlipStyle(const std::string& raw) {
    std::string s = toLowerTrim(raw);
    if (s == "animal") return AnimalBlipStyle::Animal;
    if (s == "target") return AnimalBlipStyle::Target;
    if (s == "star") return AnimalBlipStyle::Star;
    if (s == "plant") return AnimalBlipStyle::Plant;
    return AnimalBlipStyle::Dot;
}

inline const char* colorModeToString(AnimalColorMode mode) {
    return (mode == AnimalColorMode::Category) ? "category" : "single";
}

inline AnimalColorMode parseColorMode(const std::string& raw) {
    return (toLowerTrim(raw) == "category") ? AnimalColorMode::Category : AnimalColorMode::Single;
}

inline std::string sanitizeHexColor(const std::string& raw, const char* fallback = "#22E5FF") {
    std::string s;
    for (char c : raw) {
        if (!std::isspace(static_cast<unsigned char>(c))) s.push_back(c);
    }
    if (s.size() == 7 && s[0] == '#') {
        bool ok = true;
        for (size_t i = 1; i < 7; ++i) {
            if (!std::isxdigit(static_cast<unsigned char>(s[i]))) {
                ok = false;
                break;
            }
        }
        if (ok) {
            for (size_t i = 1; i < 7; ++i) {
                s[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[i])));
            }
            return s;
        }
    }
    return std::string(fallback);
}

inline void writeDefaultIniIfMissing(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES) return;

    std::ofstream ofs(path, std::ios::binary);
    if (!ofs.is_open()) return;
    ofs << "; RDR.AnimalTracker - Red Dead Redemption (PC) Wildlife Map Blips & Filter Overlay\r\n"
        << ";\r\n"
        << "; Hotkeys use Windows Virtual-Key codes (hex or decimal):\r\n"
        << ";   F7 = 0x76 (118), F8 = 0x77 (119), F9 = 0x78 (120)\r\n"
        << ";\r\n"
        << "[General]\r\n"
        << "Enabled=1\r\n"
        << "ShowMapBlips=1\r\n"
        << "ShowNearbyHud=1\r\n"
        << "ShowDeadAnimals=0\r\n"
        << "WildHorsesOnly=1\r\n"
        << "Language=en_US\r\n"
        << "Theme=neutral\r\n"
        << "\r\n"
        << "[Blips]\r\n"
        << "; Blip icon style: dot (colored dot), animal (hunting icon), target, star, plant\r\n"
        << "BlipStyle=dot\r\n"
        << "; Color mode: single (one custom color for all animals) or category (color per category)\r\n"
        << "ColorMode=single\r\n"
        << "; Custom #RRGGBB hex color used when ColorMode=single (e.g. #22E5FF cyan, #4ADE80 green, #F472B6 magenta)\r\n"
        << "CustomColor=#22E5FF\r\n"
        << "BlipScale=0.80\r\n"
        << "MaxBlips=32\r\n"
        << "MaxDistance=0\r\n"
        << "\r\n"
        << "[Hotkeys]\r\n"
        << "MenuKey=0x76\r\n"
        << "HudKey=0x77\r\n"
        << "ToggleBlipsKey=0x78\r\n"
        << "\r\n"
        << "[Overlay]\r\n"
        << "Anchor=top-left\r\n"
        << "Scale=1.0\r\n"
        << "MarginX=24\r\n"
        << "MarginY=24\r\n"
        << "MaxHudRows=6\r\n"
        << "\r\n"
        << "[Filter]\r\n"
        << "DisabledSpecies=horse,mule,dog,cow,pig,sheep,goat,chicken\r\n";
}

inline int parseVkCode(const std::wstring& s, int fallback) {
    if (s.empty()) return fallback;
    try {
        int v = std::stoi(s, nullptr, 0);
        return (v >= 0x08 && v <= 0xFE) ? v : fallback;
    } catch (...) {
        return fallback;
    }
}

inline ModConfig loadConfig(HMODULE hMod) {
    ModConfig cfg;
    std::wstring path = getIniPath(hMod);
    writeDefaultIniIfMissing(path);

    cfg.enabled = GetPrivateProfileIntW(L"General", L"Enabled", 1, path.c_str()) != 0;
    cfg.showMapBlips = GetPrivateProfileIntW(L"General", L"ShowMapBlips", 1, path.c_str()) != 0;
    cfg.showNearbyHud = GetPrivateProfileIntW(L"General", L"ShowNearbyHud", 1, path.c_str()) != 0;
    cfg.showDeadAnimals = GetPrivateProfileIntW(L"General", L"ShowDeadAnimals", 0, path.c_str()) != 0;
    cfg.wildHorsesOnly = GetPrivateProfileIntW(L"General", L"WildHorsesOnly", 1, path.c_str()) != 0;

    wchar_t buf[2048] = {};
    auto readNarrow = [&](const wchar_t* sec, const wchar_t* key, const wchar_t* def) -> std::string {
        GetPrivateProfileStringW(sec, key, def, buf, 2048, path.c_str());
        std::string out;
        for (size_t i = 0; buf[i] != L'\0'; ++i) {
            wchar_t ch = buf[i];
            if (ch >= 0x20 && ch <= 0x7E) out.push_back(static_cast<char>(ch));
        }
        return out;
    };

    cfg.language = sanitizeName(readNarrow(L"General", L"Language", L"en_US"), "en_US");
    cfg.theme = sanitizeName(readNarrow(L"General", L"Theme", L"neutral"), "neutral");

    cfg.blipStyle = parseBlipStyle(readNarrow(L"Blips", L"BlipStyle", L"dot"));
    cfg.colorMode = parseColorMode(readNarrow(L"Blips", L"ColorMode", L"single"));
    cfg.customColorHex = sanitizeHexColor(readNarrow(L"Blips", L"CustomColor", L"#22E5FF"));

    try {
        cfg.blipScale = std::clamp(std::stof(readNarrow(L"Blips", L"BlipScale", L"0.80")), 0.4f, 1.5f);
    } catch (...) {
        cfg.blipScale = 0.80f;
    }
    cfg.maxBlips = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Blips", L"MaxBlips", 32, path.c_str())), 1, 64);
    try {
        cfg.maxDistance = std::max(0.0f, std::stof(readNarrow(L"Blips", L"MaxDistance", L"0")));
    } catch (...) {
        cfg.maxDistance = 0.0f;
    }

    GetPrivateProfileStringW(L"Hotkeys", L"MenuKey", L"0x76", buf, 64, path.c_str());
    cfg.menuKey = parseVkCode(buf, VK_F7);
    GetPrivateProfileStringW(L"Hotkeys", L"HudKey", L"0x77", buf, 64, path.c_str());
    cfg.hudKey = parseVkCode(buf, VK_F8);
    GetPrivateProfileStringW(L"Hotkeys", L"ToggleBlipsKey", L"0x78", buf, 64, path.c_str());
    cfg.toggleBlipsKey = parseVkCode(buf, VK_F9);

    std::string anchorStr = toLowerTrim(readNarrow(L"Overlay", L"Anchor", L"top-left"));
    if (anchorStr == "top-right") cfg.anchor = OverlayAnchor::TopRight;
    else if (anchorStr == "bottom-left") cfg.anchor = OverlayAnchor::BottomLeft;
    else if (anchorStr == "bottom-right") cfg.anchor = OverlayAnchor::BottomRight;
    else cfg.anchor = OverlayAnchor::TopLeft;

    try {
        cfg.scale = std::clamp(std::stof(readNarrow(L"Overlay", L"Scale", L"1.0")), 0.6f, 2.0f);
    } catch (...) {
        cfg.scale = 1.0f;
    }
    cfg.marginX = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Overlay", L"MarginX", 24, path.c_str())), 0, 500);
    cfg.marginY = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Overlay", L"MarginY", 24, path.c_str())), 0, 500);
    cfg.maxHudRows = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Overlay", L"MaxHudRows", 6, path.c_str())), 3, 12);

    std::string disabledCsv = readNarrow(L"Filter", L"DisabledSpecies", L"horse,mule,dog,cow,pig,sheep,goat,chicken");
    std::stringstream ss(disabledCsv);
    std::string item;
    while (std::getline(ss, item, ',')) {
        std::string key = toLowerTrim(item);
        if (!key.empty()) {
            cfg.disabledSpecies.insert(key);
        }
    }

    return cfg;
}

inline void saveFilterAndToggles(HMODULE hMod, const ModConfig& cfg, const std::string& disabledCsv) {
    std::wstring path = getIniPath(hMod);
    WritePrivateProfileStringW(L"General", L"ShowMapBlips", cfg.showMapBlips ? L"1" : L"0", path.c_str());
    WritePrivateProfileStringW(L"General", L"ShowNearbyHud", cfg.showNearbyHud ? L"1" : L"0", path.c_str());
    WritePrivateProfileStringW(L"General", L"ShowDeadAnimals", cfg.showDeadAnimals ? L"1" : L"0", path.c_str());
    WritePrivateProfileStringW(L"General", L"WildHorsesOnly", cfg.wildHorsesOnly ? L"1" : L"0", path.c_str());

    std::string styleStr = blipStyleToString(cfg.blipStyle);
    std::wstring wStyle(styleStr.begin(), styleStr.end());
    WritePrivateProfileStringW(L"Blips", L"BlipStyle", wStyle.c_str(), path.c_str());

    std::string modeStr = colorModeToString(cfg.colorMode);
    std::wstring wMode(modeStr.begin(), modeStr.end());
    WritePrivateProfileStringW(L"Blips", L"ColorMode", wMode.c_str(), path.c_str());

    std::string colStr = sanitizeHexColor(cfg.customColorHex);
    std::wstring wCol(colStr.begin(), colStr.end());
    WritePrivateProfileStringW(L"Blips", L"CustomColor", wCol.c_str(), path.c_str());

    std::wstring wcsv(disabledCsv.begin(), disabledCsv.end());
    WritePrivateProfileStringW(L"Filter", L"DisabledSpecies", wcsv.c_str(), path.c_str());
}

}
