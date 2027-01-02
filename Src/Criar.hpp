#pragma once
// cria a escada (betao + armadura) por dois cliques; incluido depois de Mapa.hpp
#include "EscadaNovaGeo.hpp"
class CriarEscadaDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver
{
public:
    double v[6] = { 3000, 1000, 2, 1, 150, 1 };
    CriarEscadaDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_NEWSTAIR_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2)
    {
        AttachToAllItems (*this);
        for (short i = 0; i < 6; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); e.SetValue (v[i]); }
    }
    ~CriarEscadaDialog () { DetachFromAllItems (*this); }
private:
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &cancel) { PostCloseRequest (DG::ModalDialog::Cancel); return; }
        if (ev.GetSource () != &ok) return;
        for (short i = 0; i < 6; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); v[i] = e.GetValue (); }
        if (v[0] < 1000 || v[0] > 6000 || v[1] < 700 || v[1] > 3000 || (v[2] != 1 && v[2] != 2 && v[2] != 3) || v[4] < 100 || v[4] > 300) {
            Msg (U ("Altura 1000 a 6000, largura 700 a 3000, forma 1, 2 ou 3, laje 100 a 300.")); return;
        }
        if (v[2] == 1 && v[0] > 5200) { Msg (U ("Recta só até 5200 mm. Use L ou U.")); return; }
        PostCloseRequest (DG::ModalDialog::Accept);
    }
    DG::Button ok, cancel;
};
static GSErrCode CriarBetao (short floorInd, const std::vector<nova::Solido>& solidos, double px, double py, double ang)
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
    API_OverriddenAttribute material;
    material = ACAPI_CreateAttributeIndex (1);
    for (const nova::Solido& s : solidos) {
        const size_t n = s.perfil.size ();
        std::vector<UInt32> a (n), b (n);
        std::vector<Int32> ea (n), eb (n), ev (n);
        auto vertice = [&] (const nova::Ponto& q, double y, UInt32& indice) {
            const double lx = s.x + q.x * std::cos (s.ang) - y * std::sin (s.ang);
            const double ly = s.y + q.x * std::sin (s.ang) + y * std::cos (s.ang);
            API_Coord3D c;
            c.x = px + lx * std::cos (ang) - ly * std::sin (ang);
            c.y = py + lx * std::sin (ang) + ly * std::cos (ang);
            c.z = q.z;
            ACAPI_Body_AddVertex (body, c, indice);
        };
        for (size_t i = 0; i < n; ++i) { vertice (s.perfil[i], s.y0, a[i]); vertice (s.perfil[i], s.y1, b[i]); }
        for (size_t i = 0; i < n; ++i) {
            ACAPI_Body_AddEdge (body, a[i], a[(i + 1) % n], ea[i]);
            ACAPI_Body_AddEdge (body, b[i], b[(i + 1) % n], eb[i]);
            ACAPI_Body_AddEdge (body, a[i], b[i], ev[i]);
        }
        UInt32 poligono = 0;
        for (size_t i = 0; i < n; ++i)
            ACAPI_Body_AddPolygon (body, { ea[i], ev[(i + 1) % n], -eb[i], -ev[i] }, 0, material, poligono);
        GS::Array<Int32> tampaA, tampaB;
        for (size_t i = 0; i < n; ++i) { tampaB.Push (eb[i]); tampaA.Push (-ea[n - 1 - i]); }
        ACAPI_Body_AddPolygon (body, tampaA, 0, material, poligono);
        ACAPI_Body_AddPolygon (body, tampaB, 0, material, poligono);
    }
    API_ElementMemo memo {};
    err = ACAPI_Body_Finish (body, &memo.morphBody, &memo.morphMaterialMapTable);
    ACAPI_Body_Dispose (&body);
    if (err == NoError) err = ACAPI_Element_Create (&element, &memo);
    ACAPI_DisposeElemMemoHdls (&memo);
    if (err == NoError) AjustarCota (element, floorInd, { { { 0, 0, 0 }, { 0, 0, 0 }, 0 } }); // base no piso
    return err;
}
static void RunCriarEscada ()
{
    CriarEscadaDialog dialog;
    if (!dialog.Invoke ()) return;
    const double* v = dialog.v;
    const double w = v[1] / 1000, e = v[4] / 1000;
    const nova::Escada escada = nova::Gerar (v[0] / 1000, w, e, int (v[2]), v[3] != 2);
    API_Element defaults {};
    defaults.header.type = API_MorphID;
    if (ACAPI_Element_GetDefaults (&defaults, nullptr) != NoError) return;
    API_Coord3D p {}, q {};
    if (!PickPoint ("Clique no meio do primeiro degrau", p)) return;
    if (!PickPoint ("Clique no sentido da subida", q)) return;
    const double ang = std::atan2 (q.y - p.y, q.x - p.x);
    const short piso = defaults.header.floorInd;
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Criar escada"), [&] () -> GSErrCode {
        GSErrCode r = CriarBetao (piso, escada.solidos, p.x, p.y, ang);
        if (r != NoError || v[5] == 0) return r;
        for (const nova::Lanco& l : escada.lancos) { // uma armadura editavel por lanco
            rebar::Stair s;
            s.width = v[1]; s.steps = l.n; s.going = escada.g * 1000; s.rise = escada.r * 1000;
            s.thick = v[4]; s.anchor = 400; s.level = l.z0 * 1000;
            std::vector<rebar::Bar> bars; std::string why;
            if (!rebar::StairBars (s, bars, why)) { Msg (U (why)); return APIERR_GENERAL; }
            const double x = p.x + l.x * std::cos (ang) - l.y * std::sin (ang);
            const double y = p.y + l.x * std::sin (ang) + l.y * std::cos (ang);
            Colocar (bars, x, y, ang + l.ang);
            Guardar (4, x, y, ang + l.ang, { s.width, s.steps, s.going, s.rise, s.thick, s.cover, s.diam, s.spac, s.distDiam, s.distSpac, s.topDiam, s.anchor, s.level });
            r = CreateMorph (piso, bars);
            if (r != NoError) return r;
        }
        if (escada.patamar) { // malha do patamar
            std::vector<rebar::Bar> bars;
            const double z = escada.pz - e + 0.03, c = 0.03;
            for (double y : rebar::Positions (escada.py0 + c, escada.py1 - c, 0.15))
                bars.push_back ({ { escada.px0 + c, y, z }, { escada.px1 - c, y, z }, 10 });
            for (double x : rebar::Positions (escada.px0 + c, escada.px1 - c, 0.15))
                bars.push_back ({ { x, escada.py0 + c, z + 0.01 }, { x, escada.py1 - c, z + 0.01 }, 10 });
            Colocar (bars, p.x, p.y, ang);
            r = CreateMorph (piso, bars);
        }
        return r;
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Msg (U ("Escada criada: " + std::to_string (escada.n) + " degraus, espelho " + std::to_string (int (escada.r * 1000 + 0.5)) +
            " mm, piso " + std::to_string (int (escada.g * 1000 + 0.5)) + " mm."));
}
