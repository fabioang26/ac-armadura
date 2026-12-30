#pragma once
// incluido em Editar.hpp: liga as armaduras de vigas e pilares seleccionadas
#include "LigacaoGeo.hpp"
static rebar::Amarracao ultimaAmarracao;
class LigacaoDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver
{
public:
    rebar::Amarracao am = ultimaAmarracao;
    LigacaoDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_LINK_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2)
    {
        AttachToAllItems (*this);
        const double v[] = { am.lap, am.dobra, double (am.diam) };
        for (short i = 0; i < 3; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); e.SetValue (v[i]); }
    }
    ~LigacaoDialog () { DetachFromAllItems (*this); }
private:
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &cancel) { PostCloseRequest (DG::ModalDialog::Cancel); return; }
        if (ev.GetSource () != &ok) return;
        double v[3];
        for (short i = 0; i < 3; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); v[i] = e.GetValue (); }
        bool diametro = v[2] == 0;
        for (int d : { 8, 10, 12, 14, 16, 20, 25, 32 }) if (std::fabs (v[2] - d) < 1e-6) diametro = true;
        if (v[0] < 20 || v[0] > 100 || v[1] < 5 || v[1] > 50 || !diametro) {
            Msg (U ("Amarracao de 20 a 100 diametros, dobra de 5 a 50, diametro 0 (o da viga) ou de 8 a 32.")); return;
        }
        am = { v[0], v[1], int (v[2] + 0.5) };
        PostCloseRequest (DG::ModalDialog::Accept);
    }
    DG::Button ok, cancel;
};
struct Seleccionada { API_Element el; Dados d; };
static void LigarArmaduras (const std::vector<Seleccionada>& lista)
{
    API_StoryInfo stories {};
    if (ACAPI_ProjectSetting_GetStorySettings (&stories) != NoError) return;
    auto cota = [&] (short piso) {
        return piso >= stories.firstStory && piso <= stories.lastStory ? (*stories.data)[piso - stories.firstStory].level : 0.0;
    };
    std::vector<rebar::VigaNo> vigas;
    std::vector<rebar::PilarNo> pilares;
    short piso = 0;
    for (const Seleccionada& s : lista) {
        const Dados& d = s.d;
        // movimento feito pelo utilizador depois de criar a armadura
        const double identidade[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };
        double m[12];
        Mover (d.tmx0, s.el.morph.tranmat.tmx, identidade, m);
        const double dz = std::fabs (s.el.morph.level - d.nivel0) > 1e-6 ? s.el.morph.level - d.nivel0 : m[11];
        const double x = m[0] * d.x + m[1] * d.y + m[3], y = m[4] * d.x + m[5] * d.y + m[7];
        const double z = cota (s.el.header.floorInd) + dz;
        if (d.tipo == 1)
            pilares.push_back ({ x, y, std::max (d.v[0], d.v[1]) / 2, z + d.v[2], z + d.v[2] + d.v[3] });
        else {
            std::vector<rebar::Bar> bars; std::string why;
            if (!rebar::BeamBars (d.v[0], d.v[1], d.v[2], d.v[3], d.viga, bars, why)) continue;
            const double cs = std::cos (d.ang), sn = std::sin (d.ang);
            rebar::VigaNo v { x, y, m[0] * cs + m[1] * sn, m[4] * cs + m[5] * sn, d.v[0], d.v[1], d.v[2], z + d.v[3], {} };
            for (const auto& bar : bars)
                if (std::fabs (bar.b.x - bar.a.x) > d.v[0] * 0.6) v.varoes.push_back ({ bar.a.y, z + bar.a.z, bar.diamMm });
            if (vigas.empty ()) piso = s.el.header.floorInd;
            vigas.push_back (v);
        }
    }
    const double base = cota (piso);
    BMKillHandle ((GSHandle*) &stories.data);
    LigacaoDialog dialog;
    if (!dialog.Invoke ()) return;
    ultimaAmarracao = dialog.am;
    std::vector<rebar::Bar> bars;
    const int nos = rebar::Ligar (vigas, pilares, dialog.am, bars);
    if (bars.empty ()) { Msg (U ("Nao encontrei ligacoes. As pontas das vigas tem de estar junto de um pilar ou de outra viga, a cotas proximas.")); return; }
    for (auto& bar : bars) { bar.a.z -= base; bar.b.z -= base; }
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Ligar armaduras"), [&] () -> GSErrCode {
        pendente.tipo = 0;
        return CreateMorph (piso, bars);
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (bars, "Nos ligados: " + std::to_string (nos) + ".\nNota: amarracoes a confirmar pelo projecto de estruturas.\n");
}
