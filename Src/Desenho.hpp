#pragma once
// desenho 3D (isometrico) dos varoes dentro das janelas, com destaque do que acabou de mudar
#include "DGNativeContexts.hpp"
#include <array>
#include <chrono>
#include <set>
// estado da pre-visualizacao de uma janela
struct VistaViva { std::vector<rebar::Bar> antes, agora; std::chrono::steady_clock::time_point visto; double angulo = 0.6; };
// clique no desenho: metade esquerda roda para um lado, metade direita para o outro
static void Rodar (VistaViva& vista, DG::UserItem& view, double x)
{
    vista.angulo += x < view.GetClientWidth () / 2 ? -0.35 : 0.35;
    view.Invalidate (); view.Redraw ();
}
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
    // caixa envolvente: a vista roda em torno do centro e mantem a escala
    rebar::P3 lo = vista.agora[0].a, hi = lo;
    for (const auto& b : vista.agora)
        for (const auto* p : { &b.a, &b.b }) {
            lo = { std::min (lo.x, p->x), std::min (lo.y, p->y), std::min (lo.z, p->z) };
            hi = { std::max (hi.x, p->x), std::max (hi.y, p->y), std::max (hi.z, p->z) };
        }
    const double cx = (lo.x + hi.x) / 2, cy = (lo.y + hi.y) / 2, cz = (lo.z + hi.z) / 2;
    const double cs = std::cos (vista.angulo), sn = std::sin (vista.angulo), ce = 0.866, se = 0.5;
    const double raio = std::max (std::hypot (hi.x - lo.x, hi.y - lo.y) / 2, 0.01);
    const double w = item.GetClientWidth (), h = item.GetClientHeight ();
    const double k = std::min ((w - 24) / (2 * raio), (h - 24) / ((hi.z - lo.z) * ce + 2 * raio * se));
    auto fundo = [&] (const rebar::P3& p) { return (p.x - cx) * sn + (p.y - cy) * cs; };
    auto linha = [&] (const rebar::P3& a, const rebar::P3& b) {
        auto u = [&] (const rebar::P3& p) { return float (w / 2 + ((p.x - cx) * cs - (p.y - cy) * sn) * k); };
        auto v = [&] (const rebar::P3& p) { return float (h / 2 - ((p.z - cz) * ce + fundo (p) * se) * k); };
        ctx.MoveTo (u (a), v (a));
        ctx.LineTo (u (b), v (b));
    };
    ctx.FillRect (0.0f, 0.0f, float (w), float (h), 30, 30, 32, 255);
    // contorno do elemento
    ctx.SetLineWidth (1.0f);
    ctx.SetForeColor (92, 92, 100);
    const rebar::P3 c[8] = { { lo.x, lo.y, lo.z }, { hi.x, lo.y, lo.z }, { hi.x, hi.y, lo.z }, { lo.x, hi.y, lo.z },
                             { lo.x, lo.y, hi.z }, { hi.x, lo.y, hi.z }, { hi.x, hi.y, hi.z }, { lo.x, hi.y, hi.z } };
    for (int i = 0; i < 4; ++i) { linha (c[i], c[(i + 1) % 4]); linha (c[i + 4], c[(i + 1) % 4 + 4]); linha (c[i], c[i + 4]); }
    ctx.SetForeColor (170, 80, 80); // como estava antes
    for (const auto& b : vista.antes) if (novos.count (ChaveVarao (b)) == 0) linha (b.a, b.b);
    // de tras para a frente, espessura conforme o diametro
    std::vector<const rebar::Bar*> ordem;
    for (const auto& b : vista.agora) ordem.push_back (&b);
    std::stable_sort (ordem.begin (), ordem.end (), [&] (const rebar::Bar* a, const rebar::Bar* b) {
        return fundo (a->a) + fundo (a->b) > fundo (b->a) + fundo (b->b);
    });
    for (const rebar::Bar* b : ordem) {
        const bool mudou = velhos.count (ChaveVarao (*b)) == 0;
        ctx.SetLineWidth (float (0.7 + b->diamMm / 12.0 + (mudou ? 1.2 : 0.0)));
        if (mudou) ctx.SetForeColor (70, 220, 120);
        else if (std::fabs (b->a.z - b->b.z) > 0.001) ctx.SetForeColor (222, 176, 118);
        else ctx.SetForeColor (112, 164, 218);
        linha (b->a, b->b);
    }
}
