#pragma once
#include <map>
#include <memory>
// incluido em AddOnMain.cpp depois de Biblioteca.hpp
#include "EscadaGeo.hpp"
static rebar::Stair ultimaEscada; // ultimos valores usados nesta sessao
class StairDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver,
    public DG::RealEditObserver, public DG::UserItemObserver,
    public DG::PanelObserver
{
public:
    // os campos tem de existir enquanto a janela esta aberta, senao o Archicad nao avisa quando mudam
    std::map<short, std::unique_ptr<DG::RealEdit>> campos;
    DG::RealEdit& Campo (short item) { return *campos.at (item); }
    rebar::Stair s = ultimaEscada;
    DG::SetAndRestoreEditUpdateDelay delay { 100 }; // actualiza enquanto escreve
    VistaViva vista;
    StairDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_STAIR_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2), view (GetReference (), 29)
    {
        for (short item : { 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28 })
            campos[item].reset (new DG::RealEdit (GetReference (), item));
        AttachToAllItems (*this);
        Attach (*this); EnableIdleEvent ();
        Preencher ();
    }
    void Preencher ()
    {
        const double v[] = { s.width, s.steps, s.going, s.rise, s.thick, s.cover, s.diam, s.spac, s.distDiam, s.distSpac, s.topDiam, s.anchor, s.level };
        for (short i = 0; i < 13; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); e.SetValue (v[i]); }
    }
    void Bloquear () // medidas lidas da escada do projecto: so leitura
    {
        for (short item : { 4, 6, 8, 10, 28 }) Campo (item).Disable ();
    }
    ~StairDialog () { Detach (*this); DetachFromAllItems (*this); }
private:
    static bool Diam (double d) { for (int v : { 6, 8, 10, 12, 14, 16, 20, 25 }) if (std::fabs (d - v) < 1e-6) return true; return false; }
    bool Read (bool quiet, std::vector<rebar::Bar>& bars)
    {
        double v[13];
        for (short i = 0; i < 13; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); v[i] = e.GetValue (); }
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
    std::vector<rebar::Bar> Calcular () // varoes com os valores que estao agora nos campos
    {
        std::vector<rebar::Bar> bars;
        Read (true, bars);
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
    DG::Button ok, cancel;
    DG::UserItem view;
};
struct LancoLido { short floorInd; double x, y, ang, width, steps, going, rise, level; std::vector<rebar::Degrau> degraus; };
// faces horizontais viradas para cima no modelo 3D: tampos dos degraus e patamares
struct Face { double s0, s1, t0, t1, z; };
static std::vector<Face> FacesDaEscada (const API_Elem_Head& head, double ox, double oy, double ux, double uy)
{
    std::vector<Face> faces;
    API_ElemInfo3D info {};
    if (ACAPI_ModelAccess_Get3DInfo (head, &info) != NoError) return faces;
    auto ler = [] (API_Component3D& c, API_3DTypeID tipo, Int32 indice) {
        c.header.typeID = tipo; c.header.index = indice;
        return ACAPI_ModelAccess_GetComponent (&c) == NoError;
    };
    for (Int32 ib = info.fbody; ib <= info.lbody; ++ib) {
        API_Component3D c {};
        if (!ler (c, API_BodyID, ib)) continue;
        const Int32 nPgon = c.body.nPgon;
        const API_Tranmat tm = c.body.tranmat;
        for (Int32 j = 1; j <= nPgon; ++j) {
            if (!ler (c, API_PgonID, j)) continue;
            const Int32 fp = c.pgon.fpedg, lp = c.pgon.lpedg, iv = c.pgon.ivect;
            if (!ler (c, API_VectID, iv < 0 ? -iv : iv)) continue;
            const double nz = (iv < 0 ? -1 : 1) * (tm.tmx[8] * c.vect.x + tm.tmx[9] * c.vect.y + tm.tmx[10] * c.vect.z);
            if (nz < 0.99) continue;
            Face f { 1e9, -1e9, 1e9, -1e9, 0 };
            for (Int32 k = fp; k <= lp; ++k) {
                if (!ler (c, API_PedgID, k)) continue;
                const Int32 pe = c.pedg.pedg;
                if (pe == 0 || !ler (c, API_EdgeID, pe < 0 ? -pe : pe)) continue;
                const Int32 iver = pe > 0 ? c.edge.vert1 : c.edge.vert2;
                if (!ler (c, API_VertID, iver)) continue;
                const double vx = c.vert.x, vy = c.vert.y, vz = c.vert.z;
                const double x = tm.tmx[0] * vx + tm.tmx[1] * vy + tm.tmx[2] * vz + tm.tmx[3] - ox;
                const double y = tm.tmx[4] * vx + tm.tmx[5] * vy + tm.tmx[6] * vz + tm.tmx[7] - oy;
                const double sv = x * ux + y * uy, tv = y * ux - x * uy;
                f.s0 = std::min (f.s0, sv); f.s1 = std::max (f.s1, sv); f.t0 = std::min (f.t0, tv); f.t1 = std::max (f.t1, tv);
                f.z = tm.tmx[8] * vx + tm.tmx[9] * vy + tm.tmx[10] * vz + tm.tmx[11];
            }
            if (f.s1 - f.s0 > 0.05) faces.push_back (f);
        }
    }
    return faces;
}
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
        API_StoryInfo stories {};
        if (ACAPI_Element_GetMemo (el.header.guid, &memo, APIMemoMask_All) != NoError || ACAPI_ProjectSetting_GetStorySettings (&stories) != NoError) {
            ACAPI_DisposeElemMemoHdls (&memo); why = "nao foi possivel ler a escada"; return -1;
        }
        int result = -1;
        const API_StairPolylineData& line = memo.stairWalkingLine;
        const Int32 nc = line.polygon.nCoords;
        bool recta = nc >= 2 && line.polygon.nArcs == 0 && line.coords != nullptr;
        API_Coord p {}, q {};
        if (recta) {
            p = (*line.coords)[1]; q = (*line.coords)[nc];
            const double len = std::hypot (q.x - p.x, q.y - p.y);
            recta = len > 0.1;
            for (Int32 k = 2; recta && k < nc; ++k) {
                const API_Coord m = (*line.coords)[k];
                recta = std::fabs ((q.x - p.x) * (m.y - p.y) - (q.y - p.y) * (m.x - p.x)) / len < 0.02;
            }
        }
        if (!recta)
            why = "so esta disponivel para escadas em linha recta (com ou sem patamares)";
        else if (el.header.floorInd < stories.firstStory || el.header.floorInd > stories.lastStory)
            why = "piso da escada nao encontrado";
        else {
            double ang = std::atan2 (q.y - p.y, q.x - p.x), ux = std::cos (ang), uy = std::sin (ang);
            std::vector<Face> faces = FacesDaEscada (el.header, p.x, p.y, ux, uy);
            std::sort (faces.begin (), faces.end (), [] (const Face& a, const Face& b) { return a.z < b.z; });
            if (faces.size () > 1 && faces.back ().s0 < faces.front ().s0) { // a subida e no sentido contrario
                ang += PI; ux = -ux; uy = -uy;
                for (Face& f : faces) f = { -f.s1, -f.s0, -f.t1, -f.t0, f.z };
            }
            std::vector<Face> niveis;
            for (const Face& f : faces) {
                if (!niveis.empty () && f.z - niveis.back ().z < 0.03) {
                    Face& n = niveis.back ();
                    n.s0 = std::min (n.s0, f.s0); n.s1 = std::max (n.s1, f.s1); n.t0 = std::min (n.t0, f.t0); n.t1 = std::max (n.t1, f.t1);
                } else
                    niveis.push_back (f);
            }
            if (niveis.size () < 2) why = "nao foi possivel ler os degraus no modelo 3D. Abra a janela 3D e tente de novo";
            else {
                const double piso = (*stories.data)[el.header.floorInd - stories.firstStory].level;
                const size_t n = memo.stairTreads == nullptr ? 0 : BMGetPtrSize (reinterpret_cast<GSPtr> (memo.stairTreads)) / sizeof (API_StairTreadType);
                const double acabamento = el.stair.finishVisible && n > 0 ? memo.stairTreads[0].thickness : 0;
                const double r = el.stair.riserHeight, g = el.stair.treadDepth, s0 = niveis[0].s0;
                const double t = (niveis[0].t0 + niveis[0].t1) / 2; // eixo do lanco
                out = { el.header.floorInd, p.x + ux * s0 - uy * t, p.y + uy * s0 + ux * t, ang, el.stair.flightWidth * 1000,
                        double (el.stair.stepNum), g * 1000, r * 1000, 0, {} };
                for (const Face& f : niveis) out.degraus.push_back ({ f.s0 - s0, f.z - piso - acabamento });
                if (out.degraus.size () < el.stair.stepNum) // o ultimo espelho chega ao piso de cima
                    out.degraus.push_back ({ out.degraus.back ().s + g, out.degraus.back ().z + r });
                out.level = (out.degraus[0].z - r) * 1000;
                result = 1;
            }
        }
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
    Report (bars, std::string (lida == 1 && lanco.degraus.size () < 2 ? "Atencao: nao foi possivel ler os degraus e patamares; armadura feita como lanco seguido.\n" : "") + (lida == 1 ? "Niveis lidos na escada: " + std::to_string (lanco.degraus.size ()) + " (de " + std::to_string (int (lanco.steps)) + " degraus).\n" : std::string ()) + "Nota: armadura da escada a confirmar pelo projecto de estruturas.\n");
}
