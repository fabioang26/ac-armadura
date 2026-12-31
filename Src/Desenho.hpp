#pragma once
// desenho 3D (isometrico) dos varoes dentro das janelas, com destaque do que acabou de mudar
#include "DGNativeContexts.hpp"
#include <array>
#include <chrono>
#include <set>
// estado da pre-visualizacao de uma janela
struct VistaViva { std::vector<rebar::Bar> antes, agora; std::chrono::steady_clock::time_point visto; };
// o Archicad so avisa que um campo mudou ao sair dele: por isso a janela confere os valores varias vezes por segundo
static bool HoraDeConferir (VistaViva& vista)
{
    const auto t = std::chrono::steady_clock::now ();
    if (t - vista.visto < std::chrono::milliseconds (150)) return false;
    vista.visto = t;
    return true;
}
static std::array<long, 7> ChaveVarao (const rebar::Bar& b)
{
    auto mm = [] (double v) { return std::lround (v * 1000); };
    return { mm (b.a.x), mm (b.a.y), mm (b.a.z), mm (b.b.x), mm (b.b.y), mm (b.b.z), long (b.diamMm) };
}
static bool Diferentes (const std::vector<rebar::Bar>& a, const std::vector<rebar::Bar>& b)
{
    if (a.size () != b.size ()) return true;
    for (size_t i = 0; i < a.size (); ++i) if (ChaveVarao (a[i]) != ChaveVarao (b[i])) return true;
    return false;
}
// verde e grosso = novo ou alterado; vermelho claro = como estava antes; restantes = sem mudanca
static void DrawBars (const DG::UserItemUpdateEvent& ev, const DG::UserItem& item, const std::vector<rebar::Bar>& bars, VistaViva& vista)
{
    NewDisplay::UserItemUpdateNativeContext ctx (ev);
    ctx.Clear ();
    const bool incompleto = bars.empty (); // valor a meio de ser escrito: mantem o ultimo desenho
    if (!incompleto) {
        const bool mudou = Diferentes (bars, vista.agora);
        if (mudou) {
            vista.antes = vista.agora.empty () ? bars : vista.agora;
            vista.agora = bars;
        }
    }
    if (vista.agora.empty ()) return;
    std::set<std::array<long, 7>> velhos, novos;
    for (const auto& b : vista.antes) velhos.insert (ChaveVarao (b));
    for (const auto& b : vista.agora) novos.insert (ChaveVarao (b));
    auto px = [] (double x, double y, double)   { return (x - y) * 0.866; };
    auto py = [] (double x, double y, double z) { return -((x + y) * 0.5 + z); };
    double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (const auto& b : vista.agora)
        for (const auto* p : { &b.a, &b.b }) {
            const double u = px (p->x, p->y, p->z), v = py (p->x, p->y, p->z);
            x0 = std::min (x0, u); x1 = std::max (x1, u); y0 = std::min (y0, v); y1 = std::max (y1, v);
        }
    const double w = item.GetClientWidth (), h = item.GetClientHeight ();
    const double k = std::min ((w - 20) / std::max (x1 - x0, 0.01), (h - 20) / std::max (y1 - y0, 0.01));
    const double ox = (w - (x1 - x0) * k) / 2, oy = (h - (y1 - y0) * k) / 2;
    auto linha = [&] (const rebar::Bar& b) {
        ctx.MoveTo (float (ox + (px (b.a.x, b.a.y, b.a.z) - x0) * k), float (oy + (py (b.a.x, b.a.y, b.a.z) - y0) * k));
        ctx.LineTo (float (ox + (px (b.b.x, b.b.y, b.b.z) - x0) * k), float (oy + (py (b.b.x, b.b.y, b.b.z) - y0) * k));
    };
    ctx.SetLineWidth (1.0f);
    ctx.SetForeColor (240, 150, 150);
    for (const auto& b : vista.antes) if (novos.count (ChaveVarao (b)) == 0) linha (b);
    for (const auto& b : vista.agora) {
        if (velhos.count (ChaveVarao (b)) == 0) continue;
        if (std::fabs (b.a.z - b.b.z) > 0.001) ctx.SetForeColor (217, 90, 48); else ctx.SetForeColor (40, 110, 200);
        linha (b);
    }
    ctx.SetLineWidth (2.6f);
    ctx.SetForeColor (0, 165, 80);
    for (const auto& b : vista.agora) if (velhos.count (ChaveVarao (b)) == 0) linha (b);
}
