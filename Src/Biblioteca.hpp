#pragma once
// elementos-tipo: escolher e clicar no sitio. Incluido em AddOnMain.cpp depois de Viga.hpp
class LibraryDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver
{
public:
    int choice = 0;
    double cota = 0;
    LibraryDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_LIBRARY_DLG, ACAPI_GetOwnResModule ()),
        s1 (GetReference (), 1), p1 (GetReference (), 2), v1 (GetReference (), 3), l1 (GetReference (), 4), cancel (GetReference (), 5), level (GetReference (), 7)
    {
        AttachToAllItems (*this);
        level.SetValue (0.0);
    }
    ~LibraryDialog () { DetachFromAllItems (*this); }
private:
    virtual void ButtonClicked (const DG::ButtonClickEvent& ev) override
    {
        choice = ev.GetSource () == &s1 ? 1 : ev.GetSource () == &p1 ? 2 : ev.GetSource () == &v1 ? 3 : ev.GetSource () == &l1 ? 4 : 0;
        cota = level.GetValue ();
        PostCloseRequest (choice > 0 ? DG::ModalDialog::Accept : DG::ModalDialog::Cancel);
    }
    DG::Button s1, p1, v1, l1, cancel;
    DG::RealEdit level;
};
static bool PickPoint (const char* prompt, API_Coord3D& pos)
{
    API_GetPointType info {};
    std::snprintf (info.prompt, sizeof (info.prompt), "%s", prompt);
    if (ACAPI_UserInput_GetPoint (&info) != NoError) return false;
    pos = info.pos;
    return true;
}
static void RunLibrary (int preset = 0) // preset: 1 sapata, 2 pilar, 3 viga
{
    LibraryDialog dialog;
    if (preset > 0) dialog.choice = preset;
    else if (!dialog.Invoke ()) return;
    // o bloco e so a base: a janela de parametros abre com os valores dele e tudo pode ser alterado
    rebar::Footing sapata; rebar::Column pilar; rebar::Beam viga;
    double a = 0.25, b = 0.25, altura = 3.0, lx = 1.2, ly = 1.2, prof = 0.4;
    if (dialog.choice == 1) {
        FootingDialog d;
        if (!d.Invoke ()) return;
        sapata = d.f; lx = d.lenX / 1000; ly = d.lenY / 1000; prof = d.depth / 1000;
    } else if (dialog.choice == 2) {
        ColumnDialog d;
        d.pa = a; d.pb = b; d.ph = altura; d.Dimensoes (true);
        if (!d.Invoke ()) return;
        pilar = d.c; a = d.pa; b = d.pb; altura = d.ph;
    } else {
        BeamDialog d;
        d.w = 0.25; d.h = 0.4;
        if (dialog.choice == 4) { d.c.bot = 10; d.c.nBot = 2; d.c.top = 10; d.c.nTop = 2; d.c.st = 6; d.c.spac = 150; d.c.endSpac = 150; d.c.support = 200; d.w = 0.2; d.h = 0.2; d.Preencher (); }
        d.Dimensoes (true);
        if (!d.Invoke ()) return;
        viga = d.c; a = d.w; altura = d.h;
    }
    API_Element defaults {};
    defaults.header.type = API_MorphID;
    if (ACAPI_Element_GetDefaults (&defaults, nullptr) != NoError) return;
    API_Coord3D p {}, q {};
    if (!PickPoint (dialog.choice <= 2 ? "Clique no centro do elemento" : "Clique no eixo do primeiro apoio", p)) return;
    if (dialog.choice > 2 && !PickPoint ("Clique no eixo do segundo apoio", q)) return;

    std::vector<rebar::Bar> bars;
    std::string why;
    bool ok = false;
    const double z = dialog.cota;
    double x = p.x, y = p.y, ang = 0;
    if (dialog.choice == 1) ok = rebar::FootingBars (-lx / 2, lx / 2, -ly / 2, ly / 2, z, prof, sapata, bars, why);
    else if (dialog.choice == 2) ok = rebar::ColumnBars (a, b, z, altura, pilar, bars, why);
    else {
        const double top = z != 0 ? z : (dialog.choice == 4 ? 2.3 : 3.0);
        ang = std::atan2 (q.y - p.y, q.x - p.x);
        ok = rebar::BeamBars (std::hypot (q.x - p.x, q.y - p.y), a, altura, top, viga, bars, why);
    }
    if (!ok) { Msg (U (why)); return; }
    const double cs = std::cos (ang), sn = std::sin (ang);
    for (auto& bar : bars)
        for (auto* v : { &bar.a, &bar.b }) {
            const double u = v->x, w = v->y;
            v->x = x + u * cs - w * sn; v->y = y + u * sn + w * cs;
        }
    if (dialog.choice == 1) { Guardar (3, x, y, ang, { -lx / 2, lx / 2, -ly / 2, ly / 2, z, prof }); pendente.sapata = sapata; }
    else if (dialog.choice == 2) { Guardar (1, x, y, ang, { a, b, z, altura }); pendente.pilar = pilar; }
    else { Guardar (2, x, y, ang, { std::hypot (q.x - p.x, q.y - p.y), a, altura, z != 0 ? z : (dialog.choice == 4 ? 2.3 : 3.0) }); pendente.viga = viga; }
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Inserir elemento-tipo"), [&] () -> GSErrCode { return CreateMorph (defaults.header.floorInd, bars); });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (bars, "");
}
