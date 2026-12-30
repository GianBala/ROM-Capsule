/* Testes de entrada do 3DS: controles, círculo analógico, remapeamento, disposição das telas e toque com o mouse.
 * O menu, as configurações e o reamostrador são comuns aos outros sistemas e têm os testes deles em systems/nds/tests/input_test.c.
 * Inclui o main.c real (para alcançar as funções static) e usa um controle virtual do SDL e eventos simulados. */
#include <stdlib.h>
#include <unistd.h>
#define main app_main
#include "../src/main.c"
#include "../src/gpuload.h"
#undef main

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)
#define CHECKF(cond, ...) do { char m_[300]; snprintf(m_, sizeof m_, __VA_ARGS__); CHECK(cond, m_); } while (0)

typedef struct { int want; } LoopJob;
static int loop_seen[1000];
static void loop_job(void *p, int i) { __atomic_add_fetch(&loop_seen[i], ((LoopJob *)p)->want + 1, __ATOMIC_RELAXED); }

static SDL_Event mbtn(int type, int button, int x, int y) { SDL_Event e; memset(&e, 0, sizeof e); e.type = type; e.button.button = button; e.button.x = x; e.button.y = y; return e; }
static SDL_Event mmove(int x, int y) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEMOTION; e.motion.x = x; e.motion.y = y; return e; }

static Uint32 fecha_janela(Uint32 ms, void *u) {
  (void)u;
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_CLOSE;
  SDL_PushEvent(&e);
  return ms;
}

static void pump(void) {
  SDL_Event e;
  SDL_PumpEvents();
  while (SDL_PollEvent(&e)) {
    /* só o controle virtual: um controle de verdade plugado na máquina não pode entrar no teste */
    if (e.type == SDL_CONTROLLERDEVICEADDED && SDL_JoystickIsVirtual(e.cdevice.which)) pad_add(e.cdevice.which);
    else if (e.type == SDL_CONTROLLERDEVICEREMOVED) pad_remove(e.cdevice.which);
  }
}
static SDL_Joystick *js;
static Settings S;
static uint16_t poll(bool *t) { SDL_JoystickUpdate(); return pad_poll(&S, t); }
static void btn(SDL_GameControllerButton b, int v) { SDL_JoystickSetVirtualButton(js, b, v); }
static void axis(SDL_GameControllerAxis a, int v) { SDL_JoystickSetVirtualAxis(js, a, v); }
static Uint32 fecha_jogo(Uint32 ms, void *u) { (void)u; SDL_Event q; memset(&q, 0, sizeof q); q.type = SDL_QUIT; SDL_PushEvent(&q); return ms; }
/* quantas vezes os eventos que o SDL manda pelo controle virtual abririam o menu (é o que o laço do jogo pergunta) */
static int menu_opens(void) {
  int n = 0;
  SDL_Event e;
  SDL_JoystickUpdate(); SDL_PumpEvents();
  while (SDL_PollEvent(&e)) n += pad_opens_menu(&S, &e);
  return n;
}

static char CFG[64]; /* um arquivo por processo: projetos testados ao mesmo tempo não pisam no arquivo um do outro */

int main(void) {
  SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
  snprintf(CFG, sizeof CFG, "/tmp/" GAME_BIN "_input_test_%d.cfg", (int)getpid());
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER)) { printf("SDL_Init: %s\n", SDL_GetError()); return 2; }
  remove(CFG);

  puts("== controle (mapeamento padrão)");
  settings_defaults(&S);
  int idx = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 15, 0);
  CHECK(idx >= 0, "controle virtual criado");
  pump();
  CHECK(pad_at(0) != NULL, "evento ADDED abriu o controle");
  pad_add(idx);
  CHECK(pad_count() == 1, "ADDED repetido não duplica o controle");
  js = SDL_GameControllerGetJoystick(pad_at(0));
  bool t;
  CHECK(poll(&t) == 0 && !t, "nada apertado = máscara 0, sem turbo");
  btn(SDL_CONTROLLER_BUTTON_B, 1);          CHECK(poll(&t) == KEY_A, "botão da direita = A do 3DS"); btn(SDL_CONTROLLER_BUTTON_B, 0);
  btn(SDL_CONTROLLER_BUTTON_A, 1);          CHECK(poll(&t) == KEY_B, "botão de baixo = B do 3DS"); btn(SDL_CONTROLLER_BUTTON_A, 0);
  btn(SDL_CONTROLLER_BUTTON_Y, 1);          CHECK(poll(&t) == KEY_X, "botão de cima = X do 3DS"); btn(SDL_CONTROLLER_BUTTON_Y, 0);
  btn(SDL_CONTROLLER_BUTTON_X, 1);          CHECK(poll(&t) == KEY_Y, "botão da esquerda = Y do 3DS"); btn(SDL_CONTROLLER_BUTTON_X, 0);
  btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 1);  CHECK(poll(&t) == KEY_L, "LB = L do 3DS"); btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 0);
  btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 1); CHECK(poll(&t) == KEY_R, "RB = R do 3DS"); btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 0);
  btn(SDL_CONTROLLER_BUTTON_START, 1);      CHECK(poll(&t) == KEY_START, "Start = Start"); btn(SDL_CONTROLLER_BUTTON_START, 0);
  btn(SDL_CONTROLLER_BUTTON_BACK, 1);       CHECK(poll(&t) == KEY_SELECT, "Back = Select do 3DS (não abre o menu)"); btn(SDL_CONTROLLER_BUTTON_BACK, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 1);    CHECK(poll(&t) == KEY_UP, "d-pad cima"); btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN, 1);  CHECK(poll(&t) == KEY_DOWN, "d-pad baixo"); btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT, 1);  CHECK(poll(&t) == KEY_LEFT, "d-pad esquerda"); btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1); CHECK(poll(&t) == KEY_RIGHT, "d-pad direita"); btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0);
  btn(SDL_CONTROLLER_BUTTON_B, 1); btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 1);
  CHECK(poll(&t) == (KEY_A | KEY_UP), "vários botões ao mesmo tempo"); btn(SDL_CONTROLLER_BUTTON_B, 0); btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 0);
  axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32767); poll(&t); CHECK(t, "gatilho direito = turbo");
  axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768); poll(&t); CHECK(!t, "soltar o gatilho desliga o turbo");

  puts("== círculo analógico");
  {
    int16_t cx = 99, cy = 99;
    circle_pad(0, &cx, &cy);
    CHECK(cx == 0 && cy == 0, "analógico parado: círculo no centro");
    axis(SDL_CONTROLLER_AXIS_LEFTX, 32767); pump(); SDL_JoystickUpdate();
    circle_pad(0, &cx, &cy);
    CHECK(cx == 156 && cy == 0, "analógico todo para a direita = +156 (o máximo do círculo)");
    axis(SDL_CONTROLLER_AXIS_LEFTX, -32768); SDL_JoystickUpdate();
    circle_pad(0, &cx, &cy);
    CHECK(cx == -156, "analógico todo para a esquerda não passa de -156");
    axis(SDL_CONTROLLER_AXIS_LEFTX, 0);
    axis(SDL_CONTROLLER_AXIS_LEFTY, -32768); SDL_JoystickUpdate();
    circle_pad(0, &cx, &cy);
    CHECK(cx == 0 && cy == 156, "analógico para cima: y positivo (o eixo do SDL é invertido)");
    axis(SDL_CONTROLLER_AXIS_LEFTY, 32767); SDL_JoystickUpdate();
    circle_pad(0, &cx, &cy);
    CHECK(cy == -156, "analógico para baixo: y negativo");
    axis(SDL_CONTROLLER_AXIS_LEFTY, 3000); SDL_JoystickUpdate();
    circle_pad(0, &cx, &cy);
    CHECK(cx == 0 && cy == 0, "dentro da zona morta é ignorado");
    axis(SDL_CONTROLLER_AXIS_LEFTY, 16384); SDL_JoystickUpdate();
    circle_pad(0, &cx, &cy);
    CHECK(cy < 0 && cy > -156, "inclinação parcial dá valor proporcional");
    axis(SDL_CONTROLLER_AXIS_LEFTY, 0); SDL_JoystickUpdate();
    circle_pad(KEY_CPAD_RIGHT, &cx, &cy);
    CHECK(cx == 156 && cy == 0, "tecla de inclinação: totalmente à direita");
    circle_pad(KEY_CPAD_LEFT | KEY_CPAD_UP, &cx, &cy);
    CHECK(cx == -156 && cy == 156, "duas teclas: diagonal");
    circle_pad(KEY_CPAD_DOWN, &cx, &cy);
    CHECK(cx == 0 && cy == -156, "tecla para baixo");
    axis(SDL_CONTROLLER_AXIS_LEFTX, 32767); SDL_JoystickUpdate();
    circle_pad(KEY_CPAD_LEFT, &cx, &cy);
    CHECK(cx == -156, "a tecla soma por cima do analógico");
    axis(SDL_CONTROLLER_AXIS_LEFTX, 0); SDL_JoystickUpdate();
    /* o analógico não vira botão do direcional no 3DS: o direcional e o círculo são entradas separadas */
    axis(SDL_CONTROLLER_AXIS_LEFTX, 32767);
    CHECK((poll(&t) & (KEY_RIGHT | KEY_LEFT | KEY_UP | KEY_DOWN)) == 0, "analógico não aperta o direcional");
    axis(SDL_CONTROLLER_AXIS_LEFTX, 0);
  }

  puts("== configurações: remapear");
  {
    Settings s;
    settings_defaults(&s);
    CHECK(!bind_key(&s, ACT_A, SDL_SCANCODE_ESCAPE), "Esc é reservado (abre o menu)");
    CHECK(!bind_key(&s, ACT_A, SDL_SCANCODE_F11), "F11 é reservado (tela cheia)");
    CHECK(bind_key(&s, ACT_A, SDL_SCANCODE_P) && s.key[ACT_A] == SDL_SCANCODE_P, "remapear A para P");
    CHECK(bind_key(&s, ACT_A, SDL_SCANCODE_X) && s.key[ACT_A] == SDL_SCANCODE_X && s.key[ACT_B] == SDL_SCANCODE_P, "tecla já usada: A e B trocam");
    CHECK(key_action(&s, SDL_SCANCODE_X) == ACT_A, "key_action segue o novo mapeamento");
    CHECK(button_by_name("a") == KEY_A && button_by_name("start") == KEY_START && button_by_name("l") == KEY_L, "--press: nomes dos botões do 3DS");
    CHECK(button_by_name("cpad_up") == KEY_CPAD_UP && button_by_name("cpad_left") == KEY_CPAD_LEFT, "--press: inclinação do círculo analógico");
    CHECK(button_by_name("zl") == 0, "o 3DS antigo não tem ZL");
    CHECK(ACT_MASK[ACT_A] == KEY_A && ACT_MASK[ACT_TURBO] == 0, "máscara de cada ação");
  }
  puts("== o R3 abre o menu e não chega ao jogo");
  menu_opens(); /* esvazia a fila */
  btn(SDL_CONTROLLER_BUTTON_RIGHTSTICK, 1); CHECK(poll(&t) == 0 && !t && menu_opens() == 1, "R3: abre o menu uma vez e não aperta nada no aparelho");
  CHECK(menu_opens() == 0, "...segurar não abre de novo");
  btn(SDL_CONTROLLER_BUTTON_RIGHTSTICK, 0); CHECK(menu_opens() == 0, "...nem soltar");
  for (int b = 0; b < SDL_CONTROLLER_BUTTON_MISC1; b++) { if (b != SDL_CONTROLLER_BUTTON_RIGHTSTICK) btn((SDL_GameControllerButton)b, 1); }
  CHECK(menu_opens() == 0, "nenhum outro botão abre o menu, nem todos juntos");
  for (int b = 0; b < SDL_CONTROLLER_BUTTON_MISC1; b++) btn((SDL_GameControllerButton)b, 0);
  bind_pad(&S, ACT_MENU, PAD_LTRIG);
  int abriu = 0;
  for (int v = -32768; v < 32767; v += 4096) { axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, v); abriu += menu_opens(); }
  CHECK(abriu == 1 && poll(&t) == 0 && !t, "no gatilho esquerdo: apertar devagar abre uma vez só");
  axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768); menu_opens();
  settings_defaults(&S);

  puts("== remapeamento vale no controle de verdade");
  settings_defaults(&S);
  bind_pad(&S, ACT_A, SDL_CONTROLLER_BUTTON_X);
  btn(SDL_CONTROLLER_BUTTON_X, 1); CHECK(poll(&t) == KEY_A, "X agora é o A do 3DS"); btn(SDL_CONTROLLER_BUTTON_X, 0);
  btn(SDL_CONTROLLER_BUTTON_B, 1); CHECK(poll(&t) == KEY_Y, "o botão antigo passa a fazer o Y (as duas ações trocaram)"); btn(SDL_CONTROLLER_BUTTON_B, 0);
  settings_defaults(&S);

  puts("== linha de comando: --speed");
  {
    Settings v;
    settings_defaults(&v);
    CHECK(!g_speed_cli_on && speed_factor(&v, false) == 1.0 && speed_factor(&v, true) == 2.0, "sem --speed: 1x sem turbo e o turbo escolhido com ele");
    CHECK(parse_speed_arg("2.5") && g_speed_cli_on && speed_factor(&v, false) == 2.5 && speed_factor(&v, true) == 2.5, "--speed 2.5: sempre a 2,5x, com ou sem o turbo");
    CHECK(parse_speed_arg("max") && isinf(speed_factor(&v, false)), "--speed max: o mais rápido possível");
    g_speed_cli_on = false;
    CHECK(!parse_speed_arg("abc") && !parse_speed_arg("0.01") && !parse_speed_arg("5000") && !parse_speed_arg("2x") && !parse_speed_arg("") && !g_speed_cli_on,
          "valores inválidos (texto, fora de 0,05 a 1000, lixo no fim) são recusados e não ligam nada");
    CHECK(parse_speed_arg("0.05") && g_speed_cli == 0.05 && parse_speed_arg("1000") && g_speed_cli == 1000, "os limites 0,05 e 1000 valem");
    g_speed_cli_on = false;
  }

  puts("== disposição das telas");
  {
    ScreenRects r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 800, 960);
    CHECK(r.top.x == 0 && r.top.y == 0 && r.top.w == 800 && r.top.h == 480, "vertical 800x960: tela de cima em 2x");
    CHECK(r.bot.x == 80 && r.bot.y == 480 && r.bot.w == 640 && r.bot.h == 480, "vertical: tela de baixo centralizada logo abaixo, também em 2x");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 1000, 1100);
    CHECK(r.top.w == 800 && r.top.x == 100 && r.top.y == 70 && r.bot.y == 70 + 480, "vertical 1000x1100: escala inteira 2x, bloco centralizado");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 100, 100);
    CHECK(r.top.w == 400 && r.bot.w == 320 && r.bot.h == 240, "janela menor que o mínimo: nunca abaixo de 1x");
    for (int lay = 0; lay < 2; lay++) {
      int lo = lay == 0 ? LAYOUT_VERTICAL : LAYOUT_HORIZONTAL, mw, mh;
      layout_min_window(lo, false, &mw, &mh);
      r = layout_compute(lo, SCALE_INTEGER, false, mw, mh);
      bool inside = r.top.x >= 0 && r.top.y >= 0 && r.top.x + r.top.w <= mw && r.top.y + r.top.h <= mh && r.bot.x >= 0 && r.bot.y >= 0 && r.bot.x + r.bot.w <= mw && r.bot.y + r.bot.h <= mh;
      CHECK(inside && mw >= 400 && mh >= 360, lay == 0 ? "vertical: na menor janela permitida as duas telas cabem inteiras e o menu também" : "lado a lado: na menor janela permitida as duas telas cabem inteiras e o menu também");
    }
    r = layout_compute(LAYOUT_HORIZONTAL, SCALE_INTEGER, false, 1440, 480);
    CHECK(r.top.x == 0 && r.top.w == 800 && r.bot.x == 800 && r.bot.y == 0 && r.bot.w == 640, "lado a lado 1440x480: cima à esquerda, baixo à direita, 2x");
    r = layout_compute(LAYOUT_HORIZONTAL, SCALE_INTEGER, false, 1000, 700);
    CHECK(r.top.w == 400 && r.top.y == (700 - 240) / 2 && r.bot.x == r.top.x + 400, "lado a lado 1000x700: 1x (a largura limita), centralizado na vertical");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_FILL, false, 600, 1000);
    CHECK(r.top.w == 600 && r.top.h == 360 && r.bot.y == r.top.y + 360 && r.bot.w == 480, "filtro suave: preenche a janela com escala fracionária (1.5x)");
    int lw, lh;
    layout_logical(LAYOUT_VERTICAL, false, &lw, &lh);
    CHECK(lw == 400 && lh == 480, "tamanho lógico vertical");
    layout_logical(LAYOUT_HORIZONTAL, false, &lw, &lh);
    CHECK(lw == 720 && lh == 240, "tamanho lógico lado a lado");
  }

  puts("== toque com o mouse");
  {
    ScreenRects r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 800, 960);
    int tx = -1, ty = -1;
    CHECK(layout_touch(&r.bot, 400, 480 + 240, false, &tx, &ty) && tx == 160 && ty == 120, "meio da tela de baixo = (160,120)");
    CHECK(layout_touch(&r.bot, 80, 480, false, &tx, &ty) && tx == 0 && ty == 0, "canto superior esquerdo = (0,0)");
    CHECK(layout_touch(&r.bot, 719, 959, false, &tx, &ty) && tx == 319 && ty == 239, "canto inferior direito = (319,239)");
    CHECK(layout_touch(&r.bot, 82, 483, false, &tx, &ty) && tx == 1 && ty == 1, "2x: dois pixels da janela por pixel do 3DS");
    tx = ty = 7;
    CHECK(!layout_touch(&r.bot, 400, 100, false, &tx, &ty) && tx == 7 && ty == 7, "clique na tela de cima não é toque e não mexe nas coordenadas");
    CHECK(!layout_touch(&r.bot, 40, 600, false, &tx, &ty), "as faixas ao lado da tela de baixo (a tela de cima é mais larga) não tocam");
    CHECK(!layout_touch(&r.bot, 400, 479, false, &tx, &ty), "uma linha acima da tela de baixo está fora");
    CHECK(!layout_touch(&r.bot, 720, 600, false, &tx, &ty) && !layout_touch(&r.bot, 400, 960, false, &tx, &ty), "à direita e abaixo da tela está fora");
    CHECK(!layout_touch(&r.bot, 300, 100, true, &tx, &ty) && tx == 110 && ty == 0, "arrastando para cima da tela: prende na borda de cima");
    CHECK(!layout_touch(&r.bot, -50, 700, true, &tx, &ty) && tx == 0 && ty == 110, "arrastando para fora pela esquerda: prende em x=0");
    CHECK(!layout_touch(&r.bot, 900, 900, true, &tx, &ty) && tx == 319 && ty == 210, "arrastando além da borda direita: prende em x=319");
    CHECK(!layout_touch(&r.bot, 900, 2000, true, &tx, &ty) && tx == 319 && ty == 239, "arrastando além do canto inferior direito: (319,239)");
    r = layout_compute(LAYOUT_HORIZONTAL, SCALE_INTEGER, false, 1440, 480);
    CHECK(layout_touch(&r.bot, 800 + 320, 240, false, &tx, &ty) && tx == 160 && ty == 120, "lado a lado: o toque é a tela da direita");
    CHECK(!layout_touch(&r.bot, 400, 240, false, &tx, &ty), "lado a lado: a tela da esquerda não é de toque");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_FILL, false, 600, 1000);
    CHECK(layout_touch(&r.bot, r.bot.x + r.bot.w - 1, r.bot.y + r.bot.h - 1, false, &tx, &ty) && tx == 319 && ty == 239, "escala fracionária: o último pixel da tela é (319,239)");
    bool mono = true;
    int prev = -1;
    for (int x = r.bot.x; x < r.bot.x + r.bot.w; x++) { int a, b; layout_touch(&r.bot, x, r.bot.y + 10, false, &a, &b); if (a < prev || a < 0 || a > 319) mono = false; prev = a; }
    CHECK(mono, "a conversão é monotônica e fica em 0..319");
  }

  puts("== --grupo I/N");
  {
    int gi = 7, gn = 7;
    CHECK(parse_group_arg("1/2", &gi, &gn) && gi == 0 && gn == 2 && parse_group_arg("4/4", &gi, &gn) && gi == 3 && gn == 4, "a janela conta de 1 a N, e aqui de 0");
    CHECK(!parse_group_arg("0/2", &gi, &gn) && !parse_group_arg("3/2", &gi, &gn) && !parse_group_arg("1/1", &gi, &gn) && !parse_group_arg("1/5", &gi, &gn) && !parse_group_arg("2", &gi, &gn) && !parse_group_arg("1/2x", &gi, &gn) && gi == 3 && gn == 4, "o que não vale não muda nada");
  }

  puts("== caneta (mouse) do 3DS");
  {
    ScreenRects r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 800, 960);
    Pen pen = {false, false, 0, 0};
    SDL_Event e = mmove(300, 500);
    pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down, "mover o mouse sem apertar não toca");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 200, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down, "apertar sobre a tela de cima não toca");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 400, 720); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.held && pen.x == 160 && pen.y == 120, "o botão direito prende a caneta no lugar");
    e = mmove(500, 820); pen_event(&pen, &e, &r.bot, 1, 1);
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 500, 820); pen_event(&pen, &e, &r.bot, 1, 1);
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 500, 820); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 160 && pen.y == 120, "presa, não acompanha o mouse nem solta com ele");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 200, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.held, "clicar fora da tela de toque não a solta");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 410, 730); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down && !pen.held, "outro clique do direito a solta");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_MIDDLE, 400, 720); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down, "os outros botões não são a caneta");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 410, 730); pen_event(&pen, &e, &r.bot, 1, 1);
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 420, 740); pen_event(&pen, &e, &r.bot, 1, 1);
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 420, 740); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down && !pen.held, "o esquerdo toma a caneta presa de volta e a solta");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 400, 720); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 160 && pen.y == 120, "esquerdo apertado no meio da tela de baixo: toque em (160,120)");
    e = mmove(500, 720 + 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 210 && pen.y == 170, "arrastar acompanha o mouse");
    e = mmove(2000, 2000); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 319 && pen.y == 239, "arrastar para fora da tela prende na borda e segue tocando");
    e = mmove(100, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.y == 0, "arrastar por cima da tela de cima também prende (y = 0)");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 100, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down, "soltar o botão direito não solta a caneta");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 100, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down, "soltar o esquerdo levanta a caneta");
    int px = pen.x;
    e = mmove(300, 600); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down && pen.x == px, "depois de soltar, mover não faz nada");
    /* tela de alta densidade: o SDL dá posições em pontos e o renderizador trabalha em pixels (2x aqui) */
    ScreenRects r2 = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 1600, 1920);
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 400, 720); pen_event(&pen, &e, &r2.bot, 2, 2);
    CHECK(pen.down && pen.x == 160 && pen.y == 120, "janela com escala 2x de pixels por ponto: o mesmo clique dá o mesmo toque");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 0, 0); pen_event(&pen, &e, &r2.bot, 2, 2);
  }

  puts("== controle desconectado com botão apertado");
  settings_defaults(&S);
  btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 1);
  CHECK(poll(&t) == KEY_UP, "botão apertado antes de desconectar");
  SDL_JoystickDetachVirtual(idx);
  pump();
  CHECK(pad_count() == 0, "evento REMOVED fechou o controle");
  CHECK(pad_poll(&S, &t) == 0 && !t, "sem controle: nada fica preso apertado");
  {
    int16_t cx = 5, cy = 5;
    circle_pad(0, &cx, &cy);
    CHECK(cx == 0 && cy == 0, "sem controle: o círculo volta ao centro");
  }

  puts("== alta resolução: a imagem que a placa atrasa");
  {
    /* `fresh` por `cut` quadros e depois não: quantas vezes seguidas a janela repete a imagem antes de o jogo esperar pela placa */
    struct { int cut, want; const char *msg; } T[] = {
      {0, HR_LATE_MAX, "cena já conhecida: duas repetições, e depois a placa é esperada (e a resolução desce)"},
      {17, HR_LATE_NEW, "a cena deixa de ser nova no meio do atraso: a tolerância continua até a imagem chegar"},
      {1000, HR_LATE_NEW, "cena nova que não acaba: há um limite"},
    };
    for (int i = 0; i < 3; i++) {
      HrLate l = {0};
      while (l.n < 1000 && hires_may_repeat(&l, l.n < T[i].cut)) l.n++;
      CHECK(l.n == T[i].want, T[i].msg);
    }
    HrLate l = {0};
    hires_may_repeat(&l, true); /* a imagem chegou a tempo: nada a repetir */
    int k = 0;
    while (k < 1000 && hires_may_repeat(&l, false)) l.n = ++k;
    CHECK(k == HR_LATE_MAX, "a tolerância da cena nova não passa para o atraso seguinte");
    const HrLate on_time[2] = {{0}}, one[2] = {{HR_LATE_MAX - 1, true}, {HR_LATE_MAX - 1, true}}, top[2] = {{HR_LATE_MAX, true}}, bottom[2] = {{0}, {HR_LATE_MAX, true}};
    CHECK(hires_behind(true, on_time), "cena nova: o jogo esperou demais pela imagem, e a resolução cai");
    CHECK(hires_behind(false, top) && hires_behind(false, bottom), "cena nova: sem espera, mas com a imagem repetida em qualquer das telas, a resolução também cai");
    CHECK(!hires_behind(false, on_time) && !hires_behind(false, one), "cena nova: um atraso só não derruba a resolução");
  }

  puts("== o laço paralelo da GPU");
  {
    /* milhares de trabalhos seguidos, com pausas mais longas que a espera acordada: cada índice roda uma vez só, e pool_for só volta com todos terminados */
    static N3DS m;
    setenv("PN_THREADS", "6", 1);
    pool_start(&m, false);
    int errados = 0;
    unsigned s = 7;
    for (int t = 0; t < 20000; t++) {
      s = s * 1103515245u + 12345u;
      int k = (int)(s >> 16) % (t % 50 ? 12 : 1000);
      LoopJob j = {.want = t};
      memset(loop_seen, 0, sizeof loop_seen);
      pool_for(loop_job, &j, k);
      int uma = 0;
      for (int i = 0; i < 1000; i++) uma += loop_seen[i] == (i < k ? t + 1 : 0);
      errados += uma != 1000;
      if (t % 997 == 0) SDL_Delay(2);
    }
    CHECK(pool_n == 6 && errados == 0, "20 mil trabalhos: cada índice roda uma vez, com os dados do trabalho dele");
    pool_stop(&m);
    CHECK(pool_asleep == 0, "as threads terminam");
    unsetenv("PN_THREADS");
  }

  puts("== alta resolução: o que a placa aguenta");
  {
    /* uma placa de verdade: 0,7 ns por pixel com o programa próprio e 20 com o geral (a Intel integrada) */
    #define COST(p, s) (((p).own * 0.7 + (p).gen * 20) * (s) * (s) / 1e6)
    GpuLoad l = {0};
    const GpuPx cena = {0, 1.6e6}, pronta = {1.6e6, 0}, mista = {0.6e6, 1e6}, pouca = {0, 5000};
    CHECK(gpuload_cost(&l, cena, 6) == 0 && gpuload_fit(&l, cena, 2, 6, GPULOAD_FIT) == 6, "sem nenhuma medida nada é barrado");
    gpuload_add(&l, 1, 6, pouca, 50);
    CHECK(l.gen == 0, "uma fila pequena demais não serve de medida");
    gpuload_add(&l, 2, 6, (GpuPx){172e3, 0}, COST(((GpuPx){172e3, 0}), 6));
    gpuload_add(&l, 3, 4, mista, COST(mista, 4));
    CHECKF(fabs(l.own - 0.7) < 0.01 && fabs(l.gen - 20) < 0.01, "uma fila mista: o que passa do programa próprio é do geral (%.2f e %.2f ns)", l.own, l.gen);
    for (int i = 4; i < 30; i++) gpuload_add(&l, (uint64_t)i, 2, (GpuPx){0, 25e3}, 5 * COST(((GpuPx){0, 25e3}), 2));
    CHECKF(l.gen < 40, "as filas pequenas, caras por pixel, quase não mudam a medida (%.1f ns)", l.gen);
    l = (GpuLoad){.own = 0.7, .gen = 20};
    CHECK(fabs(gpuload_cost(&l, cena, 4) - 512) < 1, "o custo cresce com o quadrado da escala");
    CHECK(gpuload_cost(&l, cena, 2) > GPULOAD_HEAVY && gpuload_fit(&l, cena, 2, 4, GPULOAD_FIT) == 2, "a cena nova não cabe nem na menor escala: fica a imagem do aparelho");
    CHECK(gpuload_fit(&l, pronta, 2, 6, GPULOAD_FIT) == 4, "com os programas prontos a mesma cena cabe em 4x, e não em 6x");
    const GpuLoad rtx = {.own = 0.05, .gen = 0.8};
    CHECK(gpuload_cost(&rtx, cena, 6) < GPULOAD_FIRST && gpuload_fit(&rtx, cena, 2, 4, GPULOAD_FIT) == 4, "uma placa rápida desenha a cena nova inteira, na escala de sempre");

    /* em andamento: uma cena a cada dois quadros */
    const double T = 16.7;
    l = (GpuLoad){0};
    for (int i = 0; i < 8; i += 2) gpuload_add(&l, 100 + (uint64_t)i, 6, pronta, 50);
    CHECK(gpuload_hold(&l, 6, 2, T) == 6, "a média espera 8 quadros");
    gpuload_add(&l, 108, 6, pronta, 50);
    CHECKF(fabs(gpuload_now(&l) - 25) < 0.01 && gpuload_hold(&l, 6, 2, T) == 4, "50 ms a cada dois quadros não cabem: 6x cai para 4x (%.1f ms por quadro)", gpuload_now(&l));
    CHECK(gpuload_hold(&l, 4, 2, T) == 4, "a medida de uma escala não vale para outra");
    for (int i = 110; i < 160; i += 2) gpuload_add(&l, (uint64_t)i, 6, pronta, 26);
    CHECKF(gpuload_hold(&l, 6, 2, T) == 6 && !gpuload_room(&l, 6, T), "13 ms por quadro cabem, mas um degrau acima não (%.1f)", gpuload_now(&l));
    for (int i = 160; i < 200; i += 2) gpuload_add(&l, (uint64_t)i, 6, pronta, 10);
    CHECK(gpuload_room(&l, 6, T), "com 5 ms por quadro há lugar para subir");
    GpuLoad e = l;
    gpuload_add(&e, 199, 6, pronta, 900);
    CHECK(gpuload_hold(&e, 6, 2, T) == 6, "um engasgo só não derruba a resolução");
    gpuload_add(&l, 200, 2, pronta, 4000);
    for (int i = 201; i < 220; i++) gpuload_add(&l, (uint64_t)i, 2, pronta, 4000);
    CHECK(gpuload_hold(&l, 2, 2, T) == 2 && gpuload_hold(&l, 3, 2, T) == 3, "não passa do mínimo");
    gpuload_add(&l, 5000, 2, pronta, 1);
    CHECK(gpuload_now(&l) == 0, "depois de uma pausa a média começa de novo");
    #undef COST
  }

  puts("== alta resolução: a borda das texturas nos desenhos 2D");
  {
    /* posição e coordenada (em texels) dos três vértices; a faixa que a leitura pode usar, ou `any` = 0 se não há limite */
    enum { INF = 1000000 };
    static const struct { float x[3], y[3], u[3], v[3]; int w, h, ws, wt; bool any; float r[4]; const char *msg; } T[] = {
      {{72, 56, 72}, {136, 136, 264}, {128, 128, 0}, {16, 0, 16}, 32, 16, 3, 2, true, {56.5f, -INF, 71.5f, INF}, "o lado de cima do balão (Alpha Sapphire): só o eixo que se repete é limitado"},
      {{56, 56, 72}, {136, 264, 264}, {128, 0, 0}, {0, 0, 16}, 32, 16, 3, 2, true, {56.5f, -INF, 71.5f, INF}, "a outra metade do retângulo tem a mesma faixa"},
      {{72, 56, 72}, {264, 264, 280}, {16, 16, 0}, {16, 0, 16}, 16, 16, 0, 0, false, {0}, "o canto do balão: com a borda repetida nada é limitado"},
      {{72, 56, 72}, {136, 136, 264}, {128, 128, 0}, {16, 0, 16}, 32, 16, 2, 1, true, {56.5f, 136.5f, 71.5f, 263.5f}, "imagem que se repete e cor de fora: os dois eixos"},
      {{20, 10, 20}, {0, 0, 8}, {9, 9, 1}, {12, 2, 12}, 16, 16, 2, 2, false, {0}, "um pedaço de dentro da imagem (letra): sem limite"},
      {{20, 10, 20}, {0, 0, 8}, {9, 9, 1}, {16, 6, 16}, 16, 16, 2, 2, true, {-INF, -INF, 19.5f, INF}, "só o lado que chega à borda da imagem"},
      {{20.3f, 10.3f, 20.3f}, {0, 0, 8}, {9, 9, 1}, {16, 0, 16}, 16, 16, 2, 2, true, {10.5f, -INF, 19.8f, INF}, "fora do pixel inteiro: o que o aparelho lê continua valendo (à esquerda)"},
      {{20.7f, 10.7f, 20.7f}, {0, 0, 8}, {9, 9, 1}, {16, 0, 16}, 16, 16, 2, 2, true, {11.2f, -INF, 20.5f, INF}, "fora do pixel inteiro: o mesmo à direita"},
      {{72, 60, 76}, {136, 140, 264}, {128, 128, 0}, {16, 0, 16}, 32, 16, 2, 2, false, {0}, "um desenho girado não é um retângulo"},
      {{72, 72, 72}, {136, 136, 264}, {128, 128, 0}, {16, 0, 16}, 32, 16, 2, 2, false, {0}, "um desenho sem área"},
      {{72, 56, 72}, {136, 136, 264}, {128, 128, 0}, {16, 16, 16}, 32, 16, 0, 2, false, {0}, "uma cor só ao longo do lado: nada a limitar"},
      {{20, 10, 20}, {0, 0, 8}, {9, 9, 1}, {16, 0, 10}, 16, 16, 2, 2, false, {0}, "imagem inclinada no retângulo: a borda dela não acompanha o lado"},
    };
    static RState s;
    static uint32_t pix[4];
    for (size_t i = 0; i < sizeof T / sizeof *T; i++) for (int turn = 0; turn < 3; turn++) for (int unit = 0; unit < 3; unit++) {
      Tri t;
      memset(&t, 0, sizeof t); memset(&s, 0, sizeof s);
      int at = unit == 0 ? A_T0 : unit == 1 ? A_T1 : A_T2;
      s.tex_used = (uint8_t)(1 << unit); s.coord2 = 2;
      s.tex[unit] = (RTex){.pix = {pix}, .w = T[i].w, .h = T[i].h, .ws = T[i].ws, .wt = T[i].wt, .mag = true, .min = true};
      float y[3];
      for (int k = 0; k < 3; k++) { /* o ângulo reto em qualquer um dos três vértices */
        int o = (k + turn) % 3;
        float a[2] = {T[i].u[o] / (float)T[i].w, T[i].v[o] / (float)T[i].h};
        t.fx[k] = T[i].x[o]; y[k] = T[i].y[o];
        for (int c = 0; c < 2; c++) { if (!k) t.a0[at + c] = a[c]; else (k == 1 ? t.d1 : t.d2)[at + c] = a[c] - t.a0[at + c]; }
      }
      float r[4];
      bool any = hires_edges(&t, &s, y, r), ok = any == T[i].any;
      for (int k = 0; ok && any && k < 4; k++) ok = SDL_fabsf(r[k] - T[i].r[k]) < 1e-3f;
      if (!ok) printf("  turno %d unidade %d: %d [%g %g %g %g]\n", turn, unit, any, r[0], r[1], r[2], r[3]);
      if (!ok || (turn == 2 && unit == 2)) CHECK(ok, T[i].msg);
      if (!any || !ok) continue;
      bool clean = true;
      t.persp = true; clean &= !hires_edges(&t, &s, y, r); t.persp = false; /* 3D */
      s.tex[unit].mag = s.tex[unit].min = false; clean &= !hires_edges(&t, &s, y, r); s.tex[unit].mag = true; /* sem filtro não há mistura */
      s.tex[unit].type = 1; clean &= !hires_edges(&t, &s, y, r); s.tex[unit].type = 0;
      s.tex_used = 0; clean &= !hires_edges(&t, &s, y, r);
      if (!clean || (turn == 2 && unit == 2 && !i)) CHECK(clean, "3D, textura sem filtro, de outro tipo ou que ninguém lê: sem limite");
    }
    /* a unidade 2 com a coordenada da 1 */
    memset(&s, 0, sizeof s);
    s.tex_used = 4; s.coord2 = 1; s.tex[2] = (RTex){.pix = {pix}, .w = 16, .h = 16, .ws = 2, .wt = 2, .mag = true};
    Tri t = {.fx = {20, 10, 20}};
    const float y[3] = {0, 0, 8};
    t.a0[A_T1 + 1] = 1; t.d1[A_T1 + 1] = -1; t.d2[A_T1] = 0.4f;
    float r[4];
    CHECK(hires_edges(&t, &s, y, r) && r[0] == 10.5f && r[2] == 19.5f, "a unidade 2 pode usar a coordenada da unidade 1");

    memset(&s, 0, sizeof s);
    for (int i = 0; i < 6; i++) { s.tev_skip[i] = true; s.tev[i].as[0] = 3; }
    s.tev_skip[1] = false; s.tev[1].as[0] = 15; s.tev[1].as[2] = 4;
    s.blend = true; s.bf[0] = 6;
    for (int i = 0; i < 3; i++) s.tex[i] = (RTex){.w = 32, .h = 32, .mag = true, .min = true};
    CHECK(hires_weighted(&s, 1), "a cor pesa pela opacidade no desenho transparente (o fio cinza dos botões do Alpha Sapphire)");
    CHECK(!hires_weighted(&s, 0) && !hires_weighted(&s, 2), "a opacidade de uma textura que o desenho não usa não pesa");
    s.blend = false; CHECK(!hires_weighted(&s, 1), "desenho opaco: a cor da textura fica como está"); s.blend = true;
    s.bf[0] = 1; CHECK(!hires_weighted(&s, 1), "mistura que não usa a opacidade: idem"); s.bf[0] = 6;
    s.tex[1].lmax = 1; CHECK(!hires_weighted(&s, 1), "textura com vários níveis: idem"); s.tex[1].lmax = 0;
    s.tex[1].type = 3; CHECK(!hires_weighted(&s, 1), "projeção: idem"); s.tex[1].type = 0;
    s.tex[1].mag = false; CHECK(!hires_weighted(&s, 1), "sem filtro na ampliação: idem"); s.tex[1].mag = true;
    s.tex[1].min = false; CHECK(!hires_weighted(&s, 1), "sem filtro na redução: idem");
  }
  {
    RState s; float d[6];
    memset(&s, 0, sizeof s);
    s.tex_used = 7; s.coord2 = 2;
    for (int u = 0; u < 3; u++) { s.tex[u].w = 128; s.tex[u].h = 512; }
    s.tex[0].mag = true; s.tex[1].type = 3;
    hires_nudge(&s, d);
    CHECK(!d[0] && !d[1] && !d[2] && !d[3], "com filtro, ou projetada, a textura é lida onde o jogo pediu");
    float u = -1.0f + d[4], v = 0.125f + d[5];
    bool same = true;
    for (int i = -3; i <= 3; i++) { float e = (float)i * 2.4e-7f; same &= floorf((u + e) * 128) == -128 && floorf((v + e) * 512) == 64; }
    CHECK(same && d[4] * 128 < 0.02f && d[5] * 512 < 0.02f, "sem filtro e bem na divisa de dois texels, um erro na última casa não troca o texel (o chuvisco das pedras de Poni)");
    s.coord2 = 1; hires_nudge(&s, d);
    CHECK(d[2] > 0 && d[3] > 0 && !d[4] && !d[5], "a unidade 2 pode usar a coordenada da unidade 1");
    s.tex_used = 3; hires_nudge(&s, d);
    CHECK(!d[2] && !d[3] && !d[4], "a textura que ninguém lê não conta");
    CHECK(hires_reach(239.5f, 0, 239) == 240 && hires_reach(239.9f, 0, 239) == 240 && hires_reach(0.5f, 0, 239) == 0 && hires_reach(8.1f, 8, 20) == 8, "a figura que pinta o último pixel vai até a beira da tela (a linha preta da tela de apelido)");
    CHECK(hires_reach(239.4f, 0, 239) == 239.4f && hires_reach(0.6f, 0, 239) == 0.6f && hires_reach(240.5f, 0, 239) == 240.5f && hires_reach(-0.2f, 0, 239) == -0.2f && hires_reach(100.7f, 0, 239) == 100.7f, "a que não o pinta, a que passa da tela e a que está longe da beira ficam no lugar");
  }

  puts("== janela: sem aceleração de vídeo, sem som, --scale absurdo");
  CHECK(scale_arg("3") == 3 && scale_arg("0") == 0 && scale_arg("-3") == 0 && scale_arg("abc") == 0, "--scale: número normal passa; negativo e texto viram 0");
  CHECK(scale_arg("2000000000") == MAX_SCALE, "--scale: um número absurdo é limitado");
  /* o driver de vídeo dummy só tem o renderizador de software, e um driver de áudio que não existe faz o SDL_Init de áudio falhar: o jogo tem de abrir assim mesmo */
  SDL_setenv("SDL_AUDIODRIVER", "nonexistent", 1);
  {
    static N3DS w;
    CHECK(n3ds_init(&w), "motor inicializa");
    CHECK(window_loop(&w, "", "", 1, 3, CFG) == 0, "a janela abre e roda 3 quadros sem renderizador acelerado e sem som");
    { /* o R3 no laço de verdade: aberto o menu, o aparelho para; apertado de novo, o jogo segue */
      SDL_Event k3, q;
      memset(&k3, 0, sizeof k3); k3.type = SDL_CONTROLLERBUTTONDOWN; k3.cbutton.button = SDL_CONTROLLER_BUTTON_RIGHTSTICK;
      memset(&q, 0, sizeof q); q.type = SDL_QUIT;
      SDL_Init(SDL_INIT_VIDEO);
      SDL_PushEvent(&k3); SDL_PushEvent(&q);
      uint64_t t3 = w.now;
      CHECK(window_loop(&w, "", "", 1, 3, CFG) == 0 && w.now == t3, "R3 na janela abre o menu: o jogo não anda");
      SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER);
      SDL_PushEvent(&k3); SDL_PushEvent(&k3);
      SDL_AddTimer(3000, fecha_jogo, NULL); /* se o menu não fechasse, o laço não acabaria */
      CHECK(window_loop(&w, "", "", 1, 3, CFG) == 0 && w.now > t3, "...e o segundo aperto o fecha: o jogo segue");
    }
    { /* fechar a janela encerra, mesmo sem o SDL_QUIT (que não vem quando existe outra janela, a da alta resolução) */
      SDL_InitSubSystem(SDL_INIT_TIMER);
      SDL_TimerID tm = SDL_AddTimer(50, fecha_janela, NULL);
      uint64_t t0 = w.now;
      CHECK(window_loop(&w, "", "", 1, 120, CFG) == 0 && w.now - t0 < 60ull * FRAME_CYCLES, "o botão de fechar da janela encerra o jogo");
      SDL_RemoveTimer(tm);
    }
    /* o driver dummy não tem OpenGL: a alta resolução fica desligada, com o motivo, e as chamadas não fazem nada */
    CHECK(!hires_start(&w) && hires_reason()[0] && !hires_scale() && !w.hr, "sem OpenGL a alta resolução não liga, e diz o motivo");
    { static uint32_t px[4]; hires_attach(&w); hires_config(0, true, 3.0); CHECK(!w.hr && !hires_scale() && !hires_screen(&w, 0, 2, 2, px, true), "...e o jogo segue com a imagem do aparelho"); }
    hires_done(); hires_stop(&w);
    n3ds_free(&w);
    remove(CFG);
  }

  remove(CFG);
  SDL_Quit();
  printf(fails ? "\n%d FALHA(S)\n" : "\ntodos os testes passaram\n", fails);
  return fails != 0;
}
