#pragma once
// desenho 3D simples (isometrico) dos varoes dentro das janelas
#include "DGNativeContexts.hpp"
static void DrawBars (const DG::UserItemUpdateEvent& ev, const DG::UserItem& item, const std::vector<rebar::Bar>& bars)
{
    NewDisplay::UserItemUpdateNativeContext ctx (ev);
    ctx.Clear ();
    if (!bars.empty ()) {
        auto px = [] (double x, double y, double)   { return (x - y) * 0.866; };
        auto py = [] (double x, double y, double z) { return -((x + y) * 0.5 + z); };
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
        for (const auto& b : bars)
            for (const auto* p : { &b.a, &b.b }) {
                const double u = px (p->x, p->y, p->z), v = py (p->x, p->y, p->z);
                x0 = std::min (x0, u); x1 = std::max (x1, u); y0 = std::min (y0, v); y1 = std::max (y1, v);
            }
        const double w = item.GetClientWidth (), h = item.GetClientHeight ();
        const double k = std::min ((w - 20) / std::max (x1 - x0, 0.01), (h - 20) / std::max (y1 - y0, 0.01));
        const double ox = (w - (x1 - x0) * k) / 2, oy = (h - (y1 - y0) * k) / 2;
        for (const auto& b : bars) {
            const bool vertical = std::fabs (b.a.z - b.b.z) > 0.001;
            if (vertical) ctx.SetForeColor (217, 90, 48); else ctx.SetForeColor (40, 110, 200);
            ctx.MoveTo (float (ox + (px (b.a.x, b.a.y, b.a.z) - x0) * k), float (oy + (py (b.a.x, b.a.y, b.a.z) - y0) * k));
            ctx.LineTo (float (ox + (px (b.b.x, b.b.y, b.b.z) - x0) * k), float (oy + (py (b.b.x, b.b.y, b.b.z) - y0) * k));
        }
    }
}
