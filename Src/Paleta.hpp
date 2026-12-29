#pragma once
// paleta flutuante; incluido em AddOnMain.cpp antes de MenuCommandHandler
static const GS::Guid PaletteGuid ("{6E1B7C52-3A94-4F0D-9C1E-2B7A5D8F4A13}");
static void RunCommand ();
class IronPalette : public DG::Palette, public DG::ButtonItemObserver, public DG::PanelObserver
{
public:
    IronPalette () : DG::Palette (ACAPI_GetOwnResModule (), ID_PALETTE_DLG, ACAPI_GetOwnResModule (), PaletteGuid),
        slab (GetReference (), 1), footing (GetReference (), 2), column (GetReference (), 3), beam (GetReference (), 4), library (GetReference (), 5)
    {
        Attach (*this); slab.Attach (*this); footing.Attach (*this); column.Attach (*this); beam.Attach (*this); library.Attach (*this);
        BeginEventProcessing ();
    }
    ~IronPalette () { slab.Detach (*this); footing.Detach (*this); column.Detach (*this); beam.Detach (*this); library.Detach (*this); Detach (*this); EndEventProcessing (); }
private:
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &slab) RunCommand ();
        else if (ev.GetSource () == &footing) RunFooting ();
        else if (ev.GetSource () == &column) RunColumns ();
        else if (ev.GetSource () == &beam) RunBeams ();
        else if (ev.GetSource () == &library) RunLibrary ();
    }
    virtual void PanelCloseRequested (const DG::PanelCloseRequestEvent&, bool* accepted) override
    {
        Hide (); *accepted = true;
    }
    DG::Button slab, footing, column, beam, library;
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
