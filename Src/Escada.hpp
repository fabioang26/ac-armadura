#pragma once
// incluido em AddOnMain.cpp depois de Biblioteca.hpp
#include "EscadaGeo.hpp"
static rebar::Stair ultimaEscada; // ultimos valores usados nesta sessao
class StairDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver,
    public DG::RealEditObserver, public DG::UserItemObserver
{
public:
    rebar::Stair s = ultimaEscada;
    DG::SetAndRestoreEditUpdateDelay delay { 300 };
    StairDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_STAIR_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2), view (GetReference (), 29)
    {
        AttachToAllItems (*this);
        Preencher ();
    }
    void Preencher ()
    {
        const double v[] = { s.width, s.steps, s.going, s.rise, s.thick, s.cover, s.diam, s.spac, s.distDiam, s.distSpac, s.topDiam, s.anchor, s.level };
        for (short i = 0; i < 13; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); e.SetValue (v[i]); }
    }
    void Bloquear () // medidas lidas da escada do projecto: so leitura
    {
        for (short item : { 4, 6, 8, 10, 28 }) DG::RealEdit (GetReference (), item).Disable ();
    }
    ~StairDialog () { DetachFromAllItems (*this); }
private:
    static bool Diam (double d) { for (int v : { 6, 8, 10, 12, 14, 16, 20, 25 }) if (std::fabs (d - v) < 1e-6) return true; return false; }
    bool Read (bool quiet, std::vector<rebar::Bar>& bars)
    {
        double v[13];
        for (short i = 0; i < 13; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); v[i] = e.GetValue (); }
        std::string why = "diametros validos: 6, 8, 10, 12, 14, 16, 20, 25 (superior: 0 = sem)";
        const std::vector<rebar::Degrau> lidos = s.degraus;
        s = { v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12] };
        s.degraus = lidos;
        if (Diam (s.diam) && Diam (s.distDiam) && (s.topDiam == 0 || Diam (s.topDiam)) && rebar::StairBars (s, bars, why)) return true;
        if (!quiet) Msg (U (why));
        return false;
    }
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        std::vector<rebar::Bar> bars;
        if (ev.GetSource () == &cancel) PostCloseRequest (DG::ModalDialog::Cancel);
        else if (ev.GetSource () == &ok && Read (false, bars)) PostCloseRequest (DG::ModalDialog::Accept);
    }
    virtual void UserItemUpdate (const DG::UserItemUpdateEvent& ev) override
    {
        std::vector<rebar::Bar> bars;
        Read (true, bars);
        DrawBars (ev, view, bars);
    }
    virtual void RealEditChanged (const DG::RealEditChangeEvent&) override { view.Redraw (); }
    DG::Button ok, cancel;
    DG::UserItem view;
};
struct LancoLido { short floorInd; double x, y, ang, width, steps, going, rise, level; std::vector<rebar::Degrau> degraus; };
// 1 = escada lida, 0 = nenhuma seleccionada, -1 = seleccionada mas nao serve
static int LerEscada (LancoLido& out, std::string& why)
{
    API_SelectionInfo info {}; GS::Array<API_Neig> neigs;
    ACAPI_Selection_Get (&info, &neigs, false);
    BMKillHandle ((GSHandle*) &info.marquee.coords);
    for (const API_Neig& neig : neigs) {
        API_Element el {};
        el.header.guid = neig.guid;
        if (ACAPI_Element_Get (&el) != NoError || el.header.type != API_StairID) continue;
        API_ElementMemo memo {};
        API_Box3D box {};
        API_Elem_Head head = el.header;
        API_StoryInfo stories {};
        if (ACAPI_Element_GetMemo (el.header.guid, &memo, APIMemoMask_All) != NoError ||
            ACAPI_Element_CalcBounds (&head, &box) != NoError || ACAPI_ProjectSetting_GetStorySettings (&stories) != NoError) {
            ACAPI_DisposeElemMemoHdls (&memo); why = "nao foi possivel ler a escada"; return -1;
        }
        int result = -1;
        const API_StairPolylineData& line = memo.stairWalkingLine;
        if (line.polygon.nCoords != 2 || line.polygon.nArcs != 0 || line.coords == nullptr)
            why = "so esta disponivel para escadas de um lanco recto";
        else if (el.header.floorInd >= stories.firstStory && el.header.floorInd <= stories.lastStory) {
            API_Coord p = (*line.coords)[1], q = (*line.coords)[2];
            if (el.stair.inputDirection == APISD_Inverse) std::swap (p, q);
            const double ang = std::atan2 (q.y - p.y, q.x - p.x), ux = std::cos (ang), uy = std::sin (ang);
            const double mx = (box.xMin + box.xMax) / 2, my = (box.yMin + box.yMax) / 2;
            const double along = (p.x - mx) * ux + (p.y - my) * uy; // arranque sobre o eixo central
            const double level = box.zMax - el.stair.totalHeight - (*stories.data)[el.header.floorInd - stories.firstStory].level;
            out = { el.header.floorInd, mx + ux * along, my + uy * along, ang, el.stair.flightWidth * 1000,
                    double (el.stair.stepNum), el.stair.treadDepth * 1000, el.stair.riserHeight * 1000, level * 1000, {} };
            // cada degrau e patamar do Archicad: posicao ao longo da subida e cota do topo
            const double piso = (*stories.data)[el.header.floorInd - stories.firstStory].level;
            const size_t n = memo.stairTreads == nullptr ? 0 : BMGetPtrSize (reinterpret_cast<GSPtr> (memo.stairTreads)) / sizeof (API_StairTreadType);
            std::vector<rebar::Degrau> lidos;
            for (size_t i = 0; i < n; ++i) {
                API_Elem_Head parte = memo.stairTreads[i].head;
                API_Box3D pb {};
                if (ACAPI_Element_CalcBounds (&parte, &pb) != NoError || pb.zMax - pb.zMin <= 0) continue;
                const double s = ((pb.xMin + pb.xMax) / 2 - out.x) * ux + ((pb.yMin + pb.yMax) / 2 - out.y) * uy;
                const double acabamento = el.stair.finishVisible ? memo.stairTreads[i].thickness : 0;
                lidos.push_back ({ s, pb.zMax - piso - acabamento });
            }
            std::sort (lidos.begin (), lidos.end (), [] (const rebar::Degrau& p1, const rebar::Degrau& p2) { return p1.z < p2.z; });
            int juntos = 1;
            for (const rebar::Degrau& dg : lidos) {
                if (!out.degraus.empty () && dg.z - out.degraus.back ().z < 0.02) { // mesmo nivel
                    out.degraus.back ().s += (dg.s - out.degraus.back ().s) / ++juntos;
                } else { out.degraus.push_back (dg); juntos = 1; }
            }
            result = 1;
        } else
            why = "piso da escada nao encontrado";
        BMKillHandle ((GSHandle*) &stories.data);
        ACAPI_DisposeElemMemoHdls (&memo);
        return result;
    }
    return 0;
}
static void RunStairs ()
{
    if (EditarSeleccionada ()) return;
    LancoLido lanco {}; std::string problema;
    const int lida = LerEscada (lanco, problema);
    if (lida < 0) { Msg (U (problema)); return; }
    StairDialog dialog;
    if (lida == 1) {
        rebar::Stair& s = dialog.s;
        s.width = lanco.width; s.steps = lanco.steps; s.going = lanco.going; s.rise = lanco.rise; s.level = lanco.level; s.degraus = lanco.degraus;
        dialog.Preencher ();
        dialog.Bloquear ();
    }
    if (!dialog.Invoke ()) return;
    ultimaEscada = dialog.s;
    ultimaEscada.degraus.clear ();
    std::vector<rebar::Bar> bars; std::string why;
    if (!rebar::StairBars (dialog.s, bars, why)) { Msg (U (why)); return; }
    if (bars.size () > 4000) { Msg (U ("Mais de 4000 varoes. Aumente o espacamento.")); return; }
    short floorInd = lanco.floorInd;
    double px = lanco.x, py = lanco.y, ang = lanco.ang;
    if (lida == 0) { // sem escada seleccionada: posicao por dois cliques
        API_Element defaults {};
        defaults.header.type = API_MorphID;
        if (ACAPI_Element_GetDefaults (&defaults, nullptr) != NoError) return;
        API_Coord3D p {}, q {};
        if (!PickPoint ("Clique no eixo do arranque da escada", p)) return;
        if (!PickPoint ("Clique no sentido da subida", q)) return;
        floorInd = defaults.header.floorInd; px = p.x; py = p.y; ang = std::atan2 (q.y - p.y, q.x - p.x);
    }
    const double cs = std::cos (ang), sn = std::sin (ang);
    for (auto& bar : bars)
        for (auto* v : { &bar.a, &bar.b }) {
            const double u = v->x, w = v->y;
            v->x = px + u * cs - w * sn; v->y = py + u * sn + w * cs;
        }
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Armar escada"), [&] () -> GSErrCode {
        const rebar::Stair& s = dialog.s;
        Guardar (4, px, py, ang, { s.width, s.steps, s.going, s.rise, s.thick, s.cover, s.diam, s.spac, s.distDiam, s.distSpac, s.topDiam, s.anchor, s.level });
        pendente.nDeg = int (std::min<size_t> (s.degraus.size (), 80));
        std::copy (s.degraus.begin (), s.degraus.begin () + pendente.nDeg, pendente.deg);
        return CreateMorph (floorInd, bars);
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (bars, std::string (lida == 1 && lanco.degraus.size () < 2 ? "Atencao: nao foi possivel ler os degraus e patamares; armadura feita como lanco seguido.\n" : "") + "Nota: armadura da escada a confirmar pelo projecto de estruturas.\n");
}
