#pragma once
// pecas de ferro: varoes dobrados como uma so peca, ganchos, emendas e comprimento de corte
#include "Rebar.hpp"
#include <cmath>
#include <map>
#include <tuple>
#include <vector>
namespace pecas {
const double Stock = 12.0, Lap = 50.0, Hook = 10.0; // m; diametros
struct Peca { int diam; bool closed; std::vector<rebar::P3> pts; std::vector<long> lados; double corte; }; // lados em mm, corte em m
inline double Dist (const rebar::P3& a, const rebar::P3& b) { return std::sqrt ((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
inline std::vector<rebar::Bar> Emendar (const std::vector<rebar::Bar>& bars)
{
    std::vector<rebar::Bar> out;
    for (const auto& bar : bars) {
        const double len = Dist (bar.a, bar.b), lap = Lap * bar.diamMm / 1000.0;
        if (len <= Stock) { out.push_back (bar); continue; }
        auto at = [&] (double s) { const double t = s / len; return rebar::P3 { bar.a.x + (bar.b.x - bar.a.x) * t, bar.a.y + (bar.b.y - bar.a.y) * t, bar.a.z + (bar.b.z - bar.a.z) * t }; };
        double s = 0;
        const double part = Stock - 0.5; // folga para as dobras das pontas
        while (len - s > part) { out.push_back ({ at (s), at (s + part), bar.diamMm }); s += part - lap; }
        out.push_back ({ at (s), bar.b, bar.diamMm });
    }
    return out;
}
inline std::vector<Peca> Juntar (const std::vector<rebar::Bar>& bars)
{
    using Node = std::tuple<int, long, long, long>;
    auto node = [] (const rebar::P3& p, int d) { return Node (d, std::lround (p.x * 1000), std::lround (p.y * 1000), std::lround (p.z * 1000)); };
    std::map<Node, std::vector<size_t>> at;
    for (size_t i = 0; i < bars.size (); ++i) { at[node (bars[i].a, bars[i].diamMm)].push_back (i); at[node (bars[i].b, bars[i].diamMm)].push_back (i); }
    std::vector<bool> used (bars.size (), false);
    std::vector<Peca> out;
    auto walk = [&] (size_t i, Node from) {
        const Node start = from;
        Peca p { bars[i].diamMm, false, {}, {}, 0 };
        for (;;) {
            used[i] = true;
            const bool fwd = node (bars[i].a, p.diam) == from;
            if (p.pts.empty ()) p.pts.push_back (fwd ? bars[i].a : bars[i].b);
            p.pts.push_back (fwd ? bars[i].b : bars[i].a);
            from = node (p.pts.back (), p.diam);
            const auto& n = at[from];
            if (n.size () != 2) break;
            const size_t next = used[n[0]] ? n[1] : n[0];
            if (used[next]) break;
            i = next;
        }
        p.closed = p.pts.size () > 3 && from == start;
        double total = 0;
        for (size_t k = 1; k < p.pts.size (); ++k) { const double l = Dist (p.pts[k - 1], p.pts[k]); p.lados.push_back (std::lround (l * 1000)); total += l; }
        const double d = p.diam / 1000.0, raio = (p.diam <= 16 ? 2.5 : 4.0) * d; // raio no eixo (mandril 4 ou 7 diametros)
        const double desconto = (2.0 - 1.5707963) * raio;
        p.corte = total - (p.lados.size () - 1) * desconto + (p.closed ? 2 * Hook * d : 0.0);
        out.push_back (p);
    };
    for (const auto& n : at)
        if (n.second.size () != 2)
            for (size_t i : n.second) if (!used[i]) walk (i, n.first);
    for (size_t i = 0; i < bars.size (); ++i) if (!used[i]) walk (i, node (bars[i].a, bars[i].diamMm));
    return out;
}
inline std::vector<rebar::Bar> Desenho (const std::vector<rebar::Bar>& bars) // com emendas e ganchos
{
    // varao continuo + troco de emenda ao lado: sobrepor no mesmo eixo fazia o Archicad esconder esse troco
    std::vector<rebar::Bar> out = bars;
    double mx = 0, my = 0;
    for (const auto& bar : bars) { mx += (bar.a.x + bar.b.x) / 2; my += (bar.a.y + bar.b.y) / 2; }
    if (!bars.empty ()) { mx /= bars.size (); my /= bars.size (); }
    for (const auto& bar : bars) {
        const double len = Dist (bar.a, bar.b), d = bar.diamMm / 1000.0, lap = Lap * d, part = Stock - 0.5;
        if (len <= Stock) continue;
        const double ux = (bar.b.x - bar.a.x) / len, uy = (bar.b.y - bar.a.y) / len, uz = (bar.b.z - bar.a.z) / len, h = std::hypot (ux, uy);
        double nx = h > 1e-6 ? -uy / h : 1, ny = h > 1e-6 ? ux / h : 0;
        if (nx * (mx - bar.a.x) + ny * (my - bar.a.y) < 0) { nx = -nx; ny = -ny; } // para dentro da peca
        auto at = [&] (double t) { return rebar::P3 { bar.a.x + ux * t + nx * d, bar.a.y + uy * t + ny * d, bar.a.z + uz * t }; };
        for (double s = 0; len - s > part; s += part - lap) out.push_back ({ at (s + part - lap), at (s + part), bar.diamMm });
    }
    for (const Peca& p : Juntar (out)) {
        if (!p.closed) continue;
        const rebar::P3 c = p.pts[0], a = p.pts[1], b = p.pts[p.pts.size () - 2];
        const double la = Dist (c, a), lb = Dist (c, b), h = Hook * p.diam / 1000.0 / 1.41421356;
        if (la < 1e-6 || lb < 1e-6) continue;
        const rebar::P3 u { (a.x - c.x) / la, (a.y - c.y) / la, (a.z - c.z) / la }, v { (b.x - c.x) / lb, (b.y - c.y) / lb, (b.z - c.z) / lb };
        for (double f : { 0.0, 1.0 }) {
            const double o = f * p.diam / 1000.0;
            const rebar::P3 s { c.x + u.x * o, c.y + u.y * o, c.z + u.z * o };
            out.push_back ({ s, { s.x + (u.x + v.x) * h, s.y + (u.y + v.y) * h, s.z + (u.z + v.z) * h }, p.diam });
        }
    }
    return out;
}
}
