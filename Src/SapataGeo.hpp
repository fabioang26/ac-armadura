#pragma once
#include "Rebar.hpp"
namespace rebar {
struct Footing { double cover = 50, spac = 150, colA = 250, colB = 250, starterH = 600, stSpac = 150; int diam = 12, stDiam = 8, starter = 12; bool gaiola = false; }; // mm
// sapata rectangular alinhada com os eixos; zTop e h em metros
inline bool FootingBars (double x0, double x1, double y0, double y1, double zTop, double h, const Footing& f, std::vector<Bar>& out, std::string& err)
{
    const double c = f.cover / 1000, d = f.diam / 1000.0, s = f.spac / 1000, ds = f.starter / 1000.0, dt = f.stDiam / 1000.0;
    const double colC = 0.03, a = f.colA / 1000, b = f.colB / 1000;
    const double zb = zTop - h, z1 = zb + c + d / 2, z2 = z1 + d, up = zTop - c;
    if (up - z2 < 0.05) { err = "sapata demasiado baixa para este recobrimento"; return false; }
    if (x1 - x0 < a + 0.1 || y1 - y0 < b + 0.1) { err = "pilar maior do que a sapata"; return false; }
    for (double y : Positions (y0 + c + d / 2, y1 - c - d / 2, s)) {
        const double l = x0 + c + d / 2, r = x1 - c - d / 2;
        out.push_back ({ { l, y, z1 }, { r, y, z1 }, f.diam });
        out.push_back ({ { l, y, z1 }, { l, y, up }, f.diam });
        out.push_back ({ { r, y, z1 }, { r, y, up }, f.diam });
    }
    for (double x : Positions (x0 + c + d / 2 + d, x1 - c - d / 2 - d, s)) {
        const double l = y0 + c + d / 2, r = y1 - c - d / 2;
        out.push_back ({ { x, l, z2 }, { x, r, z2 }, f.diam });
        out.push_back ({ { x, l, z2 }, { x, l, up }, f.diam });
        out.push_back ({ { x, r, z2 }, { x, r, up }, f.diam });
    }
    if (f.gaiola) { // malha superior e cintas laterais fecham a gaiola
        const double z3 = up - d;
        if (z3 - z2 < 0.05) { err = "sapata demasiado baixa para gaiola"; return false; }
        const double l = x0 + c + d / 2, r = x1 - c - d / 2, t = y0 + c + d / 2, u = y1 - c - d / 2;
        for (double y : Positions (t, u, s)) out.push_back ({ { l, y, up }, { r, y, up }, f.diam });
        for (double x : Positions (l + d, r - d, s)) out.push_back ({ { x, t, z3 }, { x, u, z3 }, f.diam });
        const std::vector<double> niveis = Positions (z2, z3, 0.2);
        for (size_t k = 1; k + 1 < niveis.size (); ++k) {
            const double z = niveis[k];
            out.push_back ({ { l, t, z }, { r, t, z }, f.stDiam });
            out.push_back ({ { r, t, z }, { r, u, z }, f.stDiam });
            out.push_back ({ { r, u, z }, { l, u, z }, f.stDiam });
            out.push_back ({ { l, u, z }, { l, t, z }, f.stDiam });
        }
    }
    const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    const double ix = a / 2 - colC - dt - ds / 2, iy = b / 2 - colC - dt - ds / 2;
    if (ix <= 0 || iy <= 0) { err = "seccao do pilar demasiado pequena"; return false; }
    const double foot = z2 + d / 2 + ds / 2, top = zTop + f.starterH / 1000;
    for (int sx : { -1, 1 }) for (int sy : { -1, 1 }) {
        const double x = cx + sx * ix, y = cy + sy * iy;
        out.push_back ({ { x, y, foot }, { x, y, top }, f.starter });
        out.push_back ({ { x, y, foot }, { x + sx * 0.2, y, foot }, f.starter });
    }
    const double ex = ix + ds / 2 + dt / 2, ey = iy + ds / 2 + dt / 2;
    for (double z : Positions (foot + 0.05, zTop - 0.05, f.stSpac / 1000)) {
        out.push_back ({ { cx - ex, cy - ey, z }, { cx + ex, cy - ey, z }, f.stDiam });
        out.push_back ({ { cx + ex, cy - ey, z }, { cx + ex, cy + ey, z }, f.stDiam });
        out.push_back ({ { cx + ex, cy + ey, z }, { cx - ex, cy + ey, z }, f.stDiam });
        out.push_back ({ { cx - ex, cy + ey, z }, { cx - ex, cy - ey, z }, f.stDiam });
    }
    return true;
}
}
