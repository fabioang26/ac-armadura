#pragma once
#include <map>
#include <memory>
// incluido em AddOnMain.cpp depois de Sapata.hpp
#include "PilarGeo.hpp"
static rebar::Column ultimoPilar; // ultimos valores usados nesta sessao
class ColumnDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver,
    public DG::RealEditObserver, public DG::CheckItemObserver, public DG::UserItemObserver,
    public DG::PanelObserver
{
public:
    // os campos tem de existir enquanto a janela esta aberta, senao o Archicad nao avisa quando mudam
    std::map<short, std::unique_ptr<DG::RealEdit>> campos;
    DG::RealEdit& Campo (short item) { return *campos.at (item); }
    rebar::Column c = ultimoPilar;
    double pa = 0.25, pb = 0.25, ph = 3.0; // pilar mostrado no desenho
    DG::SetAndRestoreEditUpdateDelay delay { 100 }; // actualiza enquanto escreve
    VistaViva vista;
    ColumnDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_COLUMN_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2), view (GetReference (), 19)
    {
        for (short item : { 4, 6, 8, 10, 12, 14, 16, 18, 21, 23, 25 })
            campos[item].reset (new DG::RealEdit (GetReference (), item));
        AttachToAllItems (*this);
        Attach (*this); EnableIdleEvent ();
        const double v[] = { c.cover, double (c.diam), double (c.na), double (c.nb), double (c.stDiam), c.spac, c.lapSpac, c.arranque };
        for (short i = 0; i < 8; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); e.SetValue (v[i]); }
    }
    void Dimensoes (bool editavel) // blocos: editaveis; pilares do projecto: so leitura
    {
        editaDim = editavel;
        const double v[] = { pa * 1000, pb * 1000, ph * 1000 };
        for (short i = 0; i < 3; ++i) { DG::RealEdit& e = Campo (21 + 2 * i); e.SetValue (v[i]); if (!editavel) e.Disable (); }
    }
    bool editaDim = false;
    ~ColumnDialog () { Detach (*this); DetachFromAllItems (*this); }
private:
    static bool Diam (double d) { for (int v : { 6, 8, 10, 12, 14, 16, 20, 25, 32 }) if (std::fabs (d - v) < 1e-6) return true; return false; }
    bool Read (bool quiet = false)
    {
        double v[8];
        for (short i = 0; i < 8; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); v[i] = e.GetValue (); }
        if (v[0] < 20 || v[0] > 75 || !Diam (v[1]) || v[2] < 2 || v[2] > 8 || v[3] < 2 || v[3] > 8 || !Diam (v[4]) ||
            v[5] < 50 || v[5] > 400 || v[6] < 50 || v[6] > 400) {
            if (!quiet) Msg (U ("Valores invalidos. Verifique diametros, numero de varoes, recobrimento e espacamentos.")); return false;
        }
        c = { v[0], v[5], v[6], v[7], int (v[1] + 0.5), int (v[4] + 0.5), int (v[2] + 0.5), int (v[3] + 0.5) };
        if (editaDim) {
            double m[3];
            for (short i = 0; i < 3; ++i) m[i] = Campo (21 + 2 * i).GetValue ();
            if (m[0] < 100 || m[0] > 2000 || m[1] < 100 || m[1] > 2000 || m[2] < 300 || m[2] > 12000) {
                if (!quiet) Msg (U ("Medidas invalidas. Seccao de 100 a 2000 mm, altura de 300 a 12000 mm.")); return false;
            }
            pa = m[0] / 1000; pb = m[1] / 1000; ph = m[2] / 1000;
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
        if (Read (true)) rebar::ColumnBars (pa, pb, 0, ph, c, bars, why);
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
static void RunColumns ()
{
    if (EditarSeleccionada ()) return;
    std::string problems;
    const std::vector<Col> cols = ReadColumns (problems);
    if (cols.empty ()) { Msg (U ("Seleccione um ou mais pilares rectangulares.\n" + problems)); return; }
    ColumnDialog dialog;
    dialog.pa = cols[0].a; dialog.pb = cols[0].b; dialog.ph = cols[0].h;
    dialog.Dimensoes (false);
    if (!dialog.Invoke ()) return;
    ultimoPilar = dialog.c;
    std::vector<rebar::Bar> all;
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Armar pilares"), [&] () -> GSErrCode {
        for (const Col& col : cols) {
            std::vector<rebar::Bar> bars; std::string why;
            if (!rebar::ColumnBars (col.a, col.b, col.base, col.h, dialog.c, bars, why)) { problems += "- Ignorado: " + why + "\n"; continue; }
            if (bars.size () > 4000) { problems += "- Ignorado: mais de 4000 varoes\n"; continue; }
            const double cs = std::cos (col.ang), sn = std::sin (col.ang);
            for (auto& bar : bars)
                for (auto* p : { &bar.a, &bar.b }) {
                    const double x = p->x, y = p->y;
                    p->x = col.x + x * cs - y * sn; p->y = col.y + x * sn + y * cs;
                }
            Guardar (1, col.x, col.y, col.ang, { col.a, col.b, col.base, col.h });
            pendente.pilar = dialog.c;
            const GSErrCode e = CreateMorph (col.floorInd, bars);
            if (e != NoError) return e;
            all.insert (all.end (), bars.begin (), bars.end ());
        }
        return NoError;
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (all, "Nota: emenda e espacamentos a confirmar pelo projecto de estruturas.\n" + problems);
}
