#include "core/draw_primitives.hpp"

#include <algorithm>

namespace DrawPrimitives {

using namespace Gdiplus;

void drawPanelFrame(
    Graphics& g,
    float panelW,
    float panelH,
    float headerH,
    float pad,
    float scale,
    const ThemePalette& pal,
    const std::wstring& title,
    const std::wstring& hotkeysText)
{
    SolidBrush bgBr(toGdiColor(pal.panelBg));
    g.FillRectangle(&bgBr, 0.0f, 0.0f, panelW, panelH);

    SolidBrush hdrBr(toGdiColor(pal.headerBg));
    g.FillRectangle(&hdrBr, 0.0f, 0.0f, panelW, headerH);

    Pen borderPen(toGdiColor(pal.panelBorder), std::max(1.0f, 1.5f * scale));
    g.DrawRectangle(&borderPen, 0.5f, 0.5f, panelW - 1.0f, panelH - 1.0f);

    Pen sepPen(toGdiColor(pal.headerSeparator), 1.0f * scale);
    g.DrawLine(&sepPen, 0.0f, headerH, panelW, headerH);

    FontFamily uiFam(L"Segoe UI");
    Font titleFont(&uiFam, 13.5f * scale, FontStyleBold, UnitPixel);
    Font hintFont(&uiFam, 10.0f * scale, FontStyleRegular, UnitPixel);

    StringFormat sfLeft;
    sfLeft.SetAlignment(StringAlignmentNear);
    sfLeft.SetLineAlignment(StringAlignmentCenter);
    sfLeft.SetFormatFlags(StringFormatFlagsNoWrap);
    sfLeft.SetTrimming(StringTrimmingEllipsisCharacter);

    StringFormat sfRight;
    sfRight.SetAlignment(StringAlignmentFar);
    sfRight.SetLineAlignment(StringAlignmentCenter);
    sfRight.SetFormatFlags(StringFormatFlagsNoWrap);

    SolidBrush titleBr(toGdiColor(pal.headerTitle));
    SolidBrush hintBr(toGdiColor(pal.headerHotkeys));

    RectF titleRc(pad, 0.0f, panelW * 0.56f, headerH);
    g.DrawString(title.c_str(), -1, &titleFont, titleRc, &sfLeft, &titleBr);

    RectF hintRc(panelW * 0.44f, 0.0f, panelW * 0.56f - pad, headerH);
    g.DrawString(hotkeysText.c_str(), -1, &hintFont, hintRc, &sfRight, &hintBr);
}

void drawColorDot(
    Graphics& g,
    float cx,
    float cy,
    float radius,
    const Color& fillCol)
{
    SolidBrush dotBr(fillCol);
    g.FillEllipse(&dotBr, cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    Pen ringPen(Color(200, 12, 14, 18), 1.0f);
    g.DrawEllipse(&ringPen, cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
}

}
