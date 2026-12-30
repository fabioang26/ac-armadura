#pragma once
#include "Rebar.hpp"
namespace rebar {
struct Beam { double cover = 30, spac = 150, endSpac = 100, support = 250; int bot = 12, nBot = 3, top = 10, nTop = 2, st = 8; double extIni = 95, extFim = 95; }; // mm; ext = sobra para alem de cada ponta
// viga local: eixo em x de 0 a len, face superior em zTop; medidas em metros
inline bool BeamBars (double len, double w, double h, double zTop, const Beam& v, std::vector<Bar>& out, std::string& err)
{
    const double c = v.cover / 1000, dt = v.st / 1000.0, sup = v.support / 1000;
    if (len < sup + 0.3) { err = "viga demasiado curta"; return false; }
    auto ext = [] (double mm) { return std::min (std::max (mm, -100.0), 1500.0) / 1000; };
    const double x0 = -ext (v.extIni), x1 = len + ext (v.extFim);
    auto row = [&] (int diam, int n, bool top) {
        const double d = diam / 1000.0, iy = w / 2 - c - dt - d / 2;
        const double z = top ? zTop - c - dt - d / 2 : zTop - h + c + dt + d / 2;
        const double leg = std::min (12 * d, h - 2 * c - 2 * dt) * (top ? -1 : 1);
        for (int i = 0; i < n; ++i) {
            const double y = -iy + 2 * iy * i / (n - 1);
            out.push_back ({ { x0, y, z }, { x1, y, z }, diam });
            out.push_back ({ { x0, y, z }, { x0, y, z + leg }, diam });
            out.push_back ({ { x1, y, z }, { x1, y, z + leg }, diam });
        }
    };
    if (w - 2 * c - 2 * dt < 0.05 || h - 2 * c - 2 * dt < 0.08) { err = "seccao demasiado pequena"; return false; }
    row (v.bot, v.nBot, false);
    row (v.top, v.nTop, true);
    const double ey = w / 2 - c - dt / 2, zb = zTop - h + c + dt / 2, zt = zTop - c - dt / 2;
    auto stirrup = [&] (double x) {
        out.push_back ({ { x, -ey, zb }, { x, ey, zb }, v.st });
        out.push_back ({ { x, ey, zb }, { x, ey, zt }, v.st });
        out.push_back ({ { x, ey, zt }, { x, -ey, zt }, v.st });
        out.push_back ({ { x, -ey, zt }, { x, -ey, zb }, v.st });
    };
    const double a = sup / 2 + 0.05, b = len - sup / 2 - 0.05;
    const double dense = std::min (2 * h, (b - a) / 2); // zona apertada junto aos apoios
    const std::vector<double> l = Positions (a, a + dense, v.endSpac / 1000), r = Positions (b - dense, b, v.endSpac / 1000);
    for (double x : l) stirrup (x);
    if (b - dense - (a + dense) > 0.001) {
        const std::vector<double> m = Positions (a + dense, b - dense, v.spac / 1000);
        for (size_t k = 1; k + 1 < m.size (); ++k) stirrup (m[k]);
        for (double x : r) stirrup (x);
    } else
        for (size_t k = 1; k < r.size (); ++k) stirrup (r[k]);
    return true;
}
}
