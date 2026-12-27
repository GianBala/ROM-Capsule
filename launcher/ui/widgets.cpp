#include "widgets.hpp"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <map>

#include "imgui_internal.h"

// ---------------------------------------------------------------- texto

float text_w(ImFont *f, float px, const char *t) { return f->CalcTextSizeA(F(px), FLT_MAX, 0.0f, t).x; }

float line_h(float px) { return F(px) * 1.45f; }

static float snap_th() { float th = floorf(S(1) + 0.5f); return th < 1 ? 1 : th; }
static float snap(float v, float th) { return ((int)th & 1) ? floorf(v) + 0.5f : floorf(v + 0.5f); }
void hline(ImDrawList *dl, float x0, float x1, float y, ImU32 col) {
  float th = snap_th();
  dl->AddLine(ImVec2(x0, snap(y, th)), ImVec2(x1, snap(y, th)), col, th);
}
void vline(ImDrawList *dl, float x, float y0, float y1, ImU32 col) {
  float th = snap_th();
  dl->AddLine(ImVec2(snap(x, th), y0), ImVec2(snap(x, th), y1), col, th);
}

float text_h(ImFont *f, float px, const char *t, float wrap) {
  if (!t || !*t) return 0;
  float lh = line_h(px), h = 0;
  const char *p = t, *end = t + strlen(t);
  while (p < end) {  // linha a linha (\n explícitos), cada uma com a sua quebra automática
    const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
    const char *le = nl ? nl : end;
    if (wrap <= 0 || le == p) h += lh;
    else {
      const char *q = p;
      while (q < le) {
        const char *w = f->CalcWordWrapPosition(F(px), q, le, wrap);
        if (w <= q) w = q + 1;
        h += lh;
        q = w;
        while (q < le && *q == ' ') q++;
      }
    }
    p = le + 1;
  }
  return h;
}

float text_draw(ImDrawList *dl, ImFont *f, float px, ImVec2 pos, ImU32 col, const char *t, float wrap, float line_gap) {
  (void)line_gap;
  if (!t || !*t) return 0;
  float lh = line_h(px), y = 0, fs = F(px), pad = (lh - fs) * 0.5f;
  const char *p = t, *end = t + strlen(t);
  while (p < end) {
    const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
    const char *le = nl ? nl : end;
    if (wrap <= 0 || le == p) {
      if (le > p) dl->AddText(f, fs, ImVec2(pos.x, pos.y + y + pad), col, p, le);
      y += lh;
    } else {
      const char *q = p;
      while (q < le) {
        const char *w = f->CalcWordWrapPosition(fs, q, le, wrap);
        if (w <= q) w = q + 1;
        const char *te = w;
        while (te > q && te[-1] == ' ') te--;
        dl->AddText(f, fs, ImVec2(pos.x, pos.y + y + pad), col, q, te);
        y += lh;
        q = w;
        while (q < le && *q == ' ') q++;
      }
    }
    p = le + 1;
  }
  return y;
}

static std::map<std::string, std::pair<ImVec2, ImVec2>> g_rects;
static std::vector<Live> g_live;
static std::vector<ImGuiID> g_hits;
static std::string g_dups, g_focus, g_focused;
void focus_on(const std::string &name) { g_focus = name; }
void track(const std::string &name) {
  if (g_rects.count(name)) g_dups += (g_dups.empty() ? "" : ", ") + name;
  g_rects[name] = {ImGui::GetItemRectMin(), ImGui::GetItemRectMax()};
  if (!g_hits.empty() && g_hits.back() == ImGui::GetItemID()) g_hits.pop_back();
  if (ImGui::GetItemID() && !(ImGui::GetItemFlags() & (ImGuiItemFlags_Disabled | ImGuiItemFlags_NoNav))) {
    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    const ImGuiWindow *w = ImGui::GetCurrentWindow();
    g_live.push_back({name, ImGui::GetItemID(), a, b, w, w->ClipRect.Contains(ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f))});
  }
  if (!g_focus.empty() && (g_focus == name || (g_focus == "*" && !(ImGui::GetItemFlags() & (ImGuiItemFlags_Disabled | ImGuiItemFlags_NoNav))))) {
    // na hora, e não com ImGui::FocusItem(): o pedido dela se perde se o item que tinha o foco for desenhado depois, em outra área da janela
    g_focus.clear();
    ImGui::SetFocusID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
    ImGui::GetCurrentContext()->NavIdIsAlive = true;
    ImGui::SetNavCursorVisible(true);
    ImGui::GetCurrentContext()->NavHighlightItemUnderNav = true;  // o mouse parado noutro item não o acende, e a dica que aparece é a do contorno
    ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeX | ImGuiScrollFlags_KeepVisibleEdgeY);
  }
  if (Focused()) g_focused = name;
}
std::string focused_name() { return g_focused; }
const std::vector<Live> &track_live() { return g_live; }
std::string track_orphans() { return g_hits.empty() ? "" : std::to_string(g_hits.size()) + " sem nome"; }
void track_clear() { g_live.clear(); g_hits.clear(); g_rects.clear(); g_dups.clear(); g_focused.clear(); }
std::string track_dups() { return g_dups; }
bool tracked(const std::string &name, ImVec2 *center) {
  auto it = g_rects.find(name);
  if (it == g_rects.end()) return false;
  if (center) *center = ImVec2((it->second.first.x + it->second.second.x) * 0.5f, (it->second.first.y + it->second.second.y) * 0.5f);
  return true;
}

bool Focused() { return ImGui::IsItemFocused() && ImGui::GetIO().NavVisible; }

bool Hit(const char *id, ImVec2 size) {
  ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0));
  bool c = ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav);
  ImGui::PopStyleColor();
  g_hits.push_back(ImGui::GetItemID());
  return c;
}

void focus_ring(ImDrawList *dl, ImVec2 a, ImVec2 b, float rounding) {
  float th = std::max(1.0f, roundf(S(2))), g = roundf(S(3)) + ((int)th % 2 ? 0.0f : 0.5f);  // o traço ocupa pixels inteiros: entre dois, sairia com uma borda apagada de cada lado
  dl->AddRect(ImVec2(floorf(a.x) - g, floorf(a.y) - g), ImVec2(ceilf(b.x) + g, ceilf(b.y) + g), theme().fg, rounding + g, 0, th);
}

static ImU32 dim(ImU32 c, bool disabled) { return disabled ? with_alpha(c, 0.5f) : c; }
static ImU32 dim_text(ImU32 c, bool disabled) { return disabled ? with_alpha(c, 0.80f) : c; }  // o rótulo de um botão desligado continua legível: só o fundo apaga

ImU32 kind_color(int kind) {
  const Theme &t = theme();
  return kind == 1 ? t.ok : kind == 2 ? t.warn : kind == 3 ? t.bad : kind == 4 ? t.info : t.muted;
}
ImU32 kind_bg(int kind) {
  const Theme &t = theme();
  return kind == 1 ? t.ok_bg : kind == 2 ? t.warn_bg : kind == 3 ? t.bad_bg : kind == 4 ? t.info_bg : t.inset;
}

// ---------------------------------------------------------------- ícones (a mesma grade 20x20 do protótipo)

void draw_icon(ImDrawList *dl, Icon ic, ImVec2 c, float size, ImU32 col, ImU32 bg) {
  float k = size / 20.0f;
  auto P = [&](float x, float y) { return ImVec2(c.x + (x - 10) * k, c.y + (y - 10) * k); };
  float th = std::max(1.0f, 1.8f * k);
  switch (ic) {
    case Icon::Check:
      {
        ImVec2 ck[3] = {P(4, 11), P(8, 14.5f), P(16, 5.5f)};
        dl->AddPolyline(ck, 3, col, 0, std::max(1.0f, 2.0f * k));
      }
      break;
    case Icon::Warn: {
      ImVec2 t[3] = {P(10, 3), P(18, 17), P(2, 17)};
      dl->AddPolyline(t, 3, col, ImDrawFlags_Closed, th);
      dl->AddLine(P(10, 8.5f), P(10, 13), col, th);
      dl->AddCircleFilled(P(10, 14.8f), th * 0.55f, col);
      break;
    }
    case Icon::X:
      dl->AddCircle(c, 8 * k, col, 24, th);
      dl->AddLine(P(6.8f, 6.8f), P(13.2f, 13.2f), col, th);
      dl->AddLine(P(13.2f, 6.8f), P(6.8f, 13.2f), col, th);
      break;
    case Icon::Block:  // o círculo cortado
      dl->AddCircle(c, 7.4f * k, col, 24, std::max(1.2f, 2.4f * k));
      dl->AddLine(P(5.2f, 5.2f), P(14.8f, 14.8f), col, std::max(1.2f, 2.4f * k));
      break;
    case Icon::Star: {
      ImVec2 v[10];
      for (int i = 0; i < 10; i++) { float a = (float)i * 0.6283185f, r = (i % 2 ? 3.7f : 8.6f) * k; v[i] = ImVec2(c.x + sinf(a) * r, c.y - cosf(a) * r); }
      dl->AddConcavePolyFilled(v, 10, col);
      break;
    }
    case Icon::Bag:  // a mochila
      dl->AddRect(P(4, 6.5f), P(16, 17), col, 3 * k, 0, std::max(1.0f, 1.6f * k));
      dl->AddBezierCubic(P(7.2f, 6.5f), P(7.2f, 2), P(12.8f, 2), P(12.8f, 6.5f), col, std::max(1.0f, 1.6f * k));
      dl->AddLine(P(7, 11.5f), P(13, 11.5f), col, std::max(1.0f, 1.6f * k));
      break;
    case Icon::Info:
      dl->AddCircle(c, 8 * k, col, 24, th);
      dl->AddLine(P(10, 9), P(10, 14), col, th);
      dl->AddCircleFilled(P(10, 6.3f), th * 0.55f, col);
      break;
    case Icon::Folder: {
      ImVec2 t[10] = {P(2.5f, 14.5f), P(2.5f, 5.5f), P(4, 4), P(7.2f, 4), P(8.8f, 6), P(16, 6), P(17.5f, 7.5f), P(17.5f, 14.5f), P(16, 16), P(4, 16)};
      dl->AddPolyline(t, 10, col, ImDrawFlags_Closed | ImDrawFlags_RoundCornersAll, std::max(1.0f, 1.6f * k));
      break;
    }
    case Icon::File: {
      ImVec2 t[5] = {P(5, 2.5f), P(11, 2.5f), P(15, 6.5f), P(15, 17.5f), P(5, 17.5f)};
      dl->AddPolyline(t, 5, col, ImDrawFlags_Closed, std::max(1.0f, 1.6f * k));
      ImVec2 d[3] = {P(11, 2.5f), P(11, 6.5f), P(15, 6.5f)};
      dl->AddPolyline(d, 3, col, 0, std::max(1.0f, 1.6f * k));
      break;
    }
    case Icon::Play: {
      dl->AddTriangleFilled(P(6, 4), P(16, 10), P(6, 16), col);
      break;
    }
    case Icon::Explore: {
      float w = std::max(1.0f, 1.7f * k);
      ImVec2 t[8] = {P(8, 4), P(5.5f, 4), P(3.5f, 5.5f), P(3.5f, 14.5f), P(5, 16), P(14, 16), P(15.5f, 14.5f), P(15.5f, 12)};
      dl->AddPolyline(t, 8, col, 0, w);
      ImVec2 a[3] = {P(11, 3.5f), P(16.5f, 3.5f), P(16.5f, 9)};
      dl->AddPolyline(a, 3, col, 0, w);
      dl->AddLine(P(16.5f, 3.5f), P(9, 11), col, w);
      break;
    }
    case Icon::Sun: {
      float w = std::max(1.0f, 1.7f * k);
      dl->AddCircle(c, 3.6f * k, col, 20, w);
      for (int i = 0; i < 8; i++) {
        float a = (float)i * 0.7853982f, ca = cosf(a), sa = sinf(a);
        dl->AddLine(ImVec2(c.x + ca * 6.3f * k, c.y + sa * 6.3f * k), ImVec2(c.x + ca * 8.2f * k, c.y + sa * 8.2f * k), col, w);
      }
      break;
    }
    case Icon::Moon:  // um disco menos outro: a "sombra" tem a cor do fundo do botão
      dl->AddCircleFilled(c, 7 * k, col, 28);
      dl->AddCircleFilled(ImVec2(c.x + 3.2f * k, c.y - 3.0f * k), 6 * k, bg ? bg : theme().panel, 28);
      break;
    case Icon::Search:
      dl->AddCircle(P(8.5f, 8.5f), 5.5f * k, col, 22, th);
      dl->AddLine(P(13, 13), P(17, 17), col, th);
      break;
    case Icon::ChevronRight: {
      ImVec2 a[3] = {P(7.5f, 4.5f), P(13, 10), P(7.5f, 15.5f)};
      dl->AddPolyline(a, 3, col, 0, std::max(1.0f, 2.0f * k));
      break;
    }
    case Icon::ChevronLeft: {
      ImVec2 a[3] = {P(12.5f, 4.5f), P(7, 10), P(12.5f, 15.5f)};
      dl->AddPolyline(a, 3, col, 0, std::max(1.0f, 2.0f * k));
      break;
    }
    case Icon::ChevronDown: {
      ImVec2 a[3] = {P(4.5f, 7.5f), P(10, 13), P(15.5f, 7.5f)};
      dl->AddPolyline(a, 3, col, 0, std::max(1.0f, 2.0f * k));
      break;
    }
    case Icon::Group: {  // duas janelas lado a lado
      float w = std::max(1.0f, 1.6f * k);
      dl->AddRect(P(2.5f, 5.5f), P(10, 14.5f), col, 1.5f * k, 0, w);
      dl->AddRect(P(10.5f, 8), P(17.5f, 16.5f), col, 1.5f * k, 0, w);
      break;
    }
    case Icon::Menu:
      dl->AddLine(P(3, 5.5f), P(17, 5.5f), col, th);
      dl->AddLine(P(3, 10), P(17, 10), col, th);
      dl->AddLine(P(3, 14.5f), P(17, 14.5f), col, th);
      break;
  }
}

// ---------------------------------------------------------------- botões

ImVec2 input_pad(float x) { return ImVec2(S(x), std::max(S(4), (S(38) - ImGui::GetFontSize()) * 0.5f)); }

float btn_width(const char *label, const BtnOpt &o) {
  float px = o.big ? 16.0f : o.small ? 13 : 14;
  float padx = o.big ? 30 : o.small ? 11 : 14;
  float iw = o.has_icon ? S(o.big ? 17.0f : 19.0f) + S(8) : 0;
  return std::max(text_w(o.primary ? g_bold : g_font, px, label) + iw + S(padx) * 2, S(o.big ? 210.0f : o.min_w));
}

bool Btn(const char *label, const BtnOpt &o) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float px = o.big ? 16.0f : o.small ? 13 : 14;
  ImFont *f = o.primary ? g_bold : g_font;
  float tw = text_w(f, px, label);
  float pady = o.big ? 12 : o.small ? 5 : 8;
  float iw = o.has_icon ? S(o.big ? 17.0f : 19.0f) + S(8) : 0;
  ImVec2 size(btn_width(label, o), line_h(px) + S(pady) * 2 + S(2));
  ImVec2 p = ImGui::GetCursorScreenPos();
  ImGui::PushID(label);
  bool clicked = Hit("##b", size) && !o.disabled;
  track(label);
  ImGui::PopID();
  bool hov = ImGui::IsItemHovered() && !o.disabled, act = ImGui::IsItemActive() && !o.disabled;
  if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  float r = S(8);
  ImVec2 q(p.x + size.x, p.y + size.y);
  ImU32 bg = o.primary ? (hov ? t.accent_hover : t.accent) : o.danger ? (act ? mix(t.panel, t.bad, 0.16f) : hov ? mix(t.panel, t.bad, 0.08f) : t.panel) : (act ? t.line : hov ? t.inset : t.panel);
  ImU32 bd = o.primary ? bg : o.danger ? with_alpha(t.bad, 0.55f) : t.line_strong;
  ImU32 fg = o.primary ? t.accent_fg : o.danger ? t.bad : t.fg;
  dl->AddRectFilled(p, q, dim(bg, o.disabled), r);
  dl->AddRect(p, q, dim(bd, o.disabled), r, 0, S(1));
  float x = p.x + (size.x - tw - iw) * 0.5f, cy = p.y + size.y * 0.5f;
  if (o.has_icon) {
    draw_icon(dl, o.icon, ImVec2(x + S(8), cy), S(o.big ? 17.0f : 19.0f), dim_text(fg, o.disabled));
    x += iw;
  }
  dl->AddText(f, F(px), ImVec2(x, cy - F(px) * 0.5f - F(px) * 0.07f), dim_text(fg, o.disabled), label);
  if (Focused()) focus_ring(dl, p, q, r);
  return clicked;
}

bool LinkBtn(const char *label, bool danger) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float px = 13.0f;
  float tw = text_w(g_font, px, label);
  ImVec2 size(tw + S(4), line_h(px) + S(8));
  ImVec2 p = ImGui::GetCursorScreenPos();
  ImGui::PushID(label);
  bool clicked = Hit("##l", size);
  track(label);
  ImGui::PopID();
  bool hov = ImGui::IsItemHovered();
  if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  ImU32 col = danger ? t.bad : t.accent_text;
  float y = p.y + (size.y - F(px)) * 0.5f - F(px) * 0.07f;
  dl->AddText(g_font, F(px), ImVec2(p.x + S(2), y), col, label);
  float uy = y + F(px) * 1.12f;
  dl->AddLine(ImVec2(p.x + S(2), uy), ImVec2(p.x + S(2) + tw, uy), col, hov ? S(2) : S(1));
  if (Focused()) focus_ring(dl, p, ImVec2(p.x + size.x, p.y + size.y), S(4));
  return clicked;
}

bool IconBtn(const char *id, Icon ic, const char *tip) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImVec2 size(S(38), S(38)), p = ImGui::GetCursorScreenPos();
  bool clicked = Hit(id, size);
  track(id);
  bool hov = ImGui::IsItemHovered();
  if (hov) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); ImGui::SetItemTooltip("%s", tip); }
  ImU32 bg = ImGui::IsItemActive() ? t.line : hov ? t.inset : t.panel;
  ImVec2 q(p.x + size.x, p.y + size.y);
  dl->AddRectFilled(p, q, bg, S(8));
  dl->AddRect(p, q, t.line_strong, S(8), 0, S(1));
  draw_icon(dl, ic, ImVec2(p.x + size.x * 0.5f, p.y + size.y * 0.5f), S(18), t.fg, bg);
  if (Focused()) focus_ring(dl, p, q, S(8));
  return clicked;
}

bool Check(const char *label, bool *v, bool disabled) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float px = 14.0f, box = S(20), gap = S(10);
  float tw = text_w(g_font, px, label);
  float avail = ImGui::GetContentRegionAvail().x - box - gap - S(2);
  bool wrap = tw > avail && avail > S(80);  // o rótulo não cabe numa linha: quebra (e a caixa continua alinhada à primeira linha)
  float th = wrap ? text_h(g_font, px, label, avail) : line_h(px);
  ImVec2 size(wrap ? ImGui::GetContentRegionAvail().x : box + gap + tw + S(2), std::max(box, th) + S(4));
  ImVec2 p = ImGui::GetCursorScreenPos();
  ImGui::PushID(label);
  bool clicked = Hit("##c", size) && !disabled;
  track(label);
  ImGui::PopID();
  bool hov = ImGui::IsItemHovered() && !disabled;
  if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  if (clicked) *v = !*v;
  float cy = p.y + S(2) + std::max(box, line_h(px)) * 0.5f;
  ImVec2 a(p.x, cy - box * 0.5f), b(p.x + box, cy + box * 0.5f);
  if (*v) {
    dl->AddRectFilled(a, b, dim(t.accent, disabled), S(4));
    draw_icon(dl, Icon::Check, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), box * 0.78f, IM_COL32(255, 255, 255, disabled ? 140 : 255));
  } else {
    dl->AddRectFilled(a, b, dim(t.panel, disabled), S(4));
    dl->AddRect(a, b, dim(hov ? t.faint : t.line_strong, disabled), S(4), 0, S(1.5f));
  }
  if (wrap) text_draw(dl, g_font, px, ImVec2(p.x + box + gap, p.y + S(2) + (std::max(box, line_h(px)) - line_h(px)) * 0.5f), dim(t.fg, disabled), label, avail);
  else dl->AddText(g_font, F(px), ImVec2(p.x + box + gap, cy - F(px) * 0.5f - F(px) * 0.07f), dim(t.fg, disabled), label);
  if (Focused()) focus_ring(dl, p, ImVec2(p.x + size.x, p.y + size.y), S(4));
  return clicked;
}

void Chip(const char *text, int kind) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float px = 13.0f;
  float tw = text_w(g_bold, px, text);
  ImVec2 size(S(9) + S(7) + S(6) + tw + S(11), line_h(px) + S(6) + S(2));
  ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + size.x, p.y + size.y);
  ImGui::Dummy(size);
  ImU32 fg = kind_color(kind), bg = kind_bg(kind);
  dl->AddRectFilled(p, q, bg, size.y * 0.5f);
  if (kind == 0) dl->AddRect(p, q, t.line, size.y * 0.5f, 0, S(1));
  float cy = p.y + size.y * 0.5f;
  dl->AddCircleFilled(ImVec2(p.x + S(9) + S(3.5f), cy), S(3.5f), fg);
  dl->AddText(g_bold, F(px), ImVec2(p.x + S(9) + S(7) + S(6), cy - F(px) * 0.5f - F(px) * 0.07f), fg, text);
}

bool Callout(int kind, const char *title, const char *body, const char *mono, const char *btn) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x, padx = S(13), pady = S(11), icon = S(16) + S(10);
  float inner = W - padx * 2 - icon;
  float h = pady * 2 + line_h(13) + text_h(g_font, 13, body, inner);
  if (mono && *mono) h += S(2) + text_h(g_font, 13, mono, inner);
  BtnOpt bo;
  bo.small = true;
  float bh = btn ? line_h(13) + S(5) * 2 + S(2) + S(9) : 0;
  h += bh;
  ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + W, p.y + h);
  ImGui::PushID(title);
  ImGui::Dummy(ImVec2(W, h));
  ImU32 fg = kind_color(kind);
  dl->AddRectFilled(p, q, kind_bg(kind), S(9));
  dl->AddRect(p, q, with_alpha(fg, kind == 2 ? 0.40f : 0.35f), S(9), 0, S(1));
  Icon ic = kind == 1 ? Icon::Check : kind == 2 ? Icon::Warn : kind == 4 ? Icon::Info : Icon::X;
  draw_icon(dl, ic, ImVec2(p.x + padx + S(8), p.y + pady + line_h(13) * 0.5f), S(16), fg);
  float x = p.x + padx + icon, y = p.y + pady;
  text_draw(dl, g_bold, 13, ImVec2(x, y), fg, title);
  y += line_h(13);
  y += text_draw(dl, g_font, 13, ImVec2(x, y), t.fg, body, inner);
  if (mono && *mono) {
    y += S(2);
    y += text_draw(dl, g_font, 13, ImVec2(x, y), t.faint, mono, inner);
  }
  bool clicked = false;
  if (btn) {
    ImGui::SetCursorScreenPos(ImVec2(x, y + S(9)));
    clicked = Btn(btn, bo);
  }
  ImGui::SetCursorScreenPos(ImVec2(p.x, q.y));
  ImGui::PopID();
  return clicked;
}

void ProgressBar(float frac, float h) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x;
  ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + W, p.y + S(h));
  ImGui::Dummy(ImVec2(W, S(h)));
  dl->AddRectFilled(p, q, t.inset, S(6));
  frac = frac < 0 ? 0 : frac > 1 ? 1 : frac;
  if (frac > 0) {
    float w = std::max(S(h), (q.x - p.x) * frac);
    dl->AddRectFilled(p, ImVec2(p.x + w, q.y), t.accent, S(6));
  }
  dl->AddRect(p, q, t.line, S(6), 0, S(1));
}

void SectionTitle(int n, const char *title) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  ImVec2 p = ImGui::GetCursorScreenPos();
  float d = S(26);
  ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, d));
  ImVec2 c(p.x + d * 0.5f, p.y + d * 0.5f);
  dl->AddCircleFilled(c, d * 0.5f, t.inset, 24);
  dl->AddCircle(c, d * 0.5f, t.line_strong, 24, S(1));
  char b[8];
  snprintf(b, sizeof b, "%d", n);
  float w = text_w(g_bold, 12, b);
  dl->AddText(g_bold, F(12), ImVec2(c.x - w * 0.5f, c.y - F(12) * 0.5f - F(12) * 0.07f), t.muted, b);
  dl->AddText(g_bold, F(15), ImVec2(p.x + d + S(10), c.y - F(15) * 0.5f - F(15) * 0.07f), t.fg, title);
}

std::string ellipsize(ImFont *f, float px, const std::string &s, float maxw) {
  if (text_w(f, px, s.c_str()) <= maxw) return s;
  static const char *dots = "…";  // ellipsis
  float dw = text_w(f, px, dots);
  std::string o;
  size_t i = 0;
  while (i < s.size()) {
    size_t n = 1;
    unsigned char c = (unsigned char)s[i];
    if (c >= 0xF0) n = 4; else if (c >= 0xE0) n = 3; else if (c >= 0xC0) n = 2;
    std::string t = o + s.substr(i, n);
    if (text_w(f, px, t.c_str()) + dw > maxw) break;
    o = t;
    i += n;
  }
  return o + dots;
}

bool SectionToggle(const char *id, const char *title, const char *summary, bool open) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float W = ImGui::GetContentRegionAvail().x, d = S(26), hh = d + S(14);
  ImVec2 p = ImGui::GetCursorScreenPos();
  ImGui::PushID(id);
  bool clicked = Hit("##sec", ImVec2(W, hh));
  track(id);
  ImGui::PopID();
  bool hov = ImGui::IsItemHovered();
  if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  ImVec2 q(p.x + W, p.y + hh);
  if (hov) dl->AddRectFilled(p, q, t.inset, S(8));
  ImVec2 c(p.x + S(6) + d * 0.5f, p.y + hh * 0.5f);
  dl->AddCircleFilled(c, d * 0.5f, hov ? t.panel : t.inset, 24);
  dl->AddCircle(c, d * 0.5f, t.line_strong, 24, S(1));
  draw_icon(dl, open ? Icon::ChevronDown : Icon::ChevronRight, c, S(14), t.muted);
  float x = c.x + d * 0.5f + S(10);
  dl->AddText(g_bold, F(15), ImVec2(x, c.y - F(15) * 0.5f - F(15) * 0.07f), t.fg, title);
  if (summary && *summary && !open) {  // aberta, o resumo é redundante: o conteúdo está logo abaixo
    float tx = x + text_w(g_bold, 15, title) + S(16), avail = q.x - S(12) - tx;
    if (avail > S(60)) {
      std::string e = ellipsize(g_font, 13, summary, avail);
      float sw = text_w(g_font, 13, e.c_str());
      dl->AddText(g_font, F(13), ImVec2(q.x - S(12) - sw, c.y - F(13) * 0.5f - F(13) * 0.07f), t.muted, e.c_str());
    }
  }
  if (Focused()) focus_ring(dl, p, q, S(8));
  return clicked;
}

int ProfileChips(const char *id, int sel, const bool off[4], const bool saved[4], const char *const tip[4]) {
  const Theme &t = theme();
  ImDrawList *dl = ImGui::GetWindowDrawList();
  float w = S(46), h = S(36), gap = S(6);
  int hit = 0;
  ImVec2 p0 = ImGui::GetCursorScreenPos();
  ImGui::PushID(id);
  for (int n = 1; n <= 4; n++) {
    ImGui::SetCursorScreenPos(ImVec2(p0.x + (float)(n - 1) * (w + gap), p0.y));
    ImGui::PushID(n);
    bool click = Hit("##p", ImVec2(w, h)) && !off[n - 1];
    char nm[128];
    snprintf(nm, sizeof nm, "%s:perfil%d", id, n);
    track(nm);
    bool over = ImGui::IsItemHovered(), hov = over && !off[n - 1];
    if (over && tip && tip[n - 1] && *tip[n - 1]) ImGui::SetItemTooltip("%s", tip[n - 1]);
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    bool s = sel == n;
    float al = off[n - 1] ? 0.45f : 1.0f;
    ImU32 bg = s ? mix(t.panel, t.accent, 0.07f) : hov ? t.inset : t.panel;
    dl->AddRectFilled(a, b, with_alpha(bg, al), S(8));
    dl->AddRect(a, b, with_alpha(s ? t.accent : t.line_strong, al), S(8), 0, s ? S(2) : S(1));
    char l[4];
    snprintf(l, sizeof l, "%d", n);
    float tw = text_w(g_bold, 14, l);
    dl->AddText(g_bold, F(14), ImVec2((a.x + b.x) * 0.5f - tw * 0.5f, (a.y + b.y) * 0.5f - F(14) * 0.5f - F(14) * 0.07f), with_alpha(t.fg, al), l);
    if (saved && saved[n - 1]) dl->AddCircleFilled(ImVec2(b.x - S(8), a.y + S(8)), S(3), with_alpha(t.ok, al));
    if (Focused()) focus_ring(dl, a, b, S(8));
    if (click) hit = n;
    ImGui::PopID();
  }
  ImGui::PopID();
  ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y));
  ImGui::Dummy(ImVec2(4 * w + 3 * gap, h));  // o cursor avança a altura das abas (as abas foram posicionadas à mão)
  return hit;
}

void Hint(const char *text, ImU32 col) {
  float W = ImGui::GetContentRegionAvail().x;
  float h = text_h(g_font, 13, text, W);
  ImVec2 p = ImGui::GetCursorScreenPos();
  ImGui::Dummy(ImVec2(W, h));
  text_draw(ImGui::GetWindowDrawList(), g_font, 13, p, col ? col : theme().faint, text, W);
}
