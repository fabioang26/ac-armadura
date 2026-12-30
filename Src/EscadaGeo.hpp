#pragma once
// lanco recto: x = desenvolvimento, y = largura (centrada), z = altura; medidas em mm, varoes em metros
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "Rebar.hpp"
#include "SapataGeo.hpp"
namespace rebar {
struct Stair { double width = 1200, steps = 16, going = 280, rise = 175, thick = 150, cover = 25,
    diam = 12, spac = 150, distDiam = 8, distSpac = 200, topDiam = 10, anchor = 500, level = 0; };
inline bool StairBars (const Stair& s, std::vector<Bar>& out, std::string& err)
{
    const int n = int (s.steps + 0.5);
    const double w = s.width / 1000, g = s.going / 1000, r = s.rise / 1000, e = s.thick / 1000,
        c = s.cover / 1000, d = s.diam / 1000, dd = s.distDiam / 1000, a = s.anchor / 1000, z0 = s.level / 1000;
    if (n < 2 || n > 30 || w < 0.6 || w > 4 || g < 0.2 || g > 0.45 || r < 0.1 || r > 0.25) { err = "degraus: 2 a 30, largura 600 a 4000, piso 200 a 450, espelho 100 a 250 mm"; return false; }
    if (e < 0.1 || e > 0.4 || c < 0.02 || c > 0.05 || e - 2 * c - d - dd < 0.02) { err = "espessura da laje ou recobrimento invalido"; return false; }
    if (s.spac < 50 || s.spac > 300 || s.distSpac < 50 || s.distSpac > 400 || a < 0.1 || a > 2) { err = "espacamento ou amarracao invalida"; return false; }
    const double L = n * g, H = n * r, t = r / g, cs = std::cos (std::atan (t));
    auto seg = [&] (double x1, double y, double z1, double x2, double z2, double diam) {
        out.push_back ({ { x1, y, z0 + z1 }, { x2, y, z0 + z2 }, int (diam + 0.5) });
    };
    auto across = [&] (double x, double z, double diam) {
        out.push_back ({ { x, -w / 2 + c, z0 + z }, { x, w / 2 - c, z0 + z }, int (diam + 0.5) });
    };
    const double kb = (e - c - d / 2) / cs; // inferior: distancia vertical abaixo dos cantos dos degraus
    // inferior: em cima segue recto para o patim e so depois dobra (nao dobra no canto reentrante)
    const double xi = std::max (0.0, (kb - (e - c - d / 2)) / t), zi = xi * t - kb;
    const double zs = H - c - d / 2, xs = (zs + kb) / t;
    for (double y : Positions (-w / 2 + c + d / 2, w / 2 - c - d / 2, s.spac / 1000)) {
        seg (xi - a, y, zi, xi, zi, s.diam);
        seg (xi, y, zi, xs, zs, s.diam);
        seg (xs, y, zs, xs + a, zs, s.diam);
    }
    const double slope = L / cs;
    for (double u : Positions (0.05, slope - 0.05, s.distSpac / 1000)) {
        const double x = u * cs;
        across (x, x * t - kb + (d + dd) / 2 / cs, s.distDiam);
    }
    if (s.topDiam > 0) { // superior nos apoios, um quarto do vao
        const double dt = s.topDiam / 1000, kt = (c + dt / 2) / cs, zb = -(e - c - dt / 2), xb = (zb + kt) / t;
        for (double y : Positions (-w / 2 + c + dt / 2, w / 2 - c - dt / 2, s.spac / 1000)) {
            seg (xb - a, y, zb, xb, zb, s.topDiam);
            seg (xb, y, zb, L / 4, L / 4 * t - kt, s.topDiam);
            seg (L * 3 / 4, y, L * 3 / 4 * t - kt, L, H - kt, s.topDiam);
            seg (L, y, H - kt, L + a, H - kt, s.topDiam);
        }
    }
    const std::vector<double> ys = Positions (-w / 2 + c, w / 2 - c, s.distSpac / 1000);
    for (int i = 0; i < n; ++i) { // varao de cada degrau e do focinho
        const double x = i * g + c, z = (i + 1) * r - c;
        for (double y : ys) {
            seg (x, y, i * r - std::min (0.08, e - c), x, z, s.distDiam);
            seg (x, y, z, (i + 1) * g, z, s.distDiam);
        }
        across (x, z, s.distDiam);
    }
    return true;
}
}
