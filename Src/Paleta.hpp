#pragma once
// paleta flutuante; incluido em AddOnMain.cpp antes de MenuCommandHandler
static const GS::Guid PaletteGuid ("{6E1B7C52-3A94-4F0D-9C1E-2B7A5D8F4A13}");
static void RunCommand ();
#include "NativeImage.hpp"
#include "RibbonImg.hpp"
class IronPalette : public DG::Palette, public DG::UserItemObserver, public DG::PanelObserver
{
public:
    IronPalette () : DG::Palette (ACAPI_GetOwnResModule (), ID_PALETTE_DLG, ACAPI_GetOwnResModule (), PaletteGuid),
        barra (GetReference (), 1),
        imagem (reinterpret_cast<const char*> (barraPng), static_cast<UInt32> (sizeof (barraPng)), NewDisplay::NativeImage::PNG)
    {
        Attach (*this); barra.Attach (*this);
        BeginEventProcessing ();
    }
    ~IronPalette () { barra.Detach (*this); Detach (*this); EndEventProcessing (); }
private:
    virtual void UserItemUpdate (const DG::UserItemUpdateEvent& ev) override
    {
        NewDisplay::UserItemUpdateNativeContext ctx (ev);
        ctx.DrawImage (imagem, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, false);
    }
    virtual void UserItemMouseDown (const DG::UserItemMouseDownEvent& ev, bool* /*processed*/) override
    {
        const auto p = ev.GetMouseOffset ();
        for (const ZonaBarra& z : zonasBarra) {
            if (p.GetX () < z.x0 || p.GetX () >= z.x1 || p.GetY () < z.y0 || p.GetY () >= z.y1) continue;
            switch (z.accao) {
                case 1: RunLibrary (); break;
                case 2: RunFooting (); break;
                case 3: RunBeams (); break;
                case 4: RunColumns (); break;
                case 5: RunCommand (); break;
                case 6: RunLibrary (1); break;
                case 7: RunLibrary (2); break;
                case 8: RunLibrary (3); break;
                case 9: Msg (U ("KAZA26\nSeleccione os elementos no projecto e clique no icone de Armaduras.")); break;
                default: Msg (U ("Esta funcao ainda nao esta disponivel.")); break;
            }
            return;
        }
    }
    virtual void PanelCloseRequested (const DG::PanelCloseRequestEvent&, bool* accepted) override
    {
        Hide (); *accepted = true;
    }
    DG::UserItem barra;
    NewDisplay::NativeImage imagem;
};
static GS::Ref<IronPalette> ironPalette;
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
        API_PalEnabled_FloorPlan | API_PalEnabled_3D, GSGuid2APIGuid (PaletteGuid));
}
