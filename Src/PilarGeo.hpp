#pragma once
#include "Rebar.hpp"
namespace rebar {
struct Column { double cover = 30, spac = 150, lapSpac = 100, lap = 50; int diam = 12, stDiam = 8, na = 2, nb = 2; }; // mm; lap em diametros
// pilar rectangular centrado na origem; a, b, base e h em metros
inline bool ColumnBars (double a, double b, double base, double h, const Column& c, std::vector<Bar>& out, std::string& err)
{
    const double cv = c.cover / 1000, d = c.diam / 1000.0, dt = c.stDiam / 1000.0, lap = c.lap * d;
    const double ix = a / 2 - cv - dt - d / 2, iy = b / 2 - cv - dt - d / 2;
    if (ix < d || iy < d) { err = "seccao demasiado pequena para estes diametros"; return false; }
    if (h < lap + 0.2) { err = "pilar mais baixo do que a emenda"; return false; }
    const double top = base + h + lap; // os varoes sobem para emendar no piso seguinte
    for (int i = 0; i < c.na; ++i)
        for (int j = 0; j < c.nb; ++j) {
            if (i > 0 && i < c.na - 1 && j > 0 && j < c.nb - 1) continue;
            double x = -ix + 2 * ix * i / (c.na - 1);
            const double y = -iy + 2 * iy * j / (c.nb - 1);
            if (i == 0) x += d; else if (i == c.na - 1) x -= d; // encostado ao arranque
            out.push_back ({ { x, y, base }, { x, y, top }, c.diam });
        }
    const double ex = a / 2 - cv - dt / 2, ey = b / 2 - cv - dt / 2;
    auto stirrup = [&] (double z) {
        out.push_back ({ { -ex, -ey, z }, { ex, -ey, z }, c.stDiam });
        out.push_back ({ { ex, -ey, z }, { ex, ey, z }, c.stDiam });
        out.push_back ({ { ex, ey, z }, { -ex, ey, z }, c.stDiam });
        out.push_back ({ { -ex, ey, z }, { -ex, -ey, z }, c.stDiam });
    };
    for (double z : Positions (base + 0.05, base + lap, c.lapSpac / 1000)) stirrup (z);
    const std::vector<double> rest = Positions (base + lap, base + h - 0.05, c.spac / 1000);
    for (size_t k = 1; k < rest.size (); ++k) stirrup (rest[k]);
    return true;
}
}
