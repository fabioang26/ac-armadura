#pragma once
// incluido em AddOnMain.cpp depois de Report()
class FootingDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver
{
public:
    rebar::Footing f;
    FootingDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_FOOTING_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2)
    {
        AttachToAllItems (*this);
        const double v[] = { f.cover, double (f.diam), f.spac, f.colA, f.colB, double (f.starter), f.starterH, double (f.stDiam), f.stSpac };
        for (short i = 0; i < 9; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); e.SetValue (v[i]); }
    }
    ~FootingDialog () { DetachFromAllItems (*this); }
private:
    static bool Diam (double d) { for (int v : { 6, 8, 10, 12, 14, 16, 20, 25, 32 }) if (std::fabs (d - v) < 1e-6) return true; return false; }
    bool Read ()
    {
        double v[9];
        for (short i = 0; i < 9; ++i) { DG::RealEdit e (GetReference (), 4 + 2 * i); v[i] = e.GetValue (); }
        if (v[0] < 20 || v[0] > 100 || !Diam (v[1]) || !Diam (v[5]) || !Diam (v[7]) || v[2] < 50 || v[2] > 500 ||
            v[3] < 150 || v[4] < 150 || v[6] < 200 || v[6] > 3000 || v[8] < 50 || v[8] > 400) {
            Msg (U ("Valores invalidos. Verifique diametros, recobrimento, espacamentos e medidas.")); return false;
        }
        f = { v[0], v[2], v[3], v[4], v[6], v[8], int (v[1] + 0.5), int (v[7] + 0.5), int (v[5] + 0.5) };
        return true;
    }
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        if (ev.GetSource () == &cancel) PostCloseRequest (DG::ModalDialog::Cancel);
        else if (ev.GetSource () == &ok && Read ()) PostCloseRequest (DG::ModalDialog::Accept);
    }
    DG::Button ok, cancel;
};
static void RunFooting ()
{
    std::string problems;
    std::vector<Host> hosts = ReadSelection (problems);
    if (hosts.empty ()) { Msg (U ("Seleccione a(s) laje(s) que representam as sapatas.\n" + problems)); return; }
    FootingDialog dialog;
    if (!dialog.Invoke ()) return;
    std::vector<rebar::Bar> all;
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Inserir sapatas"), [&] () -> GSErrCode {
        for (const Host& h : hosts) {
            if (!h.isSlab || h.rings.size () != 1 || h.rings[0].size () != 4) { problems += "- Ignorado: a sapata tem de ser uma laje rectangular\n"; continue; }
            const rebar::Ring& r = h.rings[0];
            double x0 = r[0].x, x1 = r[0].x, y0 = r[0].y, y1 = r[0].y;
            for (const auto& p : r) { x0 = std::min (x0, p.x); x1 = std::max (x1, p.x); y0 = std::min (y0, p.y); y1 = std::max (y1, p.y); }
            bool aligned = true;
            for (const auto& p : r) if ((std::fabs (p.x - x0) > 0.001 && std::fabs (p.x - x1) > 0.001) || (std::fabs (p.y - y0) > 0.001 && std::fabs (p.y - y1) > 0.001)) aligned = false;
            if (!aligned) { problems += "- Ignorado: a sapata tem de estar alinhada com os eixos X e Y\n"; continue; }
            std::vector<rebar::Bar> bars; std::string why;
            if (!rebar::FootingBars (x0, x1, y0, y1, h.zTop, h.thickness, dialog.f, bars, why)) { problems += "- Ignorado: " + why + "\n"; continue; }
            if (bars.size () > 4000) { problems += "- Ignorado: mais de 4000 varoes\n"; continue; }
            const GSErrCode e = CreateMorph (h.floorInd, bars);
            if (e != NoError) return e;
            all.insert (all.end (), bars.begin (), bars.end ());
        }
        return NoError;
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (all, "Nota: dobras e estribos contam como trocos rectos separados.\n" + problems);
}
