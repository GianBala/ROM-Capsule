#pragma once
// Os tipos dos Pokémon e dos golpes: nome, cor e um símbolo desenhado aqui (nada disto sai das ROMs, que em metade das gerações não têm símbolo nenhum). A numeração é a de PKN_TYPE_*.
#include "imgui.h"

const char *type_name(int type);
ImU32 type_color(int type);
void draw_type(ImDrawList *dl, int type, ImVec2 center, float size);  // o símbolo num círculo da cor do tipo; size = o diâmetro
float type_chip_w(int type);                                          // a etiqueta: símbolo e nome
constexpr float kChipH = 24;                                          // a altura dela, em medidas do layout
void type_chip(ImDrawList *dl, int type, ImVec2 pos);
