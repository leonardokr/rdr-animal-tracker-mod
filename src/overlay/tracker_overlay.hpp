#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cstdint>
#include <string>

#include "core/config.hpp"
#include "core/i18n.hpp"
#include "core/theme.hpp"
#include "tracker/animal_tracker.hpp"

/**
 * Layered GDI+ overlay rendering both the compact nearby animal HUD (F8) and
 * the interactive keyboard-driven animal filter selector menu (F7).
 */
class TrackerOverlay {
public:
    TrackerOverlay(const I18n& i18n, const Theme& theme);
    ~TrackerOverlay();

    TrackerOverlay(const TrackerOverlay&) = delete;
    TrackerOverlay& operator=(const TrackerOverlay&) = delete;

    bool init(HINSTANCE hInst);
    void shutdown();

    /**
     * Polls hotkeys (F7/F8/F9 and menu navigation keys) and updates the layered window.
     */
    void tick(AnimalTracker& tracker, ModConfig& cfg, HWND gameHwnd);

private:
    bool isKeyPressedEdge(int vk);
    bool isKeyRepeatable(int vk);
    void handleMenuInput(AnimalTracker& tracker, ModConfig& cfg, bool& dirty);

    void hideOverlay();
    void renderHud(const TrackerSnapshot& snap, const ModConfig& cfg, HWND gameHwnd);
    void renderMenu(
        const TrackerSnapshot& snap,
        const AnimalCatalog::SpeciesFilter& filter,
        const ModConfig& cfg,
        HWND gameHwnd);
    void commitBitmapToWindow(HBITMAP hbm, int w, int h, HWND gameHwnd, bool centerOnGame, const ModConfig& cfg);

    const I18n& m_i18n;
    const Theme& m_theme;

    ULONG_PTR m_gdiplusToken = 0;
    HWND m_hwnd = nullptr;
    bool m_visible = false;
    bool m_menuOpen = false;
    int m_selectedTab = 0;
    int m_selectedRow = 0;
    int m_scrollOffset = 0;

    uint64_t m_lastRenderHash = 0;
    uint8_t m_prevKeyState[256] = {};
    uint64_t m_keyRepeatMs[256] = {};
};
