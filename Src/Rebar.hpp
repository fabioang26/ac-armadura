#pragma once
// Nucleo de calculo e disposicao de armaduras. Nao depende da API do Archicad.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace rebar {

struct P2 { double x, y; };
struct P3 { double x, y, z; };
struct Bar { P3 a, b; int diamMm; };
using Ring = std::vector<P2>;
using Interval = std::pair<double, double>;
struct Rect { double x0, x1, z0, z1; };   // abertura numa parede (ao longo, em altura)

struct Params {
    double coverMm = 30;
    int diamX = 10, diamY = 8;          // laje: X / Y ; parede: vertical / horizontal
    double spacXMm = 150, spacYMm = 200;
    bool topMesh = false;               // so lajes
    double angleDeg = 0;                // so lajes: direccao dos varoes X
};

struct DesignInput {
    double fck = 25, fyk = 500;         // MPa
    double gk = 2.0, qk = 2.0;          // kN/m2, sem o peso proprio
    double spanM = 0;                   // 0 = usar o menor vao da laje
    double coverMm = 30;
};

struct Suggestion {
    bool ok = false;
    int diamMain = 0, diamSec = 0;
    double spacMainMm = 0, spacSecMm = 0;
    std::string text;
};

inline double BarAreaMm2 (int d)   { return 3.14159265358979 * d * d / 4.0; }
inline double KgPerM (int d)       { return BarAreaMm2 (d) * 7850.0 / 1.0e6; }

inline double Fctm (double fck)    { return 0.30 * std::pow (fck, 2.0 / 3.0); }

// Escolhe diametro e espacamento que garantem asReq (mm2/m)
inline bool PickBars (double asReq, double maxSpac, int minDiam, int& diam, double& spac)
{
    const int diams[] = { 8, 10, 12, 16, 20, 25 };
    for (int d : diams) {
        if (d < minDiam) continue;
        double s = std::min (maxSpac, 1000.0 * BarAreaMm2 (d) / asReq);
        s = std::floor (s / 25.0) * 25.0;
        if (s >= (d < 25 ? 125.0 : 100.0)) { diam = d; spac = s; return true; }
    }
    return false;
}

// Opiniao para laje macica, armada numa direccao, simplesmente apoiada (NP EN 1992-1-1)
inline Suggestion SuggestSlab (double hMm, const DesignInput& in)
{
    Suggestion r;
    char buf[1200];
    if (in.spanM <= 0 || hMm <= 0 || in.fck < 12 || in.fck > 50 || in.fyk <= 0 || in.gk < 0 || in.qk < 0) {
        r.text = "Dados invalidos (fck entre 12 e 50 MPa; vao e cargas positivos).";
        return r;
    }
    const double fyd = in.fyk / 1.15;
    const double self = 25.0 * hMm / 1000.0;
    const double qEd = 1.35 * (self + in.gk) + 1.5 * in.qk;         // kN/m2
    const double med = qEd * in.spanM * in.spanM / 8.0;             // kNm/m
    const double vEd = qEd * in.spanM / 2.0;                        // kN/m
    int diam = 10;
    double spac = 0, d = 0, as = 0, asMin = 0, k = 0;
    for (int pass = 0; pass < 3; ++pass) {
        d = hMm - in.coverMm - diam / 2.0;
        if (d <= 0) { r.text = "Recobrimento maior do que a espessura permite."; return r; }
        k = med * 1.0e6 / (1000.0 * d * d * in.fck);
        if (k > 0.167) { r.text = "Momento demasiado elevado para esta espessura (sem armadura de compressao). Aumente a laje ou reduza o vao."; return r; }
        const double z = std::min (0.95 * d, d * (0.5 + std::sqrt (0.25 - k / 1.134)));
        asMin = std::max (0.26 * Fctm (in.fck) / in.fyk, 0.0013) * 1000.0 * d;
        as = std::max (med * 1.0e6 / (fyd * z), asMin);
        const int before = diam;
        if (!PickBars (as, std::min (3.0 * hMm, 400.0), 8, diam, spac)) { r.text = "Area de aco fora da gama de varoes. Reveja a espessura."; return r; }
        if (diam == before) break;
    }
    d = hMm - in.coverMm - diam / 2.0;
    const double asProv = BarAreaMm2 (diam) * 1000.0 / spac;
    const double asSec = 0.20 * asProv;
    if (!PickBars (asSec, std::min (3.5 * hMm, 450.0), 8, r.diamSec, r.spacSecMm)) return r;

    const double kk = std::min (2.0, 1.0 + std::sqrt (200.0 / d));
    const double rho = std::min (0.02, asProv / (1000.0 * d));
    const double vRdc = std::max (0.12 * kk * std::cbrt (100.0 * rho * in.fck),
                                  0.035 * std::pow (kk, 1.5) * std::sqrt (in.fck)) * d;   // kN/m

    r.ok = true; r.diamMain = diam; r.spacMainMm = spac;
    std::snprintf (buf, sizeof (buf),
        "OPINIAO (nao e projecto de estruturas)\n"
        "Vao %.2f m, h = %.0f mm, d = %.0f mm\n"
        "pEd = %.2f kN/m2; MEd = %.1f kNm/m\n"
        "As = %.0f mm2/m (minimo %.0f)\n"
        "Principal: diam. %d // %.0f mm (%.0f mm2/m)\n"
        "Distribuicao: diam. %d // %.0f mm\n"
        "Corte: VEd = %.1f / VRd,c = %.1f kN/m - %s\n"
        "Nao verificado: flecha, fendilhacao, apoios, consolas.\n"
        "Nao serve para consolas. Confirme com um engenheiro.",
        in.spanM, hMm, d, qEd, med, as, asMin, diam, spac, asProv, r.diamSec, r.spacSecMm,
        vEd, vRdc, vEd <= vRdc ? "OK" : "NAO VERIFICA");
    r.text = buf;
    return r;
}

// Paredes: apenas armaduras minimas. diamMain = vertical, diamSec = horizontal
inline Suggestion SuggestWall (double tMm, const DesignInput& in)
{
    Suggestion r;
    char buf[1000];
    if (tMm <= 0 || in.fck < 12 || in.fck > 50 || in.fyk <= 0) { r.text = "Dados invalidos."; return r; }
    const double asV = 0.002 * 1000.0 * tMm / 2.0;                    // por face
    if (!PickBars (asV, std::min (3.0 * tMm, 400.0), 10, r.diamMain, r.spacMainMm)) return r;
    const double provV = BarAreaMm2 (r.diamMain) * 1000.0 / r.spacMainMm;
    const double asH = std::max (0.25 * provV, 0.001 * 1000.0 * tMm / 2.0);
    if (!PickBars (asH, 400.0, 8, r.diamSec, r.spacSecMm)) return r;
    r.ok = true;
    std::snprintf (buf, sizeof (buf),
        "OPINIAO (nao e projecto de estruturas)\n"
        "Parede com %.0f mm, duas faces\n"
        "Vertical: diam. %d // %.0f mm por face\n"
        "Horizontal: diam. %d // %.0f mm por face\n"
        "Sao so ARMADURAS MINIMAS (EC2 9.6).\n"
        "Nao considera cargas verticais, vento, sismo nem impulso de terras.\n"
        "Muros de suporte e paredes resistentes precisam de calculo por um engenheiro.",
        tMm, r.diamMain, r.spacMainMm, r.diamSec, r.spacSecMm);
    r.text = buf;
    return r;
}

inline std::vector<double> Positions (double lo, double hi, double s)
{
    std::vector<double> v;
    if (hi < lo || s <= 0) return v;
    const int n = std::max (1, (int) std::ceil ((hi - lo) / s - 1e-9));
    if (hi - lo < 1e-6) { v.push_back (lo); return v; }
    for (int i = 0; i <= n; ++i) v.push_back (lo + (hi - lo) * i / n);
    return v;
}

// Troços da recta y = cte dentro do poligono (contorno + furos, regra par-impar)
inline std::vector<Interval> ScanLine (const std::vector<Ring>& rings, double y)
{
    std::vector<double> xs;
    for (const Ring& r : rings) {
        for (size_t i = 0; i < r.size (); ++i) {
            const P2 a = r[i], b = r[(i + 1) % r.size ()];
            if ((a.y <= y && b.y > y) || (b.y <= y && a.y > y))
                xs.push_back (a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y));
        }
    }
    std::sort (xs.begin (), xs.end ());
    std::vector<Interval> out;
    for (size_t i = 0; i + 1 < xs.size (); i += 2) out.push_back ({ xs[i], xs[i + 1] });
    return out;
}

inline std::vector<Interval> Intersect (const std::vector<Interval>& a, const std::vector<Interval>& b)
{
    std::vector<Interval> out;
    for (const auto& i : a)
        for (const auto& j : b) {
            const double lo = std::max (i.first, j.first), hi = std::min (i.second, j.second);
            if (hi > lo) out.push_back ({ lo, hi });
        }
    return out;
}

inline P2 Rot (P2 p, double a) { return { p.x * std::cos (a) - p.y * std::sin (a), p.x * std::sin (a) + p.y * std::cos (a) }; }

// Varoes paralelos a direccao "angle", no nivel z, respeitando o recobrimento c (m)
inline void SlabLayer (const std::vector<Ring>& rings, double angle, double z, int diam, double spac, double c, std::vector<Bar>& out)
{
    std::vector<Ring> local = rings;
    double lo = 1e30, hi = -1e30;
    for (Ring& r : local)
        for (P2& p : r) { p = Rot (p, -angle); lo = std::min (lo, p.y); hi = std::max (hi, p.y); }
    const double edge = c + diam / 2000.0;
    for (double y : Positions (lo + edge, hi - edge, spac)) {
        const double e = edge - 1e-6;
        auto iv = Intersect (ScanLine (local, y), Intersect (ScanLine (local, y - e), ScanLine (local, y + e)));
        for (const auto& s : iv) {
            const double x0 = s.first + c, x1 = s.second - c;
            if (x1 - x0 < 0.10) continue;
            const P2 a = Rot ({ x0, y }, angle), b = Rot ({ x1, y }, angle);
            out.push_back ({ { a.x, a.y, z }, { b.x, b.y, z }, diam });
        }
    }
}

// Menor dimensao em planta, nos eixos da armadura; shortIsX indica a direccao do menor vao
inline double ShortSpan (const std::vector<Ring>& rings, double angle, bool& shortIsX)
{
    double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30;
    if (!rings.empty ())
        for (P2 p : rings[0]) { p = Rot (p, -angle); x0 = std::min (x0, p.x); x1 = std::max (x1, p.x); y0 = std::min (y0, p.y); y1 = std::max (y1, p.y); }
    shortIsX = (x1 - x0) <= (y1 - y0);
    return shortIsX ? x1 - x0 : y1 - y0;
}

// O varao do menor vao fica sempre na camada exterior
inline bool SlabBars (const std::vector<Ring>& rings, double zTop, double h, const Params& p, std::vector<Bar>& out, std::string& err)
{
    const double c = p.coverMm / 1000.0, dx = p.diamX / 1000.0, dy = p.diamY / 1000.0;
    const int meshes = p.topMesh ? 2 : 1;
    if (h < 2 * c + meshes * (dx + dy)) { err = "Laje demasiado fina para este recobrimento e diametros."; return false; }
    const double ang = p.angleDeg * 3.14159265358979 / 180.0;
    bool shortIsX = true;
    ShortSpan (rings, ang, shortIsX);
    const double zBot = zTop - h;
    const double offX = shortIsX ? dx / 2 : dy + dx / 2;
    const double offY = shortIsX ? dx + dy / 2 : dy / 2;
    const double angY = ang + 3.14159265358979 / 2;
    SlabLayer (rings, ang,  zBot + c + offX, p.diamX, p.spacXMm / 1000.0, c, out);
    SlabLayer (rings, angY, zBot + c + offY, p.diamY, p.spacYMm / 1000.0, c, out);
    if (p.topMesh) {
        SlabLayer (rings, ang,  zTop - c - offX, p.diamX, p.spacXMm / 1000.0, c, out);
        SlabLayer (rings, angY, zTop - c - offY, p.diamY, p.spacYMm / 1000.0, c, out);
    }
    return true;
}

inline std::vector<Interval> Subtract (Interval whole, std::vector<Interval> cuts)
{
    std::sort (cuts.begin (), cuts.end ());
    std::vector<Interval> out;
    double from = whole.first;
    for (const auto& k : cuts) {
        if (k.second <= from) continue;
        if (k.first > from) out.push_back ({ from, std::min (k.first, whole.second) });
        from = k.second;
        if (from >= whole.second) break;
    }
    if (from < whole.second) out.push_back ({ from, whole.second });
    return out;
}

// Parede recta. Faces em sA < sB, medidas na perpendicular a esquerda de beg->end.
inline bool WallBars (P2 beg, P2 end, double sA, double sB, double z0, double height,
                      const std::vector<Rect>& openings, const Params& p, std::vector<Bar>& out, std::string& err)
{
    const double len = std::hypot (end.x - beg.x, end.y - beg.y);
    const double c = p.coverMm / 1000.0, dv = p.diamX / 1000.0, dh = p.diamY / 1000.0;
    if (len <= 2 * c || height <= 2 * c) { err = "Parede demasiado pequena."; return false; }
    if (sB - sA < 2 * c + 2 * (dv + dh)) { err = "Parede demasiado fina para duas faces de armadura."; return false; }
    const P2 u { (end.x - beg.x) / len, (end.y - beg.y) / len }, n { -u.y, u.x };
    auto at = [&] (double a, double s, double z) { return P3 { beg.x + u.x * a + n.x * s, beg.y + u.y * a + n.y * s, z0 + z }; };

    const double faces[2][2] = { { sA + c + dh / 2, sA + c + dh + dv / 2 },      // { horizontal, vertical }
                                 { sB - c - dh / 2, sB - c - dh - dv / 2 } };
    for (const auto& f : faces) {
        for (double a : Positions (c + dv / 2, len - c - dv / 2, p.spacXMm / 1000.0)) {
            std::vector<Interval> cuts;
            for (const Rect& o : openings)
                if (a > o.x0 - c - dv / 2 && a < o.x1 + c + dv / 2) cuts.push_back ({ o.z0 - c, o.z1 + c });
            for (const auto& s : Subtract ({ c, height - c }, cuts))
                if (s.second - s.first >= 0.10) out.push_back ({ at (a, f[1], s.first), at (a, f[1], s.second), p.diamX });
        }
        for (double z : Positions (c + dh / 2, height - c - dh / 2, p.spacYMm / 1000.0)) {
            std::vector<Interval> cuts;
            for (const Rect& o : openings)
                if (z > o.z0 - c - dh / 2 && z < o.z1 + c + dh / 2) cuts.push_back ({ o.x0 - c, o.x1 + c });
            for (const auto& s : Subtract ({ c, len - c }, cuts))
                if (s.second - s.first >= 0.10) out.push_back ({ at (s.first, f[0], z), at (s.second, f[0], z), p.diamY });
        }
    }
    return true;
}

inline double Length (const Bar& b) { return std::sqrt (std::pow (b.b.x - b.a.x, 2) + std::pow (b.b.y - b.a.y, 2) + std::pow (b.b.z - b.a.z, 2)); }

struct ScheduleRow { int diam; int count; double metres; double kg; };

inline std::vector<ScheduleRow> Schedule (const std::vector<Bar>& bars)
{
    std::vector<ScheduleRow> rows;
    for (const Bar& b : bars) {
        auto it = std::find_if (rows.begin (), rows.end (), [&] (const ScheduleRow& r) { return r.diam == b.diamMm; });
        if (it == rows.end ()) it = rows.insert (rows.end (), { b.diamMm, 0, 0.0, 0.0 });
        it->count++; it->metres += Length (b); it->kg += Length (b) * KgPerM (b.diamMm);
    }
    std::sort (rows.begin (), rows.end (), [] (const ScheduleRow& a, const ScheduleRow& b) { return a.diam < b.diam; });
    return rows;
}

}   // namespace rebar
