#pragma once
// ferros de ligacao entre vigas e pilares; metros, cotas no mesmo referencial
#include <algorithm>
#include <cmath>
#include <vector>
#include "Rebar.hpp"
namespace rebar {
struct Longo { double lado, z; int diam; };                 // varao longitudinal da viga
struct VigaNo { double x, y, ux, uy, len, w, h, top; std::vector<Longo> varoes; };
struct PilarNo { double x, y, meio, z0, z1; };
struct Amarracao { double lap = 50, dobra = 15; int diam = 0; }; // em diametros; diam 0 = o da viga
inline int Ligar (const std::vector<VigaNo>& vigas, const std::vector<PilarNo>& pilares, const Amarracao& am, std::vector<Bar>& out)
{
    struct Ponta { size_t viga; double x, y, vx, vy; bool feita; }; // v aponta para dentro da viga
    std::vector<Ponta> pontas;
    for (size_t i = 0; i < vigas.size (); ++i) {
        const VigaNo& v = vigas[i];
        pontas.push_back ({ i, v.x, v.y, v.ux, v.uy, false });
        pontas.push_back ({ i, v.x + v.ux * v.len, v.y + v.uy * v.len, -v.ux, -v.uy, false });
    }
    // desvio lateral de um varao visto da ponta (normal a esquerda de v), encostado ao da viga
    auto lado = [&] (const Ponta& p, const Longo& l) {
        const VigaNo& v = vigas[p.viga];
        const double sinal = p.vx * v.ux + p.vy * v.uy > 0 ? 1 : -1;
        const double t = l.lado * sinal, d = l.diam / 1000.0;
        return t > 0.001 ? t - d : t + d;
    };
    auto diam = [&] (const Longo& l) { return am.diam > 0 ? am.diam : l.diam; };
    auto seg = [&] (double x1, double y1, double z1, double x2, double y2, double z2, int d) {
        if (std::hypot (x2 - x1, y2 - y1) + std::fabs (z2 - z1) > 0.02) out.push_back ({ { x1, y1, z1 }, { x2, y2, z2 }, d });
    };
    int nos = 0;
    // 1. continuidade e cantos: duas pontas que se encontram
    for (size_t i = 0; i < pontas.size (); ++i)
        for (size_t j = i + 1; j < pontas.size (); ++j) {
            Ponta& a = pontas[i];
            Ponta& b = pontas[j];
            if (a.feita || b.feita || a.viga == b.viga || std::hypot (a.x - b.x, a.y - b.y) > 0.6 ||
                std::fabs (vigas[a.viga].top - vigas[b.viga].top) > 0.4) continue;
            const double dot = a.vx * b.vx + a.vy * b.vy, cruz = a.vx * b.vy - a.vy * b.vx;
            if (dot < -0.95) { // em linha: varao recto a passar o no
                for (const Longo& l : vigas[a.viga].varoes) {
                    const double s = lado (a, l), L = am.lap * diam (l) / 1000.0;
                    const double cx = (a.x + b.x) / 2 - a.vy * s, cy = (a.y + b.y) / 2 + a.vx * s;
                    seg (cx - a.vx * L, cy - a.vy * L, l.z, cx + a.vx * L, cy + a.vy * L, l.z, diam (l));
                }
            } else if (std::fabs (cruz) > 0.3) { // canto: varao em L em planta, exterior com exterior
                auto ordem = [&] (const Ponta& p, const Ponta& o, bool cima) {
                    const VigaNo& v = vigas[p.viga];
                    std::vector<std::pair<double, Longo>> r;
                    for (const Longo& l : v.varoes)
                        if ((l.z > v.top - v.h / 2) == cima) {
                            const double s = lado (p, l);
                            r.push_back ({ s * (-p.vy * o.vx + p.vx * o.vy), l });
                        }
                    std::sort (r.begin (), r.end (), [] (const auto& m, const auto& n) { return m.first < n.first; });
                    return r;
                };
                for (bool cima : { true, false }) {
                    const auto ra = ordem (a, b, cima), rb = ordem (b, a, cima);
                    const size_t n = std::min (ra.size (), rb.size ());
                    for (size_t k = 0; k < n; ++k) {
                        const Longo& la = ra[k].second;
                        const double sa = lado (a, la), sb = lado (b, rb[k].second), L = am.lap * diam (la) / 1000.0;
                        const double ax = a.x - a.vy * sa, ay = a.y + a.vx * sa, bx = b.x - b.vy * sb, by = b.y + b.vx * sb;
                        const double t = ((bx - ax) * b.vy - (by - ay) * b.vx) / cruz;
                        const double X = ax + a.vx * t, Y = ay + a.vy * t;
                        seg (X + a.vx * L, Y + a.vy * L, la.z, X, Y, la.z, diam (la));
                        seg (X, Y, la.z, X + b.vx * L, Y + b.vy * L, la.z, diam (la));
                    }
                }
            } else
                continue;
            a.feita = b.feita = true;
            ++nos;
        }
    // 2. ponta que apoia num pilar ou a meio de outra viga (T): varao em L, dobrado para dentro do apoio
    for (Ponta& p : pontas) {
        if (p.feita) continue;
        const VigaNo& v = vigas[p.viga];
        double cx = 0, cy = 0, meio = 0;
        bool apoio = false;
        for (const PilarNo& c : pilares)
            if (!apoio && std::hypot (c.x - p.x, c.y - p.y) <= c.meio + 0.35 && v.top >= c.z0 && v.top <= c.z1 + 0.8) {
                const double t = (c.x - p.x) * p.vx + (c.y - p.y) * p.vy;
                cx = p.x + p.vx * t; cy = p.y + p.vy * t; meio = c.meio; apoio = true;
            }
        for (size_t j = 0; !apoio && j < vigas.size (); ++j) {
            const VigaNo& o = vigas[j];
            const double cruz = p.vx * o.uy - p.vy * o.ux;
            if (j == p.viga || std::fabs (cruz) < 0.3 || std::fabs (v.top - o.top) > 0.4) continue;
            const double t = ((o.x - p.x) * o.uy - (o.y - p.y) * o.ux) / cruz; // ate ao eixo da outra viga
            const double X = p.x + p.vx * t, Y = p.y + p.vy * t, ao = (X - o.x) * o.ux + (Y - o.y) * o.uy;
            if (std::fabs (t) <= o.w / 2 + 0.35 && ao > -0.1 && ao < o.len + 0.1) { cx = X; cy = Y; meio = o.w / 2; apoio = true; }
        }
        if (!apoio) continue;
        for (const Longo& l : v.varoes) {
            const int d = diam (l);
            const double s = lado (p, l), L = am.lap * d / 1000.0, G = am.dobra * d / 1000.0, fundo = std::max (meio - 0.04, 0.0);
            const double nx = -p.vy * s, ny = p.vx * s;
            const double x0 = cx - p.vx * fundo + nx, y0 = cy - p.vy * fundo + ny;
            const double x1 = cx + p.vx * (meio + L) + nx, y1 = cy + p.vy * (meio + L) + ny;
            seg (x0, y0, l.z, x1, y1, l.z, d);
            seg (x0, y0, l.z, x0, y0, l.z + (l.z > v.top - v.h / 2 ? -G : G), d);
        }
        p.feita = true;
        ++nos;
    }
    return nos;
}
}
