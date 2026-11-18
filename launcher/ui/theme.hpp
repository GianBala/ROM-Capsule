#pragma once
// As cores e o estilo da interface: os mesmos tokens do protótipo aprovado (claro e escuro), com o vermelho de destaque só na ação principal.
#include <cmath>

#include "imgui.h"

struct Theme {
  bool dark;
  ImU32 bg, win, panel, inset, line, line_strong;
  ImU32 fg, muted, faint;
  ImU32 accent, accent_hover, accent_fg, accent_text;
  ImU32 ok, ok_bg, warn, warn_bg, bad, bad_bg, info, info_bg, idle;
  ImU32 sys[5];  // gb, gbc, gba, nds, 3ds
};

const Theme &theme();                       // o tema ativo
void theme_apply(bool dark, float scale);   // troca o tema e refaz o estilo da ImGui (scale = escala do monitor)
float scale();                              // a escala atual: multiplica toda medida em pixels do layout
inline float S(float v) { return v * scale(); }
constexpr float kText = 1.2f;  // todo texto é um quinto maior que o tamanho "nominal" do layout (os textos de 12 a 14 px estavam pequenos demais)
constexpr float kMinText = 14.0f;  // nenhum texto fica menor que o do campo de texto da ImGui (14 nominal): a lista de "textos pequenos" acabou
inline float F(float px) { return floorf((px < kMinText ? kMinText : px) * kText * scale() + 0.5f); }  // tamanho de FONTE em pixels inteiros: um tamanho fracionário borra os glifos
ImVec4 col4(ImU32 c);
ImU32 with_alpha(ImU32 c, float a);         // a mesma cor com outra opacidade (0 a 1)
ImU32 mix(ImU32 a, ImU32 b, float t);       // mistura a (t=0) e b (t=1), no mesmo espírito do color-mix do protótipo

extern ImFont *g_font, *g_bold;             // regular e negrito da fonte do sistema (fonts.cpp)
