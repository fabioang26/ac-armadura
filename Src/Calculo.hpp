#pragma once
#include <map>
#include <memory>
// incluido em AddOnMain.cpp depois de Editar.hpp: janela de calculo de vigas
#include "CalculoVigaGeo.hpp"
#include "CalculoPilarGeo.hpp"
static calc::Pilar ultimoCalculoPilar;
#include <algorithm>
#include <cstdio>
static calc::Viga ultimoCalculo;
class CalculoDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver, public DG::RealEditObserver, public DG::PanelObserver
{
public:
    // os campos tem de existir enquanto a janela esta aberta, senao o Archicad nao avisa quando mudam
    std::map<short, std::unique_ptr<DG::RealEdit>> campos;
    DG::RealEdit& Campo (short item) { return *campos.at (item); }
    calc::Viga v = ultimoCalculo;
    calc::Resultado r;
    bool pilar = false; // coluna seleccionada: calcula pilar e sapata
    calc::Pilar p = ultimoCalculoPilar;
    calc::ResPilar rp;
    DG::SetAndRestoreEditUpdateDelay delay { 300 };
    CalculoDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_CALC_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2), texto (GetReference (), 21)
    {
        for (short item : { 4, 6, 8, 10, 12, 14, 16, 18, 20 })
            campos[item].reset (new DG::RealEdit (GetReference (), item));
        AttachToAllItems (*this);
        Attach (*this); EnableIdleEvent ();
    }
    void Preencher ()
    {
        double x[] = { v.L, v.b, v.h, v.c, v.fck, v.fyk, v.g, v.q, double (v.apoio) };
        if (pilar) {
            const double y[] = { p.N, p.M, p.b, p.h, p.L, p.c, p.fck, p.fyk, p.solo };
            std::copy (y, y + 9, x);
            const char* nomes[] = { "Carga de cálculo N (kN)", "Momento de cálculo M (kNm)", "Secção b (mm)", "Secção h (mm)", "Altura (m)", "Recobrimento (mm)", "Betão fck (MPa)", "Aço fyk (MPa)", "Tensão do solo (kPa)" };
            for (short i = 0; i < 9; ++i) DG::LeftText (GetReference (), 3 + 2 * i).SetText (U (nomes[i]));
            DG::LeftText (GetReference (), 22).SetText (U ("N e M já majorados (estado limite último)."));
            ok.SetText (U ("Usar"));
            SetTitle (U ("KAZA26 - Pilar e sapata"));
        }
        for (short i = 0; i < 9; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); e.SetValue (x[i]); }
        Actualizar ();
    }
    ~CalculoDialog () { Detach (*this); DetachFromAllItems (*this); }
private:
    double lidos[9] = {};
    virtual void PanelIdle (const DG::PanelIdleEvent&) override // confere os campos enquanto se escreve
    {
        for (short i = 0; i < 9; ++i)
            if (Campo (4 + 2 * i).GetValue () != lidos[i]) { Actualizar (); return; }
    }
    static std::string N (double x, int casas = 1)
    {
        char s[32]; std::snprintf (s, sizeof s, "%.*f", casas, x); return s;
    }
    void Actualizar ()
    {
        double x[9];
        for (short i = 0; i < 9; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); x[i] = e.GetValue (); }
        std::copy (x, x + 9, lidos);
        if (pilar) {
            p = { x[0], x[1], x[2], x[3], x[4], x[5], x[6], x[7], x[8] };
            rp = calc::CalcularPilar (p);
            r.erro = rp.erro;
            if (!rp.erro.empty ()) { texto.SetText (U (rp.erro)); return; }
            texto.SetText (U ("PILAR\nMomento: " + N (rp.MEd) + " kNm (resiste " + N (rp.MRd) + ")\n" +
                std::to_string (4 * rp.na - 4) + " x D" + std::to_string (rp.diam) + " (" + std::to_string (rp.na) + " por face)\n" +
                "Estribos D" + std::to_string (rp.est) + " a " + std::to_string (rp.s) + " mm, emenda " + std::to_string (rp.sEmenda) + " mm\n\n" +
                "SAPATA\n" + N (rp.lado / 1000, 2) + " x " + N (rp.lado / 1000, 2) + " m, altura " + N (rp.alt / 1000, 2) + " m\n" +
                "D" + std::to_string (rp.sDiam) + " a " + std::to_string (rp.sPasso) + " mm nas duas direcções\n\n" +
                "Pré-dimensionamento. Flexão numa direcção, comprimento de encurvadura = altura, sapata centrada sem momento. Validar por engenheiro."));
            return;
        }
        v = { x[0], x[1], x[2], x[3], x[4], x[5], x[6], x[7], int (x[8] + 0.5) };
        r = calc::Calcular (v);
        if (!r.erro.empty ()) { texto.SetText (U (r.erro)); return; }
        const char* nomes[] = { "Simplesmente apoiada", "Encastrada nas duas pontas", "Encastrada e apoiada", "Consola" };
        std::string t = std::string (nomes[v.apoio - 1]) + "\n\nCarga de cálculo: " + N (r.w) + " kN/m (inclui peso próprio)\n" +
            "Momento no vão: " + N (r.Mvao) + " kNm\nMomento no apoio: " + N (r.Mapoio) + " kNm\n" +
            "Esforço transverso (a d do apoio): " + N (r.VEd) + " kN\n\n" +
            "Armadura inferior: " + std::to_string (r.baixo.n) + " x D" + std::to_string (r.baixo.d) + " (" + N (r.baixo.As / 100, 2) + " cm2)\n" +
            "Armadura superior: " + std::to_string (r.cima.n) + " x D" + std::to_string (r.cima.d) + " (" + N (r.cima.As / 100, 2) + " cm2)\n" +
            "Estribos D" + std::to_string (r.estribo) + ": " + std::to_string (r.sApoio) + " mm junto aos apoios, " + std::to_string (r.sVao) + " mm no vão\n\n" +
            "Flecha (l/d): " + N (r.ld) + " de " + N (r.ldMax) + (r.ld <= r.ldMax ? "  VERIFICA" : "  NÃO VERIFICA: aumente a altura") + "\n\n" +
            "Pré-dimensionamento. Não inclui sismo, torção, fendilhação nem amarrações. Validar por engenheiro de estruturas.";
        texto.SetText (U (t));
    }
    virtual void RealEditChanged (const DG::RealEditChangeEvent&) override { Actualizar (); }
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &cancel) { PostCloseRequest (DG::ModalDialog::Cancel); return; }
        if (ev.GetSource () != &ok) return;
        Actualizar ();
        if (!r.erro.empty ()) { Msg (U (r.erro)); return; }
        if (!pilar && r.ld > r.ldMax) { Msg (U ("A flecha nao verifica. Aumente a altura antes de usar a armadura.")); return; }
        PostCloseRequest (DG::ModalDialog::Accept);
    }
    DG::Button ok, cancel;
    DG::LeftText texto;
};
static bool LerPilarSeleccionado (calc::Pilar& p)
{
    std::string avisos;
    const std::vector<Col> cols = ReadColumns (avisos);
    if (cols.empty ()) return false;
    p.b = cols[0].a * 1000; p.h = cols[0].b * 1000; p.L = cols[0].h;
    return true;
}
// vao e seccao da primeira viga recta seleccionada
static void LerVigaSeleccionada (calc::Viga& v)
{
    API_SelectionInfo info {}; GS::Array<API_Neig> neigs;
    ACAPI_Selection_Get (&info, &neigs, false);
    BMKillHandle ((GSHandle*) &info.marquee.coords);
    for (const API_Neig& neig : neigs) {
        API_Element el {}; el.header.guid = neig.guid;
        if (ACAPI_Element_Get (&el) != NoError || el.header.type.typeID != API_BeamID) continue;
        API_ElementMemo memo {};
        if (ACAPI_Element_GetMemo (el.header.guid, &memo, APIMemoMask_BeamSegment) != NoError || memo.beamSegments == nullptr) continue;
        const auto& seg = memo.beamSegments[0].assemblySegmentData;
        v.L = std::hypot (el.beam.endC.x - el.beam.begC.x, el.beam.endC.y - el.beam.begC.y);
        v.b = seg.nominalWidth * 1000; v.h = seg.nominalHeight * 1000;
        ACAPI_DisposeElemMemoHdls (&memo);
        return;
    }
}
static void RunCalculo ()
{
    CalculoDialog dialog;
    LerVigaSeleccionada (dialog.v);
    dialog.pilar = LerPilarSeleccionado (dialog.p);
    dialog.Preencher ();
    const bool usar = dialog.Invoke ();
    ultimoCalculo = dialog.v;
    ultimoCalculoPilar = dialog.p;
    if (!usar) return;
    if (dialog.pilar) {
        const calc::ResPilar& q = dialog.rp;
        ultimoPilar.cover = dialog.p.c; ultimoPilar.diam = q.diam; ultimoPilar.na = ultimoPilar.nb = q.na;
        ultimoPilar.stDiam = q.est; ultimoPilar.spac = q.s; ultimoPilar.lapSpac = q.sEmenda;
        ultimaSapata.diam = q.sDiam; ultimaSapata.spac = q.sPasso; ultimaSapata.cover = 50;
        ultimaSapataMm[0] = ultimaSapataMm[1] = q.lado; ultimaSapataMm[2] = q.alt;
        Msg (U ("Guardado. Com o pilar seleccionado, clique em Pilares e depois em Sapatas."));
        return;
    }
    const calc::Resultado& r = dialog.r;
    calculoPendente = true;
    ultimaViga.cover = dialog.v.c;
    ultimaViga.bot = r.baixo.d; ultimaViga.nBot = r.baixo.n;
    ultimaViga.top = r.cima.d; ultimaViga.nTop = r.cima.n;
    ultimaViga.st = r.estribo; ultimaViga.endSpac = r.sApoio; ultimaViga.spac = r.sVao;
    Msg (U ("Armadura calculada guardada. Clique em Vigas para a inserir na viga seleccionada."));
}
