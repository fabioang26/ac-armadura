#pragma once
// parametros guardados em cada armadura criada, para poder ser editada depois
#include "PilarGeo.hpp"
#include "VigaGeo.hpp"
#include "SapataGeo.hpp"
#include "EscadaGeo.hpp"
#include <algorithm>
#include <cstring>
#include <initializer_list>
struct Dados {
    int magico = 0x4B5A3236, tipo = 0; // tipo: 1 pilar, 2 viga, 3 sapata, 4 escada
    double x = 0, y = 0, ang = 0;
    double v[13] = {};                 // medidas do elemento (ou campos da escada)
    rebar::Column pilar; rebar::Beam viga; rebar::Footing sapata;
    int nDeg = 0; rebar::Degrau deg[80] = {};
    double tmx0[12] = {}, nivel0 = 0;  // posicao do Morph quando foi criado
};
static Dados pendente; // preenchido antes de CreateMorph
static void Guardar (int tipo, double x, double y, double ang, std::initializer_list<double> v)
{
    pendente = Dados ();
    pendente.tipo = tipo; pendente.x = x; pendente.y = y; pendente.ang = ang;
    int i = 0;
    for (double valor : v) pendente.v[i++] = valor;
}
static bool EditarSeleccionada ();
