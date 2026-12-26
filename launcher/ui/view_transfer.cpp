// A aba "Transferir": duas caixas lado a lado, como a de um PC dentro do jogo, com os ícones lidos da ROM de cada um. A lógica está em transfer.cpp.
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

#include "lang.hpp"
#include "layout.hpp"
#include "openfolder.hpp"
#include "types.hpp"
#include "view.hpp"
#include "widgets.hpp"

static const float kFoot = 78;  // a barra de baixo (px do layout)

static void dashed_box(ImDrawList *dl, ImVec2 a, ImVec2 b, ImU32 col, float r) {  // os cantos redondos e, entre eles, traços
  float d = S(4), g = S(3), th = S(1);
  dl->PathArcTo(ImVec2(a.x + r, a.y + r), r, 3.14159f, 4.71239f, 6); dl->PathStroke(col, 0, th);
  dl->PathArcTo(ImVec2(b.x - r, a.y + r), r, 4.71239f, 6.28319f, 6); dl->PathStroke(col, 0, th);
  dl->PathArcTo(ImVec2(b.x - r, b.y - r), r, 0, 1.5708f, 6); dl->PathStroke(col, 0, th);
  dl->PathArcTo(ImVec2(a.x + r, b.y - r), r, 1.5708f, 3.14159f, 6); dl->PathStroke(col, 0, th);
  for (float x = a.x + r + g; x < b.x - r; x += d + g) { float e = std::min(x + d, b.x - r); dl->AddLine(ImVec2(x, a.y), ImVec2(e, a.y), col, th); dl->AddLine(ImVec2(x, b.y), ImVec2(e, b.y), col, th); }
  for (float y = a.y + r + g; y < b.y - r; y += d + g) { float e = std::min(y + d, b.y - r); dl->AddLine(ImVec2(a.x, y), ImVec2(a.x, e), col, th); dl->AddLine(ImVec2(b.x, y), ImVec2(b.x, e), col, th); }
}
static void text_at(ImDrawList *dl, ImFont *f, float px, float x, float cy, ImU32 col, const char *s) { dl->AddText(f, F(px), ImVec2(x, cy - F(px) * 0.57f), col, s); }

// ---------------------------------------------------------------- as abas do launcher (na barra de cima)

float View::draw_tabs(float x, float y) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  const char *lab[2] = {T("Jogos", "Games"), T("Transferir", "Transfer")};
  float h = S(40), w[2], tot = S(6) + S(4);
  for (int i = 0; i < 2; i++) tot += w[i] = text_w(g_bold, 14, lab[i]) + S(36);
  ImVec2 wp = ImGui::GetWindowPos(), a(wp.x + x, wp.y + y);
  dl->AddRectFilled(a, ImVec2(a.x + tot, a.y + h), t.inset, S(10));
  dl->AddRect(a, ImVec2(a.x + tot, a.y + h), t.line, S(10), 0, S(1));
  float cx = a.x + S(3);
  nav_tab = false;
  for (int i = 0; i < 2; i++) {
    ImGui::SetCursorScreenPos(ImVec2(cx, a.y + S(3)));
    ImGui::PushID(i);
    bool c = ImGui::InvisibleButton("##aba", ImVec2(w[i], h - S(6)), ImGuiButtonFlags_EnableNav);
    ImGui::PopID();
    track(i ? "aba:transferir" : "aba:jogos");
    nav_tab |= ImGui::IsItemFocused();
    bool hov = ImGui::IsItemHovered(), on = tab == i;
    ImVec2 p = ImGui::GetItemRectMin(), q = ImGui::GetItemRectMax();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (on) { dl->AddRectFilled(p, q, t.panel, S(7)); dl->AddRect(p, q, t.line_strong, S(7), 0, S(1)); }
    ImFont *f = on ? g_bold : g_font;
    text_at(dl, f, 14, p.x + (w[i] - text_w(f, 14, lab[i])) * 0.5f, (p.y + q.y) * 0.5f, on || hov ? t.fg : t.muted, lab[i]);
    if (Focused()) focus_ring(dl, p, q, S(7));
    if (c) set_tab(i);
    cx += w[i] + S(4);
  }
  return x + tot;
}

void View::set_tab(int i) {
  if (tr.busy()) return;
  tab = i;
  drag_k = -1;
}

// ---------------------------------------------------------------- os ícones

// o ícone centrado em `c`, ampliado `k` vezes (número inteiro de pixels da tela, para não borrar o desenho)
void View::sprite(ImDrawList *dl, int k, const PknMonInfo &m, ImVec2 c, float bw, float bh, float alpha, bool even) {  // bw x bh: o espaço, no centro c
  const TrSide &s = tr.side[k];
  if (!s.rom || !s.rom->ok) return;
  float dens = std::max(1.0f, ImGui::GetIO().DisplayFramebufferScale.x);
  auto put = [&](ImTextureID id, float w, float h) {  // w e h em pixels do monitor; o canto cai num pixel inteiro
    ImVec2 a(floorf(c.x * dens - w * 0.5f) / dens, floorf(c.y * dens - h * 0.5f) / dens);
    dl->AddImage(ImTextureRef(id), a, ImVec2(a.x + w / dens, a.y + h / dens), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, (int)(255 * alpha)));
  };
  Fronts::Tex f;
  Fronts::St st = fronts.get(s.rom, m, floorf(bw * dens), floorf(bh * dens), &f, even);
  if (st == Fronts::St::Ready) return put(f.id, f.w, f.h);
  if (st == Fronts::St::Wait && !f.late) return;  // chega em instantes: sem piscar o ícone antes
  // o ícone da caixa: enquanto o desenho demora, e para o que o jogo não tem de frente (os ovos na geração 7)
  char key[96];
  snprintf(key, sizeof key, "pkm:%d:%d:%d:%d:%d:%d", s.gi, m.species, m.egg ? 0 : m.form, m.egg ? 0 : m.gender == 1, m.egg, m.shiny && pkn_group_gen(s.rom->view.group) == 2);
  int w = 0, h = 0;
  ImTextureID id = tex.pixels(key, &w, &h, [&](uint8_t *rgba, int *iw, int *ih) { return pkn_view_icon(&s.rom->view, &m, rgba, iw, ih) == 0; });
  if (!id) {  // sem ícone (dados estranhos): um ponto de interrogação, para ele não sumir da caixa
    text_at(dl, g_bold, 18, c.x - text_w(g_bold, 18, "?") * 0.5f, c.y, with_alpha(theme().faint, alpha), "?");
    return;
  }
  bool gb = s.slots < PKN_BOX_SLOTS;  // o maior aumento em que ele cabe: uns 27 x 30 pontos, fora a borda vazia, e 56 x 56 no Game Boy
  float mult = std::max(1.0f, floorf(std::min(bw * dens / (gb ? 56.0f : 27.0f), bh * dens / (gb ? 56.0f : 30.0f))));
  put(id, (float)w * mult, (float)h * mult);
}

void View::egg_icon(ImDrawList *dl, int k, const PknMonInfo &m, ImVec2 c) {
  const TrSide &s = tr.side[k];
  if (!s.rom || !s.rom->ok) return;
  PknMonInfo n = m;
  n.egg = 0;
  float dens = std::max(1.0f, ImGui::GetIO().DisplayFramebufferScale.x);
  char key[96];
  snprintf(key, sizeof key, "pkm:%d:%d:%d:%d:%d:%d", s.gi, n.species, n.form, n.gender == 1, 0, n.shiny && pkn_group_gen(s.rom->view.group) == 2);
  int w = 0, h = 0;
  ImTextureID id = tex.pixels(key, &w, &h, [&](uint8_t *rgba, int *iw, int *ih) { return pkn_view_icon(&s.rom->view, &n, rgba, iw, ih) == 0; });
  if (!id) return;
  float z = s.slots < PKN_BOX_SLOTS ? 0.5f : std::max(1.0f, floorf(S(1) * dens));  // o Game Boy só tem o desenho de 56 x 56: vai pela metade
  float iw = (float)w * z, ih = (float)h * z;
  ImVec2 a(floorf(c.x * dens - iw * 0.5f) / dens, floorf(c.y * dens - ih * 0.5f) / dens);
  dl->AddImage(ImTextureRef(id), a, ImVec2(a.x + iw / dens, a.y + ih / dens));
}

void View::item_icon(ImDrawList *dl, int k, int item, ImVec2 c, float side) {
  const TrSide &s = tr.side[k];
  if (!s.rom || !s.rom->ok || item < 1) return;
  float dens = std::max(1.0f, ImGui::GetIO().DisplayFramebufferScale.x);
  char key[48];
  snprintf(key, sizeof key, "item:%d:%d", s.gi, item);
  int w = 0, h = 0;
  ImTextureID id = tex.pixels(key, &w, &h, [&](uint8_t *rgba, int *iw, int *ih) { *iw = *ih = PKN_ITEM_W; return pkn_view_item(&s.rom->view, item, rgba) == 0; });
  if (!id) return draw_icon(dl, Icon::Bag, c, side * 0.75f, theme().muted);
  float z = (float)w * std::max(1.0f, floorf(side * dens / (s.rom->view.group == PKN_G_RS ? 12.0f : 24.0f)));  // o desenho tem uns 24 x 24 no meio do quadro; as bolas do Ruby e do Sapphire, 12 x 12
  ImVec2 a(floorf(c.x * dens - z * 0.5f) / dens, floorf(c.y * dens - z * 0.5f) / dens);
  dl->AddImage(ImTextureRef(id), a, ImVec2(a.x + z / dens, a.y + z / dens));
}

// "Nível 23 ♂ ★", com o macho em azul e a fêmea em rosa; devolve onde acabou
static float nivel(ImDrawList *dl, const PknMonInfo &m, float x, float cy) {
  const Theme &t = theme();
  char lv[64];
  if (m.egg) snprintf(lv, sizeof lv, "%s", T("Ainda não chocou", "Not hatched yet"));
  else snprintf(lv, sizeof lv, T("Nível %d", "Level %d"), m.level);
  text_at(dl, g_font, 13, x, cy, t.muted, lv);
  x += text_w(g_font, 13, lv) + S(7);
  if (m.gender < 2) {
    const char *g = m.gender ? "♀" : "♂";
    ImU32 cor = m.gender ? (t.dark ? IM_COL32(255, 134, 194, 255) : IM_COL32(214, 51, 132, 255)) : (t.dark ? IM_COL32(110, 168, 255, 255) : IM_COL32(37, 99, 214, 255));
    for (float d : {0.0f, S(0.5f), S(1)}) text_at(dl, g_bold, 16, x + d, cy, cor, g);  // o traço do símbolo é fino em toda fonte: engrossado, a cor aparece
    x += text_w(g_bold, 16, g) + S(6);
  }
  if (m.shiny) { draw_icon(dl, Icon::Star, ImVec2(x + S(8), cy), S(17), t.dark ? IM_COL32(255, 205, 80, 255) : IM_COL32(222, 158, 0, 255)); x += S(17); }
  return x;
}

void View::tr_tip(int fs, const PknMonInfo &m, const char *why, ImVec2 a, ImVec2 b) {
  if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) return;
  const Theme &t = theme();
  float pad = S(12), in = S(210), lh = line_h(13), lw = S(24);
  std::string sp = tr.species(fs, m), ap = m.nicknamed && !m.egg ? std::string("“") + m.name + "”" : "";
  const char *item = m.item && !m.egg && pkn_group_gen(tr.side[fs].rom->view.group) > 1 ? tr.text(fs, PKN_TXT_ITEM, m.item) : "";
  bool dois = m.types[0] != m.types[1];
  float cw = type_chip_w(m.types[0]) + (dois ? S(6) + type_chip_w(m.types[1]) : 0);
  // a largura é a do texto mais comprido, entre dois limites
  in = std::max(in, text_w(g_bold, 16, sp.c_str()) + (ap.empty() ? 0 : S(8) + text_w(g_font, 13, ap.c_str())));
  in = std::max(in, cw);
  if (*item) in = std::max(in, lw + S(6) + text_w(g_font, 13, item));
  float wh = why ? std::max(S(20), text_h(g_font, 13, why, in - S(26) - S(16))) + S(16) : 0;
  float w = in + 2 * pad, h = pad + line_h(16) + lh + S(8) + S(kChipH) + (*item ? S(8) + lw : 0) + (why ? S(10) + wh : 0) + pad;
  ImVec2 scr = ImGui::GetIO().DisplaySize, p((a.x + b.x - w) * 0.5f, b.y + S(6));
  if (p.y + h > scr.y - S(6)) p.y = a.y - S(6) - h;  // embaixo da vaga; em cima, quando não cabe
  p = ImVec2(floorf(std::max(S(6), std::min(p.x, scr.x - w - S(6)))), floorf(std::max(S(6), p.y)));
  float m2 = S(10);  // a margem da sombra
  ImGui::SetNextWindowPos(ImVec2(p.x - m2, p.y - m2));
  ImGui::SetNextWindowSize(ImVec2(w + 2 * m2, h + 2 * m2));
  ImGui::SetNextWindowBgAlpha(0);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0);
  if (ImGui::BeginTooltip()) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 q(p.x + w, p.y + h);
    for (int i = 4; i > 0; i--) { float d = S(2) * (float)i; dl->AddRectFilled(ImVec2(p.x - d, p.y - d + S(2)), ImVec2(q.x + d, q.y + d + S(2)), IM_COL32(0, 0, 0, t.dark ? 26 : 12), S(10) + d); }
    dl->AddRectFilled(p, q, t.panel, S(10));
    dl->AddRect(p, q, t.line_strong, S(10), 0, S(1));
    float x = p.x + pad, y = p.y + pad;
    text_draw(dl, g_bold, 16, ImVec2(x, y), t.fg, sp.c_str());
    if (m.egg) egg_icon(dl, fs, m, ImVec2(x + text_w(g_bold, 16, sp.c_str()) + S(20), y + line_h(16) * 0.5f - S(4)));
    if (!ap.empty()) text_at(dl, g_font, 13, x + text_w(g_bold, 16, sp.c_str()) + S(8), y + line_h(16) * 0.5f, t.muted, ap.c_str());
    y += line_h(16);
    nivel(dl, m, x, y + lh * 0.5f);
    y += lh;
    y += S(8);
    type_chip(dl, m.types[0], ImVec2(x, y));
    if (dois) type_chip(dl, m.types[1], ImVec2(x + type_chip_w(m.types[0]) + S(6), y));
    y += S(kChipH);
    if (*item) {
      y += S(8);
      text_at(dl, g_font, 13, x, y + lw * 0.5f, t.fg, item);
      item_icon(dl, fs, m.item, ImVec2(x + text_w(g_font, 13, item) + S(6) + lw * 0.5f, y + lw * 0.5f), lw);
      y += lw;
    }
    if (why) {
      y += S(10);
      dl->AddRectFilled(ImVec2(x, y), ImVec2(x + in, y + wh), t.bad_bg, S(8));
      draw_icon(dl, Icon::Block, ImVec2(x + S(8) + S(9), y + S(8) + lh * 0.5f), S(18), t.bad);
      text_draw(dl, g_font, 13, ImVec2(x + S(34), y + S(8)), t.fg, why, in - S(26) - S(16));
    }
    ImGui::Dummy(ImVec2(w + 2 * m2, h + 2 * m2));
    ImGui::EndTooltip();
  }
  ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------- um lado

void View::tr_slot(int k, int pos, ImVec2 a, ImVec2 b) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  const TrCell *c = tr.cell(k, pos);
  int fs, going = k == Transfer::FROM ? tr.staged_from(pos) : -1, coming = k == Transfer::TO ? tr.staged_to(pos) : -1;
  const PknMonInfo *m = tr.info(k, pos, &fs);
  bool bad = c->st == -1, sel = k == Transfer::FROM && tr.chosen(pos), foc = tr.focus_side == k && tr.focus_pos == pos;
  bool stay = k == Transfer::FROM && c->st && c->why != PKN_WHY_OK;
  ImGui::SetCursorScreenPos(a);
  ImGui::PushID(k * 1000 + pos % PKN_BOX_SLOTS);
  bool clicked = ImGui::InvisibleButton("##vaga", ImVec2(b.x - a.x, b.y - a.y), ImGuiButtonFlags_EnableNav);
  bool pressed = ImGui::IsItemActive(), kb = Focused();
  char nm[32];
  snprintf(nm, sizeof nm, "%s:%d", k ? "para" : "de", pos);
  track(nm);
  ImGui::PopID();
  bool over = ImGui::IsMouseHoveringRect(a, b) && (drag_k >= 0 || ImGui::IsItemHovered());
  if (over) drop_pos[k] = pos;

  // pegar: um da origem que pode ir (com ele vão os escolhidos) ou um recém-separado no destino
  if (pressed && drag_k < 0 && ImGui::IsMouseDragging(0, S(6)) && !tr.busy()) {
    if (k == Transfer::FROM && tr.can_go(pos)) {
      if (!sel) { if (!ImGui::GetIO().KeyCtrl) tr.sel.clear(); tr.sel.push_back(pos); tr.focus_side = k; tr.focus_pos = pos; sel = true; }
      drag_k = k; drag_pos = pos;
    } else if (coming >= 0) { drag_k = k; drag_pos = pos; }
  }
  bool target = drag_k >= 0 && over && k == Transfer::TO && !c->st;
  bool lifted = drag_k == k && (k == Transfer::FROM ? sel : drag_pos == pos);

  ImU32 bg = 0, bd = 0;
  float bw = S(1);
  if (target) { bg = t.info_bg; bd = t.info; bw = S(2); }
  else if (sel) { bg = mix(t.panel, t.accent, 0.08f); bd = t.accent; bw = S(2); }
  else if (coming >= 0) { bg = t.ok_bg; bd = t.ok; bw = S(foc ? 2.5f : 1.5f); }
  else if (foc && m) { bg = t.inset; bd = t.line_strong; bw = S(1.5f); }
  else if (over && (m || !tr.sel.empty()) && drag_k < 0) bg = t.inset;
  float r = S(9);
  if (stay) dl->AddRectFilled(a, b, with_alpha(t.bad, t.dark ? 0.26f : 0.17f), r);
  if (bg && !(stay && (over || foc))) dl->AddRectFilled(a, b, bg, r);
  if (bd) dl->AddRect(a, b, bd, r, 0, bw);
  else if (!m || going >= 0) dashed_box(dl, a, b, with_alpha(t.line_strong, 0.75f), r);
  ImVec2 mid((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + S(2));
  dl->PushClipRect(ImVec2(a.x - S(12), a.y - S(6)), ImVec2(b.x + S(12), b.y + S(6)), true);
  if (m) sprite(dl, k, *m, mid, b.x - a.x - S(4), b.y - a.y - S(4), going >= 0 ? 0.22f : lifted ? 0.35f : stay ? 0.6f : 1.0f);
  else if (bad) text_at(dl, g_bold, 18, mid.x - text_w(g_bold, 18, "!") * 0.5f, mid.y, t.bad, "!");
  dl->PopClipRect();
  const char *mark = going >= 0 ? T("Indo", "Going") : coming >= 0 ? T("Novo", "New") : nullptr;
  if (mark) {
    float w = text_w(g_bold, 11, mark), x = std::max(a.x + S(2), b.x - w - S(5));
    dl->AddRectFilled(ImVec2(x - S(3), a.y + S(2)), ImVec2(x + w + S(3), a.y + S(2) + F(11) * 1.15f), with_alpha(coming >= 0 ? t.ok_bg : t.panel, 0.85f), S(4));
    dl->AddText(g_bold, F(11), ImVec2(x, a.y + S(2)), coming >= 0 ? t.ok : t.muted, mark);
  }
  if (stay) {  // o símbolo de bloqueio, no canto
    float z = std::min(S(20), (b.x - a.x) * 0.34f);
    ImVec2 c2(b.x - z * 0.5f - S(3), a.y + z * 0.5f + S(3));
    dl->AddCircleFilled(c2, z * 0.5f, t.panel, 24);
    draw_icon(dl, Icon::Block, c2, z, t.bad);
  }
  if (kb) { focus_ring(dl, a, b, r); nav_k = k; nav_pos = pos; }
  if (over && drag_k < 0 && m) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    tr_tip(fs, *m, stay ? pkn_why_text(c->why) : nullptr, a, b);
  } else if (over && drag_k < 0 && bad) ImGui::SetItemTooltip("%s", pkn_why_text(PKN_WHY_BAD));
  if (clicked && !drag_done && drag_k < 0) tr.click(k, pos, ImGui::GetIO().KeyCtrl || pad_on);  // no controle não há Ctrl: cada um entra ou sai da escolha
  if (kb && coming >= 0 && (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))) tr.unstage(coming);
}

void View::tr_side(int k, float x, float y, float w, float h) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  TrSide &s = tr.side[k];
  ImGui::PushID(k);
  // o jogo (com o ícone) e o perfil
  float chips = S(4 * 46 + 3 * 6), fw = w - chips - S(10);
  std::vector<std::pair<std::string, std::string>> opts;
  std::vector<int> ch = tr.choices(k);
  for (int gi : ch) opts.push_back({app.games[(size_t)gi].g->key, fw < S(230) ? app.games[(size_t)gi].short_name : app.games[(size_t)gi].g->name});  // na janela estreita, "Black" em vez de "Pokémon Bl…"
  if (opts.empty()) opts.push_back({std::string(), k ? T("Nenhum jogo para receber", "No game to receive") : T("Nenhum jogo para enviar", "No game to send from")});
  ImGui::SetCursorScreenPos(ImVec2(x, y));
  int pick = GameField(k ? "tr:para" : "tr:de", s.gi >= 0 ? app.games[(size_t)s.gi].g->key : std::string(), opts, fw);
  if (pick >= 0 && pick < (int)ch.size()) tr.set_game(k, ch[(size_t)pick]);
  if (s.gi >= 0) {
    const Game &g = app.games[(size_t)s.gi];
    bool off[4], saved[4];
    const char *tip[4];
    for (int n = 0; n < 4; n++) {
      off[n] = !g.prof[n].exists || tr.taken(k, n + 1);
      saved[n] = g.prof[n].exists;
      tip[n] = !g.prof[n].exists ? T("Perfil sem save", "Profile without a save") : tr.taken(k, n + 1) ? T("Já é o do outro lado", "Already on the other side") : g.prof[n].open ? T("Aberto agora: feche o jogo para transferir", "Open now: close the game to transfer") : T("Perfil com save", "Profile with a save");
    }
    ImGui::SetCursorScreenPos(ImVec2(x + fw + S(10), y + S(1)));
    int hit = ProfileChips(k ? "tr:para" : "tr:de", s.profile, off, saved, tip);
    if (hit) tr.set_profile(k, hit);
  }
  // a caixa
  float top = floorf(y + S(38) + S(10)), head = floorf(S(52)), hint = line_h(13) * 2 + S(6);
  ImVec2 a(x, top), b(x + w, floorf(y + h - hint));
  dl->AddRectFilled(a, b, t.panel, S(12));
  dl->AddRectFilled(a, ImVec2(b.x, a.y + head), t.inset, S(12), ImDrawFlags_RoundCornersTop);
  hline(dl, a.x, b.x, a.y + head, t.line);
  dl->AddRect(a, b, t.line_strong, S(12), 0, S(1));
  int kind;
  std::string note = tr.note(k, &kind);
  bool ok = tr.ready(k);
  if (ok) {
    for (int d = 0; d < 2; d++) {
      ImGui::SetCursorScreenPos(ImVec2(d ? b.x - S(7) - S(38) : a.x + S(7), a.y + S(7)));
      if (IconBtn(d ? (k ? "tr:para:depois" : "tr:de:depois") : (k ? "tr:para:antes" : "tr:de:antes"), d ? Icon::ChevronRight : Icon::ChevronLeft, d ? T("Próxima caixa", "Next box") : T("Caixa anterior", "Previous box"))) tr.set_box(k, s.box + (d ? 1 : -1));
      if (drag_k >= 0 && ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax())) {  // segurar em cima da seta vira a caixa sem soltar
        flip_seen = true;
        if (flip_at < 0) flip_at = now + 0.45;
        else if (now >= flip_at) { tr.set_box(k, s.box + (d ? 1 : -1)); flip_at = now + 0.7; }
      }
    }
    char l1[120], l2[120];
    int n = s.count(s.box);
    for (auto &m : tr.staged) n += k ? m.to_box == s.box : -(m.from_box == s.box);
    snprintf(l2, sizeof l2, T("Caixa %d de %d · %d de %d", "Box %d of %d · %d of %d"), s.box + 1, s.nboxes, n, s.slots);
    snprintf(l1, sizeof l1, "%s", s.names[(size_t)s.box].c_str());
    float cx = (a.x + b.x) * 0.5f, maxw = w - S(110);
    if (*l1) {
      std::string e = ellipsize(g_bold, 14, l1, maxw);
      text_at(dl, g_bold, 14, cx - text_w(g_bold, 14, e.c_str()) * 0.5f, a.y + head * 0.5f - S(10), t.fg, e.c_str());
      text_at(dl, g_font, 13, cx - text_w(g_font, 13, l2) * 0.5f, a.y + head * 0.5f + S(11), t.faint, l2);
    } else text_at(dl, g_bold, 14, cx - text_w(g_bold, 14, l2) * 0.5f, a.y + head * 0.5f, t.fg, l2);
    int cols = s.slots == 20 ? 5 : 6, rows = s.slots / cols;
    float pad = S(9), gap = S(5), cw = (w - 2 * pad - (float)(cols - 1) * gap) / (float)cols, chh = std::min((b.y - a.y - head - 2 * pad - (float)(rows - 1) * gap) / (float)rows, cw * 1.12f);
    for (int i = 0; i < s.slots && ok; i++) {
      ImVec2 p(a.x + pad + (float)(i % cols) * (cw + gap), a.y + head + pad + (float)(i / cols) * (chh + gap));
      tr_slot(k, s.box * PKN_BOX_SLOTS + i, p, ImVec2(p.x + cw, p.y + chh));
      ok = tr.ready(k);
    }
  } else {
    float tw = std::min(w - S(60), S(360)), th = text_h(g_font, 14, note.c_str(), tw);
    text_draw(dl, g_font, 14, ImVec2((a.x + b.x) * 0.5f - std::min(tw, text_w(g_font, 14, note.c_str())) * 0.5f, (a.y + head + b.y - th) * 0.5f), kind ? kind_color(kind) : t.muted, note.c_str(), tw);
  }
  if (drag_k >= 0 && ImGui::IsMouseHoveringRect(a, b)) drop_side = k;
  // a linha de baixo: o aviso deste lado ou a dica
  ImGui::SetCursorScreenPos(ImVec2(x, b.y + S(6)));
  if (ok) {
    if (!note.empty()) text_draw(dl, g_font, 13, ImVec2(x, b.y + S(6)), kind_color(kind), note.c_str(), w);
    else if (k == Transfer::FROM) {
      const char *lk = T("Escolher a caixa toda", "Choose the whole box");
      const char *tx = pad_on ? T("X ou Quadrado leva. LT e RT trocam a caixa.", "X or Square sends. LT and RT flip the box.") : T("Ctrl + clique para escolher vários.", "Ctrl + click to choose several.");
      float lw = text_w(g_font, 13, lk) + S(4);
      bool fits = text_w(g_font, 13, tx) + lw + S(14) <= w;
      text_draw(dl, g_font, 13, ImVec2(x, b.y + S(6)), t.faint, tx, w);
      ImGui::SetCursorScreenPos(fits ? ImVec2(x + w - lw, b.y + S(2)) : ImVec2(x - S(2), b.y + S(6) + line_h(13) - S(4)));
      if (LinkBtn(lk)) tr.choose_box();
    } else text_draw(dl, g_font, 13, ImVec2(x, b.y + S(6)), t.faint, pad_on ? T("X ou Quadrado devolve. LT e RT trocam a caixa.", "X or Square returns. LT and RT flip the box.") : T("Solte numa vaga livre. Para desistir, arraste de volta.", "Drop on a free slot. To change your mind, drag it back."), w);
  }
  ImGui::PopID();
}

// ---------------------------------------------------------------- o meio: levar ou devolver, e o cartão de quem está escolhido

void View::tr_middle(float x, float y, float w, float h) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  int back = tr.focus_side == Transfer::TO ? tr.staged_to(tr.focus_pos) : -1, n = (int)tr.sel.size();
  bool giving = n == 0 && back >= 0, on = n > 0 || giving;
  char lab[80];
  if (giving) snprintf(lab, sizeof lab, "%s", T("Devolver", "Return"));
  else if (n > 1) snprintf(lab, sizeof lab, T("Levar os %d", "Send all %d"), n);
  else snprintf(lab, sizeof lab, "%s", T("Levar", "Send"));
  float top = y + S(48), bh = S(46);
  ImGui::SetCursorScreenPos(ImVec2(x, top));
  bool c = ImGui::InvisibleButton("##levar", ImVec2(w, bh), ImGuiButtonFlags_EnableNav) && on;
  track("tr:levar");
  ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
  bool hov = ImGui::IsItemHovered() && on;
  if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  ImU32 col = on ? t.accent_text : t.faint;
  dl->AddRectFilled(a, b, hov ? t.inset : t.panel, S(10));
  dl->AddRect(a, b, on ? t.accent : t.line, S(10), 0, S(on ? 2 : 1));
  float tw = text_w(g_bold, 14, lab), aw = S(20), tx = a.x + (w - tw - aw - S(8)) * 0.5f, cy = (a.y + b.y) * 0.5f;
  if (giving) tx += aw + S(8);
  text_at(dl, g_bold, 14, tx, cy, col, lab);
  float ax = giving ? tx - aw - S(8) : tx + tw + S(8), dir = giving ? -1.0f : 1.0f, tip = giving ? ax : ax + aw;
  dl->AddLine(ImVec2(ax, cy), ImVec2(ax + aw, cy), col, S(2));
  dl->AddLine(ImVec2(tip - dir * S(6), cy - S(6)), ImVec2(tip, cy), col, S(2));
  dl->AddLine(ImVec2(tip - dir * S(6), cy + S(6)), ImVec2(tip, cy), col, S(2));
  if (Focused()) focus_ring(dl, a, b, S(10));
  if (c) {
    if (giving) tr.unstage(back);
    else { std::vector<int> v = tr.sel; std::sort(v.begin(), v.end()); tr.stage(v, tr.side[Transfer::TO].box * PKN_BOX_SLOTS); }
  }

  ImVec2 p(x, b.y + S(10)), q(x + w, y + h);
  dl->AddRectFilled(p, q, t.panel, S(12));
  dl->AddRect(p, q, t.line, S(12), 0, S(1));
  float in = S(14);
  ImGui::SetCursorScreenPos(ImVec2(p.x + S(1), p.y + S(1)));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(in, in));
  ImGui::BeginChild("##cartao", ImVec2(w - S(2), q.y - p.y - S(2)), ImGuiChildFlags_AlwaysUseWindowPadding | (pad_on ? ImGuiChildFlags_NavFlattened : 0));
  pad_scroll(dlg == Dlg::None);
  dl = ImGui::GetWindowDrawList();
  int fs = 0;
  int *visto = ImGui::GetStateStorage()->GetIntRef(ImGui::GetID("visto"), -1), agora = tr.focus_side * 10000 + tr.focus_pos;
  if (*visto != agora) { ImGui::SetScrollY(0); *visto = agora; }  // outro Pokémon: o cartão volta ao começo
  const PknMonInfo *m = tr.focus_side >= 0 ? tr.info(tr.focus_side, tr.focus_pos, &fs) : nullptr;
  if (!m) {
    Para(T("Escolha um Pokémon", "Choose a Pokémon"), 16, t.fg, g_bold);
    Gap(4);
    Para(pad_on ? T("Escolha um da caixa da esquerda para ver os detalhes.", "Choose one from the box on the left to see the details.") : T("Clique para ver os detalhes, ou arraste direto para a caixa da direita.", "Click to see the details, or drag it straight to the box on the right."), 13, t.faint);
  } else {
    float W = ImGui::GetContentRegionAvail().x;
    ImVec2 o = ImGui::GetCursorScreenPos();
    float box = S(96);
    sprite(dl, fs, *m, ImVec2(o.x + box * 0.5f, o.y + box * 0.5f - S(2)), box, box, 1, true);
    float nx = o.x + box + S(8), nw = W - box - S(8);
    const char *sp = tr.species(fs, *m);
    int bola = m->ball;  // só o ícone, ao lado do nome; o nome da bola aparece com o mouse parado nele
    if (bola) nw -= S(28);
    float px = 18;
    while (px > 12 && text_w(g_bold, px, sp) > nw) px -= 1;
    text_at(dl, g_bold, px, nx, o.y + box * 0.5f - S(14), t.fg, ellipsize(g_bold, px, sp, nw).c_str());
    if (bola) {
      ImVec2 c(nx + std::min(nw, text_w(g_bold, px, sp)) + S(m->egg ? 52 : 16), o.y + box * 0.5f - S(14));
      item_icon(dl, fs, bola, c, S(24));
      if (ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(ImVec2(c.x - S(12), c.y - S(12)), ImVec2(c.x + S(12), c.y + S(12)))) ImGui::SetTooltip("%s", tr.text(fs, PKN_TXT_ITEM, bola));
    }
    if (m->egg) {  // quem está no ovo: o ícone, e o nome com o mouse parado nele
      ImVec2 c(nx + text_w(g_bold, px, sp) + S(20), o.y + box * 0.5f - S(19));
      egg_icon(dl, fs, *m, c);
      const char *de = tr.text(fs, PKN_TXT_SPECIES, m->species);
      ImGui::SetCursorScreenPos(ImVec2(c.x - S(16), c.y - S(16)));
      ImGui::Dummy(ImVec2(S(32), S(32)));
      track("ovo:especie");
      if (*de && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", de);
      ImGui::SetCursorScreenPos(o);
    }
    nivel(dl, *m, nx, o.y + box * 0.5f + S(10));
    ImGui::Dummy(ImVec2(W, box));
    {  // os tipos
      ImVec2 l = ImGui::GetCursorScreenPos();
      type_chip(dl, m->types[0], l);
      if (m->types[1] != m->types[0]) type_chip(dl, m->types[1], ImVec2(l.x + type_chip_w(m->types[0]) + S(6), l.y));
      ImGui::Dummy(ImVec2(W, S(kChipH)));
      Gap(9);
    }
    std::string title, body, fica;
    std::vector<std::string> muda;
    bool warn = false;
    int from = tr.focus_side == Transfer::FROM ? tr.focus_pos : back >= 0 ? tr.staged[(size_t)std::min(back, (int)tr.staged.size() - 1)].from_box * PKN_BOX_SLOTS + tr.staged[(size_t)std::min(back, (int)tr.staged.size() - 1)].from_slot : -1;
    if (tr.staged.empty() && tr.focus_side == Transfer::TO) from = -1;
    if (from < 0) { title = T("Já mora aqui", "Already lives here"); body = T("Os Pokémon do jogo de destino ficam onde estão.", "The Pokémon in the destination game stay where they are."); }
    else if (tr.cell(Transfer::FROM, from)->why != PKN_WHY_OK) { warn = true; title = T("Este não pode ir", "This one can't go"); body = pkn_why_text(tr.cell(Transfer::FROM, from)->why); }
    else if (tr.ready(Transfer::TO)) {
      title = T("O que muda", "What changes");
      muda = tr.changes(from);
      fica = tr.keeps(from);
    }
    auto aviso = [&] {
      if (title.empty()) return;
      ImVec2 l = ImGui::GetCursorScreenPos();
      float iw = W - S(20), rec = S(14), vao = S(5), th = line_h(13) + S(24);
      std::vector<std::string> linhas = muda;  // um item por mudança; no fim, o que não muda
      if (!fica.empty()) linhas.push_back(fica);
      if (linhas.empty()) th += text_h(g_font, 13, body.c_str(), iw);
      for (size_t i = 0; i < linhas.size(); i++) th += text_h(g_font, 13, linhas[i].c_str(), iw - rec) + (i ? vao : 0);
      dl->AddRectFilled(l, ImVec2(l.x + W, l.y + th), warn ? t.bad_bg : t.inset, S(9));
      float tx = l.x + S(10), ty = l.y + S(10);
      if (warn) { draw_icon(dl, Icon::Block, ImVec2(tx + S(8), ty + line_h(13) * 0.5f), S(17), t.bad); tx += S(22); }
      text_draw(dl, g_bold, 13, ImVec2(tx, ty), warn ? t.bad : t.muted, title.c_str(), iw);
      tx = l.x + S(10);
      ty += line_h(13) + S(4);
      if (linhas.empty()) text_draw(dl, g_font, 13, ImVec2(tx, ty), t.fg, body.c_str(), iw);
      for (size_t i = 0; i < linhas.size(); i++) {
        ImVec2 c(tx + S(4), ty + line_h(13) * 0.5f);
        if (i < muda.size()) dl->AddCircleFilled(c, S(2.5f), t.accent, 12);
        else draw_icon(dl, Icon::Check, ImVec2(c.x + S(1), c.y), S(12), t.ok);
        ty += text_draw(dl, g_font, 13, ImVec2(tx + rec, ty), i < muda.size() ? t.fg : t.muted, linhas[i].c_str(), iw - rec) + vao;
      }
      ImGui::Dummy(ImVec2(W, th));
    };
    if (warn) {  // o motivo de não ir vem antes de tudo, para aparecer sem rolar
      aviso();
      Gap(8);
    }
    {
      int gen = pkn_group_gen(tr.side[fs].rom->view.group);
      struct Row { const char *rot; std::string val; int item = 0; std::string sub = ""; };  // o desenho do item fica à direita do nome; `sub`, embaixo
      std::vector<Row> rows = {{T("Apelido", "Nickname"), m->nicknamed ? m->name : ""}, {T("Natureza", "Nature"), tr.text(fs, PKN_TXT_NATURE, m->nature)}, {T("Habilidade", "Ability"), tr.text(fs, PKN_TXT_ABILITY, m->ability)},
        {T("Item", "Item"), gen == 1 ? "" : m->item ? tr.text(fs, PKN_TXT_ITEM, m->item) : T("Nenhum", "None"), m->item}, {T("Treinador original", "Original Trainer"), m->ot},
        {m->egg ? T("Veio de", "From") : m->hatched ? T("Nasceu em", "Hatched at") : T("Capturado em", "Caught at"), tr.met_place(fs, *m), 0, tr.met_detail(*m)}};
      if (m->egg) {  // sem apelido, item nem treinador, que é quem chocar; e quanto falta
        rows = {rows[1], rows[2], rows[5]};
        rows.insert(rows.begin(), Row{T("Falta", "Left"), Transfer::hatch_steps(*m)});
      }
      float lw = 0;
      for (auto &r : rows) lw = std::max(lw, text_w(g_font, 13, r.rot));
      lw += S(10);
      bool lado = W - lw >= S(84);  // no cartão estreito o valor vai embaixo do rótulo
      for (auto &r : rows) {
        if (r.val.empty()) continue;
        ImVec2 l = ImGui::GetCursorScreenPos(), v = lado ? ImVec2(l.x + lw, l.y) : ImVec2(l.x, l.y + line_h(13));
        float full = lado ? W - lw : W, vw = full - (r.item ? S(25) : 0), vh = text_h(g_font, 13, r.val.c_str(), vw);
        text_draw(dl, g_font, 13, l, t.faint, r.rot);
        text_draw(dl, g_font, 13, v, r.val == T("Sem registro", "Not recorded") ? t.muted : t.fg, r.val.c_str(), vw);
        if (r.item) item_icon(dl, fs, r.item, ImVec2(v.x + std::min(full - S(12), text_w(g_font, 13, r.val.c_str()) + S(16)), v.y + vh * 0.5f), S(24));
        if (!r.sub.empty()) vh += text_draw(dl, g_font, 13, ImVec2(v.x, v.y + vh), t.muted, r.sub.c_str(), full);
        ImGui::Dummy(ImVec2(W, std::max(vh, line_h(13)) + (lado ? 0 : line_h(13))));
        Gap(r.item ? 4 : 2);
      }
      bool g1 = tr.side[fs].rom && pkn_group_gen(tr.side[fs].rom->view.group) == 1;
      auto titulo = [&](const char *s) {
        Gap(7);
        ImVec2 l = ImGui::GetCursorScreenPos();
        dl->AddRectFilled(ImVec2(l.x, floorf(l.y)), ImVec2(l.x + W, floorf(l.y) + S(1)), t.line);
        text_draw(dl, g_bold, 13, ImVec2(l.x, l.y + S(7)), t.muted, s);
        ImGui::Dummy(ImVec2(W, S(9) + line_h(13)));
      };
      // a tabela dos stats: o valor, os IVs e os EVs (no Game Boy, os DVs, de 0 a 15, e o esforço, de 0 a 65535); a seta mostra o que a natureza aumenta e o que ela diminui
      float lh = line_h(13) + S(2), col[3], gc = S(14);
      bool gb = pkn_group_gen(tr.side[fs].rom->view.group) < 3;
      const char *cab[3] = {T("Valor", "Value"), gb ? "DV" : "IV", "EV"};
      bool ovo = m->egg != 0;  // o ovo só tem os IVs: os stats e o esforço começam quando ele choca
      titulo(!ovo ? T("Stats", "Stats") : gb ? "DVs" : "IVs");
      ImVec2 l = ImGui::GetCursorScreenPos();
      float right = l.x + W;
      for (int c2 = 2; c2 >= 0; c2--) {
        col[c2] = right;
        if (ovo) {
          if (c2 == 1) right -= text_w(g_font, 13, "000") + gc;
          continue;
        }
        text_draw(dl, g_font, 13, ImVec2(right - text_w(g_font, 13, cab[c2]), l.y - line_h(13) - S(2)), t.faint, cab[c2]);
        right -= std::max(text_w(g_font, 13, cab[c2]), text_w(g_font, 13, c2 == 2 && gb ? "65535" : "000")) + gc;
      }
      int up = m->nature >= 0 && m->nature / 5 != m->nature % 5 ? m->nature / 5 + 1 : -1, down = up < 0 ? -1 : m->nature % 5 + 1, row = 0;
      for (int i : {0, 1, 2, 4, 5, 3}) {
        if (g1 && i == 5) continue;
        float y = l.y + (float)row++ * lh;
        std::string nome = ellipsize(g_font, 13, Transfer::stat(i, g1), right - l.x - (i == up || i == down ? S(14) : 0));
        text_draw(dl, g_font, 13, ImVec2(l.x, y), t.muted, nome.c_str());
        int v[3] = {m->stats[i], m->iv[i], m->ev[i]};
        for (int c2 = ovo ? 1 : 0; c2 < (ovo ? 2 : 3); c2++) {
          std::string s = std::to_string(v[c2]);
          bool cheio = c2 == 1 && v[1] == (gb ? 15 : 31);  // o máximo aparece em destaque
          ImFont *f = !c2 || cheio ? g_bold : g_font;
          text_draw(dl, f, 13, ImVec2(col[c2] - text_w(f, 13, s.c_str()), y), cheio ? t.ok : !c2 || v[c2] ? t.fg : t.faint, s.c_str());
        }
        if (i == up || i == down) {
          float sx = l.x + text_w(g_font, 13, nome.c_str()) + S(9), sy = y + line_h(13) * 0.5f + S(1), d = i == up ? -S(3) : S(3);
          ImVec2 tri[3] = {ImVec2(sx - S(4), sy - d), ImVec2(sx + S(4), sy - d), ImVec2(sx, sy + d)};
          dl->AddTriangleFilled(tri[0], tri[1], tri[2], i == up ? t.accent : t.faint);
        }
      }
      ImGui::Dummy(ImVec2(W, (float)row * lh));
      titulo(T("Golpes", "Moves"));
      for (int i = 0; i < 4; i++) {  // uma etiqueta por golpe, da cor do tipo dele
        if (!m->moves[i]) continue;
        const char *s = tr.text(fs, PKN_TXT_MOVE, m->moves[i]), *tn = type_name(m->move_type[i]);
        l = ImGui::GetCursorScreenPos();
        float h2 = S(28), cy = l.y + h2 * 0.5f, tw = text_w(g_font, 12, tn), nw2 = W - S(32) - S(9);
        dl->AddRectFilled(l, ImVec2(l.x + W, l.y + h2), mix(t.panel, type_color(m->move_type[i]), t.dark ? 0.30f : 0.16f), S(8));
        draw_type(dl, m->move_type[i], ImVec2(l.x + S(16), cy), S(20));
        std::string nome = ellipsize(g_bold, 13, *s ? s : "?", nw2);
        text_at(dl, g_bold, 13, l.x + S(32), cy, t.fg, nome.c_str());
        if (text_w(g_bold, 13, nome.c_str()) + S(10) + tw <= nw2) text_at(dl, g_font, 12, l.x + W - S(9) - tw, cy, t.muted, tn);  // o nome do tipo, se sobrar lugar: o símbolo já diz
        ImGui::Dummy(ImVec2(W, h2));
        Gap(4);
      }
      Gap(8);
    }
    if (!warn) aviso();
  }
  ImGui::EndChild();
  ImGui::PopStyleVar();
}

// ---------------------------------------------------------------- a aba inteira

void View::draw_transfer(float W, float H) {
  const Theme &t = theme();
  tr.poll();
  fronts.frame();
  if (tr.phase == Transfer::Phase::Failed && dlg == Dlg::None) open_dialog(Dlg::Transfer);
  float foot = S(kFoot), pad = S(20), gap = S(16), mid = floorf(std::min(std::max(W * 0.23f, S(272)), S(320))), sw = floorf((W - 2 * pad - 2 * gap - mid) * 0.5f);
  ImVec2 o = ImGui::GetCursorScreenPos();
  float y = o.y + S(14), h = H - foot - S(14) - S(8);
  bool was = drag_k >= 0;
  drag_done = false;
  drop_side = -1;
  drop_pos[0] = drop_pos[1] = -1;
  flip_seen = false;
  nav_k = nav_pos = -1;
  if (was && (dlg != Dlg::None || tr.busy() || ImGui::IsKeyPressed(ImGuiKey_Escape, false))) { drag_k = -1; was = false; drag_done = true; }
  tr_side(Transfer::FROM, o.x + pad, y, sw, h);
  tr_middle(o.x + pad + sw + gap, y, mid, h - line_h(13) * 2 - S(6));
  tr_side(Transfer::TO, o.x + pad + sw + gap + mid + gap, y, sw, h);
  if (!flip_seen) flip_at = -1;

  if (drag_k >= 0) {  // quem está na mão, junto do mouse
    ImDrawList *fd = ImGui::GetForegroundDrawList();
    ImVec2 mp = ImGui::GetIO().MousePos;
    int fs, n = drag_k == Transfer::FROM ? (int)tr.sel.size() : 1;
    if (const PknMonInfo *m = tr.info(drag_k, drag_pos, &fs)) {
      if (n > 1) sprite(fd, fs, *m, ImVec2(mp.x + S(7), mp.y - S(5)), S(74), S(74), 0.45f);
      sprite(fd, fs, *m, mp, S(74), S(74), 0.95f);
    }
    if (n > 1) {
      std::string s = std::to_string(n);
      float r = S(12);
      ImVec2 c(mp.x + S(26), mp.y - S(24));
      fd->AddCircleFilled(c, r, t.accent, 24);
      text_at(fd, g_bold, 13, c.x - text_w(g_bold, 13, s.c_str()) * 0.5f, c.y, t.accent_fg, s.c_str());
    }
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (!ImGui::IsMouseDown(0)) {  // soltou
      int k = drag_k, pos = drag_pos, box = tr.side[Transfer::TO].box * PKN_BOX_SLOTS;
      drag_k = -1;
      drag_done = true;
      if (k == Transfer::FROM && drop_side == Transfer::TO) { std::vector<int> v = tr.sel; std::sort(v.begin(), v.end()); tr.stage(v, drop_pos[1] >= 0 ? drop_pos[1] : box); }
      else if (k == Transfer::TO && drop_side == Transfer::FROM) tr.unstage(tr.staged_to(pos));
      else if (k == Transfer::TO && drop_side == Transfer::TO && drop_pos[1] >= 0 && drop_pos[1] != pos) tr.move_staged(tr.staged_to(pos), drop_pos[1]);
    }
  }

  // a barra de baixo: o resumo e as duas ações
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float fy = o.y + H - foot;
  dl->AddRectFilled(ImVec2(o.x, fy), ImVec2(o.x + W, o.y + H), t.panel);
  hline(dl, o.x, o.x + W, fy, t.line);
  int n = (int)tr.staged.size();
  char s1[120];
  if (!n) snprintf(s1, sizeof s1, "%s", T("Nenhum Pokémon separado", "No Pokémon set aside"));
  else snprintf(s1, sizeof s1, n == 1 ? T("%d Pokémon pronto para ir", "%d Pokémon ready to go") : T("%d Pokémon prontos para ir", "%d Pokémon ready to go"), n);
  text_draw(dl, g_bold, 16, ImVec2(o.x + pad, fy + S(12)), t.fg, s1);
  text_draw(dl, g_font, 13, ImVec2(o.x + pad, fy + S(12) + line_h(16)), t.faint, n ? T("Nada foi gravado ainda.", "Nothing has been written yet.") : pad_on ? T("Escolha na caixa da esquerda e leve para a da direita.", "Choose in the box on the left and send to the one on the right.") : T("Arraste da caixa da esquerda para a da direita.", "Drag from the left box to the right one."));
  BtnOpt u, g;
  u.disabled = !n;
  g.big = g.primary = true;
  g.disabled = !n || tr.blocked();
  const char *lu = T("Devolver tudo", "Return all"), *lg = T("Transferir…", "Transfer…");
  float gw = btn_width(lg, g), uw = btn_width(lu, u), gh = line_h(16) + S(26), uh = line_h(14) + S(18);
  ImGui::SetCursorScreenPos(ImVec2(o.x + W - pad - gw - S(12) - uw, fy + (foot - uh) * 0.5f));
  if (Btn(lu, u)) tr.unstage_all();
  ImGui::SetCursorScreenPos(ImVec2(o.x + W - pad - gw, fy + (foot - gh) * 0.5f));
  if (Btn(lg, g)) { tr.phase = Transfer::Phase::Idle; open_dialog(Dlg::Transfer); }
  ImGui::SetCursorScreenPos(ImVec2(o.x, o.y));
  ImGui::Dummy(ImVec2(W, H));
}

// ---------------------------------------------------------------- conferir, gravando, pronto

static void bullet(int kind, const char *txt) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImVec2 p = ImGui::GetCursorScreenPos();
  float W = ImGui::GetContentRegionAvail().x, x = S(30), h = text_h(g_font, 14, txt, W - x), r = S(10);
  ImVec2 c(p.x + r, p.y + line_h(14) * 0.5f);
  dl->AddCircleFilled(c, r, kind_bg(kind), 24);
  if (kind == 1) draw_icon(dl, Icon::Check, c, S(12), t.ok);
  else text_at(dl, g_bold, 13, c.x - text_w(g_bold, 13, "!") * 0.5f, c.y, kind_color(kind), "!");
  text_draw(dl, g_font, 14, ImVec2(p.x + x, p.y), t.fg, txt, W - x);
  ImGui::Dummy(ImVec2(W, h));
  Gap(8);
}

void View::tr_modal() {
  const Theme &t = theme();
  if (!begin_modal("##transf", 620, &dlg_open_now)) return;
  bool close = false, done = tr.phase == Transfer::Phase::Done;
  const Game *a = tr.side[0].gi >= 0 ? &app.games[(size_t)tr.side[0].gi] : nullptr, *b = tr.side[1].gi >= 0 ? &app.games[(size_t)tr.side[1].gi] : nullptr;
  std::string na = a ? a->short_name : "", nb = b ? b->short_name : "";
  int n = done ? (int)tr.went.size() : (int)tr.staged.size();
  if (tr.phase == Transfer::Phase::Failed) {
    modal_head(T("A transferência não foi feita", "The transfer was not made"));
    Para(tr.error.c_str(), 14, t.fg);
    Gap(16);
    BtnOpt ok;
    ok.primary = true;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - btn_width(T("Fechar", "Close"), ok));
    if (Btn(T("Fechar", "Close"), ok) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) { close = true; tr.phase = Transfer::Phase::Idle; }
  } else if (tr.busy()) {
    modal_head(T("Transferindo…", "Transferring…"));
    char s[300];
    snprintf(s, sizeof s, T("Copiando os dois saves, gravando o do %s e conferindo. Só depois disso o do %s muda.", "Copying both saves, writing the %s one and checking it. Only then does the %s one change."), nb.c_str(), na.c_str());
    Para(s, 14, t.fg);
    Gap(8);
  } else {
    char h[240];
    if (done) snprintf(h, sizeof h, n == 1 ? T("%d Pokémon chegou ao %s", "%d Pokémon arrived in %s") : T("%d Pokémon chegaram ao %s", "%d Pokémon arrived in %s"), n, nb.c_str());
    else snprintf(h, sizeof h, T("Transferir %d Pokémon do %s para o %s?", "Transfer %d Pokémon from %s to %s?"), n, na.c_str(), nb.c_str());
    modal_head(h);
    // quem vai (ou foi): o ícone e o nome, em linhas; uma lista longa rola
    float W = ImGui::GetContentRegionAvail().x, gp = S(8), sw = tr.side[done].slots < PKN_BOX_SLOTS ? S(60) : S(44), ih = sw;  // sw: a largura do desenho, maior no Game Boy
    auto cada = [&](auto &&f) {
      float cx = 0, cy = 0;
      for (int i = 0; i < n; i++) {
        const PknMonInfo *m = done ? &tr.went[(size_t)i] : &tr.cell(0, tr.staged[(size_t)i].from_box * PKN_BOX_SLOTS + tr.staged[(size_t)i].from_slot)->m;
        int k = done ? 1 : 0;
        std::string nm = tr.species(k, *m);
        float w = S(6 + 6 + 12) + sw + text_w(g_font, 14, nm.c_str());
        if (cx > 0 && cx + w > W - S(14)) { cx = 0; cy += ih + gp; }
        f(cx, cy, w, k, *m, nm);
        cx += w + gp;
      }
      return cy + ih;
    };
    float tot = cada([](float, float, float, int, const PknMonInfo &, const std::string &) {});
    float vis = std::min(tot, ih * 3.5f + gp * 3);
    ImGui::BeginChild("##quem", ImVec2(W, vis), pad_on ? ImGuiChildFlags_NavFlattened : 0);
    pad_scroll(true);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    cada([&](float x, float y, float w, int k, const PknMonInfo &m, const std::string &nm) {
      ImVec2 q(p.x + x, p.y + y);
      dl->AddRectFilled(q, ImVec2(q.x + w, q.y + ih), t.inset, S(9));
      sprite(dl, k, m, ImVec2(q.x + S(6) + sw * 0.5f, q.y + ih * 0.5f), sw, ih - S(2), 1);
      text_at(dl, g_font, 14, q.x + S(12) + sw, q.y + ih * 0.5f, t.fg, nm.c_str());
    });
    ImGui::Dummy(ImVec2(W - S(14), tot));
    ImGui::EndChild();
    Gap(14);
    char s[700];
    if (done) {
      snprintf(s, sizeof s, T("O save do %s foi gravado e relido sem erros.", "The %s save was written and read back without errors."), nb.c_str());
      bullet(1, s);
      snprintf(s, sizeof s, n == 1 ? T("Ele saiu do %s.", "It left %s.") : T("Eles saíram do %s.", "They left %s."), na.c_str());
      bullet(1, s);
      bullet(1, T("Os dois saves de antes ficaram guardados ao lado dos novos, com a data no nome e o final .bak.", "Both previous saves were kept next to the new ones, with the date in the name and ending in .bak."));
    } else {
      bool volta = tr.ready(0) && tr.ready(1) && pkn_route(tr.side[1].s.tab->group, tr.side[0].s.tab->group);
      if (!volta) snprintf(s, sizeof s, T("É só de ida: do %s não dá para voltar ao %s.", "It's one way: from %s there is no going back to %s."), nb.c_str(), na.c_str());
      if (!volta) bullet(2, s);
      std::vector<std::string> it = tr.items_back();
      if (!tr.items_kept().empty()) bullet(1, !it.empty() ? T("Os outros itens que eles seguram vão junto.", "The other items they hold go along.") : n == 1 ? T("O item que ele segura vai junto.", "The item it holds goes along.") : T("Os itens que eles seguram vão junto.", "The items they hold go along."));
      if (!it.empty()) {
        std::string l;
        for (size_t i = 0; i < it.size() && i < 8; i++) l += (i ? ", " : "") + it[i];
        if (it.size() > 8) l += T(" e mais ", " and ") + std::to_string(it.size() - 8) + T("", " more");
        snprintf(s, sizeof s, it.size() == 1 ? T("Volta para a mochila do %s: %s.", "Goes back to the Bag in %s: %s.") : T("Voltam para a mochila do %s: %s.", "Go back to the Bag in %s: %s."), na.c_str(), l.c_str());
        bullet(1, s);
      }
      snprintf(s, sizeof s, T("Os dois saves são copiados antes, e o do %s só muda depois de o do %s ser conferido.", "Both saves are copied first, and the %s one only changes after the %s one is checked."), na.c_str(), nb.c_str());
      bullet(1, s);
    }
    Gap(6);
    BtnOpt no, yes;
    yes.primary = true;
    yes.has_icon = done;
    yes.icon = Icon::Play;
    yes.disabled = done ? app.opening() || !b || b->build != Build::Ready : tr.blocked() || !n;
    std::string ly = done ? T("Jogar ", "Play ") + nb : std::string(T("Transferir agora", "Transfer now"));
    const char *ln = done ? T("Transferir mais", "Transfer more") : T("Cancelar", "Cancel");
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - btn_width(ln, no) - S(10) - btn_width(ly.c_str(), yes));
    if (Btn(ln, no) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) { close = true; tr.phase = Transfer::Phase::Idle; }
    ImGui::SameLine(0, S(10));
    if (Btn(ly.c_str(), yes)) {
      if (done) { close = true; tr.phase = Transfer::Phase::Idle; app.play(tr.side[1].gi, tr.side[1].profile); }
      else tr.start();
    }
  }
  if (close) { dlg = Dlg::None; ImGui::CloseCurrentPopup(); }
  end_modal();
}
