#pragma once
// escada de betao gerada: recta, em L ou em U; metros, origem no arranque, +x = primeiro lanco
#include <algorithm>
#include <cmath>
#include <vector>
namespace nova {
struct Ponto { double x, z; };
struct Solido { std::vector<Ponto> perfil; double x, y, ang, y0, y1; }; // perfil x-z extrudido em y, depois rodado
struct Lanco { double x, y, ang, z0; int n; };
struct Escada { double r = 0, g = 0; int n = 0; std::vector<Lanco> lancos; std::vector<Solido> solidos;
    bool patamar = false; double px0 = 0, px1 = 0, py0 = 0, py1 = 0, pz = 0; };
inline Escada Gerar (double H, double w, double e, int forma, bool esquerda)
{
    Escada s;
    s.n = std::max (6, int (H / 0.175 + 0.5));
    s.r = H / s.n;
    s.g = std::max (0.25, std::min (0.30, 0.63 - 2 * s.r)); // Blondel: 2 espelhos + 1 piso = 630 mm
    const double lado = esquerda ? 1 : -1, pi = 3.14159265358979;
    const int n1 = forma == 1 ? s.n : (s.n + 1) / 2;
    s.lancos.push_back ({ 0, 0, 0, 0, n1 });
    if (forma != 1) {
        const double x1 = (n1 - 1) * s.g, z = n1 * s.r, folga = 0.1;
        s.patamar = true; s.pz = z; s.px0 = x1; s.px1 = x1 + w; s.py0 = -w / 2; s.py1 = w / 2;
        if (forma == 2) s.lancos.push_back ({ x1 + w / 2, lado * w / 2, lado * pi / 2, z, s.n - n1 });
        else {
            s.lancos.push_back ({ x1, lado * (w + folga), pi, z, s.n - n1 });
            (esquerda ? s.py1 : s.py0) = lado * (1.5 * w + folga);
        }
        s.solidos.push_back ({ { { s.px0, z - e }, { s.px0, z }, { s.px1, z }, { s.px1, z - e } }, 0, 0, 0, s.py0, s.py1 });
    }
    for (const Lanco& l : s.lancos) {
        const double cs = std::cos (std::atan (s.r / s.g)), fim = (l.n - 1) * s.g;
        Solido t { { { 0, l.z0 } }, l.x, l.y, l.ang, -w / 2, w / 2 };
        for (int i = 0; i < l.n; ++i) {
            t.perfil.push_back ({ i * s.g, l.z0 + (i + 1) * s.r });
            if (i + 1 < l.n) t.perfil.push_back ({ (i + 1) * s.g, l.z0 + (i + 1) * s.r });
        }
        t.perfil.push_back ({ fim, l.z0 + (l.n - 1) * s.r - e / cs });
        t.perfil.push_back ({ e / cs * s.g / s.r, l.z0 });
        s.solidos.push_back (t);
    }
    return s;
}
}
