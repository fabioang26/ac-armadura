#pragma once
// pilar curto + sapata quadrada centrada, NP EN 1992-1-1 (kN, kNm, m; seccao em mm)
#include <algorithm>
#include <cmath>
#include <string>
namespace calc {
struct Pilar { double N = 600, M = 10, b = 300, h = 300, L = 3, c = 30, fck = 25, fyk = 500, solo = 200; };
struct ResPilar {
    int diam = 0, na = 0, est = 8, s = 0, sEmenda = 0;
    double As = 0, MEd = 0, MRd = 0, lado = 0, alt = 0; // lado e altura da sapata em mm
    int sDiam = 0, sPasso = 0;
    std::string erro;
};
// momento resistente (kNm) para o esforco axial NEd, com na varoes por face; h = direccao da flexao
inline double MRd (const Pilar& p, double b, double h, int na, int diam, double NEd)
{
    const double fcd = p.fck / 1.5, fyd = p.fyk / 1.15, area = 3.14159265 * diam * diam / 4, d1 = p.c + 8 + diam / 2.0;
    double lo = 1, hi = 20 * h, M = 0;
    for (int it = 0; it < 60; ++it) {
        const double x = (lo + hi) / 2, bloco = std::min (0.8 * x, h);
        double N = bloco * b * fcd;
        M = N * (h / 2 - bloco / 2);
        for (int i = 0; i < na; ++i) {
            const double y = d1 + i * (h - 2 * d1) / (na - 1); // desde a face comprimida
            const double eps = x <= h ? 0.0035 * (x - y) / x : 0.002 * (x - y) / (x - 3 * h / 7);
            const double n = (i == 0 || i == na - 1) ? na : 2;
            const double F = n * area * std::max (-fyd, std::min (fyd, eps * 200000));
            N += F; M += F * (h / 2 - y);
        }
        (N / 1000 > NEd ? hi : lo) = x;
    }
    return M / 1e6;
}
inline ResPilar CalcularPilar (const Pilar& p)
{
    ResPilar r;
    const double menor = std::min (p.b, p.h), maior = std::max (p.b, p.h);
    if (p.N <= 0 || p.N > 20000 || p.M < 0 || p.M > 5000 || menor < 200 || maior > 1000 || p.L < 1 || p.L > 12 || p.c < 25 || p.c > 75 ||
        p.fck < 16 || p.fck > 50 || p.fyk < 400 || p.fyk > 600 || p.solo < 50 || p.solo > 1000) {
        r.erro = "Dados fora dos limites (secção 200 a 1000, altura 1 a 12 m, recobrimento 25 a 75, solo 50 a 1000 kPa)."; return r;
    }
    const double fcd = p.fck / 1.5, fyd = p.fyk / 1.15, Ac = p.b * p.h;
    const double l0 = p.L * 1000, lambda = l0 / (menor / std::sqrt (12.0)), n = p.N * 1000 / (Ac * fcd);
    if (lambda > 100) { r.erro = "Pilar demasiado esbelto. Aumente a secção."; return r; }
    // momento com excentricidade mínima, imperfeição (l0/400) e 2.ª ordem pela curvatura nominal (5.8.8, Kr = 1, fi = 2)
    double e2 = 0;
    if (lambda > 10.78 / std::sqrt (n)) {
        const double kfi = std::max (1.0, 1 + (0.35 + p.fck / 200 - lambda / 150) * 2);
        const double curv = kfi * (fyd / 200000) / (0.45 * (menor - p.c - 16));
        e2 = curv * l0 * l0 / 10;
    }
    r.MEd = std::max (p.M + p.N * (l0 / 400 + e2) / 1000, p.N * (std::max (menor / 30, 20.0) + e2) / 1000);
    const double AsMin = std::max (0.1 * p.N * 1000 / fyd, 0.002 * Ac);
    for (int diam : { 12, 16, 20, 25 })
        for (int na = 2; na <= 5; ++na) {
            const double As = (4 * na - 4) * 3.14159265 * diam * diam / 4, livre = (menor - 2 * p.c - 16 - na * diam) / (na - 1);
            if (As < AsMin || As > 0.04 * Ac || livre < std::max (diam, 25) || (r.As > 0 && As >= r.As)) continue;
            const double m = MRd (p, maior, menor, na, diam, p.N); // eixo fraco
            const double Nmax = (Ac - As) * fcd / 1000 + As * std::min (fyd, 400.0) / 1000;
            if (m < r.MEd || p.N > Nmax) continue;
            r.As = As; r.diam = diam; r.na = na; r.MRd = m;
        }
    if (r.As == 0) { r.erro = "Secção de pilar insuficiente. Aumente a secção."; return r; }
    r.s = int (std::min ({ 20.0 * r.diam, menor, 300.0 }) / 25) * 25;
    r.sEmenda = int (r.s * 0.6 / 25) * 25;
    r.est = r.diam > 32 ? 10 : 8;
    // sapata: area pela tensao admissivel (carga de servico = N/1,4; +10% peso proprio)
    const double B = std::max (std::ceil (std::sqrt (1.1 * p.N / 1.4 / p.solo) * 10) * 100, maior + 200);
    const double press = p.N / (B * B / 1e6), a = (B - menor) / 2, nu = 0.6 * (1 - p.fck / 250);
    const double fctm = 0.3 * std::pow (p.fck, 2.0 / 3.0), M = press * (B / 1000) * std::pow (a / 1000, 2) / 2;
    for (double h = 300; h <= 1500; h += 50) {
        const double d = h - 50 - 16;
        const double As = std::max (M * 1e6 / (0.9 * d * fyd), std::max (0.26 * fctm / p.fyk, 0.0013) * B * d);
        if (p.N * 1000 / (2 * (p.b + p.h) * d) > 0.4 * nu * fcd) continue;
        bool passa = true;
        for (double av = d / 2; av <= std::min (2 * d, (B - maior) / 2); av += d / 10) { // puncoamento a varias distancias
            const double u = 2 * (p.b + p.h) + 2 * 3.14159265 * av;
            const double area = p.b * p.h + 2 * av * (p.b + p.h) + 3.14159265 * av * av;
            const double V = std::max (p.N - press * std::min (area, B * B) / 1e6, 0.0);
            const double k = std::min (1 + std::sqrt (200 / d), 2.0), rho = std::min (As / (B * d), 0.02);
            const double vc = std::max (0.12 * k * std::cbrt (100 * rho * p.fck), 0.035 * std::pow (k, 1.5) * std::sqrt (p.fck));
            if (V * 1000 / (u * d) > vc * 2 * d / av) { passa = false; break; }
        }
        if (!passa) continue;
        for (int diam : { 12, 16, 20, 25 }) {
            const double passo = std::floor (3.14159265 * diam * diam / 4 * (B - 100) / As / 25) * 25;
            if (passo >= 100) { r.sDiam = diam; r.sPasso = int (std::min (passo, 250.0)); break; }
        }
        if (r.sDiam == 0) continue;
        r.lado = B; r.alt = h;
        return r;
    }
    r.erro = "Sapata não verifica até 1,5 m de altura. Confirme carga e solo.";
    return r;
}
}
