#pragma once
#include <map>
#include <memory>
// incluido em AddOnMain.cpp depois de Pilar.hpp
#include "VigaGeo.hpp"
static bool calculoPendente = false; // armadura calculada a espera de ser usada
static rebar::Beam ultimaViga; // ultimos valores usados nesta sessao
class BeamDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver,
    public DG::RealEditObserver, public DG::CheckItemObserver, public DG::UserItemObserver,
    public DG::PanelObserver
{
public:
    // os campos tem de existir enquanto a janela esta aberta, senao o Archicad nao avisa quando mudam
    std::map<short, std::unique_ptr<DG::RealEdit>> campos;
    DG::RealEdit& Campo (short item) { return *campos.at (item); }
    rebar::Beam c = ultimaViga;
    double len = 4, w = 0.25, h = 0.4; // viga mostrada no desenho
    DG::SetAndRestoreEditUpdateDelay delay { 100 }; // actualiza enquanto escreve
    VistaViva vista;
    BeamDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_BEAM_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2), view (GetReference (), 21)
    {
        for (short item : { 4, 6, 8, 10, 12, 14, 16, 18, 20, 23, 25, 27, 29 })
            campos[item].reset (new DG::RealEdit (GetReference (), item));
        AttachToAllItems (*this);
        Attach (*this); EnableIdleEvent ();
        const double v[] = { c.cover, double (c.bot), double (c.nBot), double (c.top), double (c.nTop), double (c.st), c.spac, c.endSpac, c.support };
        for (short i = 0; i < 9; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); e.SetValue (v[i]); }
        Campo (23).SetValue (c.extIni);
        Campo (25).SetValue (c.extFim);
    }
    void Preencher () // escreve os valores actuais de c nos campos
    {
        const double v[] = { c.cover, double (c.bot), double (c.nBot), double (c.top), double (c.nTop), double (c.st), c.spac, c.endSpac, c.support };
        for (short i = 0; i < 9; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); e.SetValue (v[i]); }
        Campo (23).SetValue (c.extIni);
        Campo (25).SetValue (c.extFim);
    }
    void Dimensoes (bool editavel)
    {
        editaDim = editavel;
        const double v[] = { w * 1000, h * 1000 };
        for (short i = 0; i < 2; ++i) { DG::RealEdit& e = Campo (27 + 2 * i); e.SetValue (v[i]); if (!editavel) e.Disable (); }
    }
    bool editaDim = false;
    ~BeamDialog () { Detach (*this); DetachFromAllItems (*this); }
private:
    static bool Diam (double d) { for (int v : { 6, 8, 10, 12, 14, 16, 20, 25, 32 }) if (std::fabs (d - v) < 1e-6) return true; return false; }
    bool Read (bool quiet = false)
    {
        double v[9];
        for (short i = 0; i < 9; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); v[i] = e.GetValue (); }
        if (v[0] < 20 || v[0] > 75 || !Diam (v[1]) || v[2] < 2 || v[2] > 8 || !Diam (v[3]) || v[4] < 2 || v[4] > 8 || !Diam (v[5]) ||
            v[6] < 50 || v[6] > 400 || v[7] < 50 || v[7] > 400 || v[8] < 100 || v[8] > 1500) {
            if (!quiet) Msg (U ("Valores invalidos. Verifique diametros, numero de varoes, recobrimento e espacamentos.")); return false;
        }
        c = { v[0], v[6], v[7], v[8], int (v[1] + 0.5), int (v[2] + 0.5), int (v[3] + 0.5), int (v[4] + 0.5), int (v[5] + 0.5) };
        c.extIni = Campo (23).GetValue ();
        c.extFim = Campo (25).GetValue ();
        if (editaDim) {
            const double mw = Campo (27).GetValue (), mh = Campo (29).GetValue ();
            if (mw < 100 || mw > 1000 || mh < 150 || mh > 2000) {
                if (!quiet) Msg (U ("Medidas invalidas. Largura de 100 a 1000 mm, altura de 150 a 2000 mm.")); return false;
            }
            w = mw / 1000; h = mh / 1000;
        }
        return true;
    }
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &cancel) PostCloseRequest (DG::ModalDialog::Cancel);
        else if (ev.GetSource () == &ok && Read ()) PostCloseRequest (DG::ModalDialog::Accept);
    }
    DG::Button ok, cancel;
    DG::UserItem view;
    std::vector<rebar::Bar> Calcular () // varoes com os valores que estao agora nos campos
    {
        std::vector<rebar::Bar> bars; std::string why;
        if (Read (true)) rebar::BeamBars (len, w, h, 0, c, bars, why);
        return bars;
    }
    virtual void UserItemMouseDown (const DG::UserItemMouseDownEvent& ev, bool* /*processed*/) override
    {
        Rodar (vista, view, ev.GetMouseOffset ().GetX ());
    }
    virtual void PanelIdle (const DG::PanelIdleEvent&) override
    {
        if (!HoraDeConferir (vista)) return;
        const std::vector<rebar::Bar> bars = Calcular ();
        if (!bars.empty () && Diferentes (bars, vista.agora)) { view.Invalidate (); view.Redraw (); }
    }
    virtual void UserItemUpdate (const DG::UserItemUpdateEvent& ev) override
    {
        DrawBars (ev, view, Calcular (), vista);
    }
    virtual void RealEditChanged (const DG::RealEditChangeEvent&) override { view.Redraw (); }

};
// cota do topo do betao em relacao ao piso, qualquer que seja o ponto de referencia da viga
static bool BeamTop (const API_Element& el, double& top)
{
    API_Box3D box {};
    API_Elem_Head head = el.header;
    if (ACAPI_Element_CalcBounds (&head, &box) != NoError) return false;
    API_StoryInfo info {};
    if (ACAPI_ProjectSetting_GetStorySettings (&info) != NoError) return false;
    bool found = false;
    if (el.header.floorInd >= info.firstStory && el.header.floorInd <= info.lastStory) {
        top = box.zMax - (*info.data)[el.header.floorInd - info.firstStory].level;
        found = true;
    }
    BMKillHandle ((GSHandle*) &info.data);
    return found;
}
struct Viga { short floorInd; double x, y, ang, len, w, h, top; };
static void RunBeams ()
{
    if (EditarSeleccionada ()) return;
    std::string problems;
    std::vector<Viga> beams;
    API_SelectionInfo info {}; GS::Array<API_Neig> neigs;
    const GSErrCode sel = ACAPI_Selection_Get (&info, &neigs, false);
    BMKillHandle ((GSHandle*) &info.marquee.coords);
    if (sel == NoError)
        for (const API_Neig& neig : neigs) {
            API_Element el {}; el.header.guid = neig.guid;
            if (ACAPI_Element_Get (&el) != NoError || el.header.type.typeID != API_BeamID) continue;
            API_ElementMemo memo {};
            if (ACAPI_Element_GetMemo (el.header.guid, &memo, APIMemoMask_BeamSegment) != NoError || memo.beamSegments == nullptr) continue;
            const auto& seg = memo.beamSegments[0].assemblySegmentData;
            const double dx = el.beam.endC.x - el.beam.begC.x, dy = el.beam.endC.y - el.beam.begC.y;
            double top = 0;
            if (!BeamTop (el, top)) problems += "- Ignorado: nao foi possivel ler a cota da viga\n";
            else if (seg.circleBased) problems += "- Ignorado: viga circular\n";
            else if (el.beam.isSlanted || std::fabs (el.beam.curveAngle) > 1e-6) problems += "- Ignorado: viga inclinada ou curva (ainda nao suportada)\n";
            else beams.push_back ({ el.header.floorInd, el.beam.begC.x, el.beam.begC.y, std::atan2 (dy, dx), std::hypot (dx, dy),
                                    seg.nominalWidth, seg.nominalHeight, top });
            ACAPI_DisposeElemMemoHdls (&memo);
        }
    if (beams.empty ()) { Msg (U ("Seleccione uma ou mais vigas rectas.\n" + problems)); return; }
    BeamDialog dialog;
    dialog.len = beams[0].len; dialog.w = beams[0].w; dialog.h = beams[0].h;
    dialog.Dimensoes (false);
    if (!dialog.Invoke ()) return;
    ultimaViga = dialog.c;
    calculoPendente = false;
    std::vector<rebar::Bar> all;
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Armar vigas"), [&] () -> GSErrCode {
        for (const Viga& v : beams) {
            std::vector<rebar::Bar> bars; std::string why;
            if (!rebar::BeamBars (v.len, v.w, v.h, v.top, dialog.c, bars, why)) { problems += "- Ignorado: " + why + "\n"; continue; }
            if (bars.size () > 4000) { problems += "- Ignorado: mais de 4000 varoes\n"; continue; }
            Colocar (bars, v.x, v.y, v.ang);
            Guardar (2, v.x, v.y, v.ang, { v.len, v.w, v.h, v.top });
            pendente.viga = dialog.c;
            const GSErrCode e = CreateMorph (v.floorInd, bars);
            if (e != NoError) return e;
            all.insert (all.end (), bars.begin (), bars.end ());
        }
        return NoError;
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (all, "Nota: ancoragem e espacamentos a confirmar pelo projecto de estruturas.\n" + problems);
}
