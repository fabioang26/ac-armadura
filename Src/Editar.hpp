#pragma once
// incluido em AddOnMain.cpp depois de Escada.hpp: reabre os parametros de uma armadura seleccionada
static bool LerDados (const API_Guid& guid, Dados& out)
{
    API_Elem_Head head {};
    head.guid = guid;
    API_ElementUserData ud {};
    if (ACAPI_Element_GetUserData (&head, &ud) != NoError || ud.dataHdl == nullptr) return false;
    const bool ok = BMGetHandleSize (ud.dataHdl) == static_cast<GSSize> (sizeof (Dados));
    if (ok) std::memcpy (&out, *ud.dataHdl, sizeof (Dados));
    BMKillHandle (&ud.dataHdl);
    return ok && out.magico == 0x4B5A3236 && out.tipo >= 1 && out.tipo <= 4;
}
// nova posicao = (movimento feito pelo utilizador) aplicado ao Morph novo
static void Mover (const double* antes, const double* agora, const double* novo, double* out)
{
    double r[12] = {}; // movimento = agora * inversa(antes)
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) r[4 * i + j] += agora[4 * i + k] * antes[4 * j + k];
        r[4 * i + 3] = agora[4 * i + 3];
        for (int j = 0; j < 3; ++j) r[4 * i + 3] -= r[4 * i + j] * antes[4 * j + 3];
    }
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 4; ++j) {
            out[4 * i + j] = j == 3 ? r[4 * i + 3] : 0;
            for (int k = 0; k < 3; ++k) out[4 * i + j] += r[4 * i + k] * novo[4 * k + j];
        }
}
#include "Ligacao.hpp"
static bool Editar (const API_Element& antigo, Dados d)
{
    std::vector<rebar::Bar> bars; std::string why;
    bool ok = false;
    if (d.tipo == 1) {
        ultimoPilar = d.pilar;
        ColumnDialog dlg;
        dlg.pa = d.v[0]; dlg.pb = d.v[1]; dlg.ph = d.v[3]; dlg.Dimensoes (true);
        if (!dlg.Invoke ()) return true;
        d.pilar = dlg.c; d.v[0] = dlg.pa; d.v[1] = dlg.pb; d.v[3] = dlg.ph;
        ok = rebar::ColumnBars (d.v[0], d.v[1], d.v[2], d.v[3], d.pilar, bars, why);
    } else if (d.tipo == 2) {
        ultimaViga = d.viga;
        BeamDialog dlg;
        dlg.len = d.v[0]; dlg.w = d.v[1]; dlg.h = d.v[2]; dlg.Dimensoes (true);
        if (!dlg.Invoke ()) return true;
        d.viga = dlg.c; d.v[1] = dlg.w; d.v[2] = dlg.h;
        ok = rebar::BeamBars (d.v[0], d.v[1], d.v[2], d.v[3], d.viga, bars, why);
    } else if (d.tipo == 3) {
        ultimaSapata = d.sapata;
        FootingDialog dlg;
        dlg.Medidas ((d.v[1] - d.v[0]) * 1000, (d.v[3] - d.v[2]) * 1000, d.v[5] * 1000);
        if (!dlg.Invoke ()) return true;
        d.sapata = dlg.f;
        const double cx = (d.v[0] + d.v[1]) / 2, cy = (d.v[2] + d.v[3]) / 2;
        d.v[0] = cx - dlg.lenX / 2000; d.v[1] = cx + dlg.lenX / 2000;
        d.v[2] = cy - dlg.lenY / 2000; d.v[3] = cy + dlg.lenY / 2000; d.v[5] = dlg.depth / 1000;
        ok = rebar::FootingBars (d.v[0], d.v[1], d.v[2], d.v[3], d.v[4], d.v[5], d.sapata, bars, why);
    } else {
        StairDialog dlg;
        dlg.s = { d.v[0], d.v[1], d.v[2], d.v[3], d.v[4], d.v[5], d.v[6], d.v[7], d.v[8], d.v[9], d.v[10], d.v[11], d.v[12] };
        dlg.s.degraus.assign (d.deg, d.deg + d.nDeg);
        dlg.Preencher ();
        if (!dlg.Invoke ()) return true;
        const rebar::Stair& s = dlg.s;
        const double v[] = { s.width, s.steps, s.going, s.rise, s.thick, s.cover, s.diam, s.spac, s.distDiam, s.distSpac, s.topDiam, s.anchor, s.level };
        std::copy (v, v + 13, d.v);
        ok = rebar::StairBars (s, bars, why);
    }
    if (!ok) { Msg (U (why)); return true; }
    if (bars.size () > 4000) { Msg (U ("Mais de 4000 varoes. Aumente o espacamento.")); return true; }
    const double cs = std::cos (d.ang), sn = std::sin (d.ang);
    for (auto& bar : bars)
        for (auto* p : { &bar.a, &bar.b }) {
            const double x = p->x, y = p->y;
            p->x = d.x + x * cs - y * sn; p->y = d.y + x * sn + y * cs;
        }
    const GSErrCode err = ACAPI_CallUndoableCommand (U ("Editar armadura"), [&] () -> GSErrCode {
        pendente = d;
        GSErrCode e = CreateMorph (antigo.header.floorInd, bars);
        if (e != NoError) return e;
        API_Element novo {}, mask {};
        novo.header.guid = ultimoCriado;
        e = ACAPI_Element_Get (&novo);
        if (e != NoError) return e;
        double tmx[12];
        Mover (d.tmx0, antigo.morph.tranmat.tmx, novo.morph.tranmat.tmx, tmx);
        std::copy (tmx, tmx + 12, novo.morph.tranmat.tmx);
        novo.morph.level += antigo.morph.level - d.nivel0;
        ACAPI_ELEMENT_MASK_CLEAR (mask);
        ACAPI_ELEMENT_MASK_SET (mask, API_MorphType, tranmat);
        ACAPI_ELEMENT_MASK_SET (mask, API_MorphType, level);
        e = ACAPI_Element_Change (&novo, &mask, nullptr, 0, true);
        if (e != NoError) return e;
        GS::Array<API_Guid> apagar;
        apagar.Push (antigo.header.guid);
        return ACAPI_Element_Delete (apagar);
    });
    if (err != NoError) { Msg (U ("Erro do Archicad. Codigo: " + std::to_string (err))); return true; }
    Report (bars, "Armadura actualizada.\n");
    return true;
}
static bool EditarSeleccionada ()
{
    API_SelectionInfo info {}; GS::Array<API_Neig> neigs;
    ACAPI_Selection_Get (&info, &neigs, false);
    BMKillHandle ((GSHandle*) &info.marquee.coords);
    std::vector<Seleccionada> lista;
    int vigas = 0;
    for (const API_Neig& neig : neigs) {
        Seleccionada s {};
        s.el.header.guid = neig.guid;
        if (ACAPI_Element_Get (&s.el) == NoError && s.el.header.type == API_MorphID && LerDados (neig.guid, s.d)) {
            if (s.d.tipo == 2) ++vigas;
            lista.push_back (s);
        }
    }
    if (lista.empty ()) return false;
    // duas ou mais armaduras com pelo menos uma viga: ligar; uma so: editar
    bool soVigasEPilares = true;
    for (const Seleccionada& s : lista) if (s.d.tipo != 1 && s.d.tipo != 2) soVigasEPilares = false;
    if (lista.size () > 1 && vigas > 0 && soVigasEPilares) { LigarArmaduras (lista); return true; }
    return Editar (lista[0].el, lista[0].d);
}
