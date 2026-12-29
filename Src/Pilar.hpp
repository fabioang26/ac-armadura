#pragma once
// incluido em AddOnMain.cpp depois de Sapata.hpp
#include "PilarGeo.hpp"
class ColumnDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver,
    public DG::RealEditObserver, public DG::CheckItemObserver, public DG::UserItemObserver
{
public:
    rebar::Column c;
    ColumnDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_COLUMN_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2), view (GetReference (), 19)
    {
        AttachToAllItems (*this);
        const double v[] = { c.cover, double (c.diam), double (c.na), double (c.nb), double (c.stDiam), c.spac, c.lapSpac, c.lap };
        for (short i = 0; i < 8; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); e.SetValue (v[i]); }
    }
    ~ColumnDialog () { DetachFromAllItems (*this); }
private:
    static bool Diam (double d) { for (int v : { 6, 8, 10, 12, 14, 16, 20, 25, 32 }) if (std::fabs (d - v) < 1e-6) return true; return false; }
    bool Read (bool quiet = false)
    {
        double v[8];
        for (short i = 0; i < 8; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); v[i] = e.GetValue (); }
        if (v[0] < 20 || v[0] > 75 || !Diam (v[1]) || v[2] < 2 || v[2] > 8 || v[3] < 2 || v[3] > 8 || !Diam (v[4]) ||
            v[5] < 50 || v[5] > 400 || v[6] < 50 || v[6] > 400 || v[7] < 20 || v[7] > 100) {
            if (!quiet) Msg (U ("Valores invalidos. Verifique diametros, numero de varoes, recobrimento e espacamentos.")); return false;
        }
        c = { v[0], v[5], v[6], v[7], int (v[1] + 0.5), int (v[4] + 0.5), int (v[2] + 0.5), int (v[3] + 0.5) };
        return true;
    }
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &cancel) PostCloseRequest (DG::ModalDialog::Cancel);
        else if (ev.GetSource () == &ok && Read ()) PostCloseRequest (DG::ModalDialog::Accept);
    }
    DG::Button ok, cancel;
    DG::UserItem view;
    virtual void UserItemUpdate (const DG::UserItemUpdateEvent& ev) override
    {
        std::vector<rebar::Bar> bars; std::string why;
        if (Read (true)) rebar::ColumnBars (0.25, 0.25, 0, 3.0, c, bars, why);
        DrawBars (ev, view, bars);
    }
    virtual void RealEditChanged (const DG::RealEditChangeEvent&) override { view.Redraw (); }

};
static void RunColumns ()
{
    std::string problems;
    Msg (U ("Pilares, passo 1: comando recebido."));
    const std::vector<Col> cols = ReadColumns (problems);
    for (const Col& col : cols)
        Msg (U ("Pilares, passo 2: pilar lido, " + std::to_string (col.a) + " x " + std::to_string (col.b) + " m, altura " + std::to_string (col.h) + " m, base " + std::to_string (col.base) + " m."));
    if (cols.empty ()) { Msg (U ("Seleccione um ou mais pilares rectangulares.\n" + problems)); return; }
    ColumnDialog dialog;
    if (!dialog.Invoke ()) { Msg (U ("Pilares, passo 3: a janela fechou sem inserir.")); return; }
    Msg (U ("Pilares, passo 3: a inserir."));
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
            const GSErrCode e = CreateMorph (col.floorInd, bars);
            if (e != NoError) return e;
            all.insert (all.end (), bars.begin (), bars.end ());
        }
        return NoError;
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (all, "Nota: emenda e espacamentos a confirmar pelo projecto de estruturas.\n" + problems);
}
