#pragma once
// lanco recto: x = desenvolvimento, y = largura (centrada), z = altura; medidas em mm, varoes em metros
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "Rebar.hpp"
#include "SapataGeo.hpp"
namespace rebar {
struct Degrau { double s, z; }; // centro ao longo da subida e cota do topo (m)
struct Stair { double width = 1200, steps = 16, going = 280, rise = 175, thick = 150, cover = 25,
    diam = 12, spac = 150, distDiam = 8, distSpac = 200, topDiam = 10, anchor = 500, level = 0;
    std::vector<Degrau> degraus = {}; }; // vazio = lanco uniforme sem patamares
inline bool StairBars (const Stair& s, std::vector<Bar>& out, std::string& err)
{
    const int n = int (s.steps + 0.5);
    const double w = s.width / 1000, g = s.going / 1000, r = s.rise / 1000, e = s.thick / 1000,
        c = s.cover / 1000, d = s.diam / 1000, dd = s.distDiam / 1000, a = s.anchor / 1000, z0 = s.level / 1000;
    if (n < 2 || n > 30 || w < 0.6 || w > 4 || g < 0.2 || g > 0.45 || r < 0.1 || r > 0.25) { err = "degraus: 2 a 30, largura 600 a 4000, piso 200 a 450, espelho 100 a 250 mm"; return false; }
    if (e < 0.1 || e > 0.4 || c < 0.02 || c > 0.05 || e - 2 * c - d - dd < 0.02) { err = "espessura da laje ou recobrimento invalido"; return false; }
    if (s.spac < 50 || s.spac > 300 || s.distSpac < 50 || s.distSpac > 400 || a < 0.1 || a > 2) { err = "espacamento ou amarracao invalida"; return false; }
    const double t = r / g, cs = std::cos (std::atan (t));
    auto seg = [&] (double x1, double y, double z1, double x2, double z2, double diam) {
        if (std::fabs (x2 - x1) + std::fabs (z2 - z1) > 0.01) out.push_back ({ { x1, y, z0 + z1 }, { x2, y, z0 + z2 }, int (diam + 0.5) });
    };
    auto across = [&] (double x, double z, double diam) {
        out.push_back ({ { x, -w / 2 + c, z0 + z }, { x, w / 2 - c, z0 + z }, int (diam + 0.5) });
    };
    // perfil: inicio e cota de cada nivel (degrau ou patamar)
    std::vector<double> ini, top;
    const std::vector<Degrau>& dg = s.degraus;
    if (dg.size () >= 2) {
        const size_t m = dg.size ();
        for (size_t k = 0; k < m; ++k) {
            const bool antes = k == 0 || dg[k].s - dg[k - 1].s > 1.3 * g, depois = k + 1 == m || dg[k + 1].s - dg[k].s > 1.3 * g;
            const bool patamar = k > 0 && antes && depois && k + 1 < m;
            ini.push_back (patamar ? ini.back () + g : dg[k].s - g / 2);
            top.push_back (dg[k].z - z0);
        }
    } else
        for (int i = 0; i < n; ++i) { ini.push_back (i * g); top.push_back ((i + 1) * r); }
    const size_t m = ini.size ();
    if (m > 80) { err = "escada com demasiados degraus"; return false; }
    const double fim = ini.back () + g;
    // lancos: do primeiro espelho ate ao espelho que chega a um patamar (ou ao piso de cima)
    struct Lanco { double s0, z0, s1, z1; };
    std::vector<Lanco> lancos;
    size_t a0 = 0;
    for (size_t k = 0; k < m; ++k) {
        const bool patamar = k + 1 < m && ini[k + 1] - ini[k] > 1.5 * g;
        if (!patamar && k + 1 < m) continue;
        const double base = a0 == 0 ? top[0] - r : top[a0 - 1];
        if (patamar) lancos.push_back ({ ini[a0], base, ini[k], top[k] });
        else lancos.push_back ({ ini[a0], base, fim, top[k] });
        a0 = k + 1;
    }
    const std::vector<double> ysP = Positions (-w / 2 + c + d / 2, w / 2 - c - d / 2, s.spac / 1000);
    const double kv = e - c - d / 2;
    auto dist = [&] (double x1, double z1, double x2, double z2) { // distribuicao por cima da armadura inferior
        const double comp = std::hypot (x2 - x1, z2 - z1);
        if (comp < 0.15) return;
        for (double u : Positions (0.05, comp - 0.05, s.distSpac / 1000))
            across (x1 + (x2 - x1) * u / comp, z1 + (z2 - z1) * u / comp + (d + dd) / 2, s.distDiam);
    };
    double bAnterior = 0;
    for (size_t j = 0; j < lancos.size (); ++j) {
        const Lanco& l = lancos[j];
        const double b = l.z0 - t * l.s0 - kv / cs;
        const double zi = j == 0 ? l.z0 - kv : lancos[j - 1].z1 - kv; // apoio ou patamar de baixo
        const double xi = (zi - b) / t;
        const double zs = l.z1 - c - d / 2, xs = (zs - b) / t; // segue recto para o patamar de cima
        for (double y : ysP) {
            if (j == 0) seg (xi - a, y, zi, xi, zi, s.diam);
            else seg ((zi - bAnterior) / t - a, y, zi, xi, zi, s.diam); // patamar: dobra so para o lanco seguinte
            seg (xi, y, zi, xs, zs, s.diam);
            seg (xs, y, zs, xs + a, zs, s.diam);
        }
        if (j > 0) dist ((zi - bAnterior) / t, zi, xi, zi); // patamar
        dist (xi, zi, xs, zs);
        bAnterior = b;
    }
    if (s.topDiam > 0 && !lancos.empty ()) { // superior nos apoios, um quarto do lanco
        const double dt = s.topDiam / 1000, kt = (c + dt / 2) / cs;
        const Lanco& p = lancos.front ();
        const Lanco& u = lancos.back ();
        const double bp = p.z0 - t * p.s0 - kt, bu = u.z0 - t * u.s0 - kt, zb = p.z0 - (e - c - dt / 2), xb = (zb - bp) / t;
        const double x1 = p.s0 + (p.s1 - p.s0) / 4, x3 = u.s1 - (u.s1 - u.s0) / 4;
        for (double y : Positions (-w / 2 + c + dt / 2, w / 2 - c - dt / 2, s.spac / 1000)) {
            seg (xb - a, y, zb, xb, zb, s.topDiam);
            seg (xb, y, zb, x1, t * x1 + bp, s.topDiam);
            seg (x3, y, t * x3 + bu, u.s1, t * u.s1 + bu, s.topDiam);
            seg (u.s1, y, t * u.s1 + bu, u.s1 + a, t * u.s1 + bu, s.topDiam);
        }
    }
    const std::vector<double> ys = Positions (-w / 2 + c, w / 2 - c, s.distSpac / 1000);
    for (size_t i = 0; i < m; ++i) { // varao de cada degrau e do focinho
        const double base = i == 0 ? top[0] - r : top[i - 1], x = ini[i] + c, z = top[i] - c;
        for (double y : ys) {
            seg (x, y, base - std::min (0.08, e - c), x, z, s.distDiam);
            seg (x, y, z, ini[i] + g, z, s.distDiam);
        }
        across (x, z, s.distDiam);
    }
    return true;
}
}
