#pragma once
#include <map>
#include <memory>
// incluido em AddOnMain.cpp depois de Report()
struct Col { short floorInd; double x, y, ang, base, a, b, h; };
static std::vector<Col> ReadColumns (std::string& problems)
{
    std::vector<Col> cols;
    API_SelectionInfo info {}; GS::Array<API_Neig> neigs;
    const GSErrCode err = ACAPI_Selection_Get (&info, &neigs, false);
    BMKillHandle ((GSHandle*) &info.marquee.coords);
    if (err != NoError) return cols;
    for (const API_Neig& neig : neigs) {
        API_Element el {}; el.header.guid = neig.guid;
        if (ACAPI_Element_Get (&el) != NoError || el.header.type.typeID != API_ColumnID) continue;
        API_ElementMemo memo {};
        if (ACAPI_Element_GetMemo (el.header.guid, &memo, APIMemoMask_ColumnSegment) != NoError || memo.columnSegments == nullptr) continue;
        const auto& seg = memo.columnSegments[0].assemblySegmentData;
        if (seg.circleBased) problems += "- Ignorado: pilar circular (ainda nao suportado)\n";
        else cols.push_back ({ el.header.floorInd, el.column.origoPos.x, el.column.origoPos.y, el.column.axisRotationAngle,
                               el.column.bottomOffset, seg.nominalWidth, seg.nominalHeight, el.column.height });
        ACAPI_DisposeElemMemoHdls (&memo);
    }
    return cols;
}
static rebar::Footing ultimaSapata; // ultimos valores usados nesta sessao
class FootingDialog : public DG::ModalDialog, public DG::ButtonItemObserver, public DG::CompoundItemObserver,
    public DG::RealEditObserver, public DG::CheckItemObserver, public DG::UserItemObserver,
    public DG::PanelObserver
{
public:
    // os campos tem de existir enquanto a janela esta aberta, senao o Archicad nao avisa quando mudam
    std::map<short, std::unique_ptr<DG::RealEdit>> campos;
    DG::RealEdit& Campo (short item) { return *campos.at (item); }
    std::unique_ptr<DG::CheckBox> caixa;
    rebar::Footing f = ultimaSapata;
    double pa = 0, pb = 0; // pilar seleccionado (mm), 0 = usar os campos
    DG::SetAndRestoreEditUpdateDelay delay { 100 }; // actualiza enquanto escreve
    VistaViva vista;
    double lenX = 1200, lenY = 1200, depth = 400; // mm, so para sapatas a partir de pilares
    FootingDialog () : DG::ModalDialog (ACAPI_GetOwnResModule (), ID_FOOTING_DLG, ACAPI_GetOwnResModule ()),
        ok (GetReference (), 1), cancel (GetReference (), 2), view (GetReference (), 27)
    {
        for (short item : { 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26 })
            campos[item].reset (new DG::RealEdit (GetReference (), item));
        caixa.reset (new DG::CheckBox (GetReference (), 28));
        AttachToAllItems (*this);
        Attach (*this); EnableIdleEvent ();
        if (f.gaiola) (*caixa).Check ();
        const double v[] = { f.cover, double (f.diam), f.spac, f.colA, f.colB, double (f.starter), f.starterH, double (f.stDiam), f.stSpac, lenX, lenY, depth };
        for (short i = 0; i < 12; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); e.SetValue (v[i]); }
    }
    void Medidas (double x, double y, double prof) // mm, ao editar uma sapata existente
    {
        const double v[] = { x, y, prof };
        for (short i = 0; i < 3; ++i) { DG::RealEdit& e = Campo (22 + 2 * i); e.SetValue (v[i]); }
        lenX = x; lenY = y; depth = prof;
    }
    ~FootingDialog () { Detach (*this); DetachFromAllItems (*this); }
private:
    static bool Diam (double d) { for (int v : { 6, 8, 10, 12, 14, 16, 20, 25, 32 }) if (std::fabs (d - v) < 1e-6) return true; return false; }
    bool Read (bool quiet = false)
    {
        double v[12];
        for (short i = 0; i < 12; ++i) { DG::RealEdit& e = Campo (4 + 2 * i); v[i] = e.GetValue (); }
        if (v[0] < 20 || v[0] > 100 || !Diam (v[1]) || !Diam (v[5]) || !Diam (v[7]) || v[2] < 50 || v[2] > 500 ||
            v[3] < 150 || v[4] < 150 || v[6] < 200 || v[6] > 3000 || v[8] < 50 || v[8] > 400 ||
            v[9] < 500 || v[9] > 6000 || v[10] < 500 || v[10] > 6000 || v[11] < 200 || v[11] > 2000) {
            if (!quiet) Msg (U ("Valores invalidos. Verifique diametros, recobrimento, espacamentos e medidas.")); return false;
        }
        f = { v[0], v[2], v[3], v[4], v[6], v[8], int (v[1] + 0.5), int (v[7] + 0.5), int (v[5] + 0.5) };
        f.gaiola = (*caixa).IsChecked ();
        lenX = v[9]; lenY = v[10]; depth = v[11];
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
        if (Read (true) && pa > 0) { f.colA = pa; f.colB = pb; }
        if (Read (true)) rebar::FootingBars (-lenX / 2000, lenX / 2000, -lenY / 2000, lenY / 2000, 0, depth / 1000, f, bars, why);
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
static void RunFooting ()
{
    if (EditarSeleccionada ()) return;
    std::string problems;
    const std::vector<Col> cols = ReadColumns (problems);
    std::string slabProblems;
    std::vector<Host> hosts;
    if (cols.empty ()) hosts = ReadSelection (slabProblems);
    if (hosts.empty () && cols.empty ()) { Msg (U ("Seleccione pilares (ou lajes rectangulares que representem as sapatas).\n" + problems + slabProblems)); return; }
    problems += slabProblems;
    FootingDialog dialog;
    if (!cols.empty ()) { dialog.pa = cols[0].a * 1000; dialog.pb = cols[0].b * 1000; }
    if (!dialog.Invoke ()) return;
    ultimaSapata = dialog.f;
    std::vector<rebar::Bar> all;
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Inserir sapatas"), [&] () -> GSErrCode {
        for (const Col& col : cols) {
            rebar::Footing f = dialog.f;
            f.colA = col.a * 1000; f.colB = col.b * 1000;
            const double hx = dialog.lenX / 2000, hy = dialog.lenY / 2000;
            std::vector<rebar::Bar> bars; std::string why;
            if (!rebar::FootingBars (-hx, hx, -hy, hy, col.base, dialog.depth / 1000, f, bars, why)) { problems += "- Ignorado: " + why + "\n"; continue; }
            if (bars.size () > 4000) { problems += "- Ignorado: mais de 4000 varoes\n"; continue; }
            const double cs = std::cos (col.ang), sn = std::sin (col.ang);
            for (auto& bar : bars)
                for (auto* p : { &bar.a, &bar.b }) {
                    const double x = p->x, y = p->y;
                    p->x = col.x + x * cs - y * sn; p->y = col.y + x * sn + y * cs;
                }
            Guardar (3, col.x, col.y, col.ang, { -hx, hx, -hy, hy, col.base, dialog.depth / 1000 });
            pendente.sapata = f;
            const GSErrCode e = CreateMorph (col.floorInd, bars);
            if (e != NoError) return e;
            all.insert (all.end (), bars.begin (), bars.end ());
        }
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
            Guardar (3, 0, 0, 0, { x0, x1, y0, y1, h.zTop, h.thickness });
            pendente.sapata = dialog.f;
            const GSErrCode e = CreateMorph (h.floorInd, bars);
            if (e != NoError) return e;
            all.insert (all.end (), bars.begin (), bars.end ());
        }
        return NoError;
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return; }
    Report (all, "Nota: dobras e estribos contam como trocos rectos separados.\n" + problems);
}
