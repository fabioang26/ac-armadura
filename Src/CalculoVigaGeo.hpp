#pragma once
// pre-dimensionamento de vigas rectangulares com carga uniforme, NP EN 1992-1-1 (kN, m; seccao em mm)
#include <algorithm>
#include <cmath>
#include <string>
namespace calc {
struct Viga { double L = 4, b = 250, h = 400, c = 30, fck = 25, fyk = 500, g = 10, q = 5; int apoio = 1; };
struct Varoes { int n = 0, d = 0; double As = 0, req = 0; };
struct Resultado {
    double w = 0, Mvao = 0, Mapoio = 0, VEd = 0, VRdc = 0, VRdmax = 0, d = 0, ld = 0, ldMax = 0;
    Varoes baixo, cima;
    int estribo = 8, sApoio = 0, sVao = 0;
    std::string erro;
};
// menor area de varoes (numa camada) que cumpre As pedido pelo momento M
inline bool Escolher (const Viga& v, double M, double AsFixo, bool principal, Varoes& out, double& dUsado)
{
    const double fcd = v.fck / 1.5, fyd = v.fyk / 1.15, fctm = 0.3 * std::pow (v.fck, 2.0 / 3.0);
    bool achou = false;
    for (int diam : { 10, 12, 16, 20, 25, 32 }) {
        const double d = v.h - v.c - 8 - diam / 2.0;
        double req = AsFixo;
        if (principal) {
            const double mu = M * 1e6 / (v.b * d * d * fcd);
            if (mu > 0.295) continue; // x/d > 0,45: seria preciso armadura de compressao
            req = (1 - std::sqrt (1 - 2 * mu)) * v.b * d * fcd / fyd;
            req = std::max (req, std::max (0.26 * fctm / v.fyk, 0.0013) * v.b * d);
        }
        const double livre = std::max (diam, 25), util = v.b - 2 * v.c - 16;
        const int nMax = std::min (8, int ((util + livre) / (diam + livre))), n = std::max (2, int (std::ceil (req / (3.14159265 * diam * diam / 4))));
        if (n > nMax) continue;
        const double As = n * 3.14159265 * diam * diam / 4;
        if (!achou || As < out.As) { out = { n, diam, As, req }; dUsado = d; achou = true; }
    }
    return achou;
}
inline Resultado Calcular (const Viga& v)
{
    Resultado r;
    if (v.L < 0.5 || v.L > 15 || v.b < 150 || v.b > 1000 || v.h < 200 || v.h > 2000 || v.c < 20 || v.c > 75 || v.fck < 16 || v.fck > 50 ||
        v.fyk < 400 || v.fyk > 600 || v.g < 0 || v.q < 0 || v.g + v.q > 500 || v.apoio < 1 || v.apoio > 4) {
        r.erro = "Dados fora dos limites (vao 0,5 a 15 m, b 150 a 1000, h 200 a 2000, fck 16 a 50, apoio 1 a 4)."; return r;
    }
    r.w = 1.35 * (v.g + 25 * v.b * v.h / 1e6) + 1.5 * v.q;
    const double L = v.L, w = r.w, wL2 = w * L * L;
    double V = w * L / 2, K = 1.0;
    if (v.apoio == 1) r.Mvao = wL2 / 8;
    else if (v.apoio == 2) { r.Mvao = wL2 / 16; r.Mapoio = wL2 / 12; K = 1.5; }
    else if (v.apoio == 3) { r.Mvao = wL2 * 9 / 128; r.Mapoio = wL2 / 8; V = w * L * 5 / 8; K = 1.3; }
    else { r.Mapoio = wL2 / 2; V = w * L; K = 0.4; }
    double dBaixo = 0, dCima = 0;
    const bool consola = v.apoio == 4;
    const double Mcima = v.apoio == 1 ? 0.15 * r.Mvao : r.Mapoio; // apoio simples: encastramento parcial
    if (!Escolher (v, r.Mvao, 157, !consola, r.baixo, dBaixo) || !Escolher (v, Mcima, 157, true, r.cima, dCima)) {
        r.erro = "Seccao insuficiente a flexao. Aumente a altura ou a largura."; return r;
    }
    r.d = consola ? dCima : dBaixo;
    const double fcd = v.fck / 1.5, fywd = v.fyk / 1.15, d = r.d, z = 0.9 * d;
    r.VEd = std::max (V - w * d / 1000, 0.0);
    const Varoes& tracao = consola ? r.cima : r.baixo;
    const double k = std::min (1 + std::sqrt (200 / d), 2.0), rho = std::min (tracao.As / (v.b * d), 0.02);
    r.VRdc = std::max (0.12 * k * std::cbrt (100 * rho * v.fck), 0.035 * std::pow (k, 1.5) * std::sqrt (v.fck)) * v.b * d / 1000;
    const double nu = 0.6 * (1 - v.fck / 250);
    double cot = 2.5;
    r.VRdmax = v.b * z * nu * fcd / (cot + 1 / cot) / 1000;
    if (r.VEd > r.VRdmax) { cot = 1; r.VRdmax = v.b * z * nu * fcd / 2 / 1000; }
    if (r.VEd > r.VRdmax) { r.erro = "Seccao insuficiente ao esforco transverso. Aumente a seccao."; return r; }
    const double aswMin = 0.08 * std::sqrt (v.fck) / v.fyk * v.b; // mm2/mm
    const double Vmeio = std::max (V - w * 2 * v.h / 1000, 0.0);
    for (int st : { 8, 10, 12 }) {
        const double asw = 2 * 3.14159265 * st * st / 4;
        auto passo = [&] (double VEd) {
            const double need = VEd > r.VRdc ? VEd * 1000 / (z * fywd * cot) : 0;
            const double s = std::min ({ asw / std::max (need, aswMin), 0.75 * d, 300.0 });
            return int (s / 25) * 25;
        };
        r.estribo = st; r.sApoio = passo (r.VEd); r.sVao = passo (Vmeio);
        if (r.sApoio >= 75) break;
    }
    if (r.sApoio < 50) { r.erro = "Estribos demasiado juntos. Aumente a seccao."; return r; }
    // flecha pela relacao vao/altura (7.4.2)
    const double r0 = std::sqrt (v.fck) / 1000, rr = std::max (tracao.req / (v.b * d), 1e-5);
    double lim = rr <= r0 ? 11 + 1.5 * std::sqrt (v.fck) * r0 / rr + 3.2 * std::sqrt (v.fck) * std::pow (r0 / rr - 1, 1.5)
                          : 11 + 1.5 * std::sqrt (v.fck) * r0 / rr;
    lim *= K * std::min (500 * tracao.As / (v.fyk * tracao.req), 1.5);
    lim = std::min (lim, 40 * K); // tecto pratico para vigas pouco armadas
    if (L > 7) lim *= 7 / L;
    r.ld = L * 1000 / d; r.ldMax = lim;
    return r;
}
}
