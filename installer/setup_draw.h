// Drawing helpers for the setup window: same palette and shapes as the Voice Lab app.
#pragma once
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
namespace Gdiplus
{
using std::max;
using std::min;
} // namespace Gdiplus
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")
namespace gp = Gdiplus;

struct Rgb
{
    BYTE r, g, b;
    COLORREF Ref() const { return RGB(r, g, b); }
    gp::Color C(BYTE a = 255) const { return gp::Color(a, r, g, b); }
};
const Rgb kBg{246, 245, 242}, kCard{255, 255, 255}, kLine{229, 227, 222}, kInk{32, 35, 40}, kMuted{108, 112, 118},
    kFaint{165, 168, 172}, kAccent{20, 108, 128}, kAccentHot{14, 92, 110}, kAccentSoft{225, 239, 242},
    kRec{212, 72, 66}, kGood{52, 138, 88}, kSoft{241, 240, 236};

inline double dpi = 1;
inline int S(double v) { return int(std::lround(v * dpi)); }
inline gp::Graphics *g = nullptr;
inline HDC dc = nullptr;

inline RECT Rc(int x, int y, int w, int h) { return {x, y, x + w, y + h}; }
inline gp::RectF RF(const RECT &r)
{
    return gp::RectF(float(r.left), float(r.top), float(r.right - r.left), float(r.bottom - r.top));
}
inline void Round(const RECT &r, float radius, gp::Color fill, gp::Color border = gp::Color(0, 0, 0, 0))
{
    gp::RectF f = RF(r);
    if (border.GetA())
    {
        f.X += .5f;
        f.Y += .5f;
        f.Width -= 1;
        f.Height -= 1;
    }
    gp::GraphicsPath p;
    float d = std::min({radius * 2, f.Width, f.Height});
    if (d <= .5f)
        p.AddRectangle(f);
    else
    {
        p.AddArc(f.X, f.Y, d, d, 180, 90);
        p.AddArc(f.GetRight() - d, f.Y, d, d, 270, 90);
        p.AddArc(f.GetRight() - d, f.GetBottom() - d, d, d, 0, 90);
        p.AddArc(f.X, f.GetBottom() - d, d, d, 90, 90);
        p.CloseFigure();
    }
    if (fill.GetA())
    {
        gp::SolidBrush b(fill);
        g->FillPath(&b, &p);
    }
    if (border.GetA())
    {
        gp::Pen pen(border, 1);
        g->DrawPath(&pen, &p);
    }
}
inline void Text(RECT r, const std::wstring &s, HFONT f, Rgb color,
                 UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS)
{
    g->Flush(gp::FlushIntentionSync);
    auto old = SelectObject(dc, f);
    SetTextColor(dc, color.Ref());
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s.c_str(), -1, &r, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}
inline int TextWidth(const std::wstring &s, HFONT f)
{
    auto old = SelectObject(dc, f);
    SIZE size{};
    GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &size);
    SelectObject(dc, old);
    return size.cx;
}

// Gentle sound waves for the header band.
inline void Waves(const RECT &band, double phase)
{
    float w = float(band.right - band.left), mid = float(band.bottom - S(26));
    for (int k = 0; k < 3; ++k)
    {
        std::vector<gp::PointF> pts;
        double amp = S(10 + 7 * k), freq = 1.6 + .55 * k, shift = phase * (0.6 + .3 * k) + k * 1.7;
        for (int x = 0; x <= int(w); x += 3)
        {
            double t = x / w;
            double envelope = std::sin(3.14159 * t); // fade at the edges
            pts.emplace_back(float(band.left + x),
                             float(mid + amp * envelope * std::sin(t * 6.2832 * freq + shift)));
        }
        gp::Pen pen(kAccent.C(BYTE(38 - 9 * k)), float(S(2)));
        pen.SetLineJoin(gp::LineJoinRound);
        g->DrawLines(&pen, pts.data(), int(pts.size()));
    }
}

inline void Logo(const RECT &r, HFONT icon)
{
    gp::LinearGradientBrush brush(gp::PointF(0, float(r.top)), gp::PointF(0, float(r.bottom)),
                                  gp::Color(255, 28, 128, 150), gp::Color(255, 14, 88, 106));
    gp::GraphicsPath p;
    float d = float(r.right - r.left) * .48f;
    gp::RectF f = RF(r);
    p.AddArc(f.X, f.Y, d, d, 180, 90);
    p.AddArc(f.GetRight() - d, f.Y, d, d, 270, 90);
    p.AddArc(f.GetRight() - d, f.GetBottom() - d, d, d, 0, 90);
    p.AddArc(f.X, f.GetBottom() - d, d, d, 90, 90);
    p.CloseFigure();
    // soft shadow
    for (int i = 4; i >= 1; --i)
        Round({r.left - i, r.top + i + S(2), r.right + i, r.bottom + i + S(3)}, d / 2 + i, gp::Color(6, 14, 60, 72));
    g->FillPath(&brush, &p);
    Text(r, L"", icon, kCard, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// Toggle switch; returns its full hit rectangle (switch + label).
inline RECT Toggle(int x, int y, bool on, bool hot, const std::wstring &label, HFONT font)
{
    RECT track = Rc(x, y, S(40), S(22));
    Round(track, float(S(11)), on ? (hot ? kAccentHot.C() : kAccent.C()) : (hot ? gp::Color(255, 200, 199, 194) : kLine.C()));
    float knob = float(S(16)), kx = float(on ? track.right - S(19) : track.left + S(3));
    gp::SolidBrush white(kCard.C());
    g->FillEllipse(&white, kx, float(track.top + S(3)), knob, knob);
    int tw = TextWidth(label, font);
    Text({track.right + S(12), y - S(4), track.right + S(14) + tw, y + S(26)}, label, font, kInk);
    return {x, y - S(4), track.right + S(14) + tw, y + S(26)};
}
