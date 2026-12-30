#include "overlay/tracker_overlay.hpp"
#include "core/draw_primitives.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {

using namespace Gdiplus;
using DrawPrimitives::drawColorDot;
using DrawPrimitives::drawPanelFrame;
using DrawPrimitives::hashMix;
using DrawPrimitives::toGdiColor;

constexpr int kMenuVisibleRows = 12;
constexpr int kMenuTabCount = 10;
constexpr int kAreaTabIndex = 8;
constexpr int kOptionsTabIndex = 9;
constexpr int kOptionsRowCount = 9;
constexpr int kSpeciesActionHeaderRows = 2;

LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool isGameWindowFocused(HWND gameHwnd) {
    if (!gameHwnd || !IsWindow(gameHwnd) || IsIconic(gameHwnd)) return false;
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    if (fg == gameHwnd) return true;
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    return fgPid == GetCurrentProcessId();
}

const char* blipStyleI18nKey(AnimalBlipStyle style) {
    switch (style) {
        case AnimalBlipStyle::Dot:    return "style.dot";
        case AnimalBlipStyle::Animal: return "style.animal";
        case AnimalBlipStyle::Target: return "style.target";
        case AnimalBlipStyle::Star:   return "style.star";
        case AnimalBlipStyle::Plant:  return "style.plant";
        default:                      return "style.dot";
    }
}

std::wstring formatColorName(const std::string& hex, const I18n& i18n) {
    const auto& presets = AnimalCatalog::colorPresets();
    for (const auto& p : presets) {
        if (hex == p.hex) {
            return i18n.get(p.i18nKey);
        }
    }
    std::wstring whex(hex.begin(), hex.end());
    return i18n.get("color.custom") + L" (" + whex + L")";
}

std::vector<AnimalSpecies> buildAreaSpeciesList(const TrackerSnapshot& snap) {
    std::vector<AnimalSpecies> list;
    for (int i = 0; i < AnimalCatalog::kSpeciesCount; ++i) {
        if (snap.areaSpawnable[static_cast<size_t>(i)]) {
            list.push_back(AnimalCatalog::allSpecies()[static_cast<size_t>(i)].species);
        }
    }
    return list;
}

std::wstring buildAreaSpawnsCsv(const TrackerSnapshot& snap, const I18n& i18n) {
    std::wstring out;
    for (int i = 0; i < AnimalCatalog::kSpeciesCount; ++i) {
        if (!snap.areaSpawnable[static_cast<size_t>(i)]) continue;
        if (!out.empty()) out += L", ";
        out += i18n.get(AnimalCatalog::allSpecies()[static_cast<size_t>(i)].i18nKey);
    }
    return out;
}

}

TrackerOverlay::TrackerOverlay(const I18n& i18n, const Theme& theme)
    : m_i18n(i18n), m_theme(theme)
{
}

TrackerOverlay::~TrackerOverlay() {
    shutdown();
}

bool TrackerOverlay::init(HINSTANCE hInst) {
    GdiplusStartupInput gdiInput;
    if (GdiplusStartup(&m_gdiplusToken, &gdiInput, nullptr) != Ok) {
        return false;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = OverlayWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"RdrAnimalTrackerOverlayClass";
    RegisterClassExW(&wc);

    DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    m_hwnd = CreateWindowExW(
        exStyle,
        wc.lpszClassName,
        L"RDR Animal Tracker",
        WS_POPUP,
        0, 0, 10, 10,
        nullptr, nullptr, hInst, nullptr);

    return m_hwnd != nullptr;
}

void TrackerOverlay::shutdown() {
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    if (m_gdiplusToken) {
        GdiplusShutdown(m_gdiplusToken);
        m_gdiplusToken = 0;
    }
}

bool TrackerOverlay::isKeyPressedEdge(int vk) {
    if (vk < 0 || vk >= 256) return false;
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool prev = m_prevKeyState[vk] != 0;
    m_prevKeyState[vk] = down ? 1 : 0;
    if (down && !prev) {
        m_keyRepeatMs[vk] = GetTickCount64() + 340;
        return true;
    }
    return false;
}

bool TrackerOverlay::isKeyRepeatable(int vk) {
    if (vk < 0 || vk >= 256) return false;
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool prev = m_prevKeyState[vk] != 0;
    m_prevKeyState[vk] = down ? 1 : 0;
    uint64_t now = GetTickCount64();
    if (down && !prev) {
        m_keyRepeatMs[vk] = now + 320;
        return true;
    }
    if (down && prev && now >= m_keyRepeatMs[vk]) {
        m_keyRepeatMs[vk] = now + 70;
        return true;
    }
    return false;
}

void TrackerOverlay::hideOverlay() {
    if (m_hwnd && m_visible) {
        ShowWindow(m_hwnd, SW_HIDE);
        m_visible = false;
        m_lastRenderHash = 0;
    }
}

void TrackerOverlay::handleMenuInput(AnimalTracker& tracker, ModConfig& cfg, bool& dirty) {
    if (isKeyPressedEdge(VK_ESCAPE)) {
        m_menuOpen = false;
        tracker.persistSettings();
        dirty = true;
        return;
    }

    if (isKeyPressedEdge(VK_LEFT)) {
        m_selectedTab = (m_selectedTab + kMenuTabCount - 1) % kMenuTabCount;
        m_selectedRow = 0;
        m_scrollOffset = 0;
        dirty = true;
    } else if (isKeyPressedEdge(VK_RIGHT)) {
        m_selectedTab = (m_selectedTab + 1) % kMenuTabCount;
        m_selectedRow = 0;
        m_scrollOffset = 0;
        dirty = true;
    }

    bool isOptionsTab = (m_selectedTab == kOptionsTabIndex);
    bool isAreaTab = (m_selectedTab == kAreaTabIndex);
    auto filter = tracker.getFilterCopy();
    std::vector<AnimalSpecies> list;
    int totalRows = kOptionsRowCount;
    if (!isOptionsTab) {
        if (isAreaTab) {
            TrackerSnapshot areaSnap = tracker.getSnapshot();
            list = buildAreaSpeciesList(areaSnap);
            totalRows = list.empty() ? 0 : (kSpeciesActionHeaderRows + static_cast<int>(list.size()));
        } else {
            list = filter.speciesForTab(m_selectedTab);
            totalRows = kSpeciesActionHeaderRows + static_cast<int>(list.size());
        }
    }

    if (m_selectedRow >= totalRows) m_selectedRow = std::max(0, totalRows - 1);
    if (m_scrollOffset > std::max(0, totalRows - kMenuVisibleRows)) {
        m_scrollOffset = std::max(0, totalRows - kMenuVisibleRows);
    }

    if (totalRows > 0) {
        if (isKeyRepeatable(VK_UP)) {
            m_selectedRow = (m_selectedRow + totalRows - 1) % totalRows;
            dirty = true;
        } else if (isKeyRepeatable(VK_DOWN)) {
            m_selectedRow = (m_selectedRow + 1) % totalRows;
            dirty = true;
        } else if (isKeyPressedEdge(VK_PRIOR)) {
            m_selectedRow = std::max(0, m_selectedRow - kMenuVisibleRows);
            dirty = true;
        } else if (isKeyPressedEdge(VK_NEXT)) {
            m_selectedRow = std::min(totalRows - 1, m_selectedRow + kMenuVisibleRows);
            dirty = true;
        }

        if (m_selectedRow < m_scrollOffset) {
            m_scrollOffset = m_selectedRow;
        } else if (m_selectedRow >= m_scrollOffset + kMenuVisibleRows) {
            m_scrollOffset = m_selectedRow - kMenuVisibleRows + 1;
        }

        bool activate = isKeyPressedEdge(VK_RETURN) || isKeyPressedEdge(VK_SPACE);

        if (isOptionsTab) {
            if (activate) {
                switch (m_selectedRow) {
                    case 0:
                        tracker.toggleMapBlips();
                        cfg.showMapBlips = tracker.getShowMapBlips();
                        break;
                    case 1:
                        cfg.showNearbyHud = !cfg.showNearbyHud;
                        break;
                    case 2:
                        cfg.showAreaSpawns = !cfg.showAreaSpawns;
                        break;
                    case 3:
                        tracker.toggleDeadAnimals();
                        cfg.showDeadAnimals = tracker.getShowDeadAnimals();
                        break;
                    case 4:
                        tracker.toggleWildHorsesOnly();
                        cfg.wildHorsesOnly = tracker.getWildHorsesOnly();
                        break;
                    case 5:
                        tracker.cycleBlipStyle();
                        cfg.blipStyle = tracker.getBlipStyle();
                        break;
                    case 6:
                        tracker.toggleColorMode();
                        cfg.colorMode = tracker.getColorMode();
                        break;
                    case 7:
                        tracker.cycleCustomColorPreset();
                        cfg.customColorHex = tracker.getCustomColorHex();
                        break;
                    case 8:
                        tracker.applyWildPreset();
                        break;
                    default:
                        break;
                }
                tracker.persistSettings();
                dirty = true;
            }
        } else {
            if (activate) {
                if (m_selectedRow == 0) {
                    if (isAreaTab) {
                        tracker.setSpeciesListEnabled(list, true);
                    } else {
                        tracker.setTabAll(m_selectedTab, true);
                    }
                } else if (m_selectedRow == 1) {
                    if (isAreaTab) {
                        tracker.setSpeciesListEnabled(list, false);
                    } else {
                        tracker.setTabAll(m_selectedTab, false);
                    }
                } else {
                    int spIdx = m_selectedRow - kSpeciesActionHeaderRows;
                    if (spIdx >= 0 && spIdx < static_cast<int>(list.size())) {
                        tracker.toggleSpecies(list[static_cast<size_t>(spIdx)]);
                    }
                }
                dirty = true;
            } else if (isKeyPressedEdge('O')) {
                int spIdx = m_selectedRow - kSpeciesActionHeaderRows;
                if (spIdx >= 0 && spIdx < static_cast<int>(list.size())) {
                    tracker.selectOnlySpecies(list[static_cast<size_t>(spIdx)]);
                    dirty = true;
                }
            }
        }
    }
}

void TrackerOverlay::tick(AnimalTracker& tracker, ModConfig& cfg, HWND gameHwnd, const ModSuiteContext& modCtx) {
    if (!m_hwnd) return;

    if (!isGameWindowFocused(gameHwnd)) {
        hideOverlay();
        return;
    }

    bool dirty = false;

    bool otherModActive = modCtx.isGamblingActive() || modCtx.isHerdingActive();
    bool sharedF7Blocked = (cfg.menuKey == VK_F7) && otherModActive && !m_menuOpen;

    if (sharedF7Blocked) {
        if (cfg.menuKey >= 0 && cfg.menuKey < 256) {
            m_prevKeyState[cfg.menuKey] = ((GetAsyncKeyState(cfg.menuKey) & 0x8000) != 0) ? 1 : 0;
        }
    } else if (isKeyPressedEdge(cfg.menuKey)) {
        m_menuOpen = !m_menuOpen;
        if (!m_menuOpen) {
            tracker.persistSettings();
        }
        dirty = true;
    }

    if (m_menuOpen) {
        handleMenuInput(tracker, cfg, dirty);
    }

    TrackerSnapshot snap = tracker.getSnapshot();

    if (m_menuOpen) {
        auto filter = tracker.getFilterCopy();
        uint64_t h = 0xAA11223344556677ULL;
        hashMix(h, 1);
        hashMix(h, static_cast<uint64_t>(m_selectedTab));
        hashMix(h, static_cast<uint64_t>(m_selectedRow));
        hashMix(h, static_cast<uint64_t>(m_scrollOffset));
        hashMix(h, snap.blipsEnabled ? 1 : 0);
        hashMix(h, cfg.showNearbyHud ? 1 : 0);
        hashMix(h, cfg.showAreaSpawns ? 1 : 0);
        hashMix(h, snap.showDeadAnimals ? 1 : 0);
        hashMix(h, snap.wildHorsesOnly ? 1 : 0);
        hashMix(h, static_cast<uint64_t>(snap.blipStyle));
        hashMix(h, static_cast<uint64_t>(snap.colorMode));
        for (char c : snap.customColorHex) hashMix(h, static_cast<uint64_t>(c));
        hashMix(h, static_cast<uint64_t>(snap.nearbyFiltered.size()));
        hashMix(h, static_cast<uint64_t>(snap.areaSpawnableCount));
        for (int i = 0; i < AnimalCatalog::kSpeciesCount; ++i) {
            hashMix(h, (filter.enabled[static_cast<size_t>(i)] ? 10000ULL : 0ULL) +
                       (snap.areaSpawnable[static_cast<size_t>(i)] ? 1000ULL : 0ULL) +
                       static_cast<uint64_t>(snap.nearbyCounts[static_cast<size_t>(i)]));
        }
        if (dirty || !m_visible || h != m_lastRenderHash) {
            m_lastRenderHash = h;
            renderMenu(snap, filter, cfg, gameHwnd);
        }
        return;
    }

    if (!snap.inWorld || !cfg.showNearbyHud || modCtx.isGamblingActive()) {
        hideOverlay();
        return;
    }

    uint64_t h = 0xBB88776655443322ULL;
    hashMix(h, snap.blipsEnabled ? 1 : 0);
    hashMix(h, cfg.showAreaSpawns ? 1 : 0);
    hashMix(h, snap.showDeadAnimals ? 1 : 0);
    hashMix(h, static_cast<uint64_t>(snap.colorMode));
    for (char c : snap.customColorHex) hashMix(h, static_cast<uint64_t>(c));
    hashMix(h, static_cast<uint64_t>(snap.activeSpeciesCount));
    hashMix(h, static_cast<uint64_t>(snap.nearbyFiltered.size()));
    hashMix(h, static_cast<uint64_t>(snap.areaSpawnableCount));
    for (int i = 0; i < AnimalCatalog::kSpeciesCount; ++i) {
        if (snap.areaSpawnable[static_cast<size_t>(i)]) {
            hashMix(h, static_cast<uint64_t>(i + 1));
        }
    }
    int shown = std::min(static_cast<int>(snap.nearbyFiltered.size()), cfg.maxHudRows);
    for (int i = 0; i < shown; ++i) {
        const auto& e = snap.nearbyFiltered[static_cast<size_t>(i)];
        hashMix(h, static_cast<uint64_t>(e.species));
        hashMix(h, static_cast<uint64_t>(std::lround(e.distance)));
        hashMix(h, e.isAlive ? 1 : 0);
        hashMix(h, static_cast<uint64_t>(e.dirKey[4]));
    }

    if (dirty || !m_visible || h != m_lastRenderHash) {
        m_lastRenderHash = h;
        renderHud(snap, cfg, gameHwnd);
    }
}

void TrackerOverlay::commitBitmapToWindow(HBITMAP hbm, int w, int h, HWND gameHwnd, bool centerOnGame, const ModConfig& cfg) {
    RECT rc{};
    if (!GetClientRect(gameHwnd, &rc)) return;
    POINT tl{ rc.left, rc.top };
    POINT br{ rc.right, rc.bottom };
    ClientToScreen(gameHwnd, &tl);
    ClientToScreen(gameHwnd, &br);
    int gw = br.x - tl.x;
    int gh = br.y - tl.y;

    int x = tl.x + cfg.marginX;
    int y = tl.y + cfg.marginY;
    if (centerOnGame) {
        x = tl.x + std::max(16, (gw - w) / 2);
        y = tl.y + std::max(16, (gh - h) / 2);
    } else {
        if (cfg.anchor == OverlayAnchor::TopRight || cfg.anchor == OverlayAnchor::BottomRight) {
            x = br.x - w - cfg.marginX;
        }
        if (cfg.anchor == OverlayAnchor::BottomLeft || cfg.anchor == OverlayAnchor::BottomRight) {
            y = br.y - h - cfg.marginY;
        }
    }

    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);
    HGDIOBJ oldBmp = SelectObject(memDc, hbm);

    POINT dstPt{ x, y };
    SIZE sz{ w, h };
    POINT srcPt{ 0, 0 };
    BLENDFUNCTION bf{};
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;

    UpdateLayeredWindow(m_hwnd, screenDc, &dstPt, &sz, memDc, &srcPt, 0, &bf, ULW_ALPHA);
    if (!m_visible) {
        ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
        m_visible = true;
    }

    SelectObject(memDc, oldBmp);
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);
}

void TrackerOverlay::renderHud(const TrackerSnapshot& snap, const ModConfig& cfg, HWND gameHwnd) {
    RECT rc{};
    GetClientRect(gameHwnd, &rc);
    float resScale = std::clamp(static_cast<float>(rc.bottom - rc.top) / 1080.0f, 0.75f, 1.8f);
    float s = cfg.scale * resScale;

    const ThemePalette& pal = m_theme.palette();
    const float pad = 10.0f * s;
    const float headerH = 30.0f * s;
    const float rowH = 24.0f * s;
    const float rowGap = 3.0f * s;
    const float footerH = 24.0f * s;

    int totalNear = static_cast<int>(snap.nearbyFiltered.size());
    int showRows = std::min(totalNear, cfg.maxHudRows);
    int contentRows = std::max(1, showRows);

    float panelW = 320.0f * s;
    float boxW = panelW - pad * 2.0f;

    FontFamily uiFam(L"Segoe UI");
    Font rowFont(&uiFam, 11.5f * s, FontStyleBold, UnitPixel);
    Font subFont(&uiFam, 10.5f * s, FontStyleRegular, UnitPixel);
    Font areaHdrFont(&uiFam, 10.0f * s, FontStyleBold, UnitPixel);

    bool showAreaBox = cfg.showAreaSpawns && snap.areaSpawnableCount > 0;
    std::wstring areaCsv;
    float areaSectionH = 0.0f;
    float areaHeaderH = 18.0f * s;
    float areaBodyH = 0.0f;
    if (showAreaBox) {
        areaCsv = buildAreaSpawnsCsv(snap, m_i18n);
        Bitmap measBmp(1, 1, PixelFormat32bppPARGB);
        Graphics mg(&measBmp);
        StringFormat sfWrap;
        sfWrap.SetAlignment(StringAlignmentNear);
        sfWrap.SetLineAlignment(StringAlignmentNear);
        RectF layoutRc(0.0f, 0.0f, boxW - 14.0f * s, 260.0f * s);
        RectF boundRc;
        mg.MeasureString(areaCsv.c_str(), -1, &subFont, layoutRc, &sfWrap, &boundRc);
        areaBodyH = std::max(16.0f * s, boundRc.Height + 6.0f * s);
        areaSectionH = pad * 0.6f + areaHeaderH + areaBodyH + 4.0f * s;
    }

    float panelH = headerH + pad * 0.7f
                 + contentRows * rowH + (contentRows - 1) * rowGap
                 + areaSectionH
                 + pad * 0.6f + footerH + pad * 0.5f;

    int bmpW = std::max(1, static_cast<int>(std::ceil(panelW)));
    int bmpH = std::max(1, static_cast<int>(std::ceil(panelH)));

    Bitmap bmp(bmpW, bmpH, PixelFormat32bppPARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    drawPanelFrame(g, panelW, panelH, headerH, pad, s, pal, m_i18n.get("hud.title"), m_i18n.get("hud.hotkeys"));

    SolidBrush primaryBr(toGdiColor(pal.textPrimary));
    SolidBrush secondaryBr(toGdiColor(pal.textSecondary));
    SolidBrush mutedBr(toGdiColor(pal.textMuted));
    SolidBrush accentBr(toGdiColor(pal.textAccent));

    StringFormat sfLeft;
    sfLeft.SetAlignment(StringAlignmentNear);
    sfLeft.SetLineAlignment(StringAlignmentCenter);
    sfLeft.SetFormatFlags(StringFormatFlagsNoWrap);
    sfLeft.SetTrimming(StringTrimmingEllipsisCharacter);

    StringFormat sfRight;
    sfRight.SetAlignment(StringAlignmentFar);
    sfRight.SetLineAlignment(StringAlignmentCenter);
    sfRight.SetFormatFlags(StringFormatFlagsNoWrap);

    float curY = headerH + pad * 0.7f;

    if (showRows == 0) {
        SolidBrush rBr(toGdiColor(pal.rowBg));
        g.FillRectangle(&rBr, pad, curY, boxW, rowH);
        std::wstring msg = snap.blipsEnabled ? m_i18n.get("hud.no_nearby") : m_i18n.get("hud.blips_off");
        RectF tr(pad + 8.0f * s, curY, boxW - 16.0f * s, rowH);
        g.DrawString(msg.c_str(), -1, snap.blipsEnabled ? &subFont : &rowFont, tr, &sfLeft, snap.blipsEnabled ? &mutedBr : &accentBr);
        curY += rowH;
    } else {
        for (int i = 0; i < showRows; ++i) {
            const auto& e = snap.nearbyFiltered[static_cast<size_t>(i)];
            SolidBrush rBr(toGdiColor(pal.rowBg));
            g.FillRectangle(&rBr, pad, curY, boxW, rowH);
            Pen rPen(toGdiColor(pal.rowBorder), 1.0f);
            g.DrawRectangle(&rPen, pad, curY, boxW, rowH);

            BlipRgb rgb = AnimalTracker::resolveDisplayColor(e.category, e.isAlive, snap.colorMode, snap.customColorHex);
            drawColorDot(g, pad + 11.0f * s, curY + rowH * 0.5f, 4.5f * s, toGdiColor(rgb));

            std::wstring spName = m_i18n.get(AnimalCatalog::info(e.species).i18nKey);
            if (!e.isAlive) {
                spName += L" [" + m_i18n.get("hud.dead_tag") + L"]";
            }
            RectF nameRc(pad + 22.0f * s, curY, boxW - 95.0f * s, rowH);
            g.DrawString(spName.c_str(), -1, &rowFont, nameRc, &sfLeft, e.isAlive ? &primaryBr : &mutedBr);

            std::wstring distTxt = std::to_wstring(static_cast<int>(std::lround(e.distance))) + L"m " + m_i18n.get(e.dirKey);
            RectF distRc(pad + boxW - 80.0f * s, curY, 72.0f * s, rowH);
            g.DrawString(distTxt.c_str(), -1, &subFont, distRc, &sfRight, &accentBr);

            curY += rowH + (i + 1 < showRows ? rowGap : 0.0f);
        }
    }

    if (showAreaBox) {
        curY += pad * 0.6f;
        float boxH = areaHeaderH + areaBodyH + 4.0f * s;
        SolidBrush aBr(toGdiColor(pal.rowBg));
        g.FillRectangle(&aBr, pad, curY, boxW, boxH);
        Pen aPen(toGdiColor(pal.rowBorder), 1.0f);
        g.DrawRectangle(&aPen, pad, curY, boxW, boxH);

        std::wstring areaTitle = m_i18n.get("hud.area_spawns_title")
                               + L" (" + std::to_wstring(snap.areaSpawnableCount) + L")";
        RectF ahRc(pad + 7.0f * s, curY + 2.0f * s, boxW - 14.0f * s, areaHeaderH);
        g.DrawString(areaTitle.c_str(), -1, &areaHdrFont, ahRc, &sfLeft, &accentBr);

        StringFormat sfWrap;
        sfWrap.SetAlignment(StringAlignmentNear);
        sfWrap.SetLineAlignment(StringAlignmentNear);
        RectF abRc(pad + 7.0f * s, curY + areaHeaderH + 2.0f * s, boxW - 14.0f * s, areaBodyH);
        g.DrawString(areaCsv.c_str(), -1, &subFont, abRc, &sfWrap, &secondaryBr);

        curY += boxH;
    }

    curY += pad * 0.6f;

    SolidBrush fBr(toGdiColor(pal.footerBg));
    g.FillRectangle(&fBr, pad, curY, boxW, footerH);
    Pen fPen(toGdiColor(pal.footerBorder), 1.0f);
    g.DrawRectangle(&fPen, pad, curY, boxW, footerH);

    std::wstring leftFoot;
    if (!snap.blipsEnabled) {
        leftFoot = m_i18n.get("hud.blips_off");
    } else if (totalNear > showRows) {
        leftFoot = L"+" + std::to_wstring(totalNear - showRows) + m_i18n.get("hud.more_suffix");
    } else {
        leftFoot = m_i18n.get("hud.footer_active_prefix")
                 + std::to_wstring(snap.activeSpeciesCount)
                 + m_i18n.get("hud.footer_active_mid")
                 + std::to_wstring(AnimalCatalog::kSpeciesCount)
                 + m_i18n.get("hud.footer_active_suffix");
    }
    RectF flRc(pad + 8.0f * s, curY, boxW - 16.0f * s, footerH);
    g.DrawString(leftFoot.c_str(), -1, &subFont, flRc, &sfLeft, snap.blipsEnabled ? &secondaryBr : &accentBr);

    HBITMAP hbm = nullptr;
    if (bmp.GetHBITMAP(Color(0, 0, 0, 0), &hbm) == Ok && hbm) {
        commitBitmapToWindow(hbm, bmpW, bmpH, gameHwnd, false, cfg);
        DeleteObject(hbm);
    }
}

void TrackerOverlay::renderMenu(
    const TrackerSnapshot& snap,
    const AnimalCatalog::SpeciesFilter& filter,
    const ModConfig& cfg,
    HWND gameHwnd)
{
    RECT rc{};
    GetClientRect(gameHwnd, &rc);
    float resScale = std::clamp(static_cast<float>(rc.bottom - rc.top) / 1080.0f, 0.75f, 1.8f);
    float s = cfg.scale * resScale;

    const ThemePalette& pal = m_theme.palette();
    const float pad = 12.0f * s;
    const float headerH = 34.0f * s;
    const float tabH = 26.0f * s;
    const float rowH = 28.0f * s;
    const float rowGap = 3.0f * s;
    const float statusH = 24.0f * s;
    const float footerH = 38.0f * s;

    bool isOptionsTab = (m_selectedTab == kOptionsTabIndex);
    bool isAreaTab = (m_selectedTab == kAreaTabIndex);
    std::vector<AnimalSpecies> list;
    int totalRows = kOptionsRowCount;
    if (!isOptionsTab) {
        if (isAreaTab) {
            list = buildAreaSpeciesList(snap);
            totalRows = list.empty() ? 0 : (kSpeciesActionHeaderRows + static_cast<int>(list.size()));
        } else {
            list = filter.speciesForTab(m_selectedTab);
            totalRows = kSpeciesActionHeaderRows + static_cast<int>(list.size());
        }
    }
    int visibleRows = std::min(kMenuVisibleRows, std::max(1, totalRows));

    float panelW = 640.0f * s;
    float listAreaH = kMenuVisibleRows * rowH + (kMenuVisibleRows - 1) * rowGap;
    float panelH = headerH + pad * 0.6f
                 + tabH + pad * 0.6f
                 + listAreaH + pad * 0.6f
                 + statusH + pad * 0.4f
                 + footerH + pad * 0.6f;

    int bmpW = std::max(1, static_cast<int>(std::ceil(panelW)));
    int bmpH = std::max(1, static_cast<int>(std::ceil(panelH)));

    Bitmap bmp(bmpW, bmpH, PixelFormat32bppPARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    drawPanelFrame(g, panelW, panelH, headerH, pad, s, pal, m_i18n.get("menu.title"), m_i18n.get("menu.hotkeys"));

    FontFamily uiFam(L"Segoe UI");
    Font tabFont(&uiFam, 9.8f * s, FontStyleBold, UnitPixel);
    Font rowFont(&uiFam, 12.0f * s, FontStyleBold, UnitPixel);
    Font subFont(&uiFam, 10.5f * s, FontStyleRegular, UnitPixel);

    SolidBrush primaryBr(toGdiColor(pal.textPrimary));
    SolidBrush secondaryBr(toGdiColor(pal.textSecondary));
    SolidBrush mutedBr(toGdiColor(pal.textMuted));
    SolidBrush accentBr(toGdiColor(pal.textAccent));

    StringFormat sfCenter;
    sfCenter.SetAlignment(StringAlignmentCenter);
    sfCenter.SetLineAlignment(StringAlignmentCenter);
    sfCenter.SetFormatFlags(StringFormatFlagsNoWrap);
    sfCenter.SetTrimming(StringTrimmingEllipsisCharacter);

    StringFormat sfLeft;
    sfLeft.SetAlignment(StringAlignmentNear);
    sfLeft.SetLineAlignment(StringAlignmentCenter);
    sfLeft.SetFormatFlags(StringFormatFlagsNoWrap);
    sfLeft.SetTrimming(StringTrimmingEllipsisCharacter);

    StringFormat sfRight;
    sfRight.SetAlignment(StringAlignmentFar);
    sfRight.SetLineAlignment(StringAlignmentCenter);
    sfRight.SetFormatFlags(StringFormatFlagsNoWrap);

    float curY = headerH + pad * 0.6f;
    float boxW = panelW - pad * 2.0f;

    float tabGap = 3.0f * s;
    float tabW = (boxW - (kMenuTabCount - 1) * tabGap) / static_cast<float>(kMenuTabCount);
    for (int t = 0; t < kMenuTabCount; ++t) {
        float tx = pad + t * (tabW + tabGap);
        bool active = (t == m_selectedTab);
        SolidBrush tBr(toGdiColor(active ? pal.tabActiveBg : pal.tabBg));
        g.FillRectangle(&tBr, tx, curY, tabW, tabH);
        Pen tPen(toGdiColor(active ? pal.tabActiveBorder : pal.rowBorder), active ? 1.5f : 1.0f);
        g.DrawRectangle(&tPen, tx, curY, tabW, tabH);

        std::wstring tName = m_i18n.get(AnimalCatalog::categoryI18nKey(t));
        RectF tRc(tx + 2.0f * s, curY, tabW - 4.0f * s, tabH);
        g.DrawString(tName.c_str(), -1, &tabFont, tRc, &sfCenter, active ? &primaryBr : &mutedBr);
    }

    curY += tabH + pad * 0.6f;

    float listStartY = curY;
    float rowW = (totalRows > kMenuVisibleRows) ? (boxW - 10.0f * s) : boxW;

    if (isOptionsTab) {
        struct OptionRow {
            std::wstring label;
            std::wstring value;
            bool isCheckbox;
            bool checked;
            bool hasSwatch;
            BlipRgb swatch;
            bool isHighlighted;
        };

        std::wstring onStr = m_i18n.get("opt.on");
        std::wstring offStr = m_i18n.get("opt.off");
        BlipRgb curSingleRgb = AnimalCatalog::parseHexRgb(snap.customColorHex);

        OptionRow rows[kOptionsRowCount] = {
            { m_i18n.get("opt.map_blips"),    snap.blipsEnabled ? onStr : offStr,    true,  snap.blipsEnabled,    false, {},           snap.blipsEnabled },
            { m_i18n.get("opt.nearby_hud"),   cfg.showNearbyHud ? onStr : offStr,    true,  cfg.showNearbyHud,    false, {},           cfg.showNearbyHud },
            { m_i18n.get("opt.area_spawns"),  cfg.showAreaSpawns ? onStr : offStr,   true,  cfg.showAreaSpawns,   false, {},           cfg.showAreaSpawns },
            { m_i18n.get("opt.show_dead"),    snap.showDeadAnimals ? onStr : offStr, true,  snap.showDeadAnimals, false, {},           snap.showDeadAnimals },
            { m_i18n.get("opt.wild_horses"),  snap.wildHorsesOnly ? onStr : offStr,  true,  snap.wildHorsesOnly,  false, {},           snap.wildHorsesOnly },
            { m_i18n.get("opt.blip_icon"),    m_i18n.get(blipStyleI18nKey(snap.blipStyle)), false, false, false, {}, true },
            { m_i18n.get("opt.color_mode"),   m_i18n.get(snap.colorMode == AnimalColorMode::Single ? "opt.color_single" : "opt.color_category"), false, false, false, {}, true },
            { m_i18n.get("opt.single_color"), formatColorName(snap.customColorHex, m_i18n), false, false, true, curSingleRgb, snap.colorMode == AnimalColorMode::Single },
            { m_i18n.get("opt.reset_wild"),   m_i18n.get("opt.apply_action"),        false, false, false, {}, true }
        };

        for (int idx = 0; idx < kOptionsRowCount; ++idx) {
            bool selected = (idx == m_selectedRow);
            SolidBrush rBr(toGdiColor(selected ? pal.rowSelectedBg : pal.rowBg));
            g.FillRectangle(&rBr, pad, curY, rowW, rowH);
            Pen rPen(toGdiColor(selected ? pal.rowSelectedBorder : pal.rowBorder), selected ? 1.5f : 1.0f);
            g.DrawRectangle(&rPen, pad, curY, rowW, rowH);

            float labelX = pad + 10.0f * s;
            if (rows[idx].isCheckbox) {
                float cbSize = 15.0f * s;
                float cbX = pad + 8.0f * s;
                float cbY = curY + (rowH - cbSize) * 0.5f;
                SolidBrush cbBr(toGdiColor(rows[idx].checked ? pal.checkOnBg : pal.checkOffBg));
                g.FillRectangle(&cbBr, cbX, cbY, cbSize, cbSize);
                Pen cbPen(toGdiColor(pal.checkBorder), 1.0f);
                g.DrawRectangle(&cbPen, cbX, cbY, cbSize, cbSize);
                if (rows[idx].checked) {
                    Pen tickPen(Color(255, 10, 14, 18), std::max(1.8f, 2.0f * s));
                    g.DrawLine(&tickPen, cbX + 3.0f * s, cbY + 8.0f * s, cbX + 6.5f * s, cbY + 11.5f * s);
                    g.DrawLine(&tickPen, cbX + 6.5f * s, cbY + 11.5f * s, cbX + 12.0f * s, cbY + 4.0f * s);
                }
                labelX = cbX + cbSize + 10.0f * s;
            }

            RectF lblRc(labelX, curY, rowW * 0.58f, rowH);
            g.DrawString(rows[idx].label.c_str(), -1, &rowFont, lblRc, &sfLeft,
                         (!rows[idx].isCheckbox || rows[idx].checked) ? &primaryBr : &mutedBr);

            float valRight = pad + rowW - 10.0f * s;
            if (rows[idx].hasSwatch) {
                drawColorDot(g, valRight - 8.0f * s, curY + rowH * 0.5f, 5.5f * s, toGdiColor(rows[idx].swatch));
                valRight -= 20.0f * s;
            }
            RectF valRc(pad + rowW * 0.52f, curY, valRight - (pad + rowW * 0.52f), rowH);
            g.DrawString(rows[idx].value.c_str(), -1, &rowFont, valRc, &sfRight, rows[idx].isHighlighted ? &accentBr : &mutedBr);

            curY += rowH + rowGap;
        }
    } else if (isAreaTab && list.empty()) {
        SolidBrush rBr(toGdiColor(pal.rowBg));
        g.FillRectangle(&rBr, pad, curY, rowW, rowH);
        Pen rPen(toGdiColor(pal.rowBorder), 1.0f);
        g.DrawRectangle(&rPen, pad, curY, rowW, rowH);
        std::wstring emptyMsg = m_i18n.get("menu.area_empty");
        RectF eRc(pad + 10.0f * s, curY, rowW - 20.0f * s, rowH);
        g.DrawString(emptyMsg.c_str(), -1, &subFont, eRc, &sfLeft, &mutedBr);
    } else {
        std::wstring areaTag = m_i18n.get("menu.area_tag");
        for (int vis = 0; vis < visibleRows; ++vis) {
            int idx = m_scrollOffset + vis;
            if (idx >= totalRows) break;

            bool selected = (idx == m_selectedRow);
            SolidBrush rBr(toGdiColor(selected ? pal.rowSelectedBg : pal.rowBg));
            g.FillRectangle(&rBr, pad, curY, rowW, rowH);
            Pen rPen(toGdiColor(selected ? pal.rowSelectedBorder : pal.rowBorder), selected ? 1.5f : 1.0f);
            g.DrawRectangle(&rPen, pad, curY, rowW, rowH);

            if (idx < kSpeciesActionHeaderRows) {
                std::wstring actTxt = (idx == 0)
                    ? m_i18n.get("menu.action_select_all")
                    : m_i18n.get("menu.action_deselect_all");
                RectF actRc(pad + 10.0f * s, curY, rowW - 20.0f * s, rowH);
                g.DrawString(actTxt.c_str(), -1, &rowFont, actRc, &sfLeft, &accentBr);
            } else {
                AnimalSpecies sp = list[static_cast<size_t>(idx - kSpeciesActionHeaderRows)];
                const SpeciesInfo& spInfo = AnimalCatalog::info(sp);
                bool checked = filter.isEnabled(sp);
                int nearCnt = snap.nearbyCounts[static_cast<size_t>(sp)];
                bool spawnsHere = snap.areaSpawnable[static_cast<size_t>(sp)];

                float cbSize = 15.0f * s;
                float cbX = pad + 8.0f * s;
                float cbY = curY + (rowH - cbSize) * 0.5f;
                SolidBrush cbBr(toGdiColor(checked ? pal.checkOnBg : pal.checkOffBg));
                g.FillRectangle(&cbBr, cbX, cbY, cbSize, cbSize);
                Pen cbPen(toGdiColor(pal.checkBorder), 1.0f);
                g.DrawRectangle(&cbPen, cbX, cbY, cbSize, cbSize);
                if (checked) {
                    Pen tickPen(Color(255, 10, 14, 18), std::max(1.8f, 2.0f * s));
                    g.DrawLine(&tickPen, cbX + 3.0f * s, cbY + 8.0f * s, cbX + 6.5f * s, cbY + 11.5f * s);
                    g.DrawLine(&tickPen, cbX + 6.5f * s, cbY + 11.5f * s, cbX + 12.0f * s, cbY + 4.0f * s);
                }

                BlipRgb rgb = AnimalTracker::resolveDisplayColor(spInfo.category, true, snap.colorMode, snap.customColorHex);
                drawColorDot(g, cbX + cbSize + 13.0f * s, curY + rowH * 0.5f, 5.0f * s, toGdiColor(rgb));

                std::wstring spLabel = m_i18n.get(spInfo.i18nKey);
                if (m_selectedTab == 0 || isAreaTab) {
                    spLabel += L"  (" + m_i18n.get(AnimalCatalog::categoryI18nKey(static_cast<int>(spInfo.category) + 1)) + L")";
                }
                RectF nameRc(cbX + cbSize + 25.0f * s, curY, rowW - 165.0f * s, rowH);
                g.DrawString(spLabel.c_str(), -1, &rowFont, nameRc, &sfLeft, checked ? &primaryBr : &mutedBr);

                float rightCursor = pad + rowW - 10.0f * s;
                if (nearCnt > 0) {
                    std::wstring cntTxt = std::to_wstring(nearCnt);
                    RectF cntRc(rightCursor - 38.0f * s, curY, 38.0f * s, rowH);
                    g.DrawString(cntTxt.c_str(), -1, &rowFont, cntRc, &sfRight, &accentBr);
                    rightCursor -= 44.0f * s;
                }
                if (spawnsHere && !isAreaTab) {
                    RectF tagRc(rightCursor - 56.0f * s, curY, 56.0f * s, rowH);
                    g.DrawString(areaTag.c_str(), -1, &tabFont, tagRc, &sfRight, &secondaryBr);
                }
            }

            curY += rowH + rowGap;
        }
    }

    if (totalRows > kMenuVisibleRows) {
        float sbX = pad + boxW - 5.0f * s;
        SolidBrush sbTrack(toGdiColor(pal.rowBg));
        g.FillRectangle(&sbTrack, sbX, listStartY, 4.0f * s, listAreaH);

        float thumbRatio = static_cast<float>(kMenuVisibleRows) / static_cast<float>(totalRows);
        float thumbH = std::max(18.0f * s, listAreaH * thumbRatio);
        float maxScroll = static_cast<float>(totalRows - kMenuVisibleRows);
        float thumbY = listStartY + (static_cast<float>(m_scrollOffset) / maxScroll) * (listAreaH - thumbH);
        SolidBrush sbThumb(toGdiColor(pal.textAccent));
        g.FillRectangle(&sbThumb, sbX, thumbY, 4.0f * s, thumbH);
    }

    curY = listStartY + listAreaH + pad * 0.6f;

    SolidBrush stBr(toGdiColor(pal.rowBg));
    g.FillRectangle(&stBr, pad, curY, boxW, statusH);
    Pen stPen(toGdiColor(pal.rowBorder), 1.0f);
    g.DrawRectangle(&stPen, pad, curY, boxW, statusH);

    std::wstring blipsTxt = m_i18n.get(snap.blipsEnabled ? "menu.blips_status_on" : "menu.blips_status_off");
    RectF stLeftRc(pad + 8.0f * s, curY, boxW * 0.55f, statusH);
    g.DrawString(blipsTxt.c_str(), -1, &tabFont, stLeftRc, &sfLeft, snap.blipsEnabled ? &accentBr : &mutedBr);

    std::wstring nearTxt = m_i18n.get("menu.nearby_prefix") + std::to_wstring(snap.nearbyFiltered.size())
                         + L"  |  " + std::to_wstring(filter.countEnabled()) + L"/" + std::to_wstring(AnimalCatalog::kSpeciesCount);
    RectF stRightRc(pad + boxW * 0.45f, curY, boxW * 0.55f - 8.0f * s, statusH);
    g.DrawString(nearTxt.c_str(), -1, &tabFont, stRightRc, &sfRight, &secondaryBr);

    curY += statusH + pad * 0.4f;

    SolidBrush fBr(toGdiColor(pal.footerBg));
    g.FillRectangle(&fBr, pad, curY, boxW, footerH);
    Pen fPen(toGdiColor(pal.footerBorder), 1.0f);
    g.DrawRectangle(&fPen, pad, curY, boxW, footerH);

    std::wstring line1 = m_i18n.get("menu.controls_line1");
    std::wstring line2 = m_i18n.get("menu.controls_line2");
    RectF f1Rc(pad + 8.0f * s, curY + 3.0f * s, boxW - 16.0f * s, 16.0f * s);
    RectF f2Rc(pad + 8.0f * s, curY + 19.0f * s, boxW - 16.0f * s, 16.0f * s);
    g.DrawString(line1.c_str(), -1, &subFont, f1Rc, &sfLeft, &secondaryBr);
    g.DrawString(line2.c_str(), -1, &subFont, f2Rc, &sfLeft, &mutedBr);

    HBITMAP hbm = nullptr;
    if (bmp.GetHBITMAP(Color(0, 0, 0, 0), &hbm) == Ok && hbm) {
        commitBitmapToWindow(hbm, bmpW, bmpH, gameHwnd, true, cfg);
        DeleteObject(hbm);
    }
}
