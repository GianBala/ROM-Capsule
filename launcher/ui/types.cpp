#include "types.hpp"

#include <cmath>
#include <algorithm>
#include <vector>

#include "lang.hpp"
#include "theme.hpp"
#include "widgets.hpp"
extern "C" {
#include "../core/pkmrom.h"
}

static const struct { const char *pt, *en; unsigned rgb; } TYPES[PKN_TYPES] = {
    {"Normal", "Normal", 0x8E8F7A},   {"Lutador", "Fighting", 0xC4383A}, {"Voador", "Flying", 0x7F93E0}, {"Venenoso", "Poison", 0xA347A0}, {"Terrestre", "Ground", 0xC2923A},
    {"Pedra", "Rock", 0xA38C38},      {"Inseto", "Bug", 0x86991B},       {"Fantasma", "Ghost", 0x6D5894}, {"Aço", "Steel", 0x7C889C},      {"Fogo", "Fire", 0xE56A2A},
    {"Água", "Water", 0x3F82E0},      {"Planta", "Grass", 0x4CA338},     {"Elétrico", "Electric", 0xD9A808}, {"Psíquico", "Psychic", 0xE84C7E}, {"Gelo", "Ice", 0x3FAFB8},
    {"Dragão", "Dragon", 0x5F4BDC},   {"Sombrio", "Dark", 0x62504A},     {"Fada", "Fairy", 0xD873B2},    {"???", "???", 0x5E8F86}};

static int ok(int t) { return t >= 0 && t < PKN_TYPES ? t : PKN_TYPE_NONE; }
const char *type_name(int t) { return T(TYPES[ok(t)].pt, TYPES[ok(t)].en); }
ImU32 type_color(int t) { unsigned c = TYPES[ok(t)].rgb; return IM_COL32(c >> 16, c >> 8 & 255, c & 255, 255); }

void draw_type(ImDrawList *dl, int type, ImVec2 c, float size) {  // a grade é de 20 x 20, com o círculo de raio 10
  float k = size / 20.0f;
  ImU32 w = IM_COL32(255, 255, 255, 255), bg = type_color(type);
  auto P = [&](float x, float y) { return ImVec2(c.x + (x - 10) * k, c.y + (y - 10) * k); };
  auto fill = [&](std::vector<ImVec2> v, ImU32 col) {
    float area = 0;
    for (size_t i = 0; i < v.size(); i++) { ImVec2 a = v[i], b = v[(i + 1) % v.size()]; area += a.x * b.y - b.x * a.y; }
    if (area < 0) std::reverse(v.begin(), v.end());  // no sentido contrário a suavização come a borda por dentro
    for (auto &p : v) p = P(p.x, p.y);
    dl->AddConcavePolyFilled(v.data(), (int)v.size(), col);
  };
  auto line = [&](float x0, float y0, float x1, float y1, float th, ImU32 col) { dl->AddLine(P(x0, y0), P(x1, y1), col, th * k); };
  auto disc = [&](float x, float y, float r, ImU32 col) { dl->AddCircleFilled(P(x, y), r * k, col, 32); };
  auto star = [&](float x, float y, float r) {  // quatro pontas
    std::vector<ImVec2> v;
    for (int i = 0; i < 8; i++) { float a = (float)i * 0.7853982f, q = i % 2 ? r * 0.36f : r; v.push_back(ImVec2(x + sinf(a) * q, y - cosf(a) * q)); }
    fill(v, w);
  };
  disc(10, 10, 10, bg);
  switch (ok(type)) {
    case PKN_TYPE_NORMAL: dl->AddCircle(c, 4.2f * k, w, 24, 2.4f * k); break;
    case PKN_TYPE_FIGHTING:  // um punho de frente
      dl->AddRectFilled(P(4.6f, 6), P(15.4f, 14.6f), w, 2.4f * k);
      for (float x : {7.3f, 10.0f, 12.7f}) line(x, 6, x, 10, 0.9f, bg);
      line(4.6f, 10.4f, 12, 10.4f, 0.9f, bg);
      break;
    case PKN_TYPE_FLYING:  // uma asa
      fill({{4.2f, 15.4f}, {4.4f, 11}, {6.6f, 7.2f}, {10.8f, 4.8f}, {16.8f, 3.8f}, {15.9f, 6.8f}, {13.4f, 8.2f}, {15.4f, 8.4f}, {14, 11}, {11, 11.8f}, {12.8f, 12.2f}, {10.8f, 14}, {7.4f, 14.2f}}, w);
      break;
    case PKN_TYPE_POISON: disc(8.4f, 11.2f, 4.2f, w); disc(14.2f, 7.6f, 2.1f, w); disc(10.6f, 4.6f, 1.4f, w); disc(7.2f, 10, 1.1f, bg); break;
    case PKN_TYPE_GROUND: fill({{3.4f, 14.4f}, {7, 8.4f}, {9.6f, 8.4f}, {13, 14.4f}}, w); fill({{13.6f, 14.4f}, {11.4f, 10.4f}, {13, 8.8f}, {14.6f, 8.8f}, {17, 14.4f}}, w); break;
    case PKN_TYPE_ROCK: fill({{7, 4.8f}, {12.8f, 4.8f}, {16, 9.4f}, {13.6f, 15}, {6.4f, 15}, {4, 10}}, w); line(7.4f, 9.2f, 12.8f, 4.8f, 0.9f, bg); line(7.4f, 9.2f, 4, 10, 0.9f, bg); line(7.4f, 9.2f, 9.6f, 15, 0.9f, bg); break;
    case PKN_TYPE_BUG:  // um besouro visto de cima
      disc(10, 6, 2.2f, w);
      dl->AddEllipseFilled(P(10, 11.6f), ImVec2(4 * k, 4.6f * k), w, 0, 24);
      line(10, 7.6f, 10, 16, 0.9f, bg);
      for (int s : {-1, 1}) { float d = (float)s; line(10 + d * 1.2f, 4.6f, 10 + d * 3.2f, 2.9f, 0.9f, w); line(10 + d * 3.4f, 9.6f, 10 + d * 6, 8.2f, 1, w); line(10 + d * 3.8f, 12, 10 + d * 6.4f, 12.2f, 1, w); line(10 + d * 3, 14.4f, 10 + d * 5.2f, 16, 1, w); }
      break;
    case PKN_TYPE_GHOST: {
      std::vector<ImVec2> v;
      for (int i = 0; i <= 12; i++) { float a = (float)i * 0.2617994f; v.push_back(ImVec2(10 - cosf(a) * 5, 9.4f - sinf(a) * 5)); }
      for (ImVec2 p : {ImVec2(15, 15.6f), ImVec2(12.5f, 13.8f), ImVec2(10, 15.6f), ImVec2(7.5f, 13.8f), ImVec2(5, 15.6f)}) v.push_back(p);
      fill(v, w);
      disc(8.1f, 9, 1.1f, bg);
      disc(11.9f, 9, 1.1f, bg);
      break;
    }
    case PKN_TYPE_STEEL: dl->AddNgonFilled(c, 6 * k, w, 6); disc(10, 10, 2.5f, bg); break;
    case PKN_TYPE_FIRE:
      fill({{10.6f, 3.2f}, {13, 6.4f}, {13.2f, 8.4f}, {14.2f, 7.4f}, {15.4f, 10.8f}, {14.4f, 14}, {11.8f, 16}, {8.2f, 16}, {5.6f, 14}, {4.8f, 11}, {6, 8.2f}, {7.4f, 9.4f}, {8.4f, 6}}, w);
      fill({{10.2f, 10}, {12.4f, 12.8f}, {11.6f, 14.8f}, {8.8f, 14.8f}, {8, 12.8f}}, bg);
      break;
    case PKN_TYPE_WATER: fill({{10, 3.4f}, {12.8f, 7.6f}, {14.4f, 10.6f}, {14.2f, 13}, {12.4f, 15.2f}, {10, 16}, {7.6f, 15.2f}, {5.8f, 13}, {5.6f, 10.6f}, {7.2f, 7.6f}}, w); break;
    case PKN_TYPE_GRASS:
      fill({{16, 4}, {15.8f, 9}, {13.6f, 13}, {9.8f, 14.4f}, {6.4f, 13.4f}, {5.6f, 10.4f}, {7.4f, 7}, {11, 4.8f}}, w);
      line(4.2f, 16, 13.4f, 6.8f, 1.1f, bg);
      line(4, 16.2f, 6.6f, 13.6f, 1.4f, w);
      break;
    case PKN_TYPE_ELECTRIC: fill({{12.4f, 2.4f}, {4.8f, 11.4f}, {9.2f, 11.4f}, {7.6f, 17.6f}, {15.2f, 8.6f}, {10.8f, 8.6f}}, w); break;
    case PKN_TYPE_PSYCHIC: {  // um olho
      std::vector<ImVec2> v;
      for (int i = 0; i <= 10; i++) { float a = (float)i / 10; v.push_back(ImVec2(3.4f + 13.2f * a, 10 - 4.6f * sinf(a * 3.1415927f))); }
      for (int i = 9; i > 0; i--) { float a = (float)i / 10; v.push_back(ImVec2(3.4f + 13.2f * a, 10 + 4.6f * sinf(a * 3.1415927f))); }
      fill(v, w);
      disc(10, 10, 2.9f, bg);
      disc(10, 10, 1.2f, w);
      break;
    }
    case PKN_TYPE_ICE:
      for (int i = 0; i < 6; i++) {
        float a = (float)i * 1.0471976f, s = sinf(a), o = cosf(a);
        line(10, 10, 10 + s * 6.4f, 10 - o * 6.4f, 1.3f, w);
        for (int d : {-1, 1}) { float b = a + (float)d * 0.95f; line(10 + s * 3.8f, 10 - o * 3.8f, 10 + s * 3.8f + sinf(b) * 2.3f, 10 - o * 3.8f - cosf(b) * 2.3f, 1.1f, w); }
      }
      break;
    case PKN_TYPE_DRAGON:  // três garras
      for (float x : {0.0f, 4.0f, 8.0f}) { float d = x == 4 ? 0 : 1.2f; fill({{6.2f + x, 4 + d}, {7.8f + x, 8 + d}, {7.2f + x, 12}, {4.4f + x, 16 - d}, {5.2f + x, 11.6f}, {5.2f + x, 8 + d}}, w); }
      break;
    case PKN_TYPE_DARK: disc(9.4f, 10, 5.8f, w); disc(12.2f, 8.4f, 4.7f, bg); break;
    case PKN_TYPE_FAIRY: star(8.8f, 11, 6.2f); star(14.6f, 5.6f, 2.9f); break;
    default: dl->AddText(g_bold, 14 * k, ImVec2(c.x - g_bold->CalcTextSizeA(14 * k, 1e9f, 0, "?").x * 0.5f, c.y - 7.4f * k), w, "?");
  }
}

float type_chip_w(int type) { return S(3 + 18 + 6 + 9) + text_w(g_bold, 12, type_name(type)); }
void type_chip(ImDrawList *dl, int type, ImVec2 p) {
  const Theme &t = theme();
  float h = S(kChipH), w = type_chip_w(type), cy = p.y + h * 0.5f, fs = F(12);
  dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), mix(t.panel, type_color(type), t.dark ? 0.32f : 0.18f), h * 0.5f);
  draw_type(dl, type, ImVec2(p.x + S(3) + S(9), cy), S(18));
  dl->AddText(g_bold, fs, ImVec2(p.x + S(27), cy - fs * 0.57f), t.fg, type_name(type));
}
