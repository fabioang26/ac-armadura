#include "APIEnvir.h"
#include "ACAPinc.h"

#include "ResourceIds.hpp"
#include "Rebar.hpp"
#include "SapataGeo.hpp"
#include "Pecas.hpp"
#include <map>
#include "RS.hpp"
#include "DGModule.hpp"
#include "UniString.hpp"

#include <cstdlib>
#include <fstream>

static const short AddOnMenuID = ID_ADDON_MENU;
#ifndef PI
static const double PI = 3.14159265358979323846;
#endif

// Elemento seleccionado, ja convertido para a geometria do nucleo (cotas relativas ao piso)
struct Host {
    bool isSlab = false;
    short floorInd = 0;
    std::vector<rebar::Ring> rings;                 // laje
    double zTop = 0;
    rebar::P2 beg {}, end {};                       // parede
    double sA = 0, sB = 0, z0 = 0, height = 0;
    std::vector<rebar::Rect> openings;
    double thickness = 0;
};

static GS::UniString U (const std::string& s) { return GS::UniString (s.c_str (), CC_UTF8); }
static void Msg (const GS::UniString& s) { ACAPI_WriteReport (s, true); }

static bool ReadSlab (const API_Element& el, Host& host, std::string& why)
{
    if (el.slab.poly.nArcs > 0) { why = "laje com arcos (ainda nao suportado)"; return false; }
    API_ElementMemo memo {};
    if (ACAPI_Element_GetMemo (el.header.guid, &memo, APIMemoMask_Polygon) != NoError || memo.coords == nullptr) {
        why = "nao foi possivel ler o contorno";
        return false;
    }
    for (Int32 p = 1; p <= el.slab.poly.nSubPolys; ++p) {
        rebar::Ring ring;
        // indices a partir de 1; o ultimo ponto repete o primeiro
        for (Int32 i = (*memo.pends)[p - 1] + 1; i < (*memo.pends)[p]; ++i)
            ring.push_back ({ (*memo.coords)[i].x, (*memo.coords)[i].y });
        host.rings.push_back (ring);
    }
    ACAPI_DisposeElemMemoHdls (&memo);
    host.isSlab = true;
    host.thickness = el.slab.thickness;
    host.zTop = el.slab.level + el.slab.offsetFromTop;
    return true;
}

static bool ReadWall (const API_Element& el, Host& host, std::string& why)
{
    const API_WallType& wall = el.wall;
    if (wall.type != APIWtyp_Normal || std::fabs (wall.angle) > 1e-6) { why = "so paredes rectas de espessura constante"; return false; }
    if (wall.modelElemStructureType == API_ProfileStructure) { why = "paredes com perfil complexo nao sao suportadas"; return false; }
    if (wall.profileType != APISect_Normal) { why = "paredes inclinadas ou com perfil nao sao suportadas"; return false; }

    host.beg = { wall.begC.x, wall.begC.y };
    host.end = { wall.endC.x, wall.endC.y };
    host.thickness = wall.thickness;
    host.z0 = wall.bottomOffset;
    host.height = wall.height;
    if (!wall.flipped) { host.sB = wall.offsetFromOutside; host.sA = host.sB - wall.thickness; }
    else               { host.sA = -wall.offsetFromOutside; host.sB = host.sA + wall.thickness; }

    API_ElementMemo memo {};
    if (ACAPI_Element_GetMemo (el.header.guid, &memo) != NoError) { why = "nao foi possivel ler as aberturas"; return false; }
    bool ok = true;
    for (API_Guid* list : { memo.wallWindows, memo.wallDoors }) {
        if (list == nullptr) continue;
        const UInt32 n = BMpGetSize (reinterpret_cast<GSPtr> (list)) / sizeof (API_Guid);
        for (UInt32 i = 0; i < n; ++i) {
            API_Element opening {};
            opening.header.guid = list[i];
            if (ACAPI_Element_Get (&opening) != NoError) { ok = false; why = "nao foi possivel ler uma porta ou janela"; continue; }
            const double half = opening.window.openingBase.width / 2;
            host.openings.push_back ({ opening.window.objLoc - half, opening.window.objLoc + half,
                                       opening.window.lower, opening.window.lower + opening.window.openingBase.height });
        }
    }
    ACAPI_DisposeElemMemoHdls (&memo);
    return ok;
}

static std::vector<Host> ReadSelection (std::string& problems)
{
    std::vector<Host> hosts;
    API_SelectionInfo info {};
    GS::Array<API_Neig> neigs;
    const GSErrCode err = ACAPI_Selection_Get (&info, &neigs, false);
    BMKillHandle (reinterpret_cast<GSHandle*> (&info.marquee.coords));
    if (err != NoError) return hosts;

    for (const API_Neig& neig : neigs) {
        API_Element el {};
        el.header.guid = neig.guid;
        if (ACAPI_Element_Get (&el) != NoError) continue;
        Host host;
        host.floorInd = el.header.floorInd;
        std::string why;
        bool ok = false;
        if (el.header.type.typeID == API_SlabID)       ok = ReadSlab (el, host, why);
        else if (el.header.type.typeID == API_WallID)  ok = ReadWall (el, host, why);
        else why = "nao e parede nem laje";
        if (ok) hosts.push_back (host);
        else problems += "- Ignorado: " + why + "\n";
    }
    return hosts;
}

#include "Desenho.hpp"

class RebarDialog : public DG::ModalDialog,
                    public DG::ButtonItemObserver,
                    public DG::CompoundItemObserver,
    public DG::RealEditObserver, public DG::CheckItemObserver, public DG::UserItemObserver,
    public DG::PanelObserver
{
public:
    rebar::Params params;
    DG::SetAndRestoreEditUpdateDelay delay { 100 }; // actualiza enquanto escreve
    VistaViva vista;

    explicit RebarDialog (const Host& h) :
        DG::ModalDialog (ACAPI_GetOwnResModule (), ID_ADDON_DLG, ACAPI_GetOwnResModule ()),
        host (h),
        insertButton (GetReference (), 1), closeButton (GetReference (), 2), suggestButton (GetReference (), 3),
        info (GetReference (), 4),
        cover (GetReference (), 6),
        labelX (GetReference (), 7), diamX (GetReference (), 8),
        spacX (GetReference (), 10),
        labelY (GetReference (), 11), diamY (GetReference (), 12),
        spacY (GetReference (), 14),
        angle (GetReference (), 16),
        topMesh (GetReference (), 17),
        fck (GetReference (), 19), fyk (GetReference (), 21),
        gk (GetReference (), 23), qk (GetReference (), 25), span (GetReference (), 27),
        opinion (GetReference (), 28), view (GetReference (), 29)
    {
        AttachToAllItems (*this);
        Attach (*this); EnableIdleEvent ();

        cover.SetValue (params.coverMm);
        diamX.SetValue (params.diamX);    spacX.SetValue (params.spacXMm);
        diamY.SetValue (params.diamY);    spacY.SetValue (params.spacYMm);
        angle.SetValue (0);
        fck.SetValue (25);  fyk.SetValue (500);
        gk.SetValue (2);    qk.SetValue (2);   span.SetValue (0);

        if (host.isSlab) {
            info.SetText (U ("Laje seleccionada. Os valores aplicam-se a todas."));
        } else {
            info.SetText (U ("Parede seleccionada. Duas faces."));
            labelX.SetText (U ("Diam. vertical (mm)"));
            labelY.SetText (U ("Diam. horizontal (mm)"));
            angle.Disable ();  topMesh.Disable ();
            gk.Disable ();     qk.Disable ();     span.Disable ();
        }
    }

    ~RebarDialog () { Detach (*this); DetachFromAllItems (*this); }

private:
    static bool ValidDiam (double d)
    {
        for (int v : { 6, 8, 10, 12, 14, 16, 20, 25, 32 })
            if (std::fabs (d - v) < 1e-6) return true;
        return false;
    }

    bool ReadParams (bool quiet = false)
    {
        if (!ValidDiam (diamX.GetValue ()) || !ValidDiam (diamY.GetValue ())) { if (!quiet) Msg (U ("Diametro invalido. Use 6, 8, 10, 12, 14, 16, 20, 25 ou 32 mm.")); return false; }
        if (spacX.GetValue () < 50 || spacY.GetValue () < 50 || spacX.GetValue () > 1000 || spacY.GetValue () > 1000) { if (!quiet) Msg (U ("Espacamento entre 50 e 1000 mm.")); return false; }
        if (cover.GetValue () < 10 || cover.GetValue () > 100) { if (!quiet) Msg (U ("Recobrimento entre 10 e 100 mm.")); return false; }
        params.coverMm = cover.GetValue ();
        params.diamX = static_cast<int> (diamX.GetValue () + 0.5);
        params.diamY = static_cast<int> (diamY.GetValue () + 0.5);
        params.spacXMm = spacX.GetValue ();
        params.spacYMm = spacY.GetValue ();
        params.angleDeg = angle.GetValue ();
        params.topMesh = topMesh.IsChecked ();
        return true;
    }

    void Suggest ()
    {
        rebar::DesignInput in;
        in.fck = fck.GetValue ();  in.fyk = fyk.GetValue ();
        in.gk = gk.GetValue ();    in.qk = qk.GetValue ();
        in.coverMm = cover.GetValue ();
        bool shortIsX = true;
        rebar::Suggestion s;
        if (host.isSlab) {
            const double shortest = rebar::ShortSpan (host.rings, angle.GetValue () * PI / 180.0, shortIsX);
            in.spanM = span.GetValue () > 0 ? span.GetValue () : shortest;
            s = rebar::SuggestSlab (host.thickness * 1000.0, in);
        } else {
            s = rebar::SuggestWall (host.thickness * 1000.0, in);
        }
        opinion.SetText (U (s.text));
        if (!s.ok) return;
        // laje: o principal vai na direccao do menor vao; parede: principal = vertical
        const bool mainIsX = !host.isSlab || shortIsX;
        diamX.SetValue (mainIsX ? s.diamMain : s.diamSec);
        spacX.SetValue (mainIsX ? s.spacMainMm : s.spacSecMm);
        diamY.SetValue (mainIsX ? s.diamSec : s.diamMain);
        spacY.SetValue (mainIsX ? s.spacSecMm : s.spacMainMm);
        view.Redraw ();
    }

    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &suggestButton)      Suggest ();
        else if (ev.GetSource () == &closeButton)   PostCloseRequest (DG::ModalDialog::Cancel);
        else if (ev.GetSource () == &insertButton && ReadParams ()) PostCloseRequest (DG::ModalDialog::Accept);
    }

    const Host& host;
    DG::Button insertButton, closeButton, suggestButton;
    DG::LeftText info;
    DG::RealEdit cover;
    DG::LeftText labelX;    DG::RealEdit diamX;
    DG::RealEdit spacX;
    DG::LeftText labelY;    DG::RealEdit diamY;
    DG::RealEdit spacY;
    DG::RealEdit angle;
    DG::CheckBox topMesh;
    DG::RealEdit fck, fyk, gk, qk, span;
    DG::LeftText opinion;
    DG::UserItem view;
    std::vector<rebar::Bar> Calcular () // varoes com os valores que estao agora nos campos
    {
        std::vector<rebar::Bar> bars; std::string why;
        if (ReadParams (true)) {
            if (host.isSlab) rebar::SlabBars (host.rings, host.zTop, host.thickness, params, bars, why);
            else rebar::WallBars (host.beg, host.end, host.sA, host.sB, host.z0, host.height, host.openings, params, bars, why);
        }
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
    virtual void CheckItemChanged (const DG::CheckItemChangeEvent&) override { view.Redraw (); }

};

#include "Dados.hpp"
static API_Guid ultimoCriado {};
static API_OverriddenAttribute superficieAco;
// superficie metalica propria; criada uma vez em cada projecto
static API_OverriddenAttribute Aco ()
{
    API_Attribute attr {};
    attr.header.typeID = API_MaterialID;
    CHCopyC ("KAZA26 Aco", attr.header.name);
    API_OverriddenAttribute r;
    r = ACAPI_CreateAttributeIndex (1);
    if (ACAPI_Attribute_Search (&attr.header) == NoError) { r = attr.header.index; return r; }
    attr.material.mtype = APIMater_MetalID;
    attr.material.ambientPc = 55; attr.material.diffusePc = 60; attr.material.specularPc = 90; attr.material.shine = 5000;
    attr.material.surfaceRGB = { 0.42, 0.45, 0.50 };
    attr.material.specularRGB = { 0.95, 0.96, 1.0 };
    if (ACAPI_Attribute_Create (&attr, nullptr) == NoError) r = attr.header.index;
    return r;
}
// armaduras sem parametros (lajes, paredes, ligacoes): guarda os totais por diametro para o mapa de aco
static void Resumir (const std::vector<rebar::Bar>& bars)
{
    pendente = Dados ();
    pendente.tipo = 5;
    const int diametros[9] = { 6, 8, 10, 12, 14, 16, 20, 25, 32 };
    for (const auto& p : pecas::Juntar (pecas::Emendar (bars)))
        for (int i = 0; i < 9; ++i)
            if (diametros[i] == p.diam) { pendente.deg[i].s += 1; pendente.deg[i].z += p.corte; }
}
// guarda no Morph os parametros e a posicao em que foi criado
static void GuardarDados (const API_Guid& guid)
{
    if (pendente.tipo == 0) return;
    API_Element el {};
    el.header.guid = guid;
    if (ACAPI_Element_Get (&el) != NoError) return;
    std::copy (el.morph.tranmat.tmx, el.morph.tranmat.tmx + 12, pendente.tmx0);
    pendente.nivel0 = el.morph.level;
    API_ElementUserData ud {};
    ud.dataVersion = 1;
    ud.platformSign = GS::Act_Platform_Sign;
    ud.flags = APIUserDataFlag_FillWith | APIUserDataFlag_Pickup;
    ud.dataHdl = BMAllocateHandle (static_cast<GSSize> (sizeof (Dados)), ALLOCATE_CLEAR, 0);
    if (ud.dataHdl == nullptr) return;
    std::memcpy (*ud.dataHdl, &pendente, sizeof (Dados));
    API_Elem_Head head = el.header;
    ACAPI_Element_SetUserData (&head, &ud);
    BMKillHandle (&ud.dataHdl);
}
// Junta um varao (prisma de 8 lados) ao corpo do morph
static void AddBar (void* body, const rebar::Bar& bar)
{
    const int N = 8;
    const double len = rebar::Length (bar), r = bar.diamMm / 2000.0;
    if (len < 1e-4) return; // varao sem comprimento estragaria o solido
    const double ux = (bar.b.x - bar.a.x) / len, uy = (bar.b.y - bar.a.y) / len, uz = (bar.b.z - bar.a.z) / len;
    double e1x = 0, e1y = 0, e1z = 1;                       // varao horizontal
    if (std::fabs (uz) > 0.9) { e1x = 1; e1z = 0; }         // varao vertical
    const double e2x = uy * e1z - uz * e1y, e2y = uz * e1x - ux * e1z, e2z = ux * e1y - uy * e1x;

    UInt32 bot[N], top[N];
    for (int i = 0; i < N; ++i) {
        const double a = 2 * PI * i / N, c = r * std::cos (a), s = r * std::sin (a);
        const double ox = c * e1x + s * e2x, oy = c * e1y + s * e2y, oz = c * e1z + s * e2z;
        API_Coord3D p;
        p.x = bar.a.x + ox; p.y = bar.a.y + oy; p.z = bar.a.z + oz;
        ACAPI_Body_AddVertex (body, p, bot[i]);
        p.x = bar.b.x + ox; p.y = bar.b.y + oy; p.z = bar.b.z + oz;
        ACAPI_Body_AddVertex (body, p, top[i]);
    }
    Int32 eb[N], et[N], ev[N];
    for (int i = 0; i < N; ++i) {
        ACAPI_Body_AddEdge (body, bot[i], bot[(i + 1) % N], eb[i]);
        ACAPI_Body_AddEdge (body, top[i], top[(i + 1) % N], et[i]);
        ACAPI_Body_AddEdge (body, bot[i], top[i], ev[i]);
    }
    const API_OverriddenAttribute material = superficieAco;
    UInt32 polygon = 0;
    for (int i = 0; i < N; ++i)
        ACAPI_Body_AddPolygon (body, { eb[i], ev[(i + 1) % N], -et[i], -ev[i] }, 0, material, polygon);
    GS::Array<Int32> capA, capB;
    for (int i = 0; i < N; ++i) { capB.Push (et[i]); capA.Push (-eb[N - 1 - i]); }
    ACAPI_Body_AddPolygon (body, capA, 0, material, polygon);
    ACAPI_Body_AddPolygon (body, capB, 0, material, polygon);
}

// as cotas dos varoes sao relativas ao piso: confirma onde o Morph ficou e corrige a altura
static void AjustarCota (const API_Element& criado, short floorInd, const std::vector<rebar::Bar>& bars)
{
    if (bars.empty ()) return;
    API_StoryInfo info {};
    if (ACAPI_ProjectSetting_GetStorySettings (&info) != NoError) return;
    const bool existe = floorInd >= info.firstStory && floorInd <= info.lastStory;
    const double piso = existe ? (*info.data)[floorInd - info.firstStory].level : 0.0;
    BMKillHandle ((GSHandle*) &info.data);
    double minimo = bars[0].a.z;
    for (const auto& bar : bars) minimo = std::min ({ minimo, bar.a.z, bar.b.z });
    API_Box3D box {};
    API_Elem_Head head = criado.header;
    if (!existe || ACAPI_Element_CalcBounds (&head, &box) != NoError) return;
    const double falta = piso + minimo - box.zMin;
    if (std::fabs (falta) < 0.05) return; // diferencas pequenas sao o raio do varao
    API_Element element {}, mask {};
    element.header.guid = criado.header.guid;
    if (ACAPI_Element_Get (&element) != NoError) return;
    ACAPI_ELEMENT_MASK_CLEAR (mask);
    ACAPI_ELEMENT_MASK_SET (mask, API_MorphType, level);
    element.morph.level += falta;
    ACAPI_Element_Change (&element, &mask, nullptr, 0, true);
}
static GSErrCode CreateMorph (short floorInd, const std::vector<rebar::Bar>& bars)
{
    API_Element element {};
    element.header.type = API_MorphID;
    GSErrCode err = ACAPI_Element_GetDefaults (&element, nullptr);
    if (err != NoError) return err;

    element.header.floorInd = floorInd;
    element.morph.level = 0.0;
    double* tmx = element.morph.tranmat.tmx;
    for (int i = 0; i < 12; ++i) tmx[i] = 0.0;
    tmx[0] = tmx[5] = tmx[10] = 1.0;

    void* body = nullptr;
    err = ACAPI_Body_Create (nullptr, nullptr, &body);
    if (err != NoError) return err;
    superficieAco = Aco ();
    for (const rebar::Bar& bar : pecas::Desenho (bars)) AddBar (body, bar);

    API_ElementMemo memo {};
    err = ACAPI_Body_Finish (body, &memo.morphBody, &memo.morphMaterialMapTable);
    ACAPI_Body_Dispose (&body);
    if (err == NoError) err = ACAPI_Element_Create (&element, &memo);
    ACAPI_DisposeElemMemoHdls (&memo);
    if (err == NoError) {
        AjustarCota (element, floorInd, bars);
        ultimoCriado = element.header.guid;
        if (pendente.tipo == 0) Resumir (bars);
        GuardarDados (ultimoCriado);
    }
    pendente.tipo = 0;
    return err;
}

static std::string Num (double v)
{
    char b[32];
    std::snprintf (b, sizeof (b), "%.2f", v);
    std::string s = b;
    std::replace (s.begin (), s.end (), '.', ',');
    return s;
}

static void Report (const std::vector<rebar::Bar>& bars, std::string text)
{
    std::map<std::pair<int, std::string>, int> list; // diametro e medidas -> quantidade
    std::map<int, std::pair<double, int>> byDiam;    // metros, pecas
    for (const auto& p : pecas::Juntar (pecas::Emendar (bars))) {
        std::string m;
        for (long v : p.lados) m += (m.empty () ? "" : "+") + std::to_string (v);
        ++list[{ p.diam, (p.closed ? "estribo " : "") + m + " mm, corte " + Num (p.corte) + " m" }];
        byDiam[p.diam].first += p.corte; ++byDiam[p.diam].second;
    }
    std::string csv = "Diametro (mm);Pecas;Comprimento de corte (m);Massa (kg)\n", head;
    double total = 0;
    for (const auto& r : byDiam) {
        const double kg = r.second.first * 3.14159265 * r.first * r.first / 4.0 * 7850.0 / 1e6;
        csv += std::to_string (r.first) + ";" + std::to_string (r.second.second) + ";" + Num (r.second.first) + ";" + Num (kg) + "\n";
        total += kg;
    }
    head = "Total: " + Num (total) + " kg (sem desperdicio)\n";
    int lines = 0;
    for (const auto& r : list)
        if (++lines <= 12) head += std::to_string (r.second) + " x D" + std::to_string (r.first.first) + ": " + r.first.second + "\n";
    if (lines > 12) head += "... e mais " + std::to_string (lines - 12) + " medidas\n";
    const char* home = std::getenv ("USERPROFILE");
    if (home == nullptr) home = std::getenv ("HOME");
    if (home != nullptr) {
        std::ofstream f (std::string (home) + "/mapa_aco.csv");
        f << csv;
        f.close ();
        text += f.fail () ? "\nNao foi possivel gravar o mapa_aco.csv (feche-o no Excel)." : "\nResumo gravado em mapa_aco.csv, na sua pasta de utilizador.";
    }
    Msg (U (head + text));
}

#include "Sapata.hpp"
#include "Pilar.hpp"
#include "Viga.hpp"
#include "Biblioteca.hpp"
#include "Escada.hpp"
#include "Editar.hpp"
#include "Calculo.hpp"
#include "Mapa.hpp"
#include "Criar.hpp"

static void RunCommand ()
{
    std::string problems;
    const std::vector<Host> hosts = ReadSelection (problems);
    if (hosts.empty ()) { Msg (U ("Seleccione primeiro paredes ou lajes.\n" + problems)); return; }
    for (const Host& h : hosts)
        if (h.isSlab != hosts[0].isSlab) { Msg (U ("Seleccione so paredes ou so lajes de cada vez.")); return; }

    RebarDialog dialog (hosts[0]);
    if (!dialog.Invoke ()) return;

    std::vector<rebar::Bar> all;
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Inserir armaduras"), [&] () -> GSErrCode {
        for (const Host& h : hosts) {
            std::vector<rebar::Bar> bars;
            std::string why;
            const bool ok = h.isSlab
                ? rebar::SlabBars (h.rings, h.zTop, h.thickness, dialog.params, bars, why)
                : rebar::WallBars (h.beg, h.end, h.sA, h.sB, h.z0, h.height, h.openings, dialog.params, bars, why);
            if (!ok) { problems += "- Ignorado: " + why + "\n"; continue; }
            if (bars.empty ()) continue;
            if (bars.size () > 4000) { problems += "- Ignorado: mais de 4000 varoes num elemento\n"; continue; }
            const GSErrCode e = CreateMorph (h.floorInd, bars);
            if (e != NoError) return e;
            all.insert (all.end (), bars.begin (), bars.end ());
        }
        return NoError;
    });
    if (err != NoError) { Msg (U ("Erro do Archicad ao criar as armaduras. Codigo: " + std::to_string (err))); return; }
    Report (all, problems);
}

#include "Paleta.hpp"

static GSErrCode MenuCommandHandler (const API_MenuParams* menuParams)
{
    // a barra aparece primeiro, seja qual for o comando do menu (o item 3 abre/fecha a barra)
    if (menuParams->menuItemRef.menuResID == AddOnMenuID && menuParams->menuItemRef.itemIndex != 3)
        ShowPalette ();
    if (menuParams->menuItemRef.menuResID == AddOnMenuID && menuParams->menuItemRef.itemIndex == 1)
        RunCommand ();
    else if (menuParams->menuItemRef.menuResID == AddOnMenuID && menuParams->menuItemRef.itemIndex == 2)
        RunFooting ();
    else if (menuParams->menuItemRef.menuResID == AddOnMenuID && menuParams->menuItemRef.itemIndex == 3)
        TogglePalette ();
    else if (menuParams->menuItemRef.menuResID == AddOnMenuID && menuParams->menuItemRef.itemIndex == 4)
        RunColumns ();
    else if (menuParams->menuItemRef.menuResID == AddOnMenuID && menuParams->menuItemRef.itemIndex == 5)
        RunBeams ();
    else if (menuParams->menuItemRef.menuResID == AddOnMenuID && menuParams->menuItemRef.itemIndex == 6)
        RunLibrary ();
    return NoError;
}

API_AddonType CheckEnvironment (API_EnvirParams* envir)
{
    RSGetIndString (&envir->addOnInfo.name, ID_ADDON_INFO, 1, ACAPI_GetOwnResModule ());
    RSGetIndString (&envir->addOnInfo.description, ID_ADDON_INFO, 2, ACAPI_GetOwnResModule ());
    return APIAddon_Preload; // carrega ao abrir o Archicad, para a barra aparecer sozinha
}

GSErrCode RegisterInterface (void)
{
#ifdef ServerMainVers_2700
    return ACAPI_MenuItem_RegisterMenu (AddOnMenuID, 0, MenuCode_UserDef, MenuFlag_Default);
#else
    return ACAPI_Register_Menu (AddOnMenuID, 0, MenuCode_UserDef, MenuFlag_Default);
#endif
}

GSErrCode Initialize (void)
{
    ACAPI_KeepInMemory (true);
    const GSErrCode palErr = RegisterPalette ();
    if (palErr != NoError) return palErr;
    ACAPI_ProjectOperation_CatchProjectEvent (APINotify_New | APINotify_NewAndReset | APINotify_Open, ProjectoAberto);
#ifdef ServerMainVers_2700
    return ACAPI_MenuItem_InstallMenuHandler (AddOnMenuID, MenuCommandHandler);
#else
    return ACAPI_Install_MenuHandler (AddOnMenuID, MenuCommandHandler);
#endif
}

GSErrCode FreeData (void)
{
    ironPalette = nullptr;
    ACAPI_UnregisterModelessWindow (GS::CalculateHashValue (PaletteGuid));
    return NoError;
}
