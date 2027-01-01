#pragma once
// paleta flutuante; incluido em AddOnMain.cpp antes de MenuCommandHandler
static const GS::Guid PaletteGuid ("{6E1B7C52-3A94-4F0D-9C1E-2B7A5D8F4A13}");
static void RunCommand ();
#include "NativeImage.hpp"
#include "RibbonImg.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <vector>
class IronPalette : public DG::Palette, public DG::UserItemObserver, public DG::PanelObserver
{
public:
    IronPalette () : DG::Palette (ACAPI_GetOwnResModule (), ID_PALETTE_DLG, ACAPI_GetOwnResModule (), PaletteGuid),
        barra (GetReference (), 1),
        imagem (reinterpret_cast<const char*> (barraPng), static_cast<UInt32> (sizeof (barraPng)), NewDisplay::NativeImage::PNG)
    {
        SetClientSize (1200, 124); // o Archicad pode ter guardado o tamanho da barra antiga
        Attach (*this); barra.Attach (*this);
        barra.EnableMouseMoveEvent (); // sem isto o Archicad nao avisa quando o rato passa
        for (const Cartao& k : cartoes)
            destaque.emplace_back (k.dados == nullptr ? nullptr : new NewDisplay::NativeImage (reinterpret_cast<const char*> (k.dados), static_cast<UInt32> (k.tamanho), NewDisplay::NativeImage::PNG));
        EnableIdleEvent ();
        Entrada ();
        BeginEventProcessing ();
    }
    ~IronPalette () { barra.Detach (*this); Detach (*this); EndEventProcessing (); }
    void Entrada () { entrada = 1.0f; antes = Relogio::now (); } // aparecer suavemente
private:
    using Relogio = std::chrono::steady_clock;
    static const int N = sizeof (zonasBarra) / sizeof (zonasBarra[0]);
    float brilho[N] = {}, clique[N] = {};
    float entrada = 1.0f;
    int sobre = -1;
    Relogio::time_point antes = Relogio::now ();
    template <class P> static int Zona (const P& p)
    {
        for (int i = 0; i < N; ++i) {
            const ZonaBarra& z = zonasBarra[i];
            if (p.GetX () >= z.x0 && p.GetX () < z.x1 && p.GetY () >= z.y0 && p.GetY () < z.y1) return i;
        }
        return -1;
    }
    virtual void UserItemMouseMoved (const DG::UserItemMouseMoveEvent& ev, bool* /*noDefaultCursor*/) override { sobre = Zona (ev.GetMouseOffset ()); }
    virtual void UserItemMouseExited (const DG::UserItemMouseExitedEvent&) override { sobre = -1; }
    virtual void PanelIdle (const DG::PanelIdleEvent&) override
    {
        const auto agora = Relogio::now ();
        const float dt = std::chrono::duration<float> (agora - antes).count ();
        if (dt < 0.015f) return; // no maximo cerca de 60 imagens por segundo
        antes = agora;
        const float k = 1.0f - std::exp (-std::min (dt, 0.05f) / 0.08f);
        bool mudou = false;
        auto ir = [&] (float& v, float alvo) {
            if (v == alvo) return;
            v += (alvo - v) * k;
            if (std::fabs (alvo - v) < 0.01f) v = alvo;
            mudou = true;
        };
        for (int i = 0; i < N; ++i) { ir (brilho[i], i == sobre ? 1.0f : 0.0f); ir (clique[i], 0.0f); }
        ir (entrada, 0.0f);
        if (mudou) barra.Redraw ();
    }
    virtual void UserItemUpdate (const DG::UserItemUpdateEvent& ev) override
    {
        NewDisplay::UserItemUpdateNativeContext ctx (ev);
        ctx.DrawImage (imagem, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, false);
        for (int i = 0; i < N; ++i) {
            const ZonaBarra& z = zonasBarra[i];
            const float b = brilho[i], c = clique[i];
            if (b <= 0.0f && c <= 0.0f) continue;
            if (destaque[i] != nullptr) { // cartao dourado: aparece e sobe; no clique desce
                ctx.DrawImage (*destaque[i], 0.5f, 0.5f, 0.0f, static_cast<float> (z.x0), z.y0 + 3.0f - 5.0f * b + 3.0f * c, true, b);
                if (c > 0.0f) ctx.FillRect (z.x0 + 3.0f, static_cast<float> (z.y0), z.x1 - 3.0f, static_cast<float> (z.y1), 240, 190, 128, static_cast<unsigned char> (c * 60));
            }
            const bool activo = z.accao > 0;
            const float x0 = z.x0 + 2.0f, x1 = z.x1 - 2.0f, meio = (x0 + x1) / 2;
            if (!activo) ctx.FillRect (x0, z.y0, x1, z.y1, 255, 255, 255, static_cast<unsigned char> (b * 8));
            if (activo) { // linha dourada que cresce a partir do centro
                const float m = (x1 - x0) / 2 * b;
                ctx.FillRect (meio - m, z.y1 - 2.0f, meio + m, static_cast<float> (z.y1), 201, 160, 110, static_cast<unsigned char> (255 * b));
            }
        }
        if (entrada > 0.0f) ctx.FillRect (0.0f, 0.0f, 1200.0f, 124.0f, 30, 30, 32, static_cast<unsigned char> (255 * entrada));
    }
    virtual void UserItemMouseDown (const DG::UserItemMouseDownEvent& ev, bool* /*processed*/) override
    {
        const auto p = ev.GetMouseOffset ();
        const int i = Zona (p);
        if (i >= 0) {
            clique[i] = 1.0f; barra.Redraw ();
            switch (zonasBarra[i].accao) {
                case 1: RunLibrary (); break;
                case 2: RunFooting (); break;
                case 3: RunBeams (); break;
                case 4: RunColumns (); break;
                case 5: RunCommand (); break;
                case 6: RunLibrary (1); break;
                case 7: RunLibrary (2); break;
                case 8: RunLibrary (3); break;
                case 10: RunStairs (); break;
                case 11: RunCalculo (); break;
                case 12: RunRelatorio (false); break;
                case 13: RunRelatorio (true); break;
                case 9: Msg (U ("Add-on criado por KAZA26.\n\nSeleccione os elementos no projecto e clique no icone de Armaduras.")); break;
                default: Msg (U ("Esta funcao ainda nao esta disponivel.")); break;
            }
        }
    }
    virtual void PanelCloseRequested (const DG::PanelCloseRequestEvent&, bool* accepted) override
    {
        Hide (); *accepted = true;
    }
    DG::UserItem barra;
    NewDisplay::NativeImage imagem;
    std::vector<std::unique_ptr<NewDisplay::NativeImage>> destaque;
};
static GS::Ref<IronPalette> ironPalette;
static void ShowPalette ()
{
    if (ironPalette == nullptr) ironPalette = new IronPalette ();
    if (!ironPalette->IsVisible ()) { ironPalette->Entrada (); ironPalette->Show (); }
}
static GSErrCode ProjectoAberto (API_NotifyEventID notifID, Int32)
{
    if (notifID == APINotify_New || notifID == APINotify_NewAndReset || notifID == APINotify_Open) ShowPalette ();
    return NoError;
}
static void TogglePalette ()
{
    if (ironPalette == nullptr) { ironPalette = new IronPalette (); ironPalette->Show (); }
    else if (ironPalette->IsVisible ()) ironPalette->Hide ();
    else ironPalette->Show ();
}
static GSErrCode PaletteCallback (Int32, API_PaletteMessageID messageID, GS::IntPtr param)
{
    if (messageID == APIPalMsg_OpenPalette) { if (ironPalette == nullptr) ironPalette = new IronPalette (); ironPalette->Show (); }
    if (ironPalette == nullptr) {
        if (messageID == APIPalMsg_IsPaletteVisible) *reinterpret_cast<bool*> (param) = false;
        return NoError;
    }
    switch (messageID) {
        case APIPalMsg_ClosePalette:
        case APIPalMsg_HidePalette_Begin: ironPalette->Hide (); break;
        case APIPalMsg_HidePalette_End: ironPalette->Show (); break;
        case APIPalMsg_DisableItems_Begin: ironPalette->DisableItems (); break;
        case APIPalMsg_DisableItems_End: ironPalette->EnableItems (); break;
        case APIPalMsg_IsPaletteVisible: *reinterpret_cast<bool*> (param) = ironPalette->IsVisible (); break;
        default: break;
    }
    return NoError;
}
static GSErrCode RegisterPalette ()
{
    return ACAPI_RegisterModelessWindow (GS::CalculateHashValue (PaletteGuid), PaletteCallback,
        API_PalEnabled_FloorPlan | API_PalEnabled_3D | API_PalEnabled_Section | API_PalEnabled_Elevation | API_PalEnabled_InteriorElevation, GSGuid2APIGuid (PaletteGuid));
}
