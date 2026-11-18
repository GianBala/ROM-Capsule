#include "theme.hpp"

static Theme g_light = {
  false,
  IM_COL32(0xE8, 0xEB, 0xF0, 255), IM_COL32(0xF5, 0xF6, 0xF9, 255), IM_COL32(0xFF, 0xFF, 0xFF, 255), IM_COL32(0xED, 0xEF, 0xF4, 255), IM_COL32(0xD6, 0xDB, 0xE3, 255), IM_COL32(0xBC, 0xC4, 0xD0, 255),
  IM_COL32(0x12, 0x16, 0x1F, 255), IM_COL32(0x3A, 0x45, 0x57, 255), IM_COL32(0x4E, 0x58, 0x6C, 255),
  IM_COL32(0xD4, 0x2E, 0x08, 255), IM_COL32(0xBA, 0x28, 0x06, 255), IM_COL32(0xFF, 0xFF, 0xFF, 255), IM_COL32(0xBC, 0x2A, 0x06, 255),
  IM_COL32(0x17, 0x80, 0x3A, 255), IM_COL32(0xE2, 0xF3, 0xE7, 255), IM_COL32(0x8A, 0x5A, 0x00, 255), IM_COL32(0xFA, 0xEF, 0xD3, 255),
  IM_COL32(0xC0, 0x21, 0x2E, 255), IM_COL32(0xFB, 0xE4, 0xE6, 255), IM_COL32(0x24, 0x57, 0xB8, 255), IM_COL32(0xE3, 0xEB, 0xFA, 255), IM_COL32(0x85, 0x8E, 0xA0, 255),
  {IM_COL32(0x7E, 0x9A, 0x1A, 255), IM_COL32(0x7C, 0x5C, 0xD6, 255), IM_COL32(0x4F, 0x5B, 0xD5, 255), IM_COL32(0x6F, 0x7A, 0x8C, 255), IM_COL32(0x1C, 0x97, 0xAC, 255)},
};

static Theme g_dark = {
  true,
  IM_COL32(0x0A, 0x0D, 0x13, 255), IM_COL32(0x13, 0x17, 0x20, 255), IM_COL32(0x1A, 0x1F, 0x2A, 255), IM_COL32(0x0F, 0x13, 0x1A, 255), IM_COL32(0x29, 0x30, 0x40, 255), IM_COL32(0x3B, 0x45, 0x58, 255),
  IM_COL32(0xF1, 0xF3, 0xF7, 255), IM_COL32(0xC6, 0xCD, 0xDA, 255), IM_COL32(0xAD, 0xB6, 0xC6, 255),
  IM_COL32(0xD4, 0x2E, 0x08, 255), IM_COL32(0xE5, 0x39, 0x1A, 255), IM_COL32(0xFF, 0xFF, 0xFF, 255), IM_COL32(0xFF, 0x7B, 0x58, 255),
  IM_COL32(0x4C, 0xC2, 0x6A, 255), IM_COL32(0x12, 0x28, 0x1A, 255), IM_COL32(0xE0, 0xA5, 0x2E, 255), IM_COL32(0x2A, 0x21, 0x10, 255),
  IM_COL32(0xFF, 0x6F, 0x78, 255), IM_COL32(0x2D, 0x15, 0x19, 255), IM_COL32(0x7D, 0xA9, 0xFF, 255), IM_COL32(0x14, 0x21, 0x3B, 255), IM_COL32(0x66, 0x70, 0x85, 255),
  {IM_COL32(0x7E, 0x9A, 0x1A, 255), IM_COL32(0x7C, 0x5C, 0xD6, 255), IM_COL32(0x4F, 0x5B, 0xD5, 255), IM_COL32(0x6F, 0x7A, 0x8C, 255), IM_COL32(0x1C, 0x97, 0xAC, 255)},
};

static const Theme *g_theme = &g_light;
static float g_scale = 1.0f;
ImFont *g_font = nullptr, *g_bold = nullptr;

const Theme &theme() { return *g_theme; }
float scale() { return g_scale; }
ImVec4 col4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

ImU32 with_alpha(ImU32 c, float a) {
  unsigned al = (unsigned)(((c >> IM_COL32_A_SHIFT) & 0xFF) * a);
  return (c & ~IM_COL32_A_MASK) | (al << IM_COL32_A_SHIFT);
}

ImU32 mix(ImU32 a, ImU32 b, float t) {
  auto ch = [&](int shift) { return (unsigned)(((a >> shift) & 0xFF) * (1 - t) + ((b >> shift) & 0xFF) * t + 0.5f); };
  return IM_COL32(ch(IM_COL32_R_SHIFT), ch(IM_COL32_G_SHIFT), ch(IM_COL32_B_SHIFT), 255);
}

void theme_apply(bool dark, float scale_factor) {
  g_theme = dark ? &g_dark : &g_light;
  g_scale = scale_factor;
  const Theme &t = *g_theme;
  ImGuiStyle &s = ImGui::GetStyle();
  s = ImGuiStyle();
  s.FontSizeBase = 14.0f * kText;
  s.FontScaleDpi = scale_factor;
  s.WindowPadding = ImVec2(0, 0);
  s.WindowBorderSize = 0;
  s.ChildBorderSize = 0;
  s.PopupBorderSize = 1;
  s.FrameBorderSize = 1;
  s.FrameRounding = 8;
  s.PopupRounding = 12;
  s.ChildRounding = 0;
  s.GrabRounding = 6;
  s.ScrollbarRounding = 6;
  s.ScrollbarSize = 12;
  s.FramePadding = ImVec2(10, 8);
  s.ItemSpacing = ImVec2(0, 0);  // o espaçamento é todo explícito (SameLine com intervalo, Gap)
  s.ItemInnerSpacing = ImVec2(8, 4);
  s.ScaleAllSizes(scale_factor);
  s.FontScaleDpi = scale_factor;  // o ScaleAllSizes não mexe nas escalas de fonte, mas deixa claro

  ImVec4 *c = s.Colors;
  c[ImGuiCol_Text] = col4(t.fg);
  c[ImGuiCol_TextDisabled] = col4(t.faint);
  c[ImGuiCol_WindowBg] = col4(t.win);
  c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_PopupBg] = col4(t.panel);
  c[ImGuiCol_Border] = col4(t.line_strong);
  c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_FrameBg] = col4(t.panel);
  c[ImGuiCol_FrameBgHovered] = col4(t.panel);
  c[ImGuiCol_FrameBgActive] = col4(t.panel);
  c[ImGuiCol_CheckMark] = col4(t.accent);
  c[ImGuiCol_Button] = col4(t.panel);
  c[ImGuiCol_ButtonHovered] = col4(t.inset);
  c[ImGuiCol_ButtonActive] = col4(t.line);
  c[ImGuiCol_Header] = col4(t.inset);
  c[ImGuiCol_HeaderHovered] = col4(t.inset);
  c[ImGuiCol_HeaderActive] = col4(t.line);
  c[ImGuiCol_Separator] = col4(t.line);
  c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
  c[ImGuiCol_ScrollbarGrab] = col4(t.line_strong);
  c[ImGuiCol_ScrollbarGrabHovered] = col4(t.faint);
  c[ImGuiCol_ScrollbarGrabActive] = col4(t.muted);
  c[ImGuiCol_TextSelectedBg] = col4(with_alpha(t.accent, 0.30f));
  c[ImGuiCol_NavCursor] = col4(t.accent_text);
  c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.03f, 0.04f, 0.07f, 0.62f);
}
