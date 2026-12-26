#include "pad.hpp"

#include <algorithm>
#include <cmath>

bool Pad::init(bool only_virtual) {
  virt = only_virtual;
  SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");  // quem lê é update(): com a leitura da SDL, esperar um evento com um controle ligado vira um laço de 1 ms
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");  // quem cuida do foco também é update(): com a regra da SDL, um botão apertado na troca de janela se perderia
  on = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
  return on;
}

void Pad::close() {
  for (SDL_Gamepad *g : pads) SDL_CloseGamepad(g);
  pads.clear();
  down = hit = held = 0;
  scroll = 0;
  fresh = true;
}

// uma alavanca que liga acima de um ponto e só desliga abaixo de outro: no limite ela não fica ligando e desligando
static bool past(float v, bool was, float lo, float hi) { return v > (was ? lo : hi); }

bool Pad::update(bool focus) {
  if (!on) return false;
  SDL_UpdateGamepads();
  SDL_FlushEvents(SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED);  // a leitura é direta: os eventos só acordariam o laço
  if (!focus) {
    bool was = down != 0 || scroll != 0;
    close();
    return was;
  }
  int n = 0;
  SDL_JoystickID *ids = SDL_GetGamepads(&n);
  for (size_t i = pads.size(); i-- > 0;)
    if (!SDL_GamepadConnected(pads[i])) { SDL_CloseGamepad(pads[i]); pads.erase(pads.begin() + (long)i); }
  for (int i = 0; ids && i < n; i++) {
    if (virt && !SDL_IsJoystickVirtual(ids[i])) continue;
    if (std::any_of(pads.begin(), pads.end(), [&](SDL_Gamepad *g) { return SDL_GetGamepadID(g) == ids[i]; })) continue;
    if (SDL_Gamepad *g = SDL_OpenGamepad(ids[i])) pads.push_back(g);
  }
  SDL_free(ids);

  unsigned now = 0;
  float sc = 0;
  for (SDL_Gamepad *g : pads) {
    static const struct { SDL_GamepadButton b; unsigned m; } map[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_UP, Up}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, Down}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, Left}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, Right},
        {SDL_GAMEPAD_BUTTON_SOUTH, Ok}, {SDL_GAMEPAD_BUTTON_EAST, Back}, {SDL_GAMEPAD_BUTTON_WEST, Third}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, LB},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, RB}, {SDL_GAMEPAD_BUTTON_START, Start}};
    for (auto &m : map) if (SDL_GetGamepadButton(g, m.b)) now |= m.m;
    auto axis = [&](SDL_GamepadAxis a) { return (float)SDL_GetGamepadAxis(g, a) / 32767.0f; };
    if (past(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER), down & LT, 0.3f, 0.5f)) now |= LT;
    if (past(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), down & RT, 0.3f, 0.5f)) now |= RT;
    float x = axis(SDL_GAMEPAD_AXIS_LEFTX), y = axis(SDL_GAMEPAD_AXIS_LEFTY), r = axis(SDL_GAMEPAD_AXIS_RIGHTY);
    if (fabsf(x) > fabsf(y)) {  // uma direção de cada vez: a do eixo mais inclinado
      if (past(fabsf(x), down & (Left | Right), 0.4f, 0.55f)) now |= x < 0 ? Left : Right;
    } else if (past(fabsf(y), down & (Up | Down), 0.4f, 0.55f)) now |= y < 0 ? Up : Down;
    if (fabsf(r) > 0.2f && fabsf(r) > fabsf(sc)) sc = (r < 0 ? -1.0f : 1.0f) * (fabsf(r) - 0.2f) / 0.8f;
  }
  if (fresh) held = now;
  fresh = pads.empty();
  held &= now;
  now &= ~held;
  bool changed = now != down || sc != scroll;
  hit |= now & ~down;
  down = now;
  scroll = sc;
  return changed || down != 0 || scroll != 0;
}
