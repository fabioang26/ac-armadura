#pragma once
// mapa de aco de todas as armaduras KAZA26 do projecto; incluido depois de Editar.hpp
static bool Regenerar (const Dados& d, std::vector<rebar::Bar>& bars)
{
    std::string why;
    if (d.tipo == 1) return rebar::ColumnBars (d.v[0], d.v[1], d.v[2], d.v[3], d.pilar, bars, why);
    if (d.tipo == 2) return rebar::BeamBars (d.v[0], d.v[1], d.v[2], d.v[3], d.viga, bars, why);
    if (d.tipo == 3) return rebar::FootingBars (d.v[0], d.v[1], d.v[2], d.v[3], d.v[4], d.v[5], d.sapata, bars, why);
    rebar::Stair s = { d.v[0], d.v[1], d.v[2], d.v[3], d.v[4], d.v[5], d.v[6], d.v[7], d.v[8], d.v[9], d.v[10], d.v[11], d.v[12] };
    s.degraus.assign (d.deg, d.deg + d.nDeg);
    return rebar::StairBars (s, bars, why);
}
static const int diametrosMapa[9] = { 6, 8, 10, 12, 14, 16, 20, 25, 32 };
struct Mapa {
    std::map<std::pair<std::string, std::pair<int, std::string>>, std::pair<int, double>> linhas; // elemento, diametro, forma -> pecas, metros
    double metros[9] = {}, pecas[9] = {};
    int elementos = 0;
};
static bool LerMapa (Mapa& m)
{
    GS::Array<API_Guid> lista;
    if (ACAPI_Element_GetElemList (API_MorphID, &lista) != NoError) return false;
    const char* nomes[] = { "Pilar", "Viga", "Sapata", "Escada", "Laje, parede ou ligação" };
    for (const API_Guid& guid : lista) {
        Dados d;
        if (!LerDados (guid, d, 5)) continue;
        const std::string nome = nomes[d.tipo - 1];
        if (d.tipo == 5) { // sem parametros: so ficou guardado o total por diametro
            for (int i = 0; i < 9; ++i) {
                if (d.deg[i].s <= 0) continue;
                auto& l = m.linhas[{ nome, { diametrosMapa[i], "total" } }];
                l.first += int (d.deg[i].s); l.second += d.deg[i].z;
                m.pecas[i] += d.deg[i].s; m.metros[i] += d.deg[i].z;
            }
        } else {
            std::vector<rebar::Bar> bars;
            if (!Regenerar (d, bars)) continue;
            for (const auto& p : pecas::Juntar (pecas::Emendar (bars))) {
                std::string forma;
                for (long v : p.lados) forma += (forma.empty () ? "" : "+") + std::to_string (v);
                auto& l = m.linhas[{ nome, { p.diam, (p.closed ? "estribo " : "") + forma + " mm" } }];
                ++l.first; l.second += p.corte;
                for (int i = 0; i < 9; ++i) if (diametrosMapa[i] == p.diam) { ++m.pecas[i]; m.metros[i] += p.corte; }
            }
        }
        ++m.elementos;
    }
    return true;
}
static double Massa (int diam, double metros) { return metros * 3.14159265 * diam * diam / 4.0 * 7850.0 / 1e6; }
static void RunRelatorio (bool exportar)
{
    Mapa m;
    if (!LerMapa (m) || m.elementos == 0) { Msg (U ("Não há armaduras KAZA26 com dados neste projecto.")); return; }
    std::string texto = "Mapa de aço: " + std::to_string (m.elementos) + " armaduras\n\n";
    std::string csv = "\xEF\xBB\xBF" "Resumo por diâmetro\nDiâmetro (mm);Peças;Comprimento (m);Massa (kg)\n";
    double total = 0;
    for (int i = 0; i < 9; ++i) {
        if (m.pecas[i] <= 0) continue;
        const int d = diametrosMapa[i];
        const double kg = Massa (d, m.metros[i]);
        total += kg;
        texto += "D" + std::to_string (d) + ": " + std::to_string (int (m.pecas[i])) + " peças, " + Num (m.metros[i]) + " m, " + Num (kg) + " kg\n";
        csv += std::to_string (d) + ";" + std::to_string (int (m.pecas[i])) + ";" + Num (m.metros[i]) + ";" + Num (kg) + "\n";
    }
    texto += "\nTotal: " + Num (total) + " kg (sem desperdício)";
    csv += "Total;;;" + Num (total) + "\n\nDetalhe\nElemento;Diâmetro (mm);Forma;Peças;Comprimento total (m);Massa (kg)\n";
    if (!exportar) { Msg (U (texto)); return; }
    for (const auto& l : m.linhas)
        csv += l.first.first + ";" + std::to_string (l.first.second.first) + ";" + l.first.second.second + ";" +
               std::to_string (l.second.first) + ";" + Num (l.second.second) + ";" + Num (Massa (l.first.second.first, l.second.second)) + "\n";
    const char* home = std::getenv ("USERPROFILE");
    if (home == nullptr) home = std::getenv ("HOME");
    if (home == nullptr) { Msg (U ("Não encontrei a pasta do utilizador.")); return; }
    const std::string caminho = std::string (home) + "/KAZA26_mapa_aco.csv";
    std::ofstream f (caminho, std::ios::binary);
    f << csv;
    f.close ();
    Msg (U (f.fail () ? std::string ("Não foi possível gravar. Feche o ficheiro no Excel e tente de novo.")
                      : "Exportado para a sua pasta de utilizador: KAZA26_mapa_aco.csv\nAbra com o Excel.\n\n" + texto));
}
