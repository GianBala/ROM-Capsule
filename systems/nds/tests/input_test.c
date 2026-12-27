/* Testes de entrada: controles, remapeamento, menu, turbo e configurações salvas.
 * Inclui o main.c real (para alcançar as funções static) e usa um controle virtual do SDL e eventos simulados. */
#include <stdlib.h>
#include "testcompat.h"
#define main app_main
#include "../src/main.c"
#undef main

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)

static SDL_Event kdown(SDL_Scancode sc) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_KEYDOWN; e.key.keysym.scancode = sc; return e; }
static SDL_Event cbtn(int b) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERBUTTONDOWN; e.cbutton.button = b; return e; }
static SDL_Event mbtn(int type, int button, int x, int y) { SDL_Event e; memset(&e, 0, sizeof e); e.type = type; e.button.button = button; e.button.x = x; e.button.y = y; return e; }
/* O driver dummy manda "janela perdeu o foco" ao criar a janela e o laço solta os dois dedos nesse evento (de propósito: o botão pode ter sido solto fora da janela); para provar o ponto médio o teste tira esse evento da fila. */
static int sem_foco_perdido(void *ud, SDL_Event *ev) { (void)ud; return !(ev->type == SDL_WINDOWEVENT && ev->window.event == SDL_WINDOWEVENT_FOCUS_LOST); }
static SDL_Event mmove(int x, int y) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_MOUSEMOTION; e.motion.x = x; e.motion.y = y; return e; }
static SDL_Event caxis(int axis, int v) { SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERAXISMOTION; e.caxis.axis = axis; e.caxis.value = v; return e; }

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
static MenuResult ev(Menu *m, Settings *s, SDL_Event e, bool pad) { return menu_event(m, s, &e, CFG, pad); }
static void press(Menu *m, Settings *s, SDL_Scancode sc) { SDL_Event e = kdown(sc); menu_event(m, s, &e, CFG, true); }
static bool same(const Settings *a, const Settings *b) {
  return !memcmp(a->key, b->key, sizeof a->key) && !memcmp(a->pad, b->pad, sizeof a->pad) && a->turbo_speed == b->turbo_speed &&
         a->turbo_toggle == b->turbo_toggle && a->volume == b->volume && a->layout == b->layout && a->swap == b->swap &&
         a->scale == b->scale && a->filter == b->filter && a->turbo_audio == b->turbo_audio && a->menu_size == b->menu_size;
}

static int run_chunks(Resampler *r, const int16_t *in, int n, int chunk, double step, int16_t *out, int cap) {
  int total = 0; /* alimenta como o jogo: um bloco por quadro de vídeo */
  for (int off = 0; off < n; off += chunk)
    total += resampler_run(r, in + 2 * off, off + chunk <= n ? chunk : n - off, step, out + 2 * total, cap - total);
  return total;
}

int main(void) {
  SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
  snprintf(CFG, sizeof CFG, PN_TMP GAME_BIN "_input_test_%d.cfg", (int)getpid());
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
  btn(SDL_CONTROLLER_BUTTON_B, 1);          CHECK(poll(&t) == KEY_A, "botão da direita = A do DS"); btn(SDL_CONTROLLER_BUTTON_B, 0);
  btn(SDL_CONTROLLER_BUTTON_A, 1);          CHECK(poll(&t) == KEY_B, "botão de baixo = B do DS"); btn(SDL_CONTROLLER_BUTTON_A, 0);
  btn(SDL_CONTROLLER_BUTTON_Y, 1);          CHECK(poll(&t) == KEY_X, "botão de cima = X do DS"); btn(SDL_CONTROLLER_BUTTON_Y, 0);
  btn(SDL_CONTROLLER_BUTTON_X, 1);          CHECK(poll(&t) == KEY_Y, "botão da esquerda = Y do DS"); btn(SDL_CONTROLLER_BUTTON_X, 0);
  btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 1);  CHECK(poll(&t) == KEY_L, "LB = L do DS"); btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 0);
  btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 1); CHECK(poll(&t) == KEY_R, "RB = R do DS"); btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 0);
  btn(SDL_CONTROLLER_BUTTON_START, 1);      CHECK(poll(&t) == KEY_START, "Start = Start"); btn(SDL_CONTROLLER_BUTTON_START, 0);
  btn(SDL_CONTROLLER_BUTTON_BACK, 1);       CHECK(poll(&t) == KEY_SELECT, "Back = Select do DS (não abre o menu)"); btn(SDL_CONTROLLER_BUTTON_BACK, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 1);    CHECK(poll(&t) == KEY_UP, "d-pad cima"); btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN, 1);  CHECK(poll(&t) == KEY_DOWN, "d-pad baixo"); btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT, 1);  CHECK(poll(&t) == KEY_LEFT, "d-pad esquerda"); btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT, 0);
  btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1); CHECK(poll(&t) == KEY_RIGHT, "d-pad direita"); btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 0);
  axis(SDL_CONTROLLER_AXIS_LEFTX, 30000);   CHECK(poll(&t) == KEY_RIGHT, "analógico para a direita");
  axis(SDL_CONTROLLER_AXIS_LEFTX, -30000);  CHECK(poll(&t) == KEY_LEFT, "analógico para a esquerda");
  axis(SDL_CONTROLLER_AXIS_LEFTX, 0);
  axis(SDL_CONTROLLER_AXIS_LEFTY, -30000);  CHECK(poll(&t) == KEY_UP, "analógico para cima");
  axis(SDL_CONTROLLER_AXIS_LEFTY, 30000);   CHECK(poll(&t) == KEY_DOWN, "analógico para baixo");
  axis(SDL_CONTROLLER_AXIS_LEFTY, 10000);   CHECK(poll(&t) == 0, "analógico na zona morta é ignorado");
  axis(SDL_CONTROLLER_AXIS_LEFTY, 0);
  axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32767); poll(&t); CHECK(t, "gatilho direito = turbo");
  axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768); poll(&t); CHECK(!t, "soltar o gatilho desliga o turbo");
  axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32767);  poll(&t); CHECK(!t, "gatilho esquerdo não liga o turbo"); axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
  btn(SDL_CONTROLLER_BUTTON_B, 1); btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 1);
  CHECK(poll(&t) == (KEY_A | KEY_UP), "vários botões ao mesmo tempo"); btn(SDL_CONTROLLER_BUTTON_B, 0); btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 0);

  puts("== configurações: remapear");
  Settings s;
  settings_defaults(&s);
  CHECK(!bind_key(&s, ACT_A, SDL_SCANCODE_ESCAPE), "Esc é reservado (abre o menu)");
  CHECK(!bind_key(&s, ACT_A, SDL_SCANCODE_F11), "F11 é reservado (tela cheia)");
  CHECK(!bind_key(&s, ACT_A, SDL_SCANCODE_UNKNOWN), "tecla desconhecida é recusada");
  CHECK(s.key[ACT_A] == SDL_SCANCODE_Z, "recusar não altera nada");
  CHECK(bind_key(&s, ACT_A, SDL_SCANCODE_P) && s.key[ACT_A] == SDL_SCANCODE_P, "remapear A para Q");
  CHECK(bind_key(&s, ACT_A, SDL_SCANCODE_X) && s.key[ACT_A] == SDL_SCANCODE_X && s.key[ACT_B] == SDL_SCANCODE_P, "tecla já usada: A e B trocam");
  CHECK(key_action(&s, SDL_SCANCODE_X) == ACT_A && key_action(&s, SDL_SCANCODE_Z) == -1, "key_action segue o novo mapeamento");
  CHECK(bind_pad(&s, ACT_A, SDL_CONTROLLER_BUTTON_Y) && s.pad[ACT_A] == SDL_CONTROLLER_BUTTON_Y, "remapear A do controle para Y");
  CHECK(bind_pad(&s, ACT_A, SDL_CONTROLLER_BUTTON_A) && s.pad[ACT_B] == SDL_CONTROLLER_BUTTON_Y, "botão já usado: A e B trocam");
  CHECK(bind_pad(&s, ACT_TURBO, PAD_LTRIG) && s.pad[ACT_TURBO] == PAD_LTRIG, "turbo pode ir para o gatilho esquerdo");
  CHECK(!bind_pad(&s, ACT_A, -1), "entrada inválida é recusada");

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
  btn(SDL_CONTROLLER_BUTTON_X, 1); CHECK(poll(&t) == KEY_A, "X agora é o A do DS"); btn(SDL_CONTROLLER_BUTTON_X, 0);
  btn(SDL_CONTROLLER_BUTTON_B, 1); CHECK(poll(&t) == KEY_Y, "o botão antigo passa a fazer o Y (as duas ações trocaram)"); btn(SDL_CONTROLLER_BUTTON_B, 0);
  bind_pad(&S, ACT_TURBO, PAD_LTRIG);
  axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32767); poll(&t); CHECK(t, "turbo no gatilho esquerdo"); axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
  bind_pad(&S, ACT_TURBO, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
  btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 1); poll(&t); CHECK(t, "turbo em um botão comum (RB)"); btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 0);
  settings_defaults(&S);

  puts("== velocidade do turbo");
  Settings v;
  settings_defaults(&v);
  char lab[32];
  CHECK(v.turbo_speed == 2, "padrão: 2x (finito, para o som funcionar)");
  v.turbo_speed = 0;
  turbo_speed_step(&v, +1); CHECK(v.turbo_speed == 0, "além do máximo não passa");
  turbo_speed_step(&v, -1); CHECK(v.turbo_speed == 16, "um passo abaixo de 'máx' = 16x");
  int steps = 0; while (v.turbo_speed >= 1.0 && steps++ < 50) turbo_speed_step(&v, -1);
  CHECK(v.turbo_speed < 1.0 && v.turbo_speed > 0, "dá para descer abaixo de 1.0x (câmera lenta)");
  for (int i = 0; i < 20; i++) turbo_speed_step(&v, -1);
  CHECK(v.turbo_speed == 0.1, "o mínimo é 0.1x e para aí");
  turbo_speed_step(&v, +1); CHECK(v.turbo_speed == 0.25, "sobe de volta");
  v.turbo_speed = 2.7; turbo_speed_step(&v, +1); CHECK(v.turbo_speed == 4, "valor fora da lista: usa o degrau mais próximo (3) e sobe");
  turbo_speed_label(0, lab, sizeof lab, LANG_PT);    CHECK(!strcmp(lab, "M\xc3\xa1x"), "rótulo: Máx");
  turbo_speed_label(4, lab, sizeof lab, LANG_PT);    CHECK(!strcmp(lab, "4.0x"), "rótulo: 4.0x");
  turbo_speed_label(0.25, lab, sizeof lab, LANG_PT); CHECK(!strcmp(lab, "0.25x"), "rótulo: 0.25x");
  turbo_speed_label(0.5, lab, sizeof lab, LANG_PT);  CHECK(!strcmp(lab, "0.5x"), "rótulo: 0.5x");
  turbo_speed_label(1, lab, sizeof lab, LANG_PT);    CHECK(!strcmp(lab, "1.0x"), "rótulo: 1.0x");
  turbo_speed_label(16, lab, sizeof lab, LANG_PT);   CHECK(!strcmp(lab, "16.0x"), "rótulo: 16.0x");
  v.turbo_speed = 2;
  CHECK(speed_factor(&v, false) == 1.0, "sem turbo ligado: velocidade normal");
  CHECK(speed_factor(&v, true) == 2.0, "turbo ligado: a velocidade escolhida");
  v.turbo_speed = 0.5; CHECK(speed_factor(&v, true) == 0.5, "turbo abaixo de 1 = câmera lenta");
  v.turbo_speed = 0; CHECK(isinf(speed_factor(&v, true)), "máx = sem limite");
  speed_hud(4, lab, sizeof lab, LANG_PT);  CHECK(!strcmp(lab, ">> 4.0x"), "indicador: acelerado");
  speed_hud(0.5, lab, sizeof lab, LANG_PT); CHECK(!strcmp(lab, "<< 0.5x"), "indicador: câmera lenta");
  speed_hud_real(4, 2.14, lab, sizeof lab, LANG_PT); CHECK(!strcmp(lab, ">> 2.1x (pedido 4.0x)"), "indicador: o motor não alcança o pedido, mostra o que alcança");
  speed_hud_real(4, 3.7, lab, sizeof lab, LANG_PT); CHECK(!strcmp(lab, ">> 4.0x"), "indicador: dentro de 10% do pedido, mostra o pedido");
  speed_hud_real(INFINITY, 38.24, lab, sizeof lab, LANG_PT); CHECK(!strcmp(lab, ">> Máx (38.2x)"), "indicador: em 'máx' mostra a velocidade que o motor deu");
  speed_hud_real(INFINITY, INFINITY, lab, sizeof lab, LANG_PT); CHECK(!strcmp(lab, ">> Máx"), "indicador: 'máx' sem medida");
  turbo_speed_label(0, lab, sizeof lab, LANG_EN); CHECK(!strcmp(lab, "Max"), "rótulo em inglês: Max");
  speed_hud_real(INFINITY, 38.24, lab, sizeof lab, LANG_EN); CHECK(!strcmp(lab, ">> Max (38.2x)"), "indicador em inglês: Max com a medida");
  speed_hud_real(4, 2.14, lab, sizeof lab, LANG_EN); CHECK(!strcmp(lab, ">> 2.1x (requested 4.0x)"), "indicador em inglês: o pedido vira requested");
  speed_hud_real(0.5, 0.3, lab, sizeof lab, LANG_PT); CHECK(!strcmp(lab, "<< 0.5x"), "indicador: câmera lenta não é comparada com a medida");

  puts("== reamostrador de áudio (turbo e câmera lenta)");
  {
    enum { N = 44100 };
    static int16_t in[2 * N], out[2 * N * 4], one[2 * N * 4], chunked[2 * N * 4];
    for (int i = 0; i < N; i++) in[2 * i] = in[2 * i + 1] = (int16_t)(10000 * sin(2 * 3.14159265358979323846 * i / 100.0)); /* 441 Hz */
    #define CROSS(x, n, c) ({ int k = 0; for (int i_ = 1; i_ < (n); i_++) if ((x)[2 * (i_ - 1) + (c)] < 0 && (x)[2 * i_ + (c)] >= 0) k++; k; })
    #define PEAK(x, n) ({ int p_ = 0; for (int i_ = 0; i_ < (n); i_++) if (abs((x)[2 * i_]) > p_) p_ = abs((x)[2 * i_]); p_; })
    Resampler r;

    resampler_reset(&r);
    int n1 = run_chunks(&r, in, N, 735, 1.0, out, 2 * N);
    int maxdiff = 0; for (int i = 0; i < 2 * n1; i++) maxdiff = abs(out[i] - in[i]) > maxdiff ? abs(out[i] - in[i]) : maxdiff;
    CHECK(n1 == N && maxdiff <= 1, "velocidade 1x: o áudio sai idêntico");

    resampler_reset(&r);
    int n2 = run_chunks(&r, in, N, 735, 2.0, out, 4 * N);
    CHECK(abs(n2 - N / 2) <= 1, "2x: metade das amostras (1 s de música em 0,5 s)");
    CHECK(abs(CROSS(out, n2, 0) - 441) <= 2 && abs(CROSS(out, n2, 1) - 441) <= 2, "2x: os mesmos 441 ciclos em metade do tempo (tom uma oitava acima), nos dois canais");
    CHECK(PEAK(out, n2) > 9500 && PEAK(out, n2) <= 10000, "2x: o volume se mantém (sem estourar nem sumir)");

    resampler_reset(&r);
    int nh = run_chunks(&r, in, N, 735, 0.5, out, 4 * N);
    CHECK(abs(nh - 2 * N) <= 2, "0,5x: o dobro de amostras (câmera lenta)");
    CHECK(abs(CROSS(out, nh, 0) - 441) <= 2, "0,5x: os mesmos ciclos no dobro do tempo (tom uma oitava abaixo)");
    CHECK(PEAK(out, nh) > 9900 && PEAK(out, nh) <= 10000, "0,5x: volume mantido");

    resampler_reset(&r);
    int na = run_chunks(&r, in, N, 441, 3.7, one, 4 * N);
    resampler_reset(&r);
    int nb = run_chunks(&r, in, N, 735, 3.7, chunked, 4 * N);
    CHECK(abs(na - nb) <= 1 && !memcmp(one, chunked, sizeof(int16_t) * 2 * (na < nb ? na : nb)), "blocos de tamanhos diferentes dão exatamente o mesmo som (sem estalos nas emendas)");

    resampler_reset(&r);
    int total = 0;
    for (int f = 0; f < 600; f++) total += resampler_run(&r, in, 735, 3.0, out, 4 * N);
    CHECK(abs(total - 600 * 735 / 3) <= 2, "600 quadros a 3x: sem deriva na contagem de amostras");
    resampler_reset(&r);
    total = 0;
    for (int f = 0; f < 600; f++) total += resampler_run(&r, in, 735, 0.37, out, 4 * N);
    CHECK(abs(total - (int)(600 * 735 / 0.37)) <= 3, "600 quadros a 0,37x: sem deriva");

    resampler_reset(&r);
    int p1 = resampler_run(&r, in, 1000, 2.0, out, 10);
    int p2 = resampler_run(&r, in, 0, 2.0, out + 20, 4 * N);
    CHECK(p1 == 10 && p1 + p2 == 500, "limite de saída respeitado e o resto sai na chamada seguinte");
    resampler_reset(&r); CHECK(r.len == 0 && r.pos == 0, "reset limpa o estado");
  }

  puts("== volume do jogo");
  {
    Settings w; settings_defaults(&w);
    CHECK(w.volume == 100, "padrão: 100%");
    CHECK(volume_gain(100) == 1.0f && volume_gain(0) == 0.0f, "100% = ganho 1, 0% = mudo");
    CHECK(fabsf(volume_gain(50) - 0.25f) < 1e-6, "50% = um quarto da amplitude (curva de volume)");
    int mono = 1; for (int v = 1; v <= 100; v++) if (volume_gain(v) <= volume_gain(v - 1)) mono = 0;
    CHECK(mono, "cada ponto de volume é mais alto que o anterior");
    CHECK(volume_gain(-10) == 0.0f && volume_gain(500) == 1.0f, "fora de 0..100 é limitado");
    volume_step(&w, -1); CHECK(w.volume == 90, "passo de 10 para baixo");
    w.volume = 47; volume_step(&w, +1); CHECK(w.volume == 60, "valor quebrado (arquivo editado à mão): arredonda para a dezena e anda");
    w.volume = 3; volume_step(&w, -1); CHECK(w.volume == 0, "limite inferior");

    int16_t buf[8] = {10000, -10000, 20000, -20000, 32767, -32768, 0, 5};
    int16_t orig[8]; memcpy(orig, buf, sizeof buf);
    apply_volume(buf, 4, 100); CHECK(!memcmp(buf, orig, sizeof buf), "100%: o áudio não é tocado");
    apply_volume(buf, 4, 50);
    CHECK(buf[0] == 2500 && buf[1] == -2500 && buf[2] == 5000 && buf[3] == -5000, "50%: amplitude a um quarto, nos dois canais");
    CHECK(abs(buf[4]) <= 8192 && buf[6] == 0, "50%: valores extremos não estouram");
    memcpy(buf, orig, sizeof buf); apply_volume(buf, 4, 0);
    int zero = 1; for (int i = 0; i < 8; i++) if (buf[i]) zero = 0;
    CHECK(zero, "0%: silêncio total");

    static int16_t beep[2 * 4410];
    int n = make_beep(beep, 4410, 100);
    int peak = 0; for (int i = 0; i < 2 * n; i++) if (abs(beep[i]) > peak) peak = abs(beep[i]);
    CHECK(n == 4410, "bipe de 100 ms");
    CHECK(peak > 7500 && peak <= 8000, "bipe a 100%: amplitude parecida com a da música do jogo");
    CHECK(abs(beep[0]) < 100 && abs(beep[2 * (n - 1)]) < 100, "bipe começa e termina suave (sem estalo)");
    CHECK(CROSS(beep, n, 0) >= 43 && CROSS(beep, n, 0) <= 45, "bipe de 440 Hz (44 ciclos em 100 ms)");
    int n50 = make_beep(beep, 4410, 50);
    int peak50 = 0; for (int i = 0; i < 2 * n50; i++) if (abs(beep[i]) > peak50) peak50 = abs(beep[i]);
    CHECK(abs(peak50 - peak / 4) < 120, "bipe a 50%: um quarto da amplitude, como o jogo");
    make_beep(beep, 4410, 0);
    int silent = 1; for (int i = 0; i < 2 * 4410; i++) if (beep[i]) silent = 0;
    CHECK(silent, "bipe a 0%: silêncio");
  }

  puts("== modo do turbo: segurar x alternar");
  bool was = false, on = false;
  on = turbo_update(false, true, &was, on);  CHECK(on, "segurar: apertado = ligado");
  on = turbo_update(false, false, &was, on); CHECK(!on, "segurar: soltou = desligado");
  was = false; on = false;
  on = turbo_update(true, true, &was, on);   CHECK(on, "alternar: 1º clique liga");
  on = turbo_update(true, true, &was, on);   CHECK(on, "alternar: continuar apertado não desliga");
  on = turbo_update(true, false, &was, on);  CHECK(on, "alternar: soltar não desliga");
  on = turbo_update(true, true, &was, on);   CHECK(!on, "alternar: 2º clique desliga");
  on = turbo_update(true, false, &was, on);  CHECK(!on, "alternar: soltar de novo continua desligado");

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

  puts("== salvar e carregar");
  Settings a, b;
  settings_defaults(&a);
  bind_key(&a, ACT_A, SDL_SCANCODE_Q); bind_key(&a, ACT_START, SDL_SCANCODE_RSHIFT); bind_pad(&a, ACT_SELECT, PAD_LTRIG);
  bind_pad(&a, ACT_B, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
  a.turbo_speed = 0.25; a.turbo_toggle = true; a.volume = 40; a.layout = LAYOUT_LARGE; a.swap = true;
  a.scale = SCALE_MIXED; a.filter = FILTER_SMOOTH; a.turbo_audio = TURBO_AUDIO_KEEP; a.menu_size = MENU_SIZE_LARGE;
  CHECK(settings_save(&a, CFG), "salvou o arquivo");
  settings_defaults(&b);
  CHECK(settings_load(&b, CFG) && same(&a, &b), "carregar devolve exatamente o que foi salvo (teclas com espaço no nome, gatilho, 0.25x, alternar, disposição, filtro, troca)");
  a.turbo_speed = 0; CHECK(settings_save(&a, CFG) && settings_load(&b, CFG) && b.turbo_speed == 0, "'máx' também volta certo");
  settings_defaults(&b);
  CHECK(!settings_load(&b, PN_TMP "nao_existe_" GAME_BIN ".cfg"), "arquivo inexistente: false, sem mexer nos padrões");
  Settings d; settings_defaults(&d); CHECK(same(&b, &d), "...e os padrões continuam intactos");
  FILE *f = fopen(CFG, "w");
  fputs("volume=abc\nvolume=150\nvolume=-5\nlixo sem igual\nkey.a=TeclaQueNaoExiste\npad.a=botaoInventado\nturbo_speed=abc\nturbo_speed=-3\nkey.b=P\nturbo_mode=toggle\n", f);
  fclose(f);
  settings_defaults(&b);
  settings_load(&b, CFG);
  CHECK(b.key[ACT_A] == SDL_SCANCODE_Z && b.pad[ACT_A] == SDL_CONTROLLER_BUTTON_B, "valores inválidos no arquivo são ignorados");
  CHECK(b.volume == 100, "volume inválido no arquivo (texto, acima de 100, negativo) é ignorado");
  CHECK(b.turbo_speed == d.turbo_speed && b.key[ACT_B] == SDL_SCANCODE_P && b.turbo_toggle, "linhas válidas ao redor continuam valendo");

  puts("== menu (eventos simulados)");
  Menu m; Settings c;
  settings_defaults(&c); remove(CFG);
  c.turbo_speed = 0; /* começa em Máx para testar o menu */
  memset(&m, 0, sizeof m); menu_open(&m);
  CHECK(m.scr == SCR_MAIN && m.sel == 0 && !m.capturing, "abre na tela principal, em 'Voltar ao jogo'");
  CHECK(ev(&m, &c, kdown(SDL_SCANCODE_ESCAPE), true) == MR_RESUME, "Esc fecha o menu");
  CHECK(ev(&m, &c, kdown(SDL_SCANCODE_RETURN), true) == MR_RESUME, "Enter em 'Voltar ao jogo' fecha o menu");
  CHECK(ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_B), true) == MR_RESUME, "B do controle volta/fecha");
  CHECK(ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_BACK), true) == MR_NONE, "Select/Back do controle NÃO faz nada no menu (é botão do jogo)");
  press(&m, &c, SDL_SCANCODE_UP);
  CHECK(m.sel == MI_QUIT, "cima na primeira opção dá a volta até 'Sair'");
  CHECK(ev(&m, &c, kdown(SDL_SCANCODE_RETURN), true) == MR_QUIT, "'Sair do jogo' encerra");
  { /* "Reiniciar o jogo": logo acima de "Sair do jogo"; só aparece onde o frontend sabe ligar o aparelho de novo */
    Menu rm; memset(&rm, 0, sizeof rm); menu_open(&rm);
    press(&rm, &c, SDL_SCANCODE_UP); press(&rm, &c, SDL_SCANCODE_UP);
    CHECK(rm.sel == MI_RESET, "sem restart_visible o item não existe: cima de 'Sair do jogo' vai a 'Restaurar padrões'");
    memset(&rm, 0, sizeof rm); rm.restart_visible = true; menu_open(&rm);
    press(&rm, &c, SDL_SCANCODE_UP);
    CHECK(rm.sel == MI_QUIT, "com o item ligado, cima na primeira opção continua dando a volta até 'Sair do jogo'");
    press(&rm, &c, SDL_SCANCODE_UP);
    CHECK(rm.sel == MI_RESTART && MI_RESTART + 1 == MI_QUIT, "...e acima dele fica 'Reiniciar o jogo'");
    press(&rm, &c, SDL_SCANCODE_UP);
    CHECK(rm.sel == MI_RESET, "...abaixo de 'Restaurar padrões'");
    press(&rm, &c, SDL_SCANCODE_DOWN);
    CHECK(ev(&rm, &c, kdown(SDL_SCANCODE_RETURN), true) == MR_RESTART, "Enter em 'Reiniciar o jogo' devolve MR_RESTART (o jogo liga de novo sem fechar a janela)");
    CHECK(rm.scr == SCR_MAIN, "...e o menu segue na tela principal até quem chamou decidir");
    press(&rm, &c, SDL_SCANCODE_DOWN);
    CHECK(rm.sel == MI_QUIT, "baixo de 'Reiniciar o jogo' vai a 'Sair do jogo'");
  }
  menu_open(&m);
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == MI_VOLUME, "baixo: Volume");
  CHECK(c.volume == 100 && !m.volume_changed, "volume começa em 100%");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.volume == 90 && m.volume_changed, "esquerda: 90% e avisa que mudou (para o bipe)");
  m.volume_changed = false;
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.volume == 100, "direita: volta a 100%");
  m.volume_changed = false;
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.volume == 100, "não passa de 100%");
  for (int i = 0; i < 15; i++) press(&m, &c, SDL_SCANCODE_LEFT);
  CHECK(c.volume == 0, "não passa de 0% (mudo)");
  Settings fromfile; settings_defaults(&fromfile);
  settings_load(&fromfile, CFG); CHECK(fromfile.volume == 0, "o volume foi gravado no arquivo na hora");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(c.volume == 0, "Enter no volume não faz nada");
  for (int i = 0; i < 6; i++) press(&m, &c, SDL_SCANCODE_RIGHT);
  CHECK(c.volume == 60, "seis passos para a direita: 60%");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == MI_TURBO, "baixo: Turbo");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(m.scr == SCR_TURBO && m.sel == TI_SPEED, "Enter abre a tela do turbo, na velocidade");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.turbo_speed == 16, "esquerda diminui a velocidade (de Máx para 16x)");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.turbo_speed == 0, "direita aumenta (volta a Máx)");
  for (int i = 0; i < 12; i++) press(&m, &c, SDL_SCANCODE_LEFT);
  CHECK(c.turbo_speed > 0 && c.turbo_speed < 1.0, "segurando esquerda chega abaixo de 1.0x");
  settings_defaults(&fromfile); settings_load(&fromfile, CFG);
  CHECK(fromfile.turbo_speed == c.turbo_speed, "a velocidade foi gravada no arquivo na hora");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == TI_MODE && !c.turbo_toggle, "baixo: Modo do turbo, começa em 'Segurar'");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.turbo_toggle, "direita: Alternar");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(!c.turbo_toggle, "direita de novo: volta a Segurar");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(c.turbo_toggle, "Enter também alterna o modo");
  settings_load(&fromfile, CFG); CHECK(fromfile.turbo_toggle, "o modo foi gravado no arquivo");
  puts("== menu: som no turbo");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == TI_AUDIO && c.turbo_audio == TURBO_AUDIO_KEEP, "baixo: Som no turbo, começa em 'Tom mantido' (o padrão)");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.turbo_audio == TURBO_AUDIO_MUTE, "direita: mudo");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.turbo_audio == TURBO_AUDIO_PITCH, "direita de novo: dá a volta e vai a tom alterado");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.turbo_audio == TURBO_AUDIO_KEEP, "direita: tom mantido");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.turbo_audio == TURBO_AUDIO_PITCH, "esquerda: volta um");
  settings_load(&fromfile, CFG); CHECK(fromfile.turbo_audio == TURBO_AUDIO_PITCH, "o som no turbo foi gravado no arquivo");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(c.turbo_audio == TURBO_AUDIO_KEEP, "Enter avança o modo");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == TI_BACK, "baixo: Voltar");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(m.scr == SCR_MAIN && m.sel == MI_TURBO, "Enter em 'Voltar' volta à tela principal, em 'Turbo'");
  press(&m, &c, SDL_SCANCODE_RETURN); press(&m, &c, SDL_SCANCODE_ESCAPE);
  CHECK(m.scr == SCR_MAIN && m.sel == MI_TURBO, "Esc também volta da tela do turbo");

  puts("== menu: tela e imagem");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == MI_VIDEO, "baixo: Tela e imagem");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(m.scr == SCR_VIDEO && m.sel == 0, "Enter abre a tela, no primeiro item");
#if HAS_SCREENS
  CHECK(m.sel == VI_LAYOUT && c.layout == LAYOUT_VERTICAL, "o primeiro item é a disposição das telas, começa empilhada");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.layout == LAYOUT_HORIZONTAL, "direita: lado a lado");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.layout == LAYOUT_LARGE, "direita: tela grande");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.layout == LAYOUT_VERTICAL, "direita de novo: volta a empilhada");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(c.layout == LAYOUT_HORIZONTAL, "Enter também avança a disposição");
  settings_load(&fromfile, CFG); CHECK(fromfile.layout == LAYOUT_HORIZONTAL, "a disposição foi gravada no arquivo");
  press(&m, &c, SDL_SCANCODE_LEFT); press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.layout == LAYOUT_LARGE, "esquerda dá a volta para a tela grande");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.layout == LAYOUT_VERTICAL, "e a direita volta a empilhada");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == VI_SWAP && !c.swap, "baixo: Trocar as telas, começa em 'Não'");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.swap, "direita: trocadas");
  settings_load(&fromfile, CFG); CHECK(fromfile.swap, "a troca foi gravada no arquivo");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(!c.swap, "Enter desfaz");
  press(&m, &c, SDL_SCANCODE_DOWN);
#else
  CHECK(m.sel == VI_SCALE, "sem duas telas o primeiro item é o tamanho da imagem");
#endif
  CHECK(m.sel == VI_SCALE && c.scale == SCALE_FILL, "Tamanho da imagem começa em 'Preencher'");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.scale == SCALE_INTEGER, "direita: inteira");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.scale == SCALE_MIXED, "direita: mista");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.scale == SCALE_FILL, "direita de novo: preencher");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.scale == SCALE_MIXED, "esquerda dá a volta");
  settings_load(&fromfile, CFG); CHECK(fromfile.scale == SCALE_MIXED, "a escala foi gravada no arquivo");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == VI_FILTER && c.filter == FILTER_SHARP_BILINEAR, "baixo: Filtro da imagem, começa em 'Nítido suave'");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.filter == FILTER_SMOOTH, "esquerda: suave");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.filter == FILTER_SHARP, "esquerda: nítido");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.filter == FILTER_SHARP_BILINEAR, "esquerda de novo: dá a volta");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(c.filter == FILTER_SHARP, "Enter avança o filtro");
  settings_load(&fromfile, CFG); CHECK(fromfile.filter == FILTER_SHARP, "o filtro foi gravado no arquivo");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == VI_RES && c.resolution == 0, "baixo: Resolução 3D, começa na automática");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.resolution == 1, "direita: a do aparelho");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.resolution == 0, "esquerda: volta à automática");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == VI_SMOOTH && c.smooth_edges, "baixo: Suavizar bordas, começa ligado");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == VI_EXTRA && !c.extra_frame, "baixo: Quadro extra, começa desligado");
  press(&m, &c, SDL_SCANCODE_RIGHT); settings_load(&fromfile, CFG); CHECK(c.extra_frame && fromfile.extra_frame, "direita: liga, e fica gravado");
  press(&m, &c, SDL_SCANCODE_LEFT); settings_load(&fromfile, CFG); CHECK(!c.extra_frame && !fromfile.extra_frame, "esquerda: desliga");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == VI_MENU_SIZE && c.menu_size == MENU_SIZE_NORMAL, "baixo: Tamanho do menu, começa em 'Normal'");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.menu_size == MENU_SIZE_LARGE, "direita: grande");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.menu_size == MENU_SIZE_SMALL, "direita: pequeno (dá a volta)");
  settings_load(&fromfile, CFG); CHECK(fromfile.menu_size == MENU_SIZE_SMALL, "o tamanho do menu foi gravado no arquivo");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.menu_size == MENU_SIZE_NORMAL, "direita: normal");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == VI_BACK, "baixo: Voltar");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(m.scr == SCR_MAIN && m.sel == MI_VIDEO, "Enter em 'Voltar' volta à tela principal, em 'Tela e imagem'");
  press(&m, &c, SDL_SCANCODE_RETURN); press(&m, &c, SDL_SCANCODE_ESCAPE);
  CHECK(m.scr == SCR_MAIN && m.sel == MI_VIDEO, "Esc também volta da tela de imagem");

  puts("== menu: idioma");
  press(&m, &c, SDL_SCANCODE_DOWN); CHECK(m.sel == MI_LANG, "baixo de 'Tela e imagem': Idioma (ainda sem restart nem relógio nos testes)");
  CHECK(c.lang == LANG_EN, "o idioma padrão é inglês");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.lang == LANG_PT, "direita: português");
  settings_load(&fromfile, CFG); CHECK(fromfile.lang == LANG_PT, "o idioma foi gravado no arquivo");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(c.lang == LANG_EN, "Enter alterna de volta para inglês");
  press(&m, &c, SDL_SCANCODE_LEFT); CHECK(c.lang == LANG_PT, "esquerda também alterna (são só duas línguas)");
  press(&m, &c, SDL_SCANCODE_RIGHT); CHECK(c.lang == LANG_EN, "direita: inglês de novo (dá a volta)");
  settings_load(&fromfile, CFG); CHECK(fromfile.lang == LANG_EN, "e o arquivo volta a dizer inglês");

  puts("== menu: remapear teclado");
  press(&m, &c, SDL_SCANCODE_DOWN); press(&m, &c, SDL_SCANCODE_RETURN);
  CHECK(m.scr == SCR_KEYS && m.sel == 0, "entra em 'Remapear teclado'");
  for (int i = 0; i < 4; i++) press(&m, &c, SDL_SCANCODE_DOWN);
  CHECK(m.sel == ACT_A, "seleciona a ação A");
  press(&m, &c, SDL_SCANCODE_RETURN); CHECK(m.capturing, "Enter começa a captura");
  press(&m, &c, SDL_SCANCODE_ESCAPE); CHECK(!m.capturing && c.key[ACT_A] == SDL_SCANCODE_Z && m.scr == SCR_KEYS, "Esc cancela a captura sem trocar nada nem sair da tela");
  press(&m, &c, SDL_SCANCODE_RETURN);
  press(&m, &c, SDL_SCANCODE_F11); CHECK(m.capturing && m.msg[0] && c.key[ACT_A] == SDL_SCANCODE_Z, "F11 é recusada com aviso, continua esperando");
  press(&m, &c, SDL_SCANCODE_Q); CHECK(!m.capturing && c.key[ACT_A] == SDL_SCANCODE_Q && !m.msg[0], "tecla aceita: A passa a ser Q");
  settings_load(&fromfile, CFG); CHECK(fromfile.key[ACT_A] == SDL_SCANCODE_Q, "remapeamento gravado no arquivo");
  press(&m, &c, SDL_SCANCODE_RETURN); press(&m, &c, SDL_SCANCODE_X);
  CHECK(c.key[ACT_A] == SDL_SCANCODE_X && c.key[ACT_B] == SDL_SCANCODE_Q, "tecla já usada pela ação B: as duas trocam");
  press(&m, &c, SDL_SCANCODE_ESCAPE); CHECK(m.scr == SCR_MAIN && m.sel == MI_KEYS, "Esc volta ao menu principal, em 'Remapear teclado'");

  puts("== menu: remapear controle");
  press(&m, &c, SDL_SCANCODE_DOWN); press(&m, &c, SDL_SCANCODE_RETURN);
  CHECK(m.scr == SCR_PAD, "entra em 'Remapear controle'");
  for (int i = 0; i < 4; i++) press(&m, &c, SDL_SCANCODE_DOWN);
  ev(&m, &c, kdown(SDL_SCANCODE_RETURN), false);
  CHECK(!m.capturing && m.msg[0], "sem controle conectado: avisa e não captura");
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_A), true); CHECK(m.capturing, "A do controle confirma (com controle conectado)");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTX, 30000), true); CHECK(m.capturing, "analógico não é capturado como botão");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 5000), true); CHECK(m.capturing, "gatilho mal tocado (zona morta) é ignorado");
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_Y), true);
  CHECK(!m.capturing && c.pad[ACT_A] == SDL_CONTROLLER_BUTTON_Y, "botão Y capturado para o A");
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_A), true); CHECK(m.capturing, "confirma de novo");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 32767), true);
  CHECK(!m.capturing && c.pad[ACT_A] == PAD_RTRIG && c.pad[ACT_TURBO] == SDL_CONTROLLER_BUTTON_Y,
        "gatilho direito capturado; o turbo (que usava ele) troca com o A");
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_B), true); CHECK(m.scr == SCR_MAIN, "B do controle volta ao menu principal");

  puts("== menu: navegar com o controle");
  menu_open(&m);
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_DPAD_DOWN), true); CHECK(m.sel == MI_VOLUME, "d-pad baixo desce");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTY, 30000), true); CHECK(m.sel == MI_TURBO, "analógico para baixo desce uma vez");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTY, 31000), true); CHECK(m.sel == MI_TURBO, "analógico mantido não repete");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTY, 0), true);
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTY, -30000), true); CHECK(m.sel == MI_VOLUME, "soltar e empurrar para cima sobe");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTY, 0), true);
  c.volume = 50; ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT), true); CHECK(c.volume == 60, "d-pad direita aumenta o volume");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTX, -30000), true); CHECK(c.volume == 50, "analógico para a esquerda diminui o volume");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTX, 0), true);
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_DPAD_DOWN), true); CHECK(m.sel == MI_TURBO, "d-pad baixo: Turbo");
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_A), true); CHECK(m.scr == SCR_TURBO && m.sel == TI_SPEED, "A do controle entra na tela do turbo");
  c.turbo_speed = 4;
  ev(&m, &c, cbtn(SDL_CONTROLLER_BUTTON_DPAD_LEFT), true); CHECK(c.turbo_speed == 3, "d-pad esquerda diminui a velocidade");
  ev(&m, &c, caxis(SDL_CONTROLLER_AXIS_LEFTX, 30000), true); CHECK(c.turbo_speed == 4, "analógico para a direita aumenta");

  puts("== menu: restaurar padrões");
  menu_open(&m);
  c.volume = 30; c.extra_frame = true;
  for (int guard = 0; m.sel != MI_RESET && guard < MI_COUNT; guard++) press(&m, &c, SDL_SCANCODE_DOWN); /* o relógio escondido não conta */
  m.volume_changed = false;
  press(&m, &c, SDL_SCANCODE_RETURN);
  Settings def; settings_defaults(&def);
  CHECK(c.volume == 100 && m.volume_changed, "restaurar padrões: volume volta a 100% (com bipe)");
  CHECK(same(&c, &def) && m.msg[0], "restaurar padrões zera tudo e avisa");
  CHECK(!c.extra_frame, "...e desliga o quadro extra");
  settings_load(&fromfile, CFG); CHECK(same(&fromfile, &def), "e grava os padrões no arquivo");

  puts("== disposição das telas e toque com o mouse");
  {
    /* vertical, nítido: escala inteira, telas coladas e centralizadas */
    ScreenRects r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 512, 768);
    CHECK(r.top.x == 0 && r.top.y == 0 && r.top.w == 512 && r.top.h == 384, "vertical 512x768: tela de cima em 2x");
    CHECK(r.bot.x == 0 && r.bot.y == 384 && r.bot.w == 512 && r.bot.h == 384, "vertical: tela de baixo logo abaixo, também em 2x");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 700, 900);
    CHECK(r.top.w == 512 && r.top.x == 94 && r.top.y == 66 && r.bot.y == 66 + 384, "vertical 700x900: escala inteira 2x, bloco centralizado");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 100, 100);
    CHECK(r.top.w == 256 && r.bot.h == 192, "janela menor que o mínimo: nunca abaixo de 1x");
    for (int lay = 0; lay < 2; lay++) {
      int mw, mh;
      layout_min_window(lay == 0 ? LAYOUT_VERTICAL : LAYOUT_HORIZONTAL, false, &mw, &mh);
      r = layout_compute(lay == 0 ? LAYOUT_VERTICAL : LAYOUT_HORIZONTAL, SCALE_INTEGER, false, mw, mh);
      bool inside = r.top.x >= 0 && r.top.y >= 0 && r.top.x + r.top.w <= mw && r.top.y + r.top.h <= mh && r.bot.x >= 0 && r.bot.y >= 0 && r.bot.x + r.bot.w <= mw && r.bot.y + r.bot.h <= mh;
      CHECK(inside && mw >= 320 && mh >= 360, lay == 0 ? "vertical: na menor janela permitida as duas telas cabem inteiras (nenhuma borda cortada) e o menu também" : "lado a lado: na menor janela permitida as duas telas cabem inteiras (nenhuma borda cortada) e o menu também");
    }
    r = layout_compute(LAYOUT_HORIZONTAL, SCALE_INTEGER, false, 1024, 384);
    CHECK(r.top.x == 0 && r.top.w == 512 && r.bot.x == 512 && r.bot.y == 0 && r.bot.w == 512, "lado a lado 1024x384: cima à esquerda, baixo à direita, 2x");
    r = layout_compute(LAYOUT_HORIZONTAL, SCALE_INTEGER, false, 1000, 700);
    CHECK(r.top.w == 256 && r.top.y == (700 - 192) / 2 && r.bot.x == r.top.x + 256, "lado a lado 1000x700: 1x (a largura limita), centralizado na vertical");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_FILL, false, 640, 960);
    CHECK(r.top.w == 640 && r.top.h == 480 && r.bot.y == 480, "filtro suave: preenche a janela com escala fracionária (2.5x)");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_FILL, false, 1000, 960);
    CHECK(r.top.h == 480 && r.top.w == 640 && r.top.x == 180, "suave: a altura limita e o bloco fica centralizado na horizontal");

    r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 512, 768);
    int tx = -1, ty = -1;
    CHECK(layout_touch(&r.bot, 256, 384 + 192, false, &tx, &ty) && tx == 128 && ty == 96, "meio da tela de baixo = (128,96)");
    CHECK(layout_touch(&r.bot, 0, 384, false, &tx, &ty) && tx == 0 && ty == 0, "canto superior esquerdo = (0,0)");
    CHECK(layout_touch(&r.bot, 511, 767, false, &tx, &ty) && tx == 255 && ty == 191, "canto inferior direito = (255,191)");
    CHECK(layout_touch(&r.bot, 2, 387, false, &tx, &ty) && tx == 1 && ty == 1, "2x: dois pixels da janela por pixel do DS");
    tx = ty = 7;
    CHECK(!layout_touch(&r.bot, 256, 100, false, &tx, &ty) && tx == 7 && ty == 7, "clique na tela de cima não é toque e não mexe nas coordenadas");
    CHECK(!layout_touch(&r.bot, 256, 383, false, &tx, &ty), "uma linha acima da tela de baixo está fora");
    CHECK(!layout_touch(&r.bot, 512, 500, false, &tx, &ty) && !layout_touch(&r.bot, 256, 768, false, &tx, &ty), "à direita e abaixo da tela está fora");
    CHECK(!layout_touch(&r.bot, 300, 100, true, &tx, &ty) && tx == 150 && ty == 0, "arrastando para cima da tela: prende na borda de cima");
    CHECK(!layout_touch(&r.bot, -50, 600, true, &tx, &ty) && tx == 0 && ty == 108, "arrastando para fora pela esquerda: prende em x=0");
    CHECK(!layout_touch(&r.bot, 900, 900, true, &tx, &ty) && tx == 255 && ty == 191, "arrastando além do canto inferior direito: prende em (255,191)");
    r = layout_compute(LAYOUT_HORIZONTAL, SCALE_INTEGER, false, 1024, 384);
    CHECK(layout_touch(&r.bot, 512 + 256, 192, false, &tx, &ty) && tx == 128 && ty == 96, "lado a lado: o toque é a tela da direita");
    CHECK(!layout_touch(&r.bot, 256, 192, false, &tx, &ty), "lado a lado: a tela da esquerda não é de toque");
    r = layout_compute(LAYOUT_VERTICAL, SCALE_FILL, false, 640, 960);
    CHECK(layout_touch(&r.bot, 640 - 1, 960 - 1, false, &tx, &ty) && tx == 255 && ty == 191, "escala fracionária: o último pixel da janela é (255,191)");
    CHECK(layout_touch(&r.bot, 320, 480 + 240, false, &tx, &ty) && tx == 128 && ty == 96, "escala fracionária: o centro continua no centro");
    int exact = 1;
    for (int x = 0; x < 640; x++) { int a, b2; layout_touch(&r.bot, x, 600, false, &a, &b2); if (a != (int)((long long)x * 256 / 640)) exact = 0; if (x && a < 0) exact = 0; }
    CHECK(exact, "a conversão é monotônica e cobre 0..255 sem buracos");

    /* qual motor vai em cima: o jogo manda (POWCNT1 bit 15) e o ajuste inverte */
    static NDS gg;
    gg.fb[0][0] = 0xFFAA0000; gg.fb[1][0] = 0xFF0000BB;
    gg.powcnt1 = 0x8000;
    CHECK(screen_fb(&gg, true, false)[0] == 0xFFAA0000 && screen_fb(&gg, false, false)[0] == 0xFF0000BB, "bit 15 ligado: o motor A fica em cima");
    gg.powcnt1 = 0;
    CHECK(screen_fb(&gg, true, false)[0] == 0xFF0000BB && screen_fb(&gg, false, false)[0] == 0xFFAA0000, "bit 15 desligado: o motor B fica em cima");
    CHECK(screen_fb(&gg, true, true)[0] == 0xFFAA0000, "'trocar as telas' inverte o que o jogo pediu");
    gg.powcnt1 = 0x8000;
    CHECK(screen_fb(&gg, true, true)[0] == 0xFF0000BB && screen_fb(&gg, false, true)[0] == 0xFFAA0000, "trocar com o bit 15 ligado: B em cima");
  }

  puts("== caneta (mouse) do DS");
  {
    ScreenRects r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 512, 768);
    Pen pen = {false, 0, 0, false, 0, 0};
    SDL_Event e = mmove(300, 500);
    pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down, "mover o mouse sem apertar não toca");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 200, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down, "apertar sobre a tela de cima não toca");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 256, 576); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down && pen.pin && pen.pin_x == 128 && pen.pin_y == 96, "o botão direito não é a caneta: fixa o segundo dedo (aqui no meio da tela de baixo)");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 256, 576); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 128 && pen.y == 96, "esquerdo apertado no meio da tela de baixo: toque em (128,96)");
    e = mmove(300, 500 + 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 150 && pen.y == 108, "arrastar acompanha o mouse");
    e = mmove(900, 900); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 255 && pen.y == 191, "arrastar para fora da tela prende na borda e segue tocando");
    e = mmove(100, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 50 && pen.y == 0, "arrastar por cima da tela de cima também prende (y = 0)");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 100, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down, "soltar o botão direito não solta a caneta");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 100, 100); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down, "soltar o esquerdo levanta a caneta");
    e = mmove(300, 600); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down && pen.x == 50, "depois de soltar, mover não faz nada");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 10, 10); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.pin, "o segundo clique direito solta o dedo fixo, mesmo fora da tela de toque");
    pen_release(&pen);
    /* tela de alta densidade: o SDL dá posições em pontos e o renderizador trabalha em pixels (2x aqui) */
    ScreenRects r2 = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 1024, 1536);
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 256, 576); pen_event(&pen, &e, &r2.bot, 2, 2);
    CHECK(pen.down && pen.x == 128 && pen.y == 96, "janela com escala 2x de pixels por ponto: o mesmo clique dá o mesmo toque");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 0, 0); pen_event(&pen, &e, &r2.bot, 2, 2);
    /* a caneta chega ao jogo: o toque aparece no registrador de teclas do ARM7 e na tela de toque lida por SPI */
    static NDS gg2;
    nds_set_touch(&gg2, true, 128, 96);
    CHECK(gg2.pen && gg2.pen_x == 128 && gg2.pen_y == 96, "nds_set_touch guarda o ponto");
    nds_set_touch(&gg2, true, 999, -5);
    CHECK(gg2.pen_x == 255 && gg2.pen_y == 0, "ponto fora da tela é limitado a 0-255 x 0-191");
  }

  puts("== segundo dedo (botão direito): o jogo lê o ponto médio");
  {
    ScreenRects r = layout_compute(LAYOUT_VERTICAL, SCALE_INTEGER, false, 512, 768);
    Pen pen = {false, 0, 0, false, 0, 0};
    int x = -1, y = -1;
    SDL_Event e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 256, 200); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.pin && !pen_point(&pen, &x, &y), "o botão direito sobre a tela de cima não fixa nada");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 256, 576); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen_point(&pen, &x, &y) && x == 128 && y == 96, "só o dedo fixo: o toque fica no ponto fixado, como um polegar parado");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 356, 676); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.down && pen.x == 178 && pen.y == 146 && pen_point(&pen, &x, &y) && x == 153 && y == 121, "com o esquerdo também: o jogo lê o ponto médio dos dois dedos, (128,96) e (178,146) dão (153,121)");
    e = mmove(456, 576); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen_point(&pen, &x, &y) && x == 178 && y == 96, "arrastar o esquerdo move o ponto médio (o dedo fixo não anda): (228,96) com (128,96) dá (178,96)");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 456, 576); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.pin && pen_point(&pen, &x, &y) && x == 178, "soltar o botão direito NÃO solta o dedo fixo (ele fica até o próximo clique direito)");
    e = mbtn(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 456, 576); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.down && pen_point(&pen, &x, &y) && x == 128 && y == 96, "levantar o esquerdo deixa só o dedo fixo tocando em (128,96)");
    e = mmove(400, 500); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen_point(&pen, &x, &y) && x == 128 && y == 96, "mexer o mouse sem apertar não move o dedo fixo");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 20, 600); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(!pen.pin && !pen_point(&pen, &x, &y), "o clique direito seguinte solta o dedo fixo: o toque some");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 256, 576); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen_point(&pen, &x, &y) && x == 128 && y == 96, "sem o dedo fixo o esquerdo é o toque de sempre");
    e = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 0, 384); pen_event(&pen, &e, &r.bot, 1, 1);
    CHECK(pen.pin && pen.pin_x == 0 && pen.pin_y == 0 && pen_point(&pen, &x, &y) && x == 64 && y == 48, "dedo fixo no canto (0,0) e esquerdo no meio dão (64,48)");
    pen_release(&pen);
    CHECK(!pen.down && !pen.pin && !pen_point(&pen, &x, &y), "soltar tudo (menu, perda de foco, reinício) levanta os dois dedos");
    /* a marca do dedo fixo: cruz branca com contorno escuro no ponto fixado, e nada quando não há dedo fixo */
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, 512, 768, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *ren = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
    CHECK(ren != NULL, "renderizador de software para conferir a marca");
    if (ren) {
      SDL_SetRenderDrawColor(ren, 10, 20, 30, 255); SDL_RenderClear(ren);
      Pen mk = {false, 0, 0, false, 0, 0}; mk.pin = true; mk.pin_x = 128; mk.pin_y = 96;
      pen_marker_draw(ren, &r.bot, &mk);
      SDL_RenderPresent(ren);
      uint32_t *px = (uint32_t *)surf->pixels; int pitch = surf->pitch / 4;
      CHECK(px[576 * pitch + 256] == 0xFFFFFFFFu && px[576 * pitch + 260] == 0xFFFFFFFFu && px[570 * pitch + 256] == 0xFFFFFFFFu, "a marca é branca no centro e nos braços da cruz (em 256,576 na janela de 512x768)");
      CHECK(px[577 * pitch + 262] == 0xFF000000u && px[576 * pitch + 270] == 0xFF0A141Eu, "tem contorno escuro ao lado do traço e não passa do braço (7 px)");
      SDL_SetRenderDrawColor(ren, 10, 20, 30, 255); SDL_RenderClear(ren);
      mk.pin = false; pen_marker_draw(ren, &r.bot, &mk);
      SDL_RenderPresent(ren);
      CHECK(px[576 * pitch + 256] == 0xFF0A141Eu, "sem dedo fixo nada é desenhado");
      SDL_DestroyRenderer(ren);
    }
    if (surf) SDL_FreeSurface(surf);
  }

  puts("== controle desconectado com botão apertado");
  settings_defaults(&S);
  btn(SDL_CONTROLLER_BUTTON_DPAD_UP, 1);
  CHECK(poll(&t) == KEY_UP, "botão apertado antes de desconectar");
  SDL_JoystickDetachVirtual(idx);
  pump();
  CHECK(pad_count() == 0, "evento REMOVED fechou o controle");
  CHECK(pad_poll(&S, &t) == 0 && !t, "sem controle: nada fica preso apertado");

  remove(CFG);
  SDL_Quit();
  puts("== perfil (--perfil N)");
  {
    char out[64];
    profile_path(out, sizeof out, "/a/b/jogo.sav", 1);
    CHECK(!strcmp(out, "/a/b/jogo.sav"), "perfil 1 usa o caminho de sempre (os saves que já existem continuam valendo)");
    profile_path(out, sizeof out, "/a/b/jogo.sav", 2);
    CHECK(!strcmp(out, "/a/b/jogo-perfil2.sav"), "perfil 2 acrescenta -perfil2 antes da extensão");
    profile_path(out, sizeof out, "/a.b/jogo", 3);
    CHECK(!strcmp(out, "/a.b/jogo-perfil3"), "ponto só na pasta não conta como extensão");
    profile_path(out, sizeof out, "jogo.sav", 4);
    CHECK(!strcmp(out, "jogo-perfil4.sav"), "caminho relativo");
    profile_path(out, 12, "/a/b/jogo.sav", 2);
    CHECK(strlen(out) == 11, "buffer pequeno: o caminho é cortado, sem estourar");
    g_profile = 1;
    CHECK(!strcmp(window_title(), GAME_NAME), "título da janela sem perfil");
    g_profile = 2;
    CHECK(strstr(window_title(), "(perfil 2)") != NULL, "título da janela com o número do perfil");
    g_profile = 1;
    int p = 0;
    bool au = true;
    CHECK(parse_profile_arg("3", &p, &au) && p == 3 && !au, "--perfil 3: perfil fixo");
    CHECK(parse_profile_arg("auto", &p, &au) && p == 1 && au, "--perfil auto: começa no perfil 1 e segue para o primeiro livre");
    CHECK(!parse_profile_arg("0", &p, &au) && !parse_profile_arg("5", &p, &au) && !parse_profile_arg("-1", &p, &au) && !parse_profile_arg("", &p, &au) &&
          !parse_profile_arg("2x", &p, &au) && !parse_profile_arg("Auto", &p, &au), "fora de 1 a 4, vazio, com sobra de texto ou outro nome: recusado");
    CHECK(p == 1 && au, "...e o argumento recusado não mexe nos valores");
    CHECK(profile_after_busy(1, true, true) == 2 && profile_after_busy(3, true, true) == 4, "auto: o perfil ocupado manda para o seguinte");
    CHECK(profile_after_busy(4, true, true) == 0, "auto: com o perfil 4 também ocupado, desiste");
    CHECK(profile_after_busy(1, false, true) == 0 && profile_after_busy(2, false, true) == 0, "perfil fixo ocupado: desiste, sem tentar outro");
  }

  puts("== relógio do console (funções puras)");
  {
    ClockFields f;
    CHECK(clock_days_in_month(2000, 2) == 29 && clock_days_in_month(2024, 2) == 29 && clock_days_in_month(2023, 2) == 28 &&
          clock_days_in_month(2025, 4) == 30 && clock_days_in_month(2025, 1) == 31, "dias do mês: fevereiro bissexto (2000, 2024) e comum (2023), abril 30, janeiro 31");
    clock_fields(1709211909, &f);
    CHECK(f.year == 2024 && f.month == 2 && f.day == 29 && f.hour == 13 && f.minute == 5, "1709211909 é 2024-02-29 13:05");
    CHECK(clock_from_fields(&f) == 1709211900, "juntar os campos volta ao mesmo instante, com os segundos zerados");
    clock_fields(946684800, &f);
    CHECK(f.year == 2000 && f.month == 1 && f.day == 1 && f.hour == 0 && f.minute == 0, "início da faixa: 2000-01-01 00:00");
    clock_fields(4102444799, &f);
    CHECK(f.year == 2099 && f.month == 12 && f.day == 31 && f.hour == 23 && f.minute == 59, "fim da faixa: 2099-12-31 23:59");
    CHECK(clock_in_range(946684800) && !clock_in_range(946684799) && clock_in_range(4102444799) && !clock_in_range(4102444800), "a faixa é de 2000-01-01 a 2099-12-31");
    ClockCfg pc = {false, 0}, set = {true, -5400}, far = {true, 5000000000LL};
    CHECK(clock_naive(&set, 1000000000) == 1000000000 - 5400, "horário específico: tempo real mais o deslocamento");
    CHECK(clock_naive(&set, 1000000060) - clock_naive(&set, 1000000000) == 60, "...e um minuto real é um minuto no relógio: ele anda, não congela");
    setenv("TZ", "UTC+3", 1); tzset(); /* POSIX: três horas a oeste de Greenwich */
    CHECK(clock_naive(&pc, 1709211909) == 1709211909 - 3 * 3600, "relógio do PC: a hora local (fuso UTC-3)");
    setenv("TZ", "EST5EDT", 1); tzset();
    CHECK(clock_naive(&pc, 1720000000) == 1720000000 - 4 * 3600, "relógio do PC em julho: horário de verão (UTC-4)");
    CHECK(clock_naive(&pc, 1706000000) == 1706000000 - 5 * 3600, "relógio do PC em janeiro: UTC-5");
    unsetenv("TZ"); tzset();
    ClockCfg alvo = {true, clock_offset_for(1700000000, 1000000000)};
    CHECK(alvo.offset == 700000000 && clock_naive(&alvo, 1000000000) == 1700000000, "clock_offset_for faz o relógio mostrar o instante pedido agora");
    CHECK(!clock_cfg_ok(&far, 1000000000) && clock_cfg_ok(&set, 1700000000), "um deslocamento que leva o relógio para fora de 2000-2099 é recusado");
    ClockCfg huge = {true, INT64_MAX}, tiny = {true, INT64_MIN};
    CHECK(!clock_cfg_ok(&huge, 1700000000) && !clock_cfg_ok(&tiny, 1700000000), "deslocamentos gigantes (limites de 64 bits) são recusados sem estourar a conta");
    ClockFields a = {2024, 1, 31, 23, 59};
    clock_field_step(&a, CF_HOUR, 1); CHECK(a.hour == 0 && a.day == 31, "hora: 23 + 1 dá a volta para 0, sem mexer no dia");
    clock_field_step(&a, CF_MINUTE, 1); CHECK(a.minute == 0, "minuto: 59 + 1 dá a volta para 0");
    clock_field_step(&a, CF_MINUTE, -1); CHECK(a.minute == 59, "minuto: 0 - 1 dá a volta para 59");
    clock_field_step(&a, CF_MONTH, 1); CHECK(a.month == 2 && a.day == 29, "31 de janeiro + 1 mês: fevereiro, e o dia cabe (29 em 2024)");
    a = (ClockFields){2023, 1, 31, 0, 0};
    clock_field_step(&a, CF_MONTH, 1); CHECK(a.month == 2 && a.day == 28, "...e 28 em 2023");
    a = (ClockFields){2024, 2, 29, 0, 0};
    clock_field_step(&a, CF_YEAR, 1); CHECK(a.year == 2025 && a.day == 28, "29/02/2024 + 1 ano: 28/02/2025");
    a = (ClockFields){2099, 12, 31, 0, 0};
    clock_field_step(&a, CF_YEAR, 1); CHECK(a.year == 2000, "ano: 2099 + 1 dá a volta para 2000");
    clock_field_step(&a, CF_YEAR, -1); CHECK(a.year == 2099, "ano: 2000 - 1 dá a volta para 2099");
    clock_field_step(&a, CF_MONTH, 1); CHECK(a.month == 1 && a.year == 2099, "mês: dezembro + 1 dá a volta para janeiro (sem mexer no ano)");
    a = (ClockFields){2023, 2, 28, 0, 0};
    clock_field_step(&a, CF_DAY, 1); CHECK(a.day == 1, "dia: 28 de fevereiro de 2023 + 1 dá a volta para 1");
    clock_field_step(&a, CF_DAY, -1); CHECK(a.day == 28, "dia: 1 - 1 dá a volta para 28 (fevereiro de 2023)");
  }

  puts("== relógio nas configurações");
  {
    Settings a, b;
    settings_defaults(&a);
    CHECK(!a.clock.set && a.clock.offset == 0 && !a.clock_temp, "padrão: relógio do PC");
    a.clock = (ClockCfg){true, -5400};
    CHECK(settings_save(&a, CFG), "salvou com horário específico");
    settings_defaults(&b); settings_load(&b, CFG);
    CHECK(b.clock.set && b.clock.offset == -5400, "horário específico e deslocamento voltam do arquivo");
    a.clock = (ClockCfg){false, 0};
    settings_save(&a, CFG); settings_defaults(&b); settings_load(&b, CFG);
    CHECK(!b.clock.set, "modo PC volta como PC");
    FILE *cf = fopen(CFG, "w"); fputs("clock=set\nclock_offset=99999999999\n", cf); fclose(cf);
    settings_defaults(&b); settings_load(&b, CFG);
    CHECK(!b.clock.set && b.clock.offset == 0, "deslocamento que leva o relógio para fora de 2000-2099: volta para o relógio do PC");
    cf = fopen(CFG, "w"); fputs("clock=set\nclock_offset=abc\n", cf); fclose(cf);
    settings_defaults(&b); b.clock.offset = 123; settings_load(&b, CFG);
    CHECK(b.clock.set && b.clock.offset == 123, "deslocamento ilegível no arquivo é ignorado");
    settings_defaults(&a);
    a.clock = (ClockCfg){true, 3600}; a.clock_temp = true; a.clock_keep = (ClockCfg){false, 0};
    settings_save(&a, CFG); settings_defaults(&b); settings_load(&b, CFG);
    CHECK(!b.clock.set, "o relógio de --clock (sessão) não vai para o arquivo: grava o que estava antes");
    remove(CFG);
  }

  puts("== menu: data e hora");
  {
    Menu k; Settings s;
    settings_defaults(&s); remove(CFG);
    memset(&k, 0, sizeof k); menu_open(&k);
    int seen = 0;
    for (int i = 0; i < MI_COUNT * 2; i++) { press(&k, &s, SDL_SCANCODE_DOWN); seen += k.sel == MI_CLOCK; }
    CHECK(seen == 0, "item escondido (jogos da 1ª geração): a navegação pula 'Data e hora'");
    k.clock_mode = CLOCK_NONE; menu_open(&k);
    for (int guard = 0; k.sel != MI_CLOCK && guard < MI_COUNT; guard++) press(&k, &s, SDL_SCANCODE_DOWN);
    CHECK(k.sel == MI_CLOCK, "cartucho sem relógio: o item aparece na lista");
    CHECK(ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true) == MR_NONE && k.scr == SCR_MAIN && k.msg[0], "...mas escolher avisa e não abre a tela");
    k.clock_mode = CLOCK_ON; menu_open(&k);
    for (int guard = 0; k.sel != MI_CLOCK && guard < MI_COUNT; guard++) press(&k, &s, SDL_SCANCODE_DOWN);
    CHECK(ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true) == MR_NONE && k.scr == SCR_CLOCK && k.sel == CK_MODE && !k.draft_set, "Enter em 'Data e hora' abre a tela, em 'Relógio', no modo do PC");
    press(&k, &s, SDL_SCANCODE_RIGHT); CHECK(k.draft_set, "direita no modo: passa para horário específico");
    press(&k, &s, SDL_SCANCODE_LEFT); CHECK(!k.draft_set, "esquerda: volta para o relógio do PC");
    press(&k, &s, SDL_SCANCODE_DOWN); CHECK(k.sel == CK_DAY, "baixo: Dia");
    press(&k, &s, SDL_SCANCODE_RIGHT); CHECK(k.draft_set, "mexer num campo pede um horário específico, partindo da hora de agora");
    k.draft = (ClockFields){2030, 1, 31, 23, 59}; /* determinístico: o resto do teste não depende de que dia é hoje */
    press(&k, &s, SDL_SCANCODE_DOWN); CHECK(k.sel == CK_MONTH, "baixo: Mês");
    press(&k, &s, SDL_SCANCODE_RIGHT); CHECK(k.draft.month == 2 && k.draft.day == 28, "mês + 1: fevereiro de 2030, e o dia se ajusta (28)");
    press(&k, &s, SDL_SCANCODE_DOWN); press(&k, &s, SDL_SCANCODE_DOWN); CHECK(k.sel == CK_HOUR, "baixo, baixo: Hora (passou pelo Ano)");
    press(&k, &s, SDL_SCANCODE_RIGHT); CHECK(k.draft.hour == 0, "hora: 23 + 1 dá a volta para 0");
    press(&k, &s, SDL_SCANCODE_DOWN); press(&k, &s, SDL_SCANCODE_LEFT); CHECK(k.draft.minute == 58, "minuto - 1: 58");
    CHECK(s.clock.set == false, "nada foi aplicado ainda: as configurações continuam como estavam");
    press(&k, &s, SDL_SCANCODE_ESCAPE);
    CHECK(k.scr == SCR_MAIN && k.sel == MI_CLOCK && !s.clock.set, "Esc volta sem aplicar");
    ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true);
    k.draft_set = true; k.draft = (ClockFields){2030, 6, 15, 8, 30};
    for (int guard = 0; k.sel != CK_APPLY && guard < CK_COUNT; guard++) press(&k, &s, SDL_SCANCODE_DOWN);
    int64_t antes = (int64_t)time(NULL);
    CHECK(ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true) == MR_CLOCK, "Aplicar devolve MR_CLOCK (o jogo precisa saber)");
    int64_t depois = (int64_t)time(NULL), alvo = clock_from_fields(&k.draft);
    int64_t agora = clock_naive(&s.clock, depois);
    CHECK(s.clock.set && agora >= alvo && agora <= alvo + (depois - antes) + 1, "o relógio passa a mostrar o horário escolhido, e continua andando a partir dele");
    CHECK(k.scr == SCR_MAIN && k.sel == MI_CLOCK && k.msg[0], "volta para a tela principal, com um aviso");
    Settings salvo; settings_defaults(&salvo); settings_load(&salvo, CFG);
    CHECK(salvo.clock.set && salvo.clock.offset == s.clock.offset, "o horário específico foi gravado no arquivo na hora");
    ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true);
    CHECK(k.scr == SCR_CLOCK && k.draft_set && k.draft.year == 2030 && k.draft.month == 6, "reabrir a tela mostra o horário específico que está valendo");
    press(&k, &s, SDL_SCANCODE_LEFT); CHECK(!k.draft_set, "esquerda no modo: volta para o relógio do PC");
    for (int guard = 0; k.sel != CK_APPLY && guard < CK_COUNT; guard++) press(&k, &s, SDL_SCANCODE_DOWN);
    s.clock_temp = true; s.clock_keep = (ClockCfg){true, 123}; /* como depois de --clock */
    CHECK(ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true) == MR_CLOCK && !s.clock.set && !s.clock_temp, "Aplicar no modo do PC volta para o relógio do PC e encerra o relógio de --clock");
    settings_defaults(&salvo); settings_load(&salvo, CFG);
    CHECK(!salvo.clock.set, "...e é isso que vai para o arquivo (não o valor guardado antes do --clock)");
    ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true);
    for (int guard = 0; k.sel != CK_BACK && guard < CK_COUNT; guard++) press(&k, &s, SDL_SCANCODE_DOWN);
    CHECK(ev(&k, &s, kdown(SDL_SCANCODE_RETURN), true) == MR_NONE && k.scr == SCR_MAIN, "'Voltar' sai da tela sem aplicar");
    remove(CFG);
  }

  puts("== janela: sem aceleração de vídeo, sem som, --scale absurdo");
  CHECK(scale_arg("3") == 3 && scale_arg("0") == 0 && scale_arg("-3") == 0 && scale_arg("abc") == 0, "--scale: número normal passa; negativo e texto viram 0 (tamanho padrão)");
  CHECK(scale_arg("2000000000") == MAX_SCALE && scale_arg("99999999999999999999") == MAX_SCALE, "--scale: um número absurdo é limitado (a conta do tamanho da janela não estoura)");
  /* o driver de vídeo dummy só tem o renderizador de software, e um driver de áudio que não existe faz o SDL_Init de áudio falhar: o jogo tem de abrir assim mesmo */
  SDL_setenv("SDL_AUDIODRIVER", "nonexistent", 1);
  {
    static NDS w;
    char rom[96];
    snprintf(rom, sizeof rom, PN_TMP GAME_BIN "_window_test_%d.nds", (int)getpid());
    uint8_t *m = calloc(1, 0x4000);
    m[0x21] = 0x02; m[0x27] = 0x02; m[0x2B] = 0x02; m[0x2C] = 0x10; /* a ROM mínima do engine_test: ARM9 de 16 bytes em 0x200, vai para 0x02000000 */
    FILE *rf = fopen(rom, "wb"); fwrite(m, 1, 0x4000, rf); fclose(rf);
    free(m);
    CHECK(nds_load_profile(&w, rom, "", 1), "a ROM sintética abre");
    CHECK(window_loop(&w, rom, "", 1, 3, CFG) == 0, "a janela abre e roda 3 quadros sem renderizador acelerado e sem som");
    CHECK(!w.hr && !g_hires && !pool_n && !pool_mx && !hr_tex, "ao fechar a janela a alta resolução solta o motor, as threads e a textura");
    { /* a alta resolução na janela: o 3D só com a cor de fundo (vermelho), e a imagem do aparelho pintada de verde depois de cada quadro, para se saber qual das duas a janela mostra */
      SDL_Init(SDL_INIT_VIDEO);
      SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, 512, 768, 32, SDL_PIXELFORMAT_ARGB8888);
      View v;
      view_init(&v, SDL_CreateSoftwareRenderer(sf));
      SDL_Texture *tex = SDL_CreateTexture(v.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H * 2);
      ScreenRects r = {{0, 0, 512, 384}, {0, 384, 512, 384}};
      Settings c;
      settings_defaults(&c);
      SDL_setenv("PN_THREADS", "3", 1);
      hires_open(1);
      CHECK(g_hires && pool_n == 2, "PN_THREADS=3: duas threads além da principal");
#define QUADROS(n) do { for (int q_ = 0; q_ < (n); q_++) nds_run_frame(&w); for (int q_ = 0; q_ < SCREEN_W * SCREEN_H; q_++) { w.fb[0][q_] = 0xFF00FF00u; w.fb[1][q_] = 0xFF0000FFu; } } while (0)
#define DESENHA() do { draw_screens(&v, tex, &w, &c, &r); SDL_RenderFlush(v.ren); } while (0)
#define PONTO(x, y) (((uint32_t *)sf->pixels)[(y) * (sf->pitch / 4) + (x)] & 0xFFFFFF)
      bus9_wr16(&w, 0x04000304, 0x820F);                 /* as duas telas, o 3D e o motor A em cima */
      bus9_wr32(&w, 0x04000000, 0x00010108);             /* motor A: só o fundo 0, que é o 3D */
      bus9_wr32(&w, 0x04000350, 0x001F | 31u << 16);     /* a cor de fundo do 3D */
      bus9_wr32(&w, 0x04000540, 0);
      QUADROS(2); DESENHA();
      CHECK(w.hr == g_hires && hires_scale(g_hires) == 4 && PONTO(100, 100) == 0x00FF00, "o primeiro desenho liga a alta resolução (2x com o dobro de pontos) e ainda mostra a imagem do aparelho");
      QUADROS(3); DESENHA();
      CHECK(PONTO(0, 0) == 0xFF0000 && PONTO(511, 383) == 0xFF0000 && PONTO(100, 500) == 0x0000FF, "daí em diante a tela de cima é a da alta resolução, inteira, e a de baixo a do aparelho");
      CHECK(hr_w == 512 && hr_h == 384, "...com um pixel da imagem para cada pixel da janela");
      SDL_Texture *t0 = hr_tex;
      bus9_wr32(&w, 0x04000350, 0x7C00 | 31u << 16); bus9_wr32(&w, 0x04000540, 0);
      QUADROS(3); DESENHA();
      CHECK(PONTO(100, 100) == 0x0000FF && hr_tex == t0, "a imagem nova vai para a mesma textura");
      /* no turbo com captura o motor desenha a cena num quadro que não vai para a janela: a alta resolução a deixa para o primeiro que for */
      bus9_wr32(&w, 0x04000350, 0x03E0 | 31u << 16); bus9_wr32(&w, 0x04000540, 0);
      nds_set_draw(&w, false, false); w.cap_recent = 9; QUADROS(1);
      nds_set_draw(&w, true, true); w.cap_recent = 0; QUADROS(1);
      { int iw, ih; const uint32_t *im = hires_image(g_hires, &iw, &ih); CHECK(im && im[0] == 0xFF00FF00u, "a cena que ficou para depois num quadro pulado é desenhada no quadro seguinte"); }
      { static ClockCfg a, b;
        CHECK(restart_machine(&w, rom, "", &a, &b) && w.hr == g_hires && !hires_image(g_hires, &(int){0}, &(int){0}), "reiniciar o jogo: a alta resolução passa para o aparelho novo, sem a imagem do antigo"); }
      bus9_wr16(&w, 0x04000304, 0x020F);                 /* o motor A na tela de baixo */
      bus9_wr32(&w, 0x04000000, 0x00010108); bus9_wr32(&w, 0x04000350, 0x001F | 31u << 16); bus9_wr32(&w, 0x04000540, 0);
      QUADROS(12); DESENHA();
      CHECK(PONTO(100, 100) == 0x0000FF && PONTO(0, 384) == 0xFF0000 && PONTO(511, 767) == 0xFF0000, "com o 3D na tela de baixo, é ela que sai em alta resolução");
      c.resolution = 1; DESENHA();
      CHECK(w.hr && hires_scale(g_hires) == 2 && PONTO(100, 500) == 0xFF0000, "resolução original com as bordas suavizadas continua ligada");
      c.smooth_edges = false; DESENHA();
      CHECK(!w.hr && PONTO(100, 500) == 0x00FF00, "resolução original sem suavizar desliga: a imagem é a do aparelho");
      c.extra_frame = true; DESENHA();
      CHECK(w.hr && w.g3.mid, "...mas o quadro extra a mantém ligada: é ela que o desenha");
      normal_speed = false; DESENHA();
      CHECK(w.hr && !w.g3.mid, "no turbo não há quadro extra");
      normal_speed = true; c.extra_frame = false; DESENHA();
      CHECK(!w.hr && !w.g3.mid, "desligado, os dois saem");
      c.resolution = 3; QUADROS(1); DESENHA(); QUADROS(3); DESENHA();
      CHECK(w.hr && hr_w == 768 && PONTO(100, 500) == 0xFF0000, "3x fixa: a imagem tem 3x mesmo numa janela de 2x");
      hires_close(&w);
      DESENHA();
      CHECK(!w.hr && !pool_n && PONTO(100, 500) == 0x00FF00, "sem a alta resolução (faltou memória) a janela mostra a imagem do aparelho");
      SDL_DestroyTexture(hr_tex); hr_tex = NULL;
      view_free(&v);
      SDL_DestroyTexture(tex); SDL_DestroyRenderer(v.ren); SDL_FreeSurface(sf);
#undef QUADROS
#undef DESENHA
#undef PONTO
    }
    { /* o R3 no laço de verdade: aberto o menu, o aparelho para; apertado de novo, o jogo segue */
      SDL_Event k3, q;
      memset(&k3, 0, sizeof k3); k3.type = SDL_CONTROLLERBUTTONDOWN; k3.cbutton.button = SDL_CONTROLLER_BUTTON_RIGHTSTICK;
      memset(&q, 0, sizeof q); q.type = SDL_QUIT;
      SDL_Init(SDL_INIT_VIDEO);
      SDL_PushEvent(&k3); SDL_PushEvent(&q);
      int64_t t3 = w.now;
      CHECK(window_loop(&w, rom, "", 1, 3, CFG) == 0 && w.now == t3, "R3 na janela abre o menu: o jogo não anda");
      SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER);
      SDL_PushEvent(&k3); SDL_PushEvent(&k3);
      SDL_AddTimer(3000, fecha_jogo, NULL); /* se o menu não fechasse, o laço não acabaria */
      CHECK(window_loop(&w, rom, "", 1, 3, CFG) == 0 && w.now > t3, "...e o segundo aperto o fecha: o jogo segue");
    }
    /* "Reiniciar o jogo" dentro da janela: Esc, cima, cima e Enter já estão na fila quando o laço começa (Esc abre o menu, cima duas vezes dá a volta até o item acima de "Sair do jogo", Enter o escolhe); o aparelho volta
     * ao zero e o laço ainda roda os 3 quadros que sobram */
    SDL_Init(SDL_INIT_VIDEO);
    SDL_Event k;
    /* o segundo dedo na janela de verdade: o botão direito fixa um toque em (100,50), o esquerdo toca em (200,150) e o jogo recebe o PONTO MÉDIO (150,100) */
    SDL_SetEventFilter(sem_foco_perdido, NULL);
    k = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 32 + 100, 192 + 50); SDL_PushEvent(&k); /* a janela de 1x tem 320x384, e a tela de toque (256x192) começa em 32,192 */
    k = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 32 + 200, 192 + 150); SDL_PushEvent(&k);
    CHECK(window_loop(&w, rom, "", 1, 3, CFG) == 0 && w.pen && w.pen_x == 150 && w.pen_y == 100, "na janela, o dedo fixo (botão direito) e o esquerdo chegam ao jogo como o ponto médio dos dois");
    SDL_Init(SDL_INIT_VIDEO); /* o laço da janela termina com SDL_Quit */
    SDL_SetEventFilter(sem_foco_perdido, NULL);
    k = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 32 + 100, 192 + 50); SDL_PushEvent(&k); /* fixa... */
    k = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 5, 5); SDL_PushEvent(&k); /* ...e solta com o segundo clique direito, mesmo fora da tela de toque */
    k = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 32 + 200, 192 + 150); SDL_PushEvent(&k);
    CHECK(window_loop(&w, rom, "", 1, 3, CFG) == 0 && w.pen && w.pen_x == 200 && w.pen_y == 150, "...e sem o dedo fixo o toque volta a ser o do esquerdo");
    SDL_Init(SDL_INIT_VIDEO);
    k = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 32 + 100, 192 + 50); SDL_PushEvent(&k); /* sem o filtro, o "perdeu o foco" que o driver manda solta os dois dedos */
    k = mbtn(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 32 + 200, 192 + 150); SDL_PushEvent(&k);
    CHECK(window_loop(&w, rom, "", 1, 3, CFG) == 0 && !w.pen, "perder o foco da janela solta o dedo fixo e o esquerdo (o botão pode ter sido solto fora dela)");
    SDL_Init(SDL_INIT_VIDEO);
    k = kdown(SDL_SCANCODE_ESCAPE); SDL_PushEvent(&k);
    k = kdown(SDL_SCANCODE_UP); SDL_PushEvent(&k);
    k = kdown(SDL_SCANCODE_UP); SDL_PushEvent(&k);
    k = kdown(SDL_SCANCODE_RETURN); SDL_PushEvent(&k);
    for (int i = 0; i < 10; i++) nds_run_frame(&w);
    int64_t antes = w.now;
    CHECK(window_loop(&w, rom, "", 1, 3, CFG) == 0 && !g_dead && w.now < antes, "\"Reiniciar o jogo\" na janela liga o aparelho de novo (o tempo volta ao zero) e o jogo segue rodando");
    nds_free(&w);
    remove(rom);
    remove(CFG);
  }

  { /* o cartucho de GBA do menu (Esc > "Cartucho de GBA"): o que o launcher passa na linha de comando tem de aparecer (antes o menu dizia "nenhum cartucho na pasta" com um cartucho dentro) */
    Settings c;
    settings_defaults(&c);
    char dir[64];
    snprintf(dir, sizeof dir, "s2_menu_%ld", (long)getpid());
    mkdir(dir, 0700);
    snprintf(c.slot2_dir, sizeof c.slot2_dir, "%s", dir);
    Menu m;
    memset(&m, 0, sizeof m);
    g_slot2_rom = g_slot2_sav = NULL;
    g_slot2_off = g_slot2_size = 0;
    g_s2_cli = false;
    slot2_refresh(&m, &c, "jogo.exe");
    CHECK(m.slot2_n == 0 && m.slot2_cur == -1, "cartucho no slot 2: sem pasta com .gba e sem cartucho, a lista fica vazia (o aviso \"nenhum cartucho\" é verdadeiro)");

    /* como o launcher abre o jogo: o executável do jogo de GBA, a faixa da ROM nele e o save de verdade */
    g_slot2_rom = "C:/jogos/Pokemon FireRed/PokemonFireRed.exe";
    g_slot2_off = 2128896; g_slot2_size = 16777216;
    g_slot2_sav = "C:/jogos/Pokemon FireRed/saves/pokemon-firered.sav";
    slot2_remember_cli();
    slot2_refresh(&m, &c, "jogo.exe");
    CHECK(m.slot2_n == 1 && m.slot2_cur == 0 && !strcmp(m.slot2_names[0], "PokemonFireRed"), "o cartucho da linha de comando entra na lista e vem marcado (o menu não diz mais \"nenhum\")");

    /* uma pasta com .gba: o da linha de comando fica ao lado deles, e o marcado continua sendo o ligado de verdade */
    char a[128], b[128];
    snprintf(a, sizeof a, "%s/Alfa.gba", dir); snprintf(b, sizeof b, "%s/Zeta.gba", dir);
    FILE *fa = fopen(a, "wb"), *fb = fopen(b, "wb");
    if (fa) fclose(fa);
    if (fb) fclose(fb);
    slot2_refresh(&m, &c, "jogo.exe");
    CHECK(m.slot2_n == 3 && m.slot2_cur >= 0 && !strcmp(m.slot2_names[m.slot2_cur], "PokemonFireRed"), "com .gba na pasta, a lista tem os três e o marcado é o do launcher");

    /* trocar para um .gba da pasta: o cartucho passa a ser ele, inteiro, sem faixa nem o save do launcher; fica gravado nas configurações */
    for (int i = 0; i < m.slot2_n; i++) if (!strcmp(m.slot2_names[i], "Zeta")) m.slot2_cur = i;
    slot2_choose(&m, &c, "saves/pokemon-platinum.sav");
    CHECK(g_slot2_rom && !strcmp(g_slot2_rom, b) && g_slot2_off == 0 && g_slot2_size == 0 && !strcmp(c.slot2, b), "escolher um .gba da pasta: o caminho dele, sem faixa, e a escolha vai para as configurações");
    CHECK(g_slot2_sav && strstr(g_slot2_sav, "slot2-Zeta.sav"), "...e o save é o 'slot2-<nome>.sav' ao lado do save do DS");
    slot2_refresh(&m, &c, "jogo.exe");
    CHECK(m.slot2_cur >= 0 && !strcmp(m.slot2_names[m.slot2_cur], "Zeta") && m.slot2_n == 3, "depois da troca o marcado é o escolhido e o do launcher segue na lista");

    /* voltar ao cartucho do launcher: a faixa e o save dele voltam, e nada dele vai para as configurações */
    for (int i = 0; i < m.slot2_n; i++) if (!strcmp(m.slot2_names[i], "PokemonFireRed")) m.slot2_cur = i;
    slot2_choose(&m, &c, "saves/pokemon-platinum.sav");
    CHECK(g_slot2_rom && !strcmp(g_slot2_rom, "C:/jogos/Pokemon FireRed/PokemonFireRed.exe") && g_slot2_off == 2128896 && g_slot2_size == 16777216, "voltar ao do launcher: o executável com a faixa da ROM (e não o arquivo inteiro como ROM)");
    CHECK(g_slot2_sav && !strcmp(g_slot2_sav, "C:/jogos/Pokemon FireRed/saves/pokemon-firered.sav"), "...e o save de verdade do jogo de GBA (não um 'slot2-...sav' ao lado do DS)");
    CHECK(c.slot2[0] == 0, "o cartucho do launcher não é gravado nas configurações (vale só nesta sessão)");

    /* "Nenhum": tira o cartucho; o do launcher continua oferecido para voltar */
    m.slot2_cur = -1;
    slot2_choose(&m, &c, "saves/pokemon-platinum.sav");
    slot2_refresh(&m, &c, "jogo.exe");
    CHECK(g_slot2_rom == NULL && m.slot2_cur == -1 && m.slot2_n == 3, "\"Nenhum\" tira o cartucho e o marcado fica em nenhum, com a lista intacta");

    remove(a); remove(b);
    rmdir(dir);
    g_slot2_rom = g_slot2_sav = NULL;
    g_slot2_off = g_slot2_size = 0;
    g_s2_cli = false;
  }

  printf(fails ? "\n%d FALHA(S)\n" : "\ntodos os testes passaram\n", fails);
  return fails != 0;
}
