#include "selftest.hpp"

#include <algorithm>
#include <SDL3/SDL.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

#include "app.hpp"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "embed.h"
#include "fonts.hpp"
#include "lang.hpp"
#include "layout.hpp"
#include "nativedlg.hpp"
#include "theme.hpp"
#include "view.hpp"
#include "widgets.hpp"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wunused-function"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb/stb_image_write.h"
#pragma GCC diagnostic pop


namespace fs = std::filesystem;

namespace {

int g_checks = 0, g_fails = 0;

void check_impl(bool ok, const char *file, int line, const char *expr, const char *fmt = nullptr, ...) {
  g_checks++;
  if (ok) return;
  g_fails++;
  fprintf(stderr, "FALHOU %s:%d: %s  ", file, line, expr);
  if (fmt) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
  }
  fputc(0x0A, stderr);
}
#define CHECK(c, ...) check_impl((c), __FILE__, __LINE__, #c, ##__VA_ARGS__)

std::string J(const std::string &a, const std::string &b) { return path_join(a, b); }

// uma trava como a do motor (um byte do <save>.lock, exclusiva e sem espera): enquanto ela é segurada o launcher vê o perfil como aberto em outra janela
struct Trava { void *h = nullptr; };
Trava segura_trava(const std::string &path) {
  Trava t;
#ifdef _WIN32
  HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  OVERLAPPED ov;
  memset(&ov, 0, sizeof ov);
  if (h != INVALID_HANDLE_VALUE && LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &ov)) t.h = h;
#else
  int fd = open(path.c_str(), O_RDWR | O_CREAT, 0666);
  if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) == 0) t.h = (void *)(intptr_t)(fd + 1);
#endif
  return t;
}
void solta_trava(Trava t) {
#ifdef _WIN32
  CloseHandle((HANDLE)t.h);
#else
  close((int)(intptr_t)t.h - 1);
#endif
}

bool isdir(const std::string &p) { return pkn_is_dir(p.c_str()) != 0; }

bool exists(const std::string &p) {
  std::error_code ec;
  return fs::exists(fs::u8path(p), ec);
}

std::vector<uint8_t> read_all(const std::string &p) {
  std::vector<uint8_t> v;
  uint64_t n;
  if (pkn_file_size(p.c_str(), &n) != 0) return v;
  FILE *f = pkn_fopen(p.c_str(), "rb");
  if (!f) return v;
  v.resize((size_t)n);
  if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear();
  fclose(f);
  return v;
}

bool write_all(const std::string &p, const void *d, size_t n) {
  pkn_mkdir_p(path_dir(p).c_str());
  FILE *f = pkn_fopen(p.c_str(), "wb");
  if (!f) return false;
  bool ok = fwrite(d, 1, n, f) == n;
  fclose(f);
  return ok;
}

// ---------------------------------------------------------------- ROMs sintéticas (as mesmas do tests/core_test.c: cabeçalho válido, conteúdo aleatório)

const uint8_t LOGO_GB[48] = {0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
                             0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E};

void fill(std::vector<uint8_t> &v, uint32_t seed) {
  uint32_t x = seed * 2654435761u + 12345u;
  for (auto &b : v) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; b = (uint8_t)(x >> 11); }
}

std::vector<uint8_t> synth_rom(const PknGame *g, uint32_t seed) {
  std::vector<uint8_t> r;
  if (!strcmp(g->system, "gb") || !strcmp(g->system, "gbc")) {
    r.resize(1u << 20);
    fill(r, seed);
    memcpy(&r[0x104], LOGO_GB, 48);
    memset(&r[0x134], 0, 15);
    memcpy(&r[0x134], g->rom_code, strlen(g->rom_code));
    r[0x143] = 0x80; r[0x147] = 0x13; r[0x148] = 5; r[0x14A] = 1;
    uint8_t x = 0;
    for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - r[i] - 1);
    r[0x14D] = x;
  } else if (!strcmp(g->system, "gba")) {
    r.resize(1u << 20);
    fill(r, seed);
    r[4] = 0x24; r[5] = 0xFF; r[6] = 0xAE; r[7] = 0x51;
    memcpy(&r[0xAC], g->rom_code, 3); r[0xAF] = 'E'; r[0xB2] = 0x96;
    uint8_t x = 0;
    for (int i = 0xA0; i <= 0xBC; i++) x = (uint8_t)(x - r[i]);
    r[0xBD] = (uint8_t)(x - 0x19);
  } else if (!strcmp(g->system, "3ds")) {  // 32 KiB: a tabela de partições, o jogo em 0x4000 (até 0x7000) e o preenchimento do cartucho depois dela
    r.resize(0x8000);
    fill(r, seed);
    memcpy(&r[0x100], "NCSD", 4);
    memset(&r[0x120], 0, 64);
    r[0x120] = 0x20; r[0x124] = 0x18;
    memcpy(&r[0x4100], "NCCH", 4);
    memcpy(&r[0x4150], "CTR-P-", 6); memcpy(&r[0x4156], g->rom_code, 3); r[0x4159] = 'A';
    r[0x418F] = 4;  // sem criptografia
  } else {  // nds: uma ROM "aparada" de 32 KiB com os programas em 0x4000 e 0x5000 (a mesma do tests/core_test.c)
    r.resize(0x8000);
    fill(r, seed);
    memset(r.data(), 0, 0x200);
    memcpy(&r[0x0C], g->rom_code, 3); r[0x0F] = 'O';
    r[0x14] = 0;  // cartão de 128 KiB
    uint32_t v[] = {0x20, 0x4000, 0x2C, 0x1000, 0x30, 0x5000, 0x3C, 0x1000};
    for (int i = 0; i < 8; i += 2) for (int b = 0; b < 4; b++) r[v[i] + b] = (uint8_t)(v[i + 1] >> (8 * b));
    uint16_t c = 0xFFFF;
    for (int i = 0; i < 0x15E; i++) { c ^= r[i]; for (int b = 0; b < 8; b++) c = (c & 1) ? (uint16_t)((c >> 1) ^ 0xA001) : (uint16_t)(c >> 1); }
    r[0x15E] = (uint8_t)c; r[0x15F] = (uint8_t)(c >> 8);
  }
  return r;
}

// ---------------------------------------------------------------- ambiente isolado

void sandbox(const std::string &root) {
  std::error_code ec;
  fs::remove_all(fs::u8path(root), ec);
  const char *sub[] = {"appdata", "localappdata", "home", "desktop", "menu", "xdg-config", "xdg-data"};
  for (const char *s : sub) pkn_mkdir_p(J(root, s).c_str());
  SDL_setenv_unsafe("APPDATA", J(root, "appdata").c_str(), 1);
  SDL_setenv_unsafe("LOCALAPPDATA", J(root, "localappdata").c_str(), 1);
  SDL_setenv_unsafe("HOME", J(root, "home").c_str(), 1);
  SDL_setenv_unsafe("USERPROFILE", J(root, "home").c_str(), 1);
  SDL_setenv_unsafe("XDG_CONFIG_HOME", J(root, "xdg-config").c_str(), 1);
  SDL_setenv_unsafe("XDG_DATA_HOME", J(root, "xdg-data").c_str(), 1);
  SDL_setenv_unsafe("PKN_DESKTOP_DIR", J(root, "desktop").c_str(), 1);
  SDL_setenv_unsafe("PKN_MENU_DIR", J(root, "menu").c_str(), 1);
}

double clock_s() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// um CreateProcess de mentira: demora g_fake_ms e abre (ou recusa) um programa que sai na hora
static std::atomic<int> g_fake_ms{0}, g_fake_calls{0};
static std::atomic<bool> g_fake_fail{false};
static std::string g_fake_exe, g_fake_args, g_fake_path;
static PknProc *fake_open(const char *exe, const char *const *args, const char *workdir, char *err, size_t errn) {
  g_fake_calls++;
  g_fake_path = exe;
  g_fake_args.clear();
  for (; args && *args; args++) g_fake_args += (g_fake_args.empty() ? "" : " ") + std::string(*args);
  std::this_thread::sleep_for(std::chrono::milliseconds((int)g_fake_ms));
  if (g_fake_fail) { snprintf(err, errn, "recusado"); return nullptr; }
  const char *none[] = {nullptr};
  return pkn_spawn(g_fake_exe.c_str(), none, workdir, err, errn);
}

// a janela do jogo, de mentira: 0 = ainda não apareceu, 1 = apareceu, -1 = o sistema não diz
static int g_fake_front = 0, g_front_n = 0;
static int fake_front(PknProc *const *, int n) { g_front_n = n; return g_fake_front; }
static PknProc *open_sleeper(const char *, const char *const *, const char *, char *err, size_t errn) {  // um programa sem janela que não sai sozinho
#ifdef _WIN32
  const char *a[] = {"-n", "60", "127.0.0.1", nullptr};
  return pkn_spawn("C:\\Windows\\System32\\PING.EXE", a, nullptr, err, errn);
#else
  const char *a[] = {"60", nullptr};
  return pkn_spawn("/bin/sleep", a, nullptr, err, errn);
#endif
}

// roda o poll até a condição valer (ou o tempo acabar)
bool wait_for(App &app, const std::function<bool()> &pred, double secs = 90) {
  double t0 = clock_s();
  while (clock_s() - t0 < secs) {
    app.poll(clock_s());
    if (pred()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  app.poll(clock_s());
  return pred();
}

void pick_and_wait(App &app, int gi, const std::string &rom) {
  app.pick_rom(gi, rom);
  wait_for(app, [&] { return !app.games[(size_t)gi].val; });
}

bool build_and_wait(App &app, int gi, App::Req *rq = nullptr) {
  App::Req r = app.request_build(gi);
  if (rq) *rq = r;
  if (r == App::Req::Blocked) return false;
  if (r == App::Req::NeedsDecision) return false;
  wait_for(app, [&] { return app.games[(size_t)gi].build != Build::Building; });
  return app.games[(size_t)gi].build == Build::Ready;
}

// ---------------------------------------------------------------- DS de geração 4: o cartucho de GBA (Pal Park) e o Poké Transfer, sem janela

static bool tem(const std::vector<std::string> &v, const std::string &a) { for (auto &s : v) if (s == a) return true; return false; }
static std::string depois_de(const std::vector<std::string> &v, const std::string &a) { for (size_t i = 0; i + 1 < v.size(); i++) if (v[i] == a) return v[i + 1]; return std::string("<sem ") + a + ">"; }

void run_gba_slot(const std::string &root) {
  sandbox(root);
  std::string roms = J(root, "roms");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  int em = app.find("Emerald"), fr = app.find("FireRed"), pt = app.find("Platinum"), hg = app.find("HeartGold"), bl = app.find("Black"), red = app.find("Red");
  CHECK(em >= 0 && fr >= 0 && pt >= 0 && hg >= 0 && bl >= 0 && red >= 0);
  if (em < 0 || fr < 0 || pt < 0 || hg < 0 || bl < 0 || red < 0) return;
  Game &gem = app.games[(size_t)em], &gpt = app.games[(size_t)pt];
  CHECK(app.supports_gba_slot(gpt) && app.supports_gba_slot(app.games[(size_t)hg]), "os jogos de DS de geração 4 aceitam o cartucho");
  CHECK(!app.supports_gba_slot(app.games[(size_t)bl]) && !app.supports_gba_slot(gem) && !app.supports_gba_slot(app.games[(size_t)red]), "...e os de geração 5, os de GBA e os do Game Boy não");
  // sem nenhuma build de GBA: nada a escolher
  int kind = -1;
  CHECK(app.gba_choices().empty());
  app.cycle_slot2(pt, 1);
  CHECK(gpt.slot2.empty() && app.slot2_note(gpt, &kind).find("Nenhum jogo de GBA") != std::string::npos && kind == 0, "sem build de GBA o seletor fica em Nenhum");
  // as builds (ROMs sintéticas): o Emerald e o Platinum
  auto re = synth_rom(&pkn_games[em], 41), rp = synth_rom(&pkn_games[pt], 42);
  std::string rom_em = J(roms, "Pokemon - Emerald Version.gba"), rom_pt = J(roms, "Pokemon - Platinum Version.nds");
  write_all(rom_em, re.data(), re.size());
  write_all(rom_pt, rp.data(), rp.size());
  pick_and_wait(app, em, rom_em);
  pick_and_wait(app, pt, rom_pt);
  CHECK(build_and_wait(app, em), "Emerald: %s", gem.err.c_str());
  CHECK(build_and_wait(app, pt), "Platinum: %s", gpt.err.c_str());
  CHECK(app.gba_choices() == std::vector<int>{em}, "só o Emerald tem build pronta");
  std::vector<std::string> a;
  std::string e;
  CHECK(app.play_args(pt, 1, false, a, e) && a == std::vector<std::string>({"--perfil", "1"}), "sem cartucho, só o perfil");
  // escolher o cartucho
  app.cycle_slot2(pt, 1);
  CHECK(gpt.slot2 == "Emerald", "slot2 '%s'", gpt.slot2.c_str());
  CHECK(app.slot2_note(gpt, &kind).find("ainda não tem save") != std::string::npos && kind == 2, "sem save do Emerald, o aviso pede para salvar antes");
  CHECK(app.play_args(pt, 2, false, a, e), "%s", e.c_str());
  PknPackInfo info;
  char te[300];
  CHECK(pkn_read_trailer(gem.built_exe.c_str(), &info, te, sizeof te) == PKN_OK && info.rom_size == (1u << 20), "trailer do Emerald");
  char sav[2048];
  pkn_profile_save_path(gem.built_saves_dir.c_str(), gem.g->id, 1, sav, sizeof sav);
  CHECK(a[0] == "--perfil" && a[1] == "2" && depois_de(a, "--slot2") == gem.built_exe, "o executável do Emerald é o cartucho");
  CHECK(depois_de(a, "--slot2-offset") == std::to_string((unsigned long long)info.rom_offset) && depois_de(a, "--slot2-size") == std::to_string((unsigned long long)info.rom_size), "a ROM dentro do executável: deslocamento e tamanho do trailer");
  CHECK(depois_de(a, "--slot2-save") == sav && std::string(sav).find("pokemon-emerald.sav") != std::string::npos, "o save do cartucho é o do perfil 1 do Emerald: %s", depois_de(a, "--slot2-save").c_str());
  // o perfil escolhido no Emerald é o que vale
  app.set_profile(em, 2);
  char sav2[2048];
  pkn_profile_save_path(gem.built_saves_dir.c_str(), gem.g->id, 2, sav2, sizeof sav2);
  CHECK(app.play_args(pt, 1, false, a, e) && depois_de(a, "--slot2-save") == sav2 && std::string(sav2).find("perfil2") != std::string::npos, "o perfil 2 do Emerald: %s", depois_de(a, "--slot2-save").c_str());
  app.set_profile(em, 1);
  // o perfil do cartucho se escolhe à parte: por padrão segue o do Emerald; fixo, não segue mais
  CHECK(gpt.slot2_profile == 0 && app.slot2_profile_of(gpt) == 1, "por padrão o cartucho segue o perfil escolhido no Emerald");
  char sav3[2048];
  pkn_profile_save_path(gem.built_saves_dir.c_str(), gem.g->id, 3, sav3, sizeof sav3);
  app.set_slot2_profile(pt, 3);
  CHECK(gpt.slot2_profile == 0, "sem save no perfil 3 do Emerald, o cartucho não o escolhe");
  std::vector<uint8_t> sv3(131072, 0xFF);
  write_all(sav3, sv3.data(), sv3.size());  // agora o perfil 3 tem save
  app.set_slot2_profile(pt, 3);
  CHECK(gpt.slot2_profile == 3 && app.slot2_profile_of(gpt) == 3 && app.play_args(pt, 1, false, a, e) && depois_de(a, "--slot2-save") == sav3 && std::string(sav3).find("perfil3") != std::string::npos, "o perfil 3 fixo: %s", depois_de(a, "--slot2-save").c_str());
  app.set_profile(em, 2);
  CHECK(app.slot2_profile_of(gpt) == 3, "com o perfil fixo, trocar o do Emerald não muda o cartucho");
  app.set_profile(em, 1);
  app.set_slot2_profile(pt, 9);
  CHECK(gpt.slot2_profile == 3, "um perfil fora de 1 a 4 não vale");
  app.set_slot2_profile(pt, 0);
  CHECK(gpt.slot2_profile == 0 && app.slot2_profile_of(gpt) == 1, "0 volta a seguir o perfil do Emerald");
  pkn_remove(sav3);
  // com o save do Emerald no disco o aviso vira confirmação
  std::vector<uint8_t> sv(131072, 0xFF);
  write_all(sav, sv.data(), sv.size());
  app.poll(clock_s() + 10);
  CHECK(app.slot2_note(gpt, &kind).find("Cartucho: Emerald") != std::string::npos && kind == 1, "com save: %s", app.slot2_note(gpt, &kind).c_str());
  // Jogar passa os argumentos; "Enviar pelo Poké Transfer" abre com a conexão ligada e sem o cartucho
  int antes = app.play_calls;
  app.play(pt, 1);
  CHECK(app.play_calls == antes + 1 && tem(app.last_args, "--slot2") && tem(app.last_args, "--slot2-save") && app.last_args[1] == "1", "Jogar");
  app.play_receive(pt, 3);
  CHECK(app.play_calls == antes + 2 && app.last_args == std::vector<std::string>({"--perfil", "3", "--link", "--receber-download"}), "receber: %zu argumentos", app.last_args.size());
  // e pela rede: o mesmo, procurando o jogo de geração 5 em outro aparelho; o Jogar em rede leva o cartucho como o Jogar
  app.play_lan(pt, 3, App::Lan::Send);
  CHECK(app.play_calls == antes + 3 && app.last_args == std::vector<std::string>({"--perfil", "3", "--lan", "--link", "--receber-download"}), "Poké Transfer em rede: %zu argumentos", app.last_args.size());
  app.play_lan(pt, 1, App::Lan::Play);
  CHECK(app.play_calls == antes + 4 && tem(app.last_args, "--lan") && tem(app.last_args, "--slot2") && !tem(app.last_args, "--receber-download") && app.lan_devices(gpt) == 4, "Jogar em rede no DS");
  app.play_lan(bl, 1, App::Lan::Send);
  CHECK(app.play_calls == antes + 4, "a geração 5 não envia");
  CHECK(!app.play_args(bl, 1, true, a, e) && !e.empty(), "só o DS de geração 4 envia pelo Poké Transfer");
  CHECK(!app.play_args(em, 1, true, a, e), "...nem o de GBA");
  // o save do cartucho já está aberto em outra janela (a trava de verdade): o jogo abre MESMO ASSIM, sem cartucho, e o aviso diz por quê (o relato do usuário: Platinum com o FireRed, depois o HeartGold)
  {
    Trava t = segura_trava(std::string(sav) + ".lock");
    CHECK(t.h != nullptr, "a trava do save do Emerald");
    gem.prof_time = -100;
    app.poll(clock_s() + 20);
    CHECK(gem.prof[0].open, "o launcher vê o Emerald aberto");
    CHECK(app.slot2_note(gpt, &kind).find("abre sem cartucho") != std::string::npos && kind == 2, "a nota avisa que o jogo abre sem cartucho: %s", app.slot2_note(gpt, &kind).c_str());
    std::string nota;
    CHECK(app.play_args(pt, 1, false, a, e, false, &nota) && a == std::vector<std::string>({"--perfil", "1"}) && !tem(a, "--slot2"), "com o cartucho em uso, o jogo abre sem ele: %s", e.c_str());
    CHECK(nota.find("sem cartucho") != std::string::npos && nota.find("Emerald") != std::string::npos, "e o aviso diz qual cartucho está em uso: %s", nota.c_str());
    int antes_b = app.play_calls;
    app.last_note.clear();
    app.play(pt, 1);
    CHECK(app.play_calls == antes_b + 1 && !tem(app.last_args, "--slot2") && gpt.play_msg.empty() && !app.last_note.empty(), "o Jogar abre o jogo, sem erro e sem o cartucho");
    solta_trava(t);
    gem.prof_time = -100;
    app.poll(clock_s() + 30);
    CHECK(!gem.prof[0].open, "solta a trava e o Emerald volta a estar livre");
    CHECK(app.play_args(pt, 1, false, a, e, false, &nota) && tem(a, "--slot2") && nota.empty(), "livre de novo, o cartucho volta a ir junto");
    // num grupo, o cartucho que uma janela leva não vai para a seguinte (as duas escolheram o mesmo): a segunda abre sem ele, e o Jogar avulso depois volta ao normal
    app.cart_taken.clear();
    app.grouping = true;
    app.play(pt, 1);
    CHECK(tem(app.last_args, "--slot2") && app.cart_taken.size() == 1 && app.cart_taken[0].first == em, "a primeira janela do grupo leva o Emerald");
    app.last_note.clear();
    app.play(pt, 2);
    CHECK(!tem(app.last_args, "--slot2") && app.last_args[1] == "2" && !app.last_note.empty() && app.cart_taken.size() == 1, "a segunda, com o mesmo cartucho, abre sem ele e avisa");
    app.grouping = false;
    app.cart_taken.clear();
    app.last_note.clear();
    app.play(pt, 2);
    CHECK(tem(app.last_args, "--slot2") && app.last_note.empty(), "fora do grupo o cartucho volta a ir junto, sem aviso");
  }
  // o estado volta na abertura seguinte do launcher
  write_all(sav2, sv.data(), sv.size());  // o perfil 2 do Emerald com save, para o cartucho poder escolhê-lo
  app.set_slot2_profile(pt, 2);
  {
    App app2;
    char er2[300] = "";
    CHECK(app2.init(er2, sizeof er2));
    CHECK(app2.games[(size_t)pt].slot2 == "Emerald" && app2.games[(size_t)pt].built && app2.games[(size_t)pt].slot2_profile == 2, "o cartucho escolhido, com o perfil, fica no launcher.ini");
  }
  app.set_slot2_profile(pt, 0);
  pkn_remove(sav2);
  // a build do Emerald some: o cartucho escolhido deixa de valer, sem abrir o jogo com ele
  app.remove_build(em, false);
  CHECK(app.gba_choices().empty() && gpt.slot2 == "Emerald", "a escolha fica guardada");
  CHECK(app.slot2_note(gpt, &kind).find("já não tem build") != std::string::npos && kind == 2, "aviso");
  CHECK(!app.play_args(pt, 1, false, a, e) && e.find("build pronta") != std::string::npos, "não abre com um cartucho sem build: %s", e.c_str());
  antes = app.play_calls;
  app.play(pt, 1);
  CHECK(app.play_calls == antes && gpt.play_msg.find("build pronta") != std::string::npos, "o Jogar recusa e diz o motivo");
  app.cycle_slot2(pt, 1);
  CHECK(gpt.slot2.empty(), "sem nenhum jogo de GBA com build, o seletor volta para Nenhum");
  CHECK(app.play_args(pt, 1, false, a, e) && a == std::vector<std::string>({"--perfil", "1"}), "...e o jogo abre normal");
}

// ---------------------------------------------------------------- a máquina de estados, sem janela

// ---------------------------------------------------------------- GB, GBC e GBA: jogar em grupo pelo cabo link (2 janelas), sem janela

void run_cable(const std::string &root) {
  sandbox(root);
  std::string roms = J(root, "roms");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  int red = app.find("Red"), yel = app.find("Yellow"), gol = app.find("Gold"), rub = app.find("Ruby"), lg = app.find("LeafGreen");
  CHECK(red >= 0 && yel >= 0 && gol >= 0 && rub >= 0 && lg >= 0);
  if (red < 0 || yel < 0 || gol < 0 || rub < 0 || lg < 0) return;
  const struct { int gi; const char *ext; } J5[] = {{red, "gb"}, {yel, "gbc"}, {gol, "gbc"}, {rub, "gba"}, {lg, "gba"}};
  for (const auto &x : J5) {
    auto r = synth_rom(&pkn_games[x.gi], 60 + x.gi);
    std::string p = J(roms, std::string(pkn_games[x.gi].key) + "." + x.ext);
    write_all(p, r.data(), r.size());
    pick_and_wait(app, x.gi, p);
    CHECK(build_and_wait(app, x.gi), "a build do %s: %s", pkn_games[x.gi].key, app.games[(size_t)x.gi].err.c_str());
  }
  Game &g = app.games[(size_t)red], &gr = app.games[(size_t)rub];
  auto depois = [](const std::vector<std::string> &a, const char *v) { auto i = std::find(a.begin(), a.end(), v); return i == a.end() || i + 1 == a.end() ? std::string() : *(i + 1); };
  // o que cada lista oferece: a geração do launcher, com o Yellow (motor do Color) junto do Red
  CHECK(app.group_choices(g) == (std::vector<int>{red, yel}), "no Red: ele mesmo e o Yellow; o Gold não (%zu)", app.group_choices(g).size());
  CHECK(app.group_choices(app.games[(size_t)yel]) == (std::vector<int>{red, yel}) && app.group_choices(app.games[(size_t)gol]) == (std::vector<int>{gol}) && app.group_choices(gr) == (std::vector<int>{std::min(rub, lg), std::max(rub, lg)}), "Yellow, Gold e Ruby");
  int kind = -1;
  CHECK(app.group_note(g, &kind).find("cabo link") != std::string::npos && kind == 0, "sem escolha, a nota fala do cabo: %s", app.group_note(g, &kind).c_str());
  // só a primeira janela extra existe
  app.set_group_game(red, 1, "Yellow");
  app.set_group_game(red, 2, "Yellow");
  CHECK(g.grupo[1].key.empty() && g.grupo[2].key.empty() && app.group_count(g) == 1, "a 3ª e a 4ª janela não existem pelo cabo");
  app.set_group_game(red, 0, "Gold");
  CHECK(g.grupo[0].key.empty(), "o Gold não entra no grupo do Red: é a Time Capsule");
  app.set_group_game(red, 0, "Yellow");
  CHECK(g.grupo[0].key == "Yellow" && g.grupo[0].profile == 1 && app.group_count(g) == 2 && app.group_note(g, &kind).find("Abre 2 janelas") != std::string::npos, "%s", app.group_note(g, &kind).c_str());
  // um launcher.ini mexido à mão, com uma 3ª janela, não conta
  g.grupo[1].key = "Red"; g.grupo[1].profile = 1;
  CHECK(app.group_count(g) == 2 && !app.group_conflict(g) && app.group_profile(g, 1) == 0, "a 3ª janela que não existe não conta nem dá conflito");
  // o que cada janela recebe: o cabo ligado, o lugar dela na tela e o tamanho escolhido
  app.set_window(red, "pequena");
  app.group_log.clear();
  app.play_group(red, 2);
  CHECK(app.group_log.size() == 2 && app.group_log[0] == (std::vector<std::string>{"--perfil", "2", "--link", "--grupo", "1/2", "--janela", "pequena"}) && app.group_log[1] == (std::vector<std::string>{"--perfil", "1", "--link", "--grupo", "2/2"}), "os argumentos das duas janelas (%zu)", app.group_log.size());
  g.grupo[1] = GroupSlot();
  // jogar em rede: uma janela só, a deste jogo, com --lan; o grupo escolhido e o ponto de encontro local não entram
  CHECK(app.lan_devices(g) == 2 && app.lan_partners(g) == "Red, Blue, Yellow" && app.lan_partners(gr).find("LeafGreen") != std::string::npos, "com quem conecta: %s", app.lan_partners(g).c_str());
  app.group_log.clear();
  app.play_lan(red, 2, App::Lan::Play);
  CHECK(app.group_log.size() == 1 && app.group_log[0] == (std::vector<std::string>{"--perfil", "2", "--lan", "--janela", "pequena"}), "em rede abre só o Red (%zu)", app.group_log.size());
  app.play_lan(red, 2, App::Lan::Capsule);
  CHECK(app.group_log.size() == 2 && tem(app.group_log[1], "--time-capsule") && !tem(app.group_log[1], "--link-sock") && !tem(app.group_log[1], "--lan"), "a Time Capsule em rede");
  app.play_lan(red, 2, App::Lan::Send);
  app.play_lan(red, 2, App::Lan::Off);
  app.play_lan(rub, 1, App::Lan::Capsule);
  CHECK(app.group_log.size() == 2, "sem Poké Transfer no Red nem Time Capsule no Ruby (%zu)", app.group_log.size());
  app.play(red, 2);
  CHECK(!tem(app.last_args, "--lan"), "o Jogar comum depois não fica em rede");
  {  // build antiga: o motor recusaria a opção e fecharia; o launcher diz o que fazer e não abre nada
    int calls = app.play_calls;
    app.no_spawn = false;
    CHECK(app.knows_lan(g), "o motor desta versão conhece a rede (stubs antigos? make stubs-windows ou stubs-linux)");
    g.lan_ok = false;  // como a leitura de uma build antiga deixaria
    app.play_lan(red, 2, App::Lan::Play);
    CHECK(app.play_calls == calls && !app.opening() && g.play_msg.find("recrie-a") != std::string::npos, "build antiga: %s", g.play_msg.c_str());
    app.no_spawn = true;
    g.play_msg.clear();
  }
  // o mesmo jogo nos dois lados pega outro perfil; o perfil da principal é recusado
  app.set_profile(rub, 1);
  app.set_group_game(rub, 0, "Ruby");
  CHECK(gr.grupo[0].key == "Ruby" && gr.grupo[0].profile == 2, "Ruby com Ruby: perfil %d", gr.grupo[0].profile);
  app.set_group_profile(rub, 0, 1);
  CHECK(gr.grupo[0].profile == 2, "o perfil 1 é o da janela principal");
  app.set_profile(rub, 2);
  int antes = app.play_calls;
  app.play_group(rub, 2);
  CHECK(app.group_conflict(gr) && app.play_calls == antes && gr.play_msg.find("mesmo perfil") != std::string::npos, "o mesmo perfil dos dois lados: recusa: %s", gr.play_msg.c_str());
  app.set_profile(rub, 1);
  gr.play_msg.clear();
  app.group_log.clear();
  app.play_group(rub, 1);
  CHECK(app.group_log.size() == 2 && depois(app.group_log[0], "--perfil") == "1" && depois(app.group_log[1], "--perfil") == "2" && tem(app.group_log[1], "--link"), "Ruby no 1 e Ruby no 2");
  {  // volta na abertura seguinte
    App app2;
    char er2[300] = "";
    CHECK(app2.init(er2, sizeof er2));
    CHECK(app2.games[(size_t)red].grupo[0].key == "Yellow" && app2.games[(size_t)rub].grupo[0].key == "Ruby" && app2.games[(size_t)rub].grupo[0].profile == 2, "a escolha fica no launcher.ini");
  }
  app.remove_build(yel, false);
  antes = app.play_calls;
  app.play_group(red, 2);
  CHECK(app.play_calls == antes && g.play_msg.find("build pronta") != std::string::npos, "sem a build do outro, nenhuma janela abre: %s", g.play_msg.c_str());
}

// ---------------------------------------------------------------- Time Capsule: um jogo da geração 1 com um da 2, sem janela

void run_capsule(const std::string &root) {
  sandbox(root);
  std::string roms = J(root, "roms");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  int yel = app.find("Yellow"), blu = app.find("Blue"), gol = app.find("Gold"), cry = app.find("Crystal"), rub = app.find("Ruby"), pt = app.find("Platinum");
  CHECK(yel >= 0 && blu >= 0 && gol >= 0 && cry >= 0 && rub >= 0 && pt >= 0);
  if (yel < 0 || blu < 0 || gol < 0 || cry < 0 || rub < 0 || pt < 0) return;
  Game &g = app.games[(size_t)yel], &go = app.games[(size_t)gol];
  int kind = -1;
  for (const auto &o : app.games) CHECK(app.supports_capsule(o) == (o.gen == 1 || o.gen == 2), "a Time Capsule é só das gerações 1 e 2: %s", o.g->key);
  CHECK(app.capsule_choices(g).empty() && app.capsule_note(g, &kind).find("Nenhum jogo da geração 2") != std::string::npos && kind == 0, "%s", app.capsule_note(g, &kind).c_str());
  const struct { int gi; const char *ext; } J4[] = {{yel, "gbc"}, {blu, "gb"}, {gol, "gbc"}, {cry, "gbc"}};
  for (const auto &x : J4) {
    auto r = synth_rom(&pkn_games[x.gi], 80 + x.gi);
    std::string p = J(roms, std::string(pkn_games[x.gi].key) + "." + x.ext);
    write_all(p, r.data(), r.size());
    pick_and_wait(app, x.gi, p);
    CHECK(build_and_wait(app, x.gi), "a build do %s: %s", pkn_games[x.gi].key, app.games[(size_t)x.gi].err.c_str());
  }
  CHECK(app.capsule_choices(g) == (std::vector<int>{gol, cry}) && app.capsule_choices(go) == (std::vector<int>{blu, yel}), "o Yellow (motor do Color) é da geração 1");
  CHECK(app.capsule_choices(go).size() == 2 && app.capsule_choices(app.games[(size_t)rub]).empty() && app.capsule_choices(app.games[(size_t)pt]).empty());
  CHECK(app.capsule_note(g, &kind).find("Escolha o jogo da geração 2") != std::string::npos && app.capsule_note(go, &kind).find("geração 1") != std::string::npos && kind == 0);
  // o que não pode ser escolhido
  for (const char *k : {"Blue", "Yellow", "Silver", "Ruby", "nada"}) { app.set_capsule_game(yel, k); CHECK(g.capsula.key.empty(), "%s não entra na Time Capsule do Yellow", k); }
  app.set_capsule_game(rub, "Gold");
  CHECK(app.games[(size_t)rub].capsula.key.empty());
  int antes = app.play_calls;
  app.play_capsule(yel, 1);
  CHECK(app.play_calls == antes && !g.play_msg.empty(), "sem escolha, não abre nada: %s", g.play_msg.c_str());
  // o perfil: o escolhido nesse jogo ou, se ele não tem save, o primeiro que tenha
  auto save = [&](Game &x, int p, bool tem_save) {
    char s[2048];
    pkn_mkdir_p(x.built_saves_dir.c_str());
    pkn_profile_save_path(x.built_saves_dir.c_str(), x.g->id, p, s, sizeof s);
    std::vector<uint8_t> v(32768, 0xFF);
    if (tem_save) write_all(s, v.data(), v.size()); else pkn_remove(s);
    x.prof_time = -100;
    app.poll(clock_s());  // o launcher vê o save novo sozinho
  };
  app.set_capsule_game(yel, "Gold");
  CHECK(g.capsula.key == "Gold" && app.capsule_profile(g) == 1 && app.capsule_ready(g), "sem save nenhum: o perfil escolhido (%d)", app.capsule_profile(g));
  CHECK(app.capsule_note(g, &kind).find("ainda não tem save") != std::string::npos && kind == 2, "%s", app.capsule_note(g, &kind).c_str());
  save(go, 3, true);
  app.set_capsule_game(yel, "Gold");
  CHECK(app.capsule_profile(g) == 3, "o primeiro perfil com save: %d", app.capsule_profile(g));
  CHECK(app.capsule_note(g, &kind).find("Yellow no perfil 1") != std::string::npos && kind == 2, "falta o save deste jogo: %s", app.capsule_note(g, &kind).c_str());
  save(g, 1, true);
  CHECK(app.capsule_note(g, &kind).find("já ligados pelo cabo") != std::string::npos && kind == 1, "%s", app.capsule_note(g, &kind).c_str());
  app.set_capsule_profile(yel, 5);
  app.set_capsule_profile(yel, 0);
  CHECK(app.capsule_profile(g) == 3, "um perfil fora de 1 a 4 não vale");
  // o que cada janela recebe: o cabo e o MESMO ponto de encontro, que não é o de nenhuma geração
  char sock[512];
  CHECK(pkn_path_link_sock("capsula", sock, sizeof sock) == 0, "o caminho de testes é longo demais? %s", J(root, "localappdata").c_str());
  app.set_window(gol, "media");
  app.group_log.clear();
  app.play_capsule(yel, 1);
  CHECK(app.group_log.size() == 2 && app.group_log[0] == (std::vector<std::string>{"--perfil", "1", "--link", "--link-sock", sock, "--grupo", "1/2"}) && app.group_log[1] == (std::vector<std::string>{"--perfil", "3", "--link", "--link-sock", sock, "--grupo", "2/2", "--janela", "media"}), "os argumentos dos dois: %s", g.play_msg.c_str());
  CHECK(std::string(sock).find("link-gb") == std::string::npos && app.link_sock.empty() && g.profile == 1 && go.profile == 1, "o ponto de encontro é só da Time Capsule, e não fica para a próxima abertura");
  // ela e o grupo não se misturam
  app.set_group_game(yel, 0, "Blue");
  CHECK(g.capsula.key == "Gold" && g.grupo[0].key == "Blue");
  app.group_log.clear();
  app.play_group(yel, 1);
  CHECK(app.group_log.size() == 2 && !tem(app.group_log[0], "--link-sock") && !tem(app.group_log[1], "--link-sock"), "o grupo usa o ponto de encontro da geração");
  std::vector<std::string> a;
  std::string e;
  CHECK(app.play_args(yel, 1, false, a, e) && !tem(a, "--link"), "o Jogar comum não liga o cabo");
  CHECK(!tem(a, "--grupo") && app.group_n == 0, "nem põe a janela de um lado da tela");
  {  // uma build de antes: abre sem a opção (o motor velho a recusaria) e o painel diz qual atualizar
    CHECK(app.cable_grid_note(yel, "Gold").empty() && app.cable_grid_note(yel, "").empty(), "as duas builds de agora sabem abrir lado a lado: %s", app.cable_grid_note(yel, "Gold").c_str());
    std::string velho = J(root, "motor-velho.bin"), certo = go.built_exe;
    write_all(velho, "xx--janelaxx", 12);
    go.built_exe = velho;
    CHECK(app.cable_grid_note(yel, "Gold").find("atualize a build de Gold.") != std::string::npos, "%s", app.cable_grid_note(yel, "Gold").c_str());
    CHECK(app.cable_grid_note(gol, "Gold").find("de Gold.") != std::string::npos, "o mesmo jogo dos dois lados aparece uma vez: %s", app.cable_grid_note(gol, "Gold").c_str());
    app.no_spawn = false;
    app.group_n = 2;
    app.group_pos = 1;
    CHECK(app.play_args(gol, 3, false, a, e, true) && !tem(a, "--grupo") && app.play_args(yel, 1, false, a, e, true) && tem(a, "--grupo"), "a velha abre sem a opção, a nova com ela");
    app.group_n = 0;
    app.group_pos = -1;
    app.no_spawn = true;
    go.built_exe = certo;
  }
#ifdef _WIN32
  {  // a pasta do ponto de encontro com um caminho que não cabe num socket: recusa e explica, sem abrir janela
    std::string la = getenv("LOCALAPPDATA") ? getenv("LOCALAPPDATA") : "", comprida = J(root, std::string(100, 'z').c_str());
    SDL_setenv_unsafe("LOCALAPPDATA", comprida.c_str(), 1);
    antes = app.play_calls;
    app.play_capsule(yel, 1);
    CHECK(app.play_calls == antes && g.play_msg.find("longo demais") != std::string::npos, "caminho longo: %s", g.play_msg.c_str());
    SDL_setenv_unsafe("LOCALAPPDATA", J(root, "localappdata").c_str(), 1);
  }
#endif
  {  // volta na abertura seguinte
    App app2;
    char er2[300] = "";
    CHECK(app2.init(er2, sizeof er2));
    const Game &q = app2.games[(size_t)yel];
    CHECK(q.capsula.key == "Gold" && q.capsula.profile == 3 && q.grupo[0].key == "Blue", "as duas escolhas ficam no launcher.ini: %s %d %s", q.capsula.key.c_str(), q.capsula.profile, q.grupo[0].key.c_str());
  }
  app.remove_build(gol, false);
  antes = app.play_calls;
  app.play_capsule(yel, 1);
  CHECK(!app.capsule_ready(g) && app.play_calls == antes && g.play_msg.find("build pronta") != std::string::npos, "sem a build do outro: %s", g.play_msg.c_str());
  app.set_capsule_game(yel, "");
  CHECK(g.capsula.key.empty() && app.capsule_profile(g) == 0, "Nenhum limpa a escolha");
}

// ---------------------------------------------------------------- DS: jogar em grupo (2 a 4 janelas), sem janela

void run_group(const std::string &root) {
  sandbox(root);
  std::string roms = J(root, "roms");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  int pt = app.find("Platinum"), hg = app.find("HeartGold"), dia = app.find("Diamond"), bl = app.find("Black"), red = app.find("Red");
  CHECK(pt >= 0 && hg >= 0 && dia >= 0 && bl >= 0 && red >= 0);
  if (pt < 0 || hg < 0 || dia < 0 || bl < 0 || red < 0) return;
  Game &gpt = app.games[(size_t)pt];
  CHECK(app.supports_group(gpt) && app.supports_group(app.games[(size_t)bl]) && app.supports_group(app.games[(size_t)red]), "os jogos de DS e os do Game Boy jogam em grupo");
  CHECK(app.group_slots(gpt) == 3 && app.group_slots(app.games[(size_t)red]) == 1, "até 4 janelas no DS, 2 pelo cabo link");
  int kind = -1;
  CHECK(app.group_choices(gpt).empty() && app.group_note(gpt, &kind).find("Escolha as janelas extras") != std::string::npos && kind == 0, "sem build nenhuma, não há o que escolher");
  auto rp = synth_rom(&pkn_games[pt], 51), rh = synth_rom(&pkn_games[hg], 52), rd = synth_rom(&pkn_games[dia], 53);
  std::string rom_pt = J(roms, "Pokemon - Platinum Version.nds"), rom_hg = J(roms, "Pokemon - HeartGold Version.nds"), rom_dia = J(roms, "Pokemon - Diamond Version.nds");
  write_all(rom_pt, rp.data(), rp.size());
  write_all(rom_hg, rh.data(), rh.size());
  write_all(rom_dia, rd.data(), rd.size());
  pick_and_wait(app, pt, rom_pt);
  pick_and_wait(app, hg, rom_hg);
  pick_and_wait(app, dia, rom_dia);
  CHECK(build_and_wait(app, pt) && build_and_wait(app, hg) && build_and_wait(app, dia), "as três builds de geração 4");
  std::vector<int> ch = app.group_choices(gpt);
  auto tem_i = [&](int v) { for (int c : ch) if (c == v) return true; return false; };
  CHECK(ch.size() == 3 && tem_i(pt) && tem_i(hg) && tem_i(dia), "os três jogos de geração 4 com build, INCLUSIVE o próprio Platinum (o mesmo jogo entra de novo, em outro perfil); o Black e os de outros sistemas não entram (%zu)", ch.size());
  CHECK(app.group_note(gpt, &kind).find("Escolha as janelas extras") != std::string::npos && kind == 0 && app.group_count(gpt) == 1, "com opções mas sem escolha, a nota explica");
  // a 1ª janela extra: o HeartGold, no perfil escolhido nele (o 1)
  app.set_group_game(pt, 0, "HeartGold");
  CHECK(gpt.grupo[0].key == "HeartGold" && gpt.grupo[0].profile == 1 && app.group_profile(gpt, 0) == 1, "o 1º seletor escolhe o HeartGold no perfil 1: '%s' %d", gpt.grupo[0].key.c_str(), gpt.grupo[0].profile);
  // a 2ª: o próprio Platinum. O perfil 1 é o da janela principal, então ele fica com o 2
  app.set_group_game(pt, 1, "Platinum");
  CHECK(gpt.grupo[1].key == "Platinum" && gpt.grupo[1].profile == 2, "o mesmo jogo de novo pega outro perfil: '%s' %d", gpt.grupo[1].key.c_str(), gpt.grupo[1].profile);
  // a 3ª: o Diamond, no perfil 1
  app.set_group_game(pt, 2, "Diamond");
  CHECK(gpt.grupo[2].key == "Diamond" && gpt.grupo[2].profile == 1, "o 3º seletor: Diamond no perfil 1");
  CHECK(app.group_count(gpt) == 4 && app.group_note(gpt, &kind).find("Abre 4 janelas") != std::string::npos && kind >= 1 && !app.group_conflict(gpt), "quatro janelas: %s", app.group_note(gpt, &kind).c_str());
  // um jogo de outra geração (ou sem build) não entra
  app.set_group_game(pt, 2, "Black");
  CHECK(gpt.grupo[2].key == "Diamond", "o Black (geração 5) não entra no grupo de um jogo de geração 4");
  // o perfil de uma janela: recusa o (jogo, perfil) que já está no grupo
  app.set_group_profile(pt, 1, 1);
  CHECK(gpt.grupo[1].profile == 2, "o Platinum no perfil 1 já é a janela principal: recusa");
  app.set_group_profile(pt, 1, 3);
  CHECK(gpt.grupo[1].profile == 3, "o perfil 3 está livre");
  app.set_group_profile(pt, 0, 2);
  CHECK(gpt.grupo[0].profile == 2, "o HeartGold muda para o perfil 2");
  app.set_group_profile(pt, 0, 9);
  CHECK(gpt.grupo[0].profile == 2, "um perfil fora de 1 a 4 não vale");
  // jogar: quatro janelas, cada uma no perfil que mostra, com o sem fio local ligado; o grupo não muda o perfil escolhido de cada jogo
  int antes = app.play_calls;
  app.group_log.clear();
  app.play_group(pt, 1);
  CHECK(app.play_calls == antes + 4 && app.group_log.size() == 4, "abriu 4 janelas (%zu)", app.group_log.size());
  bool todos_link = true;
  for (auto &a : app.group_log) todos_link = todos_link && tem(a, "--link");
  CHECK(todos_link, "todas com o sem fio local ligado (--link)");
  bool grade = true;
  for (size_t k = 0; k < app.group_log.size(); k++) {
    std::string esperado = std::to_string(k + 1) + "/4";
    bool achou = false;
    for (size_t j = 0; j + 1 < app.group_log[k].size(); j++) achou = achou || (app.group_log[k][j] == "--grupo" && app.group_log[k][j + 1] == esperado);
    grade = grade && achou;
  }
  CHECK(grade, "cada janela leva o lugar dela na grade da tela: --grupo 1/4, 2/4, 3/4 e 4/4");
  {  // build antiga (sem --grupo na ajuda do motor) não recebe a opção: o motor velho a recusaria e a janela fecharia com erro
    std::string novo = J(root, "exe-com-grupo.bin"), velho = J(root, "exe-sem-grupo.bin"), emenda = J(root, "exe-emenda.bin");
    const char *txt = "xx--grupo I/Nxx";
    write_all(novo, txt, strlen(txt));
    std::vector<uint8_t> big((size_t)3 << 20, 'a');
    memcpy(big.data() + ((size_t)1 << 20) - 3, "--grupo", 7);  // o texto atravessa a emenda do primeiro bloco de 1 MiB
    write_all(emenda, big.data(), big.size());
    CHECK(App::exe_knows(novo, "--grupo"), "o executável com --grupo na ajuda é reconhecido");
    CHECK(!App::exe_knows(J(root, "exe-sem-grupo-2.bin"), "--grupo"), "arquivo que não existe: não conhece");
    CHECK(App::exe_knows(emenda, "--grupo"), "acha o texto mesmo na emenda entre dois blocos de leitura");
    std::vector<uint8_t> semtxt((size_t)3 << 20, 'a');
    write_all(velho, semtxt.data(), semtxt.size());
    CHECK(!App::exe_knows(velho, "--grupo"), "a build antiga, sem o texto, não conhece");
  }
  std::vector<std::string> perfis;
  for (auto &a : app.group_log) perfis.push_back(a[1]);
  CHECK(perfis == (std::vector<std::string>{"1", "2", "3", "1"}), "os perfis de cada janela: principal 1, HeartGold 2, Platinum 3, Diamond 1 (%s %s %s %s)", perfis[0].c_str(), perfis[1].c_str(), perfis[2].c_str(), perfis[3].c_str());
  CHECK(gpt.profile == 1 && app.games[(size_t)hg].profile == 1 && app.games[(size_t)dia].profile == 1, "o grupo não mexe no perfil escolhido de cada jogo");
  // perfil 0 = o perfil escolhido NESSE jogo (o comportamento de antes de poder escolher)
  gpt.grupo[0].profile = 0;
  app.set_profile(hg, 3);
  CHECK(app.group_profile(gpt, 0) == 3, "com o perfil em automático, a janela segue o perfil escolhido no HeartGold");
  app.group_log.clear();
  app.play_group(pt, 1);
  CHECK(app.group_log.size() == 4 && app.group_log[1][1] == "3", "e abre nesse perfil");
  app.set_profile(hg, 1);
  // o mesmo perfil do mesmo jogo duas vezes: conflito, recusa
  app.set_profile(pt, 3);
  CHECK(app.group_conflict(gpt) && app.group_note(gpt, &kind).find("mesmo perfil") != std::string::npos && kind == 3, "a principal no perfil 3 e a extra Platinum no 3: conflito");
  antes = app.play_calls;
  app.play_group(pt, 3);
  CHECK(app.play_calls == antes && gpt.play_msg.find("mesmo perfil") != std::string::npos, "o conflito recusa e explica: %s", gpt.play_msg.c_str());
  app.set_profile(pt, 1);
  gpt.play_msg.clear();
  // o estado volta na abertura seguinte do launcher
  {
    App app2;
    char er2[300] = "";
    CHECK(app2.init(er2, sizeof er2));
    const Game &q = app2.games[(size_t)pt];
    CHECK(q.grupo[0].key == "HeartGold" && q.grupo[1].key == "Platinum" && q.grupo[1].profile == 3 && q.grupo[2].key == "Diamond", "a escolha do grupo, com o perfil de cada janela, fica no launcher.ini");
  }
  // a build de um dos escolhidos some: recusa, sem abrir nenhuma janela
  app.remove_build(dia, false);
  antes = app.play_calls;
  app.play_group(pt, 1);
  CHECK(app.play_calls == antes && gpt.play_msg.find("build pronta") != std::string::npos, "sem build de um escolhido: nenhuma janela abre e o motivo aparece: %s", gpt.play_msg.c_str());
  // sem nenhuma janela extra
  app.set_group_game(pt, 0, "");
  app.set_group_game(pt, 1, "");
  app.set_group_game(pt, 2, "");
  CHECK(gpt.grupo[0].key.empty() && gpt.grupo[1].key.empty() && gpt.grupo[2].key.empty() && app.group_count(gpt) == 1, "Nenhum limpa a janela");
  antes = app.play_calls;
  app.play_group(pt, 1);
  CHECK(app.play_calls == antes && gpt.play_msg.find("pelo menos uma janela extra") != std::string::npos, "sem ninguém no grupo: recusa e pede uma janela: %s", gpt.play_msg.c_str());
}

void run_logic(const std::string &root) {
  std::string roms = J(root, "roms");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[400] = "";
  CHECK(app.init(err, sizeof err), "init: %s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  CHECK(app.assets_ok && app.stubs_ok);
  CHECK(app.games.size() >= 28, "jogos: %zu", app.games.size());
  int red = app.find("Red"), blue = app.find("Blue"), x = app.find("X");
  CHECK(red >= 0 && blue >= 0 && x >= 0);
  if (red < 0 || blue < 0 || x < 0) return;
  Game &g = app.games[(size_t)red];
  size_t pn;
  CHECK(app.icon_png("Red", &pn) != nullptr && pn > 100);
  CHECK(app.icon_png("_launcher", &pn) != nullptr);

  // um jogo de 3DS: a imagem criptografada não passa; a descriptografada vira um executável sem o preenchimento do cartucho
  {
    Game &gx3 = app.games[(size_t)x];
    std::string cif = J(roms, "x-criptografada.3ds"), boa = J(roms, "x.3ds");
    auto r3 = synth_rom(&pkn_games[x], 9);
    write_all(boa, r3.data(), r3.size());
    r3[0x418F] = 0;
    write_all(cif, r3.data(), r3.size());
    pick_and_wait(app, x, cif);
    CHECK(gx3.has_rom && gx3.rom.verdict == PKN_ROM_ENCRYPTED && !app.can_build(gx3), "veredito %s", pkn_verdict_name(gx3.rom.verdict));
    // descriptografada, mas sem a marca no cabeçalho: o conteúdo legível (ID do programa no ExHeader, ".code" no ExeFS, "IVFC" no RomFS) basta
    std::string sem = J(roms, "x-sem-marca.3ds");
    std::copy_n(r3.begin() + 0x4118, 8, r3.begin() + 0x4400);
    const uint8_t onde[] = {5, 0, 0, 0, 1, 0, 0, 0}, onde_fs[] = {8, 0, 0, 0, 16, 0, 0, 0}, lista[8] = {'.', 'c', 'o', 'd', 'e'}, ivfc[] = {'I', 'V', 'F', 'C'};
    std::copy_n(onde, 8, r3.begin() + 0x41A0);
    std::copy_n(onde_fs, 8, r3.begin() + 0x41B0);
    std::copy_n(lista, 8, r3.begin() + 0x4A00);
    std::copy_n(ivfc, 4, r3.begin() + 0x5000);
    write_all(sem, r3.data(), r3.size());
    pick_and_wait(app, x, sem);
    CHECK(gx3.rom.verdict == PKN_ROM_RECOGNIZED && app.can_build(gx3), "veredito %s", pkn_verdict_name(gx3.rom.verdict));
    pick_and_wait(app, x, boa);
    CHECK(gx3.rom.verdict == PKN_ROM_RECOGNIZED && app.can_build(gx3), "veredito %s", pkn_verdict_name(gx3.rom.verdict));
    CHECK(build_and_wait(app, x), "X: %s", gx3.err.c_str());
    PknPackInfo info;
    char te[300];
    CHECK(pkn_read_trailer(gx3.built_exe.c_str(), &info, te, sizeof te) == PKN_OK && info.rom_size == 0x7000 && !strcmp(info.ext, "3ds"), "o executável do X");
    std::vector<std::string> a3;
    std::string e3;
    CHECK(app.play_args(x, 2, false, a3, e3) && a3 == std::vector<std::string>({"--perfil", "2"}), "Jogar o X só passa o perfil");
    CHECK(!app.supports_gba_slot(gx3) && app.supports_group(gx3), "o 3DS não tem cartucho de GBA, mas joga em grupo");
    CHECK(app.play_args(x, 2, false, a3, e3, true) && a3 == std::vector<std::string>({"--perfil", "2", "--link"}), "no grupo, com o sem fio local ligado");
  }

  // as ROMs: boa (reconhecida), de outro jogo, truncada, compactada, lixo
  std::string ok1 = J(roms, "red1.gb"), ok2 = J(roms, "red2.gb"), outro = J(roms, "blue.gb"), cut = J(roms, "red-cortada.gb"), zip = J(roms, "red.zip"), lixo = J(roms, "lixo.gb");
  auto r1 = synth_rom(&pkn_games[red], 1), r2 = synth_rom(&pkn_games[red], 2), rb = synth_rom(&pkn_games[blue], 3);
  write_all(ok1, r1.data(), r1.size());
  write_all(ok2, r2.data(), r2.size());
  write_all(outro, rb.data(), rb.size());
  write_all(cut, r1.data(), 64 << 10);
  const uint8_t pk[] = {'P', 'K', 3, 4, 0, 0, 0, 0, 0, 0};
  write_all(zip, pk, sizeof pk);
  std::vector<uint8_t> junk(70000);
  fill(junk, 9);
  write_all(lixo, junk.data(), junk.size());

  pick_and_wait(app, red, outro);
  CHECK(g.has_rom && g.rom.verdict == PKN_ROM_OTHER_GAME && g.rom.game == blue && !app.can_build(g), "veredito %s", pkn_verdict_name(g.rom.verdict));
  pick_and_wait(app, red, zip);
  CHECK(g.rom.verdict == PKN_ROM_ARCHIVE && !app.can_build(g));
  pick_and_wait(app, red, cut);
  CHECK(g.rom.verdict == PKN_ROM_DAMAGED && !app.can_build(g), "veredito %s", pkn_verdict_name(g.rom.verdict));
  pick_and_wait(app, red, lixo);
  CHECK(!app.can_build(g) && (g.rom.verdict == PKN_ROM_UNKNOWN || g.rom.verdict == PKN_ROM_DAMAGED), "veredito %s", pkn_verdict_name(g.rom.verdict));
  pick_and_wait(app, red, J(roms, "nao-existe.gb"));
  CHECK(g.rom.verdict == PKN_ROM_UNREADABLE && !app.can_build(g));
  pick_and_wait(app, red, ok1);
  CHECK(g.rom.verdict == PKN_ROM_RECOGNIZED && app.can_build(g) && g.rom.sha1[0], "veredito %s", pkn_verdict_name(g.rom.verdict));
  int kind;
  CHECK(!strcmp(app.status_chip(g, &kind), "ROM reconhecida") && kind == 2);

  // trocar de ROM no meio da conferência: a antiga é descartada e vale a última
  app.pick_rom(red, ok2);
  app.pick_rom(red, ok1);
  wait_for(app, [&] { return !g.val; });
  CHECK(g.rom_path == ok1 && g.rom.verdict == PKN_ROM_RECOGNIZED);

  // criar a build no caminho padrão, com os dois atalhos
  app.set_shortcut(red, false, true);
  app.set_shortcut(red, true, true);
  App::Req rq;
  bool ready = build_and_wait(app, red, &rq);
  CHECK(rq == App::Req::Started && ready, "build: %s", g.err.c_str());
  CHECK(exists(g.exe_path) && g.built && g.built_exe == g.exe_path);
  PknPackInfo info;
  char e2[300];
  CHECK(pkn_read_trailer(g.exe_path.c_str(), &info, e2, sizeof e2) == PKN_OK && info.version == 2 && !strcmp(info.ext, "gb") && info.data_dir[0] == 0 && info.flags == 0);  // o caminho padrão: sem flags (o motor mantém o atalho ao lado do .exe)
  CHECK(!strcmp(info.id, g.built_rom_id.c_str()));
  CHECK(exists(g.exe_path + ".motor") == false && exists(g.exe_path + ".tmp") == false);
  CHECK(!g.lnk_desk.empty() && exists(g.lnk_desk) && !g.lnk_menu.empty() && exists(g.lnk_menu));
  char tgt[2048], ar[512];
  CHECK(pkn_shortcut_read(g.lnk_desk.c_str(), tgt, sizeof tgt, ar, sizeof ar) == 0 && std::string(ar).find("--perfil auto") != std::string::npos);
  CHECK(!strcmp(app.status_chip(g, &kind), "Pronto para jogar") && kind == 1);
  CHECK(g.build == Build::Ready);
  // a pasta do jogo: o executável e o atalho adaptativo (--perfil auto) lado a lado, numa pasta com o nome do jogo
  CHECK(g.game_dir == path_dir(g.exe_path) && path_join(g.game_dir, "x").find("Pok\xC3\xA9mon Red") != std::string::npos);
  CHECK(!g.lnk_game.empty() && path_dir(g.lnk_game) == g.game_dir && exists(g.lnk_game));
  CHECK(pkn_shortcut_read(g.lnk_game.c_str(), tgt, sizeof tgt, ar, sizeof ar) == 0 && std::string(ar) == "--perfil auto");
  CHECK(app.game_folder_separate(red), "no caminho padrão o executável e os dados ficam em pastas diferentes");
  {
    // os avisos de terceiros vão dentro do executável (as licenças pedem que acompanhem o programa)
    std::string lic((const char *)pkn_embed_licenses, (size_t)(pkn_embed_licenses_end - pkn_embed_licenses));
    CHECK(lic.find("GNU GENERAL PUBLIC LICENSE") != std::string::npos && lic.find("Version 3, 29 June 2007") != std::string::npos && lic.find("Copyright (C) 2026 GianBala") != std::string::npos);
    CHECK(lic.find("melonDS team") != std::string::npos && lic.find("gpu3d.c") != std::string::npos);
    CHECK(lic.find("Omar Cornut") != std::string::npos && lic.find("Meta Platforms") != std::string::npos && lic.find("Sam Lantinga") != std::string::npos);
    CHECK(lic.find("Bitstream") != std::string::npos && lic.find("libfuse") != std::string::npos && lic.find("Sean Barrett") != std::string::npos);
  }

  // o que se grava volta ao abrir de novo
  app.save_state();
  {
    App app2;
    char er2[300];
    CHECK(app2.init(er2, sizeof er2));
    Game &h = app2.games[(size_t)red];
    CHECK(h.built && h.build == Build::Ready, "build %d", (int)h.build);
    CHECK(h.has_rom && h.rom.verdict == PKN_ROM_RECOGNIZED && h.rom_path == ok1 && h.rom.sha1[0]);
    CHECK(h.desk && h.menu && !h.custom && h.lnk_desk == g.lnk_desk);
  }

  // outra ROM: a build fica desatualizada; recriar troca o executável e os saves ficam
  pkn_mkdir_p(g.data_dir.c_str());
  char sp1[2048], sp2[2048];
  pkn_profile_save_path(g.data_dir.c_str(), g.g->id, 1, sp1, sizeof sp1);
  pkn_profile_save_path(g.data_dir.c_str(), g.g->id, 2, sp2, sizeof sp2);
  std::vector<uint8_t> sa(32768, 0xA1), sb(32768, 0xB2);
  write_all(sp1, sa.data(), sa.size());
  write_all(sp2, sb.data(), sb.size());
  std::string id_antigo = g.built_rom_id;
  pick_and_wait(app, red, ok2);
  CHECK(g.build == Build::Outdated && !strcmp(app.status_chip(g, &kind), "Build desatualizada"));
  CHECK(build_and_wait(app, red) && g.built_rom_id != id_antigo && g.build == Build::Ready, "%s", g.err.c_str());
  CHECK(read_all(sp1) == sa && read_all(sp2) == sb);
  pick_and_wait(app, red, ok1);
  CHECK(g.build == Build::Outdated);
  pick_and_wait(app, red, ok2);
  CHECK(g.build == Build::Ready);  // voltar à ROM da build tira o aviso

  // perfis: o save aparece com a data e o tamanho
  app.poll(clock_s() + 5);
  CHECK(g.prof[0].exists && g.prof[0].size == 32768 && g.prof[1].exists && !g.prof[2].exists && !g.prof[0].open);

  // pastas que não servem
  app.set_custom(red, true);
  app.set_folder(red, "");
  app.refresh_pathcheck(g, clock_s(), true);
  CHECK(g.pc.kind == PKN_PC_EMPTY && !app.can_build(g) && app.request_build(red) == App::Req::Blocked);
  app.set_folder(red, std::string(300, 'a'));
  app.refresh_pathcheck(g, clock_s(), true);
  CHECK(g.pc.kind == PKN_PC_TOO_LONG && !app.can_build(g));
  app.set_folder(red, J(ok1, "dentro-de-um-arquivo"));
  app.refresh_pathcheck(g, clock_s(), true);
  CHECK(g.pc.kind == PKN_PC_NOT_WRITABLE && g.pc.blocks && !app.can_build(g));
  CHECK(g.build == Build::Outdated);

  // outra pasta (com acento e espaço): a build vai para lá, portátil, e os saves são copiados
  std::string custom = J(root, "Jogos do Pokémon");
  app.set_folder(red, custom);
  app.refresh_pathcheck(g, clock_s(), true);
  CHECK(!g.pc.blocks && g.pc.free_bytes > 0);
  CHECK(!exists(custom), "a conferência não pode criar a pasta");
  std::string old_exe = g.built_exe, old_data = g.built_data_dir;
  CHECK(build_and_wait(app, red, &rq) && rq == App::Req::Started, "%s", g.err.c_str());
  CHECK(g.built_exe == J(J(custom, "Pok\xC3\xA9mon Red"), App::exe_name(*g.g)) && exists(g.built_exe));
  CHECK(g.built_saves_dir == J(path_dir(g.built_exe), "saves") && isdir(g.built_saves_dir) && !isdir(g.built_rom_dir) && g.built_rom_dir == J(path_dir(g.built_exe), "rom")); /* a pasta rom/ não nasce: a ROM fica dentro do executável */
  CHECK(exists(g.lnk_game) && path_dir(g.lnk_game) == path_dir(g.built_exe));
  CHECK(!app.game_folder_separate(red), "na pasta escolhida o executável e os dados são a mesma pasta: só \"Explorar arquivos\"");
  CHECK(!exists(old_exe), "o executável antigo sai");
  CHECK(pkn_read_trailer(g.built_exe.c_str(), &info, e2, sizeof e2) == PKN_OK && !strcmp(info.data_dir, ".") && info.flags == PKN_FLAG_SUBFOLDERS);
  char nsp1[2048], nsp2[2048];
  pkn_profile_save_path(g.built_saves_dir.c_str(), g.g->id, 1, nsp1, sizeof nsp1);
  pkn_profile_save_path(g.built_saves_dir.c_str(), g.g->id, 2, nsp2, sizeof nsp2);
  CHECK(read_all(nsp1) == sa && read_all(nsp2) == sb, "os saves foram copiados");
  CHECK(read_all(sp1) == sa && read_all(sp2) == sb, "e os antigos ficaram");
  (void)old_data;

  // voltar ao caminho padrão: os dois lados têm saves com o mesmo nome, então o launcher pergunta
  std::vector<uint8_t> sc(32768, 0xC3);
  write_all(nsp1, sc.data(), sc.size());  // o save da pasta escolhida evoluiu
  app.set_custom(red, false);
  CHECK(g.build == Build::Outdated);
  CHECK(app.request_build(red) == App::Req::NeedsDecision);
  app.start_build(red, PKN_MIG_SKIP);
  wait_for(app, [&] { return g.build != Build::Building; });
  CHECK(g.build == Build::Ready, "%s", g.err.c_str());
  CHECK(read_all(sp1) == sa, "manter: o save da pasta nova não muda");
  // e de volta à pasta escolhida, desta vez substituindo (com cópia .bak)
  app.set_custom(red, true);
  app.set_folder(red, custom);
  write_all(sp1, sa.data(), sa.size());
  CHECK(app.request_build(red) == App::Req::NeedsDecision);
  app.start_build(red, PKN_MIG_OVERWRITE);
  wait_for(app, [&] { return g.build != Build::Building; });
  CHECK(g.build == Build::Ready, "%s", g.err.c_str());
  CHECK(read_all(nsp1) == sa, "substituir: vale o save da pasta antiga");
  int baks = 0;
  for (auto &en : fs::directory_iterator(fs::u8path(g.built_saves_dir))) if (en.path().filename().u8string().find(".bak-") != std::string::npos) baks++;
  CHECK(baks >= 1, "a cópia .bak do save substituído");

  // cancelar logo depois de começar: nunca fica arquivo temporário
  pick_and_wait(app, red, ok1);
  CHECK(g.build == Build::Outdated);
  CHECK(app.request_build(red) == App::Req::Started);
  app.cancel_build(red);
  wait_for(app, [&] { return g.build != Build::Building; });
  CHECK(g.build == Build::Ready || g.build == Build::Outdated, "estado %d", (int)g.build);
  std::string exedir = path_dir(g.built_exe);
  CHECK(!exists(g.built_exe + ".motor") && !exists(g.built_exe + ".tmp"));
  (void)exedir;

  // remover: o executável e os atalhos saem; a ROM de origem e os saves ficam
  std::string exe_antes = g.built_exe, lnk = g.lnk_desk, ddir = g.built_data_dir, lnk_pasta = g.lnk_game;
  app.remove_build(red, false);
  CHECK(!g.built && g.build == Build::None && !exists(exe_antes) && g.has_rom && exists(ok1));
  CHECK(exists(nsp1) && exists(nsp2));
  CHECK(!exists(lnk_pasta) && !isdir(J(ddir, "rom")) && isdir(path_dir(nsp1)));  // o atalho da pasta saiu; rom/ vazia sumiu; saves/ fica (tem saves)
  (void)lnk;
  // criar de novo (agora sem atalhos) e remover com os saves
  app.set_shortcut(red, false, false);
  app.set_shortcut(red, true, false);
  CHECK(build_and_wait(app, red), "%s", g.err.c_str());
  CHECK(g.lnk_desk.empty() && g.lnk_menu.empty());
  app.remove_build(red, true);
  CHECK(!g.built && !exists(nsp1) && !exists(nsp2) && !exists(J(ddir, "settings.cfg")));
  CHECK(app.games[(size_t)blue].build == Build::None);

  // escolher uma pasta que já tem o jogo: a pasta do próprio jogo vale pela de cima e a build que estiver lá é adotada
  {
    CHECK(build_and_wait(app, red), "%s", g.err.c_str());
    std::string exe1 = g.built_exe;
    std::vector<uint8_t> bin = read_all(exe1);
    std::string base2 = J(root, "adocao-a"), gdir2 = J(base2, "Pokémon Red"), exe2 = J(gdir2, App::exe_name(*g.g));
    pkn_mkdir_p(gdir2.c_str());
    write_all(exe2, bin.data(), bin.size());  // uma cópia da build, de outra instalação
    CHECK(App::is_game_folder(gdir2, "Pokémon Red") && !App::is_game_folder(base2, "Pokémon Red"), "reconhece a pasta que tem o nome do jogo");
    CHECK(!App::is_game_folder(J(base2, "Pokemon Red"), "Pokémon Red"), "sem o acento já não é a pasta do jogo (o nome faz parte do caminho)");
    app.set_folder(red, gdir2);  // a pasta do próprio jogo
    app.commit_folder(red);
    CHECK(g.folder == base2, "a pasta do jogo vale pela de cima: '%s'", g.folder.c_str());
    CHECK(g.built && g.built_exe == exe2 && g.build == Build::Ready, "a build que estava lá é adotada e fica pronta (estado %d)", (int)g.build);
    CHECK(g.built_saves_dir == J(gdir2, "saves") && exists(exe1), "os saves seguem o layout do executável, e a build anterior continua no disco");

    std::string base3 = J(root, "adocao-b"), exe3 = J(J(base3, "Pokémon Red"), App::exe_name(*g.g));
    pkn_mkdir_p(path_dir(exe3).c_str());
    std::vector<uint8_t> velho = bin;
    velho[100] ^= 0xFF;  // um byte do motor muda; o trailer segue válido
    write_all(exe3, velho.data(), velho.size());
    app.set_folder(red, base3);  // desta vez a pasta de cima
    app.commit_folder(red);
    CHECK(g.folder == base3 && g.built_exe == exe3, "com a pasta de cima também acha a build");
    CHECK(g.build == Build::Outdated, "o motor é diferente do deste launcher: desatualizada (estado %d)", (int)g.build);

    std::string base4 = J(root, "adocao-c"), gdir4 = J(base4, "Pokémon Red");
    pkn_mkdir_p(gdir4.c_str());
    app.set_folder(red, gdir4);  // a pasta do jogo, ainda vazia
    app.commit_folder(red);
    CHECK(g.folder == base4 && g.exe_path == J(gdir4, App::exe_name(*g.g)) && !exists(g.exe_path), "pasta do jogo vazia: vale a de cima, e o executável nasceria direto nela");
    CHECK(g.built_exe == exe3 && g.build == Build::Outdated, "sem build ali, a registrada continua a mesma");

    // uma build do caminho padrão, escolhida como pasta (portátil): o layout dos dados gravado nela é outro
    auto build_any = [&] {
      if (app.request_build(red) == App::Req::NeedsDecision) app.start_build(red, PKN_MIG_SKIP);
      wait_for(app, [&] { return g.build != Build::Building; });
    };
    app.set_custom(red, false);
    build_any();
    std::string exeD = g.built_exe;
    std::vector<uint8_t> bind = read_all(exeD);
    CHECK(g.build == Build::Ready && !bind.empty(), "build no caminho padrão (estado %d)", (int)g.build);
    app.set_custom(red, true);
    app.set_folder(red, J(root, "adocao-d"));
    build_any();  // uma build portátil: a do caminho padrão sai
    CHECK(g.build == Build::Ready && !exists(exeD), "agora a registrada é a portátil e a do caminho padrão saiu");
    pkn_mkdir_p(path_dir(exeD).c_str());
    write_all(exeD, bind.data(), bind.size());  // a build do caminho padrão volta ao lugar
    app.set_folder(red, path_dir(exeD));
    app.commit_folder(red);
    CHECK(g.built_exe == exeD && g.build == Build::Outdated && g.built_data_dir != g.data_dir, "build do caminho padrão adotada como pasta escolhida: os dados ficam em outro lugar, então desatualizada (estado %d)", (int)g.build);
    app.set_custom(red, false);
    CHECK(g.built_exe == exeD && g.build == Build::Ready, "e no caminho padrão ela está pronta (estado %d)", (int)g.build);
    app.remove_build(red, true);
    CHECK(!g.built);
  }

  // o launcher.ini nunca guarda a ROM
  app.save_state();
  auto ini = read_all(app.state_path);
  std::string txt(ini.begin(), ini.end());
  CHECK(!txt.empty() && txt.find("[Red]") != std::string::npos && txt.find(std::string((const char *)r1.data(), 64)) == std::string::npos);
}

// ---------------------------------------------------------------- imagens

static bool g_show = false;  // ver show_frame

struct Gfx {
  SDL_Window *win = nullptr;
  SDL_Renderer *ren = nullptr;
  SDL_Texture *target = nullptr;
  int w = 0, h = 0;
  float scale = 1.f;
};

void png_write(void *ctx, void *data, int n) { fwrite(data, 1, (size_t)n, (FILE *)ctx); }

bool save_png(Gfx &gx, const std::string &path) {
  SDL_Surface *s = SDL_RenderReadPixels(gx.ren, nullptr);
  if (!s) return false;
  SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
  SDL_DestroySurface(s);
  if (!c) return false;
  pkn_mkdir_p(path_dir(path).c_str());
  FILE *f = pkn_fopen(path.c_str(), "wb");
  bool ok = f && stbi_write_png_to_func(png_write, f, c->w, c->h, 4, c->pixels, c->pitch);
  if (f) fclose(f);
  SDL_DestroySurface(c);
  return ok;
}

}  // namespace

bool save_renderer_png(SDL_Renderer *ren, const char *path) {
  Gfx gx;
  gx.ren = ren;
  return save_png(gx, path);
}

namespace {

void resize(Gfx &gx, int w, int h) {
  if (gx.target) SDL_DestroyTexture(gx.target);
  SDL_SetWindowSize(gx.win, w, h);
  gx.target = SDL_CreateTexture(gx.ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
  gx.w = w;
  gx.h = h;
}


bool allow_system_font = false;  // as capturas usam a fonte do sistema; a interação (coordenadas fixas) a da ImGui

bool gfx_init(Gfx &gx, int w, int h) {
  if (!g_show) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  gx.win = SDL_CreateWindow("teste", w, h, SDL_WINDOW_HIDDEN);
  gx.ren = gx.win ? SDL_CreateRenderer(gx.win, "software") : nullptr;
  CHECK(gx.win && gx.ren, "%s", SDL_GetError());
  if (!gx.win || !gx.ren) return false;
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  ImGui_ImplSDL3_InitForSDLRenderer(gx.win, gx.ren);
  ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, nullptr, 0);
  ImGui_ImplSDLRenderer3_Init(gx.ren);
  load_fonts(allow_system_font);
  CHECK(g_font && g_bold);
  const char *s = getenv("PKN_SCALE");
  gx.scale = s ? (float)atof(s) : 1.0f;
  theme_apply(false, gx.scale);
  resize(gx, (int)(w * gx.scale), (int)(h * gx.scale));
  return true;
}

void gfx_done(Gfx &gx) {
  ImGui_ImplSDLRenderer3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  g_font = g_bold = nullptr;  // eram do atlas que se foi: o próximo gfx_init carrega de novo
  if (gx.target) SDL_DestroyTexture(gx.target);
  SDL_DestroyRenderer(gx.ren);
  SDL_DestroyWindow(gx.win);
}

bool g_real = false;  // o relógio dos quadros: de mentira (capturas) ou o de verdade (interação, que espera tarefas)
double g_now = 1000;
bool g_blind = false;  // só a lógica, sem desenhar: a varredura do controle passa por milhares de quadros
bool g_focus = true;  // a janela está em uso (é o que o controle olha)

// PKN_PAR_VISIVEL=1 (só em run_par_real): a janela do launcher aparece, no ritmo de quem usa, com o ponteiro do teste desenhado. Ela não toma o foco: o mouse e o teclado de quem está no computador ficam livres
void show_frame(Gfx &gx) {
  SDL_SetRenderTarget(gx.ren, nullptr);
  SDL_RenderTexture(gx.ren, gx.target, nullptr, nullptr);
  ImVec2 m = ImGui::GetIO().MousePos;
  bool dn = ImGui::GetIO().MouseDown[0];
  for (int y = 0; y < 22; y++) {  // uma seta: contorno escuro e miolo claro (vermelho enquanto aperta)
    int w = y < 16 ? y * 3 / 4 + 1 : 22 - y;
    SDL_SetRenderDrawColor(gx.ren, 20, 20, 20, 255);
    SDL_FRect r{m.x - 1, m.y + (float)y - 1, (float)w + 3, 3};
    SDL_RenderFillRect(gx.ren, &r);
  }
  for (int y = 1; y < 20; y++) {
    int w = y < 15 ? y * 3 / 4 : 20 - y;
    if (dn) SDL_SetRenderDrawColor(gx.ren, 230, 40, 20, 255); else SDL_SetRenderDrawColor(gx.ren, 255, 255, 255, 255);
    SDL_FRect r{m.x + 1, m.y + (float)y, (float)w, 1};
    SDL_RenderFillRect(gx.ren, &r);
  }
  SDL_RenderPresent(gx.ren);
  SDL_PumpEvents();
  SDL_SetRenderTarget(gx.ren, gx.target);
  SDL_Delay(16);
}

void frames(Gfx &gx, App &app, View &view, int n = 3) {
  struct Dups { ~Dups() { std::string d = track_dups(); if (!d.empty()) CHECK(false, "itens com o mesmo nome (ID repetido na ImGui) na tela: %s", d.c_str()); } } confere_dups;  // no fim de cada quadro desenhado
  SDL_SetRenderTarget(gx.ren, gx.target);
  for (int i = 0; i < n; i++) {
    g_now = g_real ? clock_s() : g_now + 0.02;
    app.poll(g_now);
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::GetIO().DeltaTime = 1.0f / 60.0f;  // os quadros saem em microssegundos: sem isto o escurecimento dos diálogos nunca aparece
    view.pad.update(g_focus);
    view.pad_frame();
    ImGui::NewFrame();
    view.frame();
    ImGui::Render();
    if (g_blind) continue;
    SDL_SetRenderDrawColor(gx.ren, 20, 24, 32, 255);
    SDL_RenderClear(gx.ren);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), gx.ren);
    if (g_show) show_frame(gx);
  }
}

void shot(Gfx &gx, App &app, View &view, const std::string &dir, const char *name) {
  frames(gx, app, view);
  for (int i = 0; i < 2000 && view.drawing(); i++) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); frames(gx, app, view); }  // os desenhos dos Pokémon vêm de outras threads
  bool ok = save_png(gx, J(dir, name));
  CHECK(ok, "captura %s", name);
  SDL_SetRenderTarget(gx.ren, nullptr);
}

// as capturas de cada estado do protótipo, com estados de verdade (builds reais com ROM sintética) e uns poucos montados à mão (progresso, erro)
void run_shots(const std::string &root, const std::string &out) {
  std::string roms = J(root, "roms-capturas");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  { const char *sl = getenv("PKN_SHOTS_LANG"); set_lang(sl && !strcmp(sl, "en") ? Lang::En : Lang::Pt); }  // PKN_SHOTS_LANG=en: todas as capturas em inglês (as do README)
  app.no_spawn = true;
  int fr = app.find("FireRed"), red = app.find("Red"), hg = app.find("HeartGold"), sx = app.find("X");
  CHECK(fr >= 0 && red >= 0 && hg >= 0 && sx >= 0);
  if (fr < 0 || red < 0 || hg < 0 || sx < 0) return;
  Gfx gx;
  int sw = 1320, sh = 780;  // PKN_SHOTS_SIZE=LARGURAxALTURA: todas as capturas num tamanho só (1080x660 é o mínimo da janela, onde o aperto dos textos aparece)
  if (const char *ss = getenv("PKN_SHOTS_SIZE")) { int w = 0, h = 0; if (sscanf(ss, "%dx%d", &w, &h) == 2 && w >= 600 && h >= 400) { sw = w; sh = h; } }
  if (!gfx_init(gx, sw, sh)) return;
  const char *st = getenv("PKN_SHOTS_THEME");
  const int base_theme = (st && !strcmp(st, "dark")) ? 2 : 1;  // claro, salvo PKN_SHOTS_THEME=dark (as do README): o sistema onde isto roda não decide a captura
  app.theme_pref = base_theme;
  {
    View view(app, gx.win, gx.ren);
    view.force_builtin = true;
    // 1. nenhum jogo
    app.selected = -1;
    shot(gx, app, view, out, "01-nenhum-jogo.png");
    // 2. sem ROM
    view.select(fr);
    shot(gx, app, view, out, "02-sem-rom.png");
    // 3. validando (à mão: uma conferência parada em 41%)
    app.games[(size_t)fr].val = std::make_unique<ValJob>();
    app.games[(size_t)fr].val->prog = 0.41f;
    app.games[(size_t)fr].has_rom = true;
    app.games[(size_t)fr].rom_path = J(roms, "Pokemon - FireRed Version.gba");
    shot(gx, app, view, out, "03-validando.png");
    app.games[(size_t)fr].val->done = false;
    app.games[(size_t)fr].val.reset();
    // 4. reconhecida (ROM sintética com o código certo)
    auto rf = synth_rom(&pkn_games[fr], 7);
    write_all(J(roms, "Pokemon - FireRed Version.gba"), rf.data(), rf.size());
    pick_and_wait(app, fr, J(roms, "Pokemon - FireRed Version.gba"));
    shot(gx, app, view, out, "04-reconhecida.png");
    // 5. verificada (à mão: o mesmo veredito que uma cópia do catálogo dá)
    {
      Game &g = app.games[(size_t)fr];
      PknRomVerdict v = g.rom.verdict;
      g.rom.verdict = PKN_ROM_VERIFIED;
      snprintf(g.rom.detail, sizeof g.rom.detail, "ROM verificada: %s, idêntica à usada nos testes.", g.g->name);
      snprintf(g.rom.code, sizeof g.rom.code, "BPRE");
      shot(gx, app, view, out, "05-verificada.png");
      g.rom.verdict = v;
    }
    // 6. outro jogo
    auto ro = synth_rom(&pkn_games[app.find("LeafGreen")], 8);
    write_all(J(roms, "outro.gba"), ro.data(), ro.size());
    pick_and_wait(app, fr, J(roms, "outro.gba"));
    shot(gx, app, view, out, "06-outro-jogo.png");
    // 7. danificada
    write_all(J(roms, "cortada.gba"), rf.data(), 400000);
    pick_and_wait(app, fr, J(roms, "cortada.gba"));
    shot(gx, app, view, out, "07-danificada.png");
    // 8. construindo (um trabalho que não roda, parado em 38%)
    pick_and_wait(app, fr, J(roms, "Pokemon - FireRed Version.gba"));
    {
      Game &g = app.games[(size_t)fr];
      g.job = std::make_unique<BuildJob>();
      g.job->prog = 38;
      g.job->step = 1;
      g.job->with_shortcuts = true;
      g.build = Build::Building;
      shot(gx, app, view, out, "08-construindo.png");
      g.job->verify = true;
      g.job->step = 3;
      g.job->prog = 91;
      shot(gx, app, view, out, "08b-verificando.png");
      g.job->done = false;
      g.job.reset();
      g.build = Build::None;
      app.set_custom(fr, false);
    }
    // 9. pronta, com perfis (build de verdade; o perfil 1 tem save, o 3 está aberto)
    app.set_shortcut(fr, false, true);
    CHECK(build_and_wait(app, fr), "%s", app.games[(size_t)fr].err.c_str());
    {
      Game &g = app.games[(size_t)fr];
      char sp[2048];
      pkn_profile_save_path(g.data_dir.c_str(), g.g->id, 1, sp, sizeof sp);
      std::vector<uint8_t> sv(131072, 1);
      write_all(sp, sv.data(), sv.size());
      app.refresh_pathcheck(g, g_now, true);
      g.prof_time = -100;  // a espera da build usou outro relógio
      app.poll(g_now + 10);
      g_now += 10;
      g.prof[2].exists = true;
      g.prof[2].open = true;
      g.prof[2].size = 131072;
      g.prof[2].mtime = g.prof[0].mtime - 86400;
      g.prof_time = g_now + 100;
      view.select(fr);
      shot(gx, app, view, out, "09-pronto-perfis.png");
      // o mesmo no tema escuro e na janela mínima
      app.theme_pref = 2;
      shot(gx, app, view, out, "09b-pronto-perfis-escuro.png");
      resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));
      shot(gx, app, view, out, "09c-pronto-900x600-escuro.png");
      app.theme_pref = base_theme;
      resize(gx, (int)(sw * gx.scale), (int)(sh * gx.scale));
      view.open_section(fr, View::SecConfig, true);  // a configuração do jogo pronto, aberta
      view.scroll_bottom = true;
      shot(gx, app, view, out, "09d-pronto-configuracao.png");
      view.scroll_bottom = false;
      view.open_section(fr, View::SecConfig, false);
      // 10. desatualizada (ROM nova)
      auto rf2 = synth_rom(&pkn_games[fr], 99);
      write_all(J(roms, "nova.gba"), rf2.data(), rf2.size());
      pick_and_wait(app, fr, J(roms, "nova.gba"));
      g.prof_time = g_now + 100;
      shot(gx, app, view, out, "10-desatualizada.png");
      // 11. erro de build
      g.build = Build::Error;
      g.err = "Não foi possível gravar " + g.exe_path + ": o disco está cheio (faltam 18 MiB). A build anterior não foi alterada.";
      shot(gx, app, view, out, "11-erro-build.png");
      g.build = Build::None;
      app.recompute(g);
    }
    // 12. um jogo de 3DS
    view.select(sx);
    shot(gx, app, view, out, "12-3ds.png");
    // 13. pasta inválida
    view.select(red);
    {
      auto rr = synth_rom(&pkn_games[red], 5);
      write_all(J(roms, "Pokemon - Red Version.gb"), rr.data(), rr.size());
      pick_and_wait(app, red, J(roms, "Pokemon - Red Version.gb"));
      app.set_custom(red, true);
#ifdef _WIN32
      app.set_folder(red, "C:\\Program Files\\ROM Capsule");
#else
      app.set_folder(red, "/opt/rom-capsule");
#endif
      app.refresh_pathcheck(app.games[(size_t)red], g_now, true);
      shot(gx, app, view, out, "13-pasta-invalida.png");
      app.set_folder(red, J(root, "OneDrive/Jogos"));
      app.refresh_pathcheck(app.games[(size_t)red], g_now, true);
      shot(gx, app, view, out, "13b-pasta-nuvem.png");
      app.set_folder(red, J(root, "Jogos"));
      app.refresh_pathcheck(app.games[(size_t)red], g_now, true);
      shot(gx, app, view, out, "13c-pasta-ok.png");
      app.set_custom(red, false);
    }
    // 14. diálogos: remover, sobre, navegador de arquivos
    view.select(fr);
    app.games[(size_t)fr].build = Build::None;
    app.recompute(app.games[(size_t)fr]);
    view.open_dialog(View::Dlg::Remove);
    shot(gx, app, view, out, "14-remover.png");
    view.dlg = View::Dlg::None;
    frames(gx, app, view, 3);
    view.open_dialog(View::Dlg::About);
    shot(gx, app, view, out, "15-sobre.png");
    resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));  // o Sobre inteiro cabe também na janela mínima
    shot(gx, app, view, out, "15c-sobre-minimo.png");
    resize(gx, (int)(sw * gx.scale), (int)(sh * gx.scale));
    view.show_licenses(true);
    shot(gx, app, view, out, "15b-licencas.png");
    view.show_licenses(false);
    view.dlg = View::Dlg::None;
    frames(gx, app, view, 3);
    view.select(hg);
    view.ask_rom();
    shot(gx, app, view, out, "16-navegador-rom.png");
    view.br.open = false;
    frames(gx, app, view, 3);
    app.toast("Build pronta: Pokémon FireRed.");
    view.select(fr);
    shot(gx, app, view, out, "17-aviso.png");
    // jogar em grupo (DS de geração 4): três jogos com build e o painel do Platinum com dois escolhidos, com o aviso de CPU se o PC tiver poucos núcleos
    {
      int pt = app.find("Platinum"), dia = app.find("Diamond");
      CHECK(pt >= 0 && dia >= 0);
      if (pt >= 0 && dia >= 0) {
        auto rp = synth_rom(&pkn_games[pt], 61), rh = synth_rom(&pkn_games[hg], 62), rd = synth_rom(&pkn_games[dia], 63);
        std::string rom_pt = J(roms, "Pokemon - Platinum Version.nds"), rom_hg = J(roms, "Pokemon - HeartGold Version.nds"), rom_dia = J(roms, "Pokemon - Diamond Version.nds");
        write_all(rom_pt, rp.data(), rp.size());
        write_all(rom_hg, rh.data(), rh.size());
        write_all(rom_dia, rd.data(), rd.size());
        pick_and_wait(app, pt, rom_pt);
        pick_and_wait(app, hg, rom_hg);
        pick_and_wait(app, dia, rom_dia);
        CHECK(build_and_wait(app, pt) && build_and_wait(app, hg) && build_and_wait(app, dia), "as três builds de geração 4 para a captura do grupo");
        int em = app.find("Emerald");
        auto rem = synth_rom(&pkn_games[em], 64);
        std::string rom_em = J(roms, "Pokemon - Emerald Version.gba");
        write_all(rom_em, rem.data(), rem.size());
        pick_and_wait(app, em, rom_em);
        CHECK(build_and_wait(app, em), "a build do Emerald para a captura do cartucho");
        {
          Game &ge = app.games[(size_t)em];  // o Emerald com save nos perfis 1 e 2 (as abas 3 e 4 ficam apagadas)
          for (int pf = 1; pf <= 2; pf++) {
            char spp[2048];
            pkn_profile_save_path(ge.built_saves_dir.c_str(), ge.g->id, pf, spp, sizeof spp);
            std::vector<uint8_t> svx(131072, 0xFF);
            write_all(spp, svx.data(), svx.size());
          }
          ge.prof_time = -100;
          app.poll(g_now + 10);
          g_now += 10;
          ge.prof_time = g_now + 100;
        }
        app.set_slot2(pt, "Emerald");
        app.set_slot2_profile(pt, 2);
        app.set_group_game(pt, 0, "HeartGold");
        app.set_group_game(pt, 1, "Platinum");  // o mesmo jogo de novo, em outro perfil
        view.select(pt);
        frames(gx, app, view, 4);
        shot(gx, app, view, out, "22-pronto-ds-secoes.png");  // as três seções fechadas, cada uma com o resumo
        view.open_section(pt, View::SecGroup, true);
        view.scroll_bottom = true;
        frames(gx, app, view, 4);
        shot(gx, app, view, out, "21-jogar-em-grupo.png");
        resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));
        shot(gx, app, view, out, "21b-jogar-em-grupo-900x600.png");
        resize(gx, (int)(sw * gx.scale), (int)(sh * gx.scale));
        view.scroll_bottom = false;
        view.open_section(pt, View::SecGroup, false);
        view.open_section(pt, View::SecConnect, true);
        view.open_section(pt, View::SecHow, true);
        view.scroll_bottom = true;
        frames(gx, app, view, 4);
        shot(gx, app, view, out, "23-pal-park-poke-transfer.png");
        resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));
        shot(gx, app, view, out, "23b-pal-park-900x600.png");
        resize(gx, (int)(sw * gx.scale), (int)(sh * gx.scale));
        view.scroll_bottom = false;
        view.open_section(pt, View::SecConnect, false);
        view.open_section(pt, View::SecHow, false);
      }
    }
    // a Time Capsule e o grupo pelo cabo, no painel do Red
    {
      int red = app.find("Red"), blue = app.find("Blue"), gold = app.find("Gold");
      const struct { int gi; const char *ext; } J3[] = {{red, "gb"}, {blue, "gb"}, {gold, "gbc"}};
      for (const auto &x : J3) {
        Game &q = app.games[(size_t)x.gi];
        if (q.build != Build::Ready) {
          auto r = synth_rom(&pkn_games[x.gi], 65 + x.gi);
          std::string p = J(roms, std::string("Pokemon - ") + pkn_games[x.gi].key + " Version." + x.ext);
          write_all(p, r.data(), r.size());
          pick_and_wait(app, x.gi, p);
          CHECK(build_and_wait(app, x.gi), "a build do %s para a captura da Time Capsule", pkn_games[x.gi].key);
        }
        char spp[2048];
        pkn_profile_save_path(q.built_saves_dir.c_str(), q.g->id, 1, spp, sizeof spp);
        std::vector<uint8_t> svx(32768, 0xFF);
        write_all(spp, svx.data(), svx.size());
        q.prof_time = -100;
      }
      app.poll(g_now + 10);
      g_now += 10;
      for (const auto &x : J3) app.games[(size_t)x.gi].prof_time = g_now + 100;
      app.set_group_game(red, 0, "Blue");
      app.set_capsule_game(red, "Gold");
      app.toast_text.clear();
      view.select(red);
      frames(gx, app, view, 4);
      shot(gx, app, view, out, "24-pronto-gb-secoes.png");
      view.open_section(red, View::SecCapsule, true);
      view.scroll_bottom = true;
      frames(gx, app, view, 4);
      shot(gx, app, view, out, "25-time-capsule.png");
      resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));
      shot(gx, app, view, out, "25b-time-capsule-900x600.png");
      resize(gx, (int)(sw * gx.scale), (int)(sh * gx.scale));
      view.open_section(red, View::SecCapsule, false);
      view.open_section(red, View::SecLan, true);
      frames(gx, app, view, 4);
      shot(gx, app, view, out, "25c-rede.png");
      view.open_section(red, View::SecLan, false);
      view.open_section(red, View::SecGroup, true);
      frames(gx, app, view, 4);
      shot(gx, app, view, out, "26-grupo-cabo.png");
      view.scroll_bottom = false;
      view.open_section(red, View::SecGroup, false);
      app.set_group_game(red, 0, "");
      app.set_capsule_game(red, "");
    }
    // o idioma padrão (inglês) e, por último (o menu aberto fica aberto), o menu com a troca de idioma no idioma das capturas
    const Lang base_lang = (getenv("PKN_SHOTS_LANG") && !strcmp(getenv("PKN_SHOTS_LANG"), "en")) ? Lang::En : Lang::Pt;
    set_lang(Lang::En);
    app.toast_text.clear();
    view.select(fr);
    shot(gx, app, view, out, "18-ingles.png");
    view.select(app.find("Red"));
    shot(gx, app, view, out, "20-ingles-red.png");
    set_lang(base_lang);
    view.select(fr);
    view.menu_open_now = true;
    shot(gx, app, view, out, "19-menu-idioma.png");
  }
  gfx_done(gx);
}


// ---------------------------------------------------------------- interação: mouse e teclado injetados na ImGui, dentro do processo (nunca no desktop)

struct Ui {
  Gfx &gx;
  App &app;
  View &view;
  void run(int n) { frames(gx, app, view, n); }
  void move(float x, float y) { ImGui::GetIO().AddMousePosEvent(x * gx.scale, y * gx.scale); run(2); }
  void click(float x, float y) {
    ImGuiIO &io = ImGui::GetIO();
    move(x, y);
    io.AddMouseButtonEvent(0, true);
    run(2);
    io.AddMouseButtonEvent(0, false);
    run(3);
  }
  void key(ImGuiKey k, bool ctrl = false) {
    ImGuiIO &io = ImGui::GetIO();
    view.on_key();
    if (ctrl) { io.AddKeyEvent(ImGuiMod_Ctrl, true); io.AddKeyEvent(ImGuiKey_LeftCtrl, true); run(2); }
    io.AddKeyEvent(k, true);
    run(2);
    io.AddKeyEvent(k, false);
    run(2);
    if (ctrl) { io.AddKeyEvent(ImGuiKey_LeftCtrl, false); io.AddKeyEvent(ImGuiMod_Ctrl, false); run(2); }
  }
  bool ctrl_click(const std::string &name) {
    ImGuiIO &io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(ImGuiKey_LeftCtrl, true);
    bool ok = click_on(name);
    io.AddKeyEvent(ImGuiKey_LeftCtrl, false);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    run(2);
    return ok;
  }
  bool click_on(const std::string &name) {  // clica no centro de um item registrado pela interface (o nome do botão, "card:<jogo>"...)
    ImVec2 c;
    for (int k = 0; k < 8 && !tracked(name, &c); k++) run(2);  // nos primeiros quadros as janelas internas ainda não têm tamanho
    if (!tracked(name, &c)) { CHECK(false, "item não encontrado na tela: %s", name.c_str()); return false; }
    ImGuiIO &io = ImGui::GetIO();
    if (g_show) {  // o ponteiro vai até o item, para, e só então clica
      ImVec2 o = io.MousePos;
      if (o.x < 0 || o.x > (float)gx.w || o.y < 0 || o.y > (float)gx.h) o = ImVec2((float)gx.w * 0.5f, (float)gx.h * 0.4f);
      for (int k = 1; k <= 30; k++) { float f = (float)k / 30, e = f * f * (3 - 2 * f); io.AddMousePosEvent(o.x + (c.x - o.x) * e, o.y + (c.y - o.y) * e); run(1); }
      run(25);
    }
    for (int k = 0; k < 6; k++) {  // a tela pode se reorganizar entre ver o item e chegar o mouse: só clica quando o item parou
      io.AddMousePosEvent(c.x, c.y);
      run(3);
      ImVec2 d;
      if (!tracked(name, &d)) break;
      bool igual = fabsf(d.x - c.x) < 1.0f && fabsf(d.y - c.y) < 1.0f;
      c = d;
      if (igual) break;
    }
    io.AddMouseButtonEvent(0, true);
    run(g_show ? 8 : 2);
    io.AddMouseButtonEvent(0, false);
    run(g_show ? 45 : 3);
    return true;
  }
  void type(const char *utf8) { ImGui::GetIO().AddInputCharactersUTF8(utf8); run(3); }
};

void run_interaction(const std::string &root) {
  sandbox(root);  // começa do zero: nada do estado gravado pelo teste da lógica
  std::string roms = J(root, "roms");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  int red = app.find("Red"), blue = app.find("Blue"), fr = app.find("FireRed"), sx = app.find("X");
  if (red < 0 || blue < 0 || fr < 0 || sx < 0) return;
  auto rr = synth_rom(&pkn_games[red], 21);
  std::string rom = J(roms, "Pokemon - Red Version.gb");
  write_all(rom, rr.data(), rr.size());
  Gfx gx;
  if (!gfx_init(gx, 1280, 1200)) return;
  g_real = true;
  app.theme_pref = 1;
  {
    View view(app, gx.win, gx.ren);
    view.force_builtin = true;
    Ui ui{gx, app, view};
    ui.run(4);
    Game &g = app.games[(size_t)red];

    // clicar num jogo da lista o abre no painel; a busca filtra e o primeiro da lista passa a ser outro
    ui.click_on("card:Red");
    CHECK(app.selected == red, "selecionado %d", app.selected);
    ui.click_on("card:Blue");
    CHECK(app.selected == blue);
    ui.click_on("card:Red");
    CHECK(app.selected == red);
    // só com o teclado: a seta leva ao vizinho da grade e Enter o abre; Shift+Tab e Tab andam entre os controles
    ui.key(ImGuiKey_RightArrow);
    ui.key(ImGuiKey_Enter);
    CHECK(app.selected == blue, "seta e Enter: selecionado %d", app.selected);
    ui.key(ImGuiKey_LeftArrow);
    ui.key(ImGuiKey_Enter);
    CHECK(app.selected == red, "seta para a esquerda e Enter: selecionado %d", app.selected);
    ui.key(ImGuiKey_DownArrow);
    ui.key(ImGuiKey_Enter);
    CHECK(app.selected == app.find("Gold"), "seta para baixo e Enter: selecionado %d", app.selected);
    ui.click_on("card:Red");
    CHECK(app.selected == red);
    ui.click_on("busca");
    ui.type("blue");
    ui.run(3);
    CHECK(!tracked("card:Red", nullptr), "a busca esconde os outros jogos");
    ui.click_on("card:Blue");
    CHECK(app.selected == blue, "a busca por blue deixa o Blue na lista");
    ui.click_on("busca");
    ui.key(ImGuiKey_A, true);
    ui.key(ImGuiKey_Backspace);
    ui.click_on("card:Red");
    CHECK(app.selected == red);

    // Ctrl+O abre o navegador de arquivos; o caminho se digita no campo; um clique na linha escolhe a ROM
    ui.key(ImGuiKey_O, true);
    CHECK(view.br.open && view.br_kind == 0 && view.br_game == red);
    ui.click_on("browser:caminho");
    ui.key(ImGuiKey_A, true);
    ui.type(roms.c_str());
    ui.key(ImGuiKey_Enter);
    CHECK(view.br.dir == roms, "dir '%s'", view.br.dir.c_str());
    ui.click_on("linha:0");
    CHECK(!view.br.open);
    wait_for(app, [&] { return !g.val; });
    ui.run(2);
    CHECK(g.has_rom && g.rom_path == rom && g.rom.verdict == PKN_ROM_RECOGNIZED, "veredito %s", pkn_verdict_name(g.rom.verdict));

#ifndef _WIN32
    if (getenv("PKN_SELFTEST_NATIVO")) {  // sem portal nem zenity o diálogo nativo falha e o launcher abre o próprio navegador
      view.force_builtin = false;
      ui.key(ImGuiKey_O, true);
      double t0 = clock_s();
      while (!view.br.open && clock_s() - t0 < 10) ui.run(2);
      CHECK(view.br.open && view.br_kind == 0, "o plano B do diálogo nativo");
      ui.key(ImGuiKey_Escape);
      view.force_builtin = true;
    }
#endif
    // Esc fecha o navegador sem escolher nada
    ui.key(ImGuiKey_O, true);
    CHECK(view.br.open);
    ui.key(ImGuiKey_Escape);
    CHECK(!view.br.open && g.rom_path == rom);

    // Ctrl+B cria a build; a lista mostra o ponto verde e as teclas 1 a 4 escolhem o perfil
    ui.key(ImGuiKey_B, true);
    CHECK(g.build == Build::Building || g.build == Build::Ready);
    wait_for(app, [&] { return g.build != Build::Building; });
    ui.run(3);
    CHECK(g.build == Build::Ready && g.built, "%s", g.err.c_str());
    ui.key(ImGuiKey_2);
    CHECK(g.profile == 2);
    ui.key(ImGuiKey_1);
    CHECK(g.profile == 1);
    ui.key(ImGuiKey_3);
    CHECK(g.profile == 3);
    ui.key(ImGuiKey_1);
    // o painel de um jogo pronto: a configuração começa fechada (com o resumo no título) e abre ao clicar nele
    CHECK(!view.section_open(red, View::SecConfig) && tracked("sec:config", nullptr) && !tracked("Caminho padrão", nullptr), "pronto: a configuração do jogo começa fechada");
    CHECK(tracked("Trocar ROM…", nullptr) && tracked("Explorar arquivos", nullptr), "a ROM e os saves ficam à vista");
    ui.click_on("sec:config");
    // o tamanho em que a janela abre: escolhido na lista, vai para o launcher.ini e para o jogo; sem escolha nenhuma, nada muda no que o jogo recebe
    {
      std::vector<std::string> a;
      std::string e;
      auto pos = [&](const char *v) { return std::find(a.begin(), a.end(), v); };
      CHECK(app.play_args(red, 1, false, a, e) && a == std::vector<std::string>({"--perfil", "1"}) && g.window.empty(), "nunca escolhido: o jogo abre como sempre (%zu)", a.size());
      auto modos = App::window_modes();
      CHECK(modos.size() == 7 && modos[0].first == "padrao" && modos[1].first == "ultimo");
      for (const auto &m : modos) {
        ui.click_on("janela");
        ui.click_on("janela:" + m.first);
        CHECK(g.window == m.first && app.play_args(red, 2, false, a, e) && pos("--janela") != a.end() && *(pos("--janela") + 1) == m.first, "escolher %s na lista: [%s]", m.first.c_str(), g.window.c_str());
        CHECK(std::string(pkn_state_get(app.state, g.g->key, "janela", "")) == m.first, "a escolha é gravada");
      }
      CHECK(app.play_args(red, 1, false, a, e, true) && pos("--janela") != a.end(), "pelo cabo link o tamanho escolhido vale também no grupo");
      // uma build de antes da opção fecharia com erro ao recebê-la: o launcher não a passa, e avisa
      std::string real_exe = g.built_exe, falso = J(root, "falso.exe");
      write_all(falso, "nada aqui", 9);
      g.built_exe = falso;
      app.no_spawn = false;
      CHECK(!app.knows_window(g) && app.play_args(red, 1, false, a, e) && pos("--janela") == a.end(), "build antiga: sem a opção");
      std::string novo = J(root, "novo.exe");
      write_all(novo, "xx--janelaxx", 12);
      g.built_exe = novo;
      CHECK(app.knows_window(g) && app.play_args(red, 1, false, a, e) && pos("--janela") != a.end(), "build nova: com a opção");
      app.no_spawn = true;
      g.built_exe = real_exe;
      app.set_window(red, "");
      ui.run(2);
    }
    CHECK(view.section_open(red, View::SecConfig) && tracked("Caminho padrão", nullptr) && tracked("Recriar build", nullptr) && tracked("Remover…", nullptr), "o clique no título abre a configuração (onde guardar, atalhos, recriar e remover)");

    // a caixa "Caminho padrão" e o campo da pasta: desmarcar habilita o campo; digitar muda a pasta
    ui.click_on("Caminho padrão");
    CHECK(g.custom && g.build == Build::Outdated, "custom=%d build=%d pasta=[%s] exe=[%s] construido=[%s]", g.custom, (int)g.build, g.folder.c_str(), g.exe_path.c_str(), g.built_exe.c_str());
    ui.click_on("Caminho padrão");
    CHECK(!g.custom && g.build == Build::Ready, "custom=%d build=%d exe=[%s] construido=[%s] saves=[%s] saves_c=[%s] dados=[%s] dados_c=[%s]", g.custom, (int)g.build, g.exe_path.c_str(), g.built_exe.c_str(), g.saves_dir.c_str(), g.built_saves_dir.c_str(), g.data_dir.c_str(), g.built_data_dir.c_str());

    // soltar um arquivo na janela escolhe a ROM do jogo aberto
    auto r2 = synth_rom(&pkn_games[red], 22);
    std::string rom2 = J(roms, "outra.gb");
    write_all(rom2, r2.data(), r2.size());
    view.on_drop_begin();
    ui.run(2);
    view.on_drop(rom2);
    wait_for(app, [&] { return !g.val; });
    ui.run(2);
    CHECK(g.rom_path == rom2 && g.build == Build::Outdated);
    view.on_drop(rom);
    wait_for(app, [&] { return !g.val; });
    ui.run(2);
    CHECK(g.build == Build::Ready);
    // a ROM de outro jogo, arrastada para um de 3DS, é recusada
    view.select(sx);
    ui.run(2);
    view.on_drop(rom);
    wait_for(app, [&] { return !app.games[(size_t)sx].val; });
    CHECK(app.games[(size_t)sx].rom.verdict == PKN_ROM_OTHER_GAME && !app.can_build(app.games[(size_t)sx]));
    view.select(red);
    ui.run(2);

    // Jogar: o programa certo abre com --perfil N; um jogo que fecha na hora com erro mostra a mensagem; o launcher minimiza e volta
    std::string fake;
#ifdef _WIN32
    fake = "C:\\Windows\\System32\\whoami.exe";
#else
    fake = "/bin/false";
#endif
    if (exists(fake)) {
      int minimizou = 0, restaurou = 0;
      app.window_hook = [&](bool m) { (m ? minimizou : restaurou)++; };
      std::string real_exe = g.built_exe;
      g.built_exe = fake;
      front_fn = fake_front;
      g_fake_front = -1;
      app.no_spawn = false;  // só aqui: o programa de mentira (whoami, /bin/false), nunca o jogo
      app.play(red, 2);
      app.no_spawn = true;
      wait_for(app, [&] { return !app.opening(); }, 15);
      CHECK(g.proc_profile == 2 && minimizou == 1);  // o programa de mentira pode já ter saído
      wait_for(app, [&] { return g.proc == nullptr; }, 15);
      CHECK(g.proc == nullptr && restaurou == 1);
      CHECK(g.play_msg.find("fechou com erro") != std::string::npos && g.play_msg.find("código") != std::string::npos, "msg '%s'", g.play_msg.c_str());
      ui.run(3);
      g.play_msg.clear();
      // o launcher só se minimiza com a janela do jogo na tela: antes disso o Windows passaria a vez ao programa de trás, e o jogo abriria por baixo dele
      minimizou = restaurou = g_fake_front = 0;
      open_fn = open_sleeper;
      app.no_spawn = false;
      app.play(red, 2);
      app.no_spawn = true;
      wait_for(app, [&] { return !app.opening(); }, 15);
      wait_for(app, [] { return false; }, 0.3);
      CHECK(g.proc && app.waiting_window() && minimizou == 0 && g_front_n == 1, "sem a janela do jogo, o launcher fica onde está (%d)", minimizou);
      g_fake_front = 1;
      app.poll(clock_s());
      app.poll(clock_s());
      CHECK(!app.waiting_window() && minimizou == 1 && restaurou == 0, "com a janela, minimiza uma vez (%d)", minimizou);
      if (g.proc) pkn_proc_kill(g.proc);
      wait_for(app, [&] { return g.proc == nullptr; }, 15);
      CHECK(restaurou == 1 && minimizou == 1, "o jogo fechou: o launcher volta (%d)", restaurou);
      // fechou sem mostrar janela nenhuma: nada a minimizar nem a restaurar, e a espera acaba
      minimizou = restaurou = g_fake_front = 0;
      app.no_spawn = false;
      app.play(red, 2);
      app.no_spawn = true;
      wait_for(app, [&] { return !app.opening(); }, 15);
      if (g.proc) pkn_proc_kill(g.proc);
      wait_for(app, [&] { return g.proc == nullptr; }, 15);
      CHECK(!g.proc && !app.waiting_window() && minimizou == 0 && restaurou == 0, "%d %d", minimizou, restaurou);
      // sem a opção de minimizar, o jogo ainda é trazido para a frente
      app.minimize_on_play = false;
      g_fake_front = 1; g_front_n = 0;
      app.no_spawn = false;
      app.play(red, 2);
      app.no_spawn = true;
      wait_for(app, [&] { return !app.opening(); }, 15);
      CHECK(g_front_n == 1 && !app.waiting_window() && minimizou == 0);
      if (g.proc) pkn_proc_kill(g.proc);
      wait_for(app, [&] { return g.proc == nullptr; }, 15);
      app.minimize_on_play = true;
      open_fn = pkn_spawn;
      front_fn = pkn_procs_front;
      ui.run(3);
      g.built_exe = real_exe;
      g.play_msg.clear();
      app.window_hook = nullptr;
    }

    // a verificação do Windows: o Jogar não trava a interface, e a build nova é aberta uma vez no fim da criação (com um executável de mentira que demora a abrir)
    if (exists(fake)) {
      g_fake_exe = fake;
      open_fn = fake_open;
      app.no_spawn = false;
      g_fake_ms = 700; g_fake_fail = false; g_fake_calls = 0;
      double t0 = clock_s();
      app.play(red, 1);
      CHECK(clock_s() - t0 < 0.3 && app.opening() && g.opening && !g.proc, "o Jogar volta na hora, com o jogo ainda abrindo");
      app.play(red, 3);
      app.remove_build(red, false);
      CHECK(g.built && !app.can_build(g), "abrindo: não se remove nem se recria a build");
      ui.run(3);
      wait_for(app, [&] { return !app.opening(); }, 15);
      CHECK(g_fake_calls == 1 && !g.opening && g.proc_profile == 1 && g.play_msg != "recusado", "um clique, uma janela (%d)", (int)g_fake_calls);
      wait_for(app, [&] { return g.proc == nullptr; }, 15);
      g_fake_ms = 0; g_fake_fail = true;
      app.play(red, 1);
      wait_for(app, [&] { return !app.opening(); }, 15);
      CHECK(g.play_msg == "recusado", "o erro ao abrir aparece no painel: [%s]", g.play_msg.c_str());
      g.play_msg.clear();
#ifdef _WIN32
      g_fake_fail = false; g_fake_ms = 700; g_fake_calls = 0;
      int passo = 0;
      CHECK(app.request_build(red) == App::Req::Started);
      wait_for(app, [&] { if (g.job) passo = std::max(passo, (int)g.job->step); return g.job && g.job->step == 3; }, 60);
      ui.run(2);
      CHECK(tracked("Pular", nullptr) && !tracked("Cancelar", nullptr), "na verificação o botão é Pular");
      wait_for(app, [&] { return g.build != Build::Building; }, 60);
      CHECK(g.build == Build::Ready && g_fake_calls == 1 && g_fake_args == "--integrate" && g_fake_path == g.built_exe && exists(g.lnk_game), "a build nova é aberta uma vez, só com --integrate (%d, [%s])", (int)g_fake_calls, g_fake_args.c_str());
      g_fake_ms = 4000; g_fake_calls = 0;
      CHECK(app.request_build(red) == App::Req::Started);
      wait_for(app, [&] { return g.job && g.job->step == 3; }, 60);
      ui.run(2);
      t0 = clock_s();
      ui.click_on("Pular");
      wait_for(app, [&] { return g.build != Build::Building; }, 60);
      CHECK(clock_s() - t0 < 2.5 && g.build == Build::Ready && exists(g.built_exe) && exists(g.lnk_game), "Pular não espera, e a build fica pronta (%.1f s)", clock_s() - t0);
      g_fake_ms = 0; g_fake_fail = true;
      CHECK(app.request_build(red) == App::Req::Started);
      wait_for(app, [&] { return g.build != Build::Building; }, 60);
      CHECK(g.build == Build::Ready && app.toast_text.find("recusado") != std::string::npos, "o Windows recusou o executável: a build fica pronta, com o aviso [%s]", app.toast_text.c_str());
#endif
      app.no_spawn = true;
      open_fn = pkn_spawn;
      ui.run(3);
    }

    // Remover…: abre o diálogo; Esc cancela; "Remover" apaga a build (o botão fica no fim da configuração: rola até lá)
    view.scroll_bottom = true;
    ui.run(3);
    ui.click_on("Remover…");
    view.scroll_bottom = false;
    CHECK(view.dlg == View::Dlg::Remove, "dlg %d", (int)view.dlg);
    ui.key(ImGuiKey_Escape);
    CHECK(view.dlg == View::Dlg::None && g.built);
    view.scroll_bottom = true;
    ui.run(3);
    ui.click_on("Remover…");
    view.scroll_bottom = false;
    CHECK(view.dlg == View::Dlg::Remove);
    std::string exe = g.built_exe;
    ui.click_on("Remover");
    CHECK(view.dlg == View::Dlg::None && !g.built && !exists(exe), "dlg %d built %d", (int)view.dlg, g.built);

    // pasta escolhida pelo navegador de pastas e "Criar build" com o mouse: a build sai na pasta nova, portátil
    ui.click_on("Caminho padrão");
    CHECK(g.custom && !g.built);
    ui.click_on("Procurar…");
    CHECK(view.br.open && view.br_kind == 1, "o navegador de pastas");
    ui.click_on("Escolher esta pasta");
    CHECK(!view.br.open && g.folder == J(root, "home"), "pasta escolhida [%s]", g.folder.c_str());
    app.refresh_pathcheck(g, clock_s(), true);
    ui.run(2);
    CHECK(!g.pc.blocks && app.can_build(g), "pc %d", (int)g.pc.kind);
    ui.click_on("Criar build");
    CHECK(g.build == Build::Building || g.build == Build::Ready);
    wait_for(app, [&] { return g.build != Build::Building; });
    ui.run(3);
    CHECK(g.build == Build::Ready && g.built_exe == J(J(J(root, "home"), "Pok\xC3\xA9mon Red"), App::exe_name(*g.g)) && exists(g.built_exe), "%s | %s", g.err.c_str(), g.built_exe.c_str());

    CHECK(app.play_calls == 0, "nenhum Jogar aconteceu sem o teste pedir (%d)", app.play_calls);
    // DS de geração 4: o passo 4 (cartucho de GBA e Poké Transfer), com o mouse
    {
      int em = app.find("Emerald"), pt = app.find("Platinum"), bl = app.find("Black");
      auto re = synth_rom(&pkn_games[em], 51), rp = synth_rom(&pkn_games[pt], 52);
      std::string rom_em = J(roms, "Pokemon - Emerald Version.gba"), rom_pt = J(roms, "Pokemon - Platinum Version.nds");
      write_all(rom_em, re.data(), re.size());
      write_all(rom_pt, rp.data(), rp.size());
      pick_and_wait(app, em, rom_em);
      pick_and_wait(app, pt, rom_pt);
      CHECK(build_and_wait(app, em) && build_and_wait(app, pt), "builds do Emerald e do Platinum");
      view.select(pt);
      ui.run(4);
      Game &gp = app.games[(size_t)pt];
      CHECK(tracked("sec:grupo", nullptr) && tracked("sec:conexao", nullptr) && tracked("sec:config", nullptr) && !tracked("Enviar pelo Poké Transfer", nullptr), "o jogo de DS pronto tem as três seções, fechadas");
      ui.click_on("sec:conexao");
      ui.click_on("cartucho");
      ui.click_on("cartucho:Emerald");
      CHECK(gp.slot2 == "Emerald", "a lista escolhe o Emerald: '%s'", gp.slot2.c_str());
      ui.click_on("cartucho:perfil2");
      CHECK(gp.slot2_profile == 0, "o perfil 2 do Emerald não tem save: a aba está apagada e não escolhe nada (%d)", gp.slot2_profile);
      {
        Game &ge = app.games[(size_t)em];
        char sv2p[2048];
        pkn_profile_save_path(ge.built_saves_dir.c_str(), ge.g->id, 2, sv2p, sizeof sv2p);
        std::vector<uint8_t> svx(131072, 0xFF);
        write_all(sv2p, svx.data(), svx.size());
        ge.prof_time = -100;
        ui.run(4);
        ui.click_on("cartucho:perfil2");
        CHECK(gp.slot2_profile == 2 && app.slot2_profile_of(gp) == 2, "com save, a aba 2 escolhe o perfil 2 do cartucho (%d)", gp.slot2_profile);
        pkn_remove(sv2p);
        ge.prof_time = -100;
      }
      ui.click_on("cartucho");
      ui.click_on("cartucho:nenhum");
      CHECK(gp.slot2.empty(), "...e volta para Nenhum");
      int antes = app.play_calls;
      ui.click_on("Enviar pelo Poké Transfer");
      CHECK(app.play_calls == antes + 1 && app.last_args.size() == 4 && app.last_args[2] == "--link" && app.last_args[3] == "--receber-download", "o botão abre o jogo para receber o Poké Transfer (%zu argumentos)", app.last_args.size());
      // o grupo: a 2ª janela é o próprio Platinum em outro perfil; a aba do perfil da principal fica apagada
      ui.click_on("sec:grupo");
      ui.click_on("grupo:janela2");
      ui.click_on("grupo:janela2:Platinum");
      CHECK(gp.grupo[0].key == "Platinum" && gp.grupo[0].profile == 2, "a lista escolhe o Platinum de novo, no perfil 2: '%s' %d", gp.grupo[0].key.c_str(), gp.grupo[0].profile);
      ui.click_on("grupo:janela2:perfil3");
      CHECK(gp.grupo[0].profile == 3, "a aba 3 escolhe o perfil 3");
      ui.click_on("grupo:janela2:perfil1");
      CHECK(gp.grupo[0].profile == 3, "a aba 1 é a da janela principal: apagada, não troca nada");
      antes = app.play_calls;
      app.group_log.clear();
      ui.click_on("Jogar em grupo");
      CHECK(app.play_calls == antes + 2 && app.group_log.size() == 2 && app.group_log[0][1] == "1" && app.group_log[1][1] == "3" && tem(app.group_log[1], "--link"), "o botão do grupo abre a principal (perfil 1) e a extra (perfil 3), com --link (%zu)", app.group_log.size());
      antes = app.play_calls;
      app.group_log.clear();
      ui.click_on("Em grupo · 2 janelas");
      CHECK(app.play_calls == antes + 2 && app.group_log.size() == 2, "o botão do rodapé faz o mesmo (%zu)", app.group_log.size());
      app.set_group_game(pt, 0, "");
      ui.run(3);
      CHECK(!tracked("Em grupo · 2 janelas", nullptr), "sem janela extra, o botão do rodapé some");
      view.select(bl);
      ui.run(4);
      ImVec2 c;
      CHECK(!tracked("Enviar pelo Poké Transfer", &c), "o jogo de geração 5 não tem o passo 4");
    }
    // o botão do tema e o menu
    int antes = app.theme_pref;
    ui.click_on("##tema");
    CHECK(app.theme_pref != antes && app.theme_pref != 0);
    bool mini = app.minimize_on_play;
    ui.click_on("##menu");
    ui.click_on("Minimizar o launcher ao jogar");
    CHECK(app.minimize_on_play != mini, "o menu ainda abre?");
    ui.key(ImGuiKey_Escape);
    app.theme_pref = 1;
    ui.run(2);
  }
  gfx_done(gx);
}


// ---------------------------------------------------------------- a aba Transferir

// Lê a lista.txt de uma pasta de `pkm_test --montar` (ou de cópias de verdade): "chave do jogo|ROM" por linha, com os saves na mesma pasta. O jogo passa a valer como build pronta.
// alguma das linhas de "O que muda" tem este trecho?
bool diz(const std::vector<std::string> &v, const char *t) { return std::any_of(v.begin(), v.end(), [&](const std::string &s) { return s.find(t) != std::string::npos; }); }
std::string tudo(const std::vector<std::string> &v) { std::string s; for (auto &l : v) s += "\n    " + l; return s; }

bool monta_transferencia(App &app, const std::string &dir, const char *lista = "lista.txt") {
  std::vector<uint8_t> l = read_all(J(dir, lista));
  std::string s(l.begin(), l.end());
  int n = 0;
  for (size_t i = 0; i < s.size();) {
    size_t e = s.find('\n', i), b = s.find('|', i);
    if (e == std::string::npos) e = s.size();
    if (b != std::string::npos && b < e) {
      std::string rom = trim(s.substr(b + 1, e - b - 1));
      int gi = app.find(s.substr(i, b - i).c_str());
      if (gi >= 0) {
        Game &g = app.games[(size_t)gi];
        g.built = true;
        g.build = Build::Ready;
        g.built_exe = rom.find(':') != std::string::npos || rom[0] == '/' ? rom : J(dir, rom);
        g.built_saves_dir = g.built_data_dir = dir;
        g.prof_time = -100;
        n++;
      }
    }
    i = e + 1;
  }
  return n > 0;
}

struct UiTr : Ui {
  UiTr(Gfx &g, App &a, View &v) : Ui{g, a, v} {}
  void espera() { for (int k = 0; k < 2000 && (view.tr.loading() || view.tr.busy() || view.drawing()); k++) { run(1); std::this_thread::sleep_for(std::chrono::milliseconds(2)); } run(3); }
  ImVec2 onde(const std::string &n) { ImVec2 c(0, 0); if (!tracked(n, &c)) CHECK(false, "item não encontrado na tela: %s", n.c_str()); return c; }
  void arrasta(ImVec2 de, ImVec2 para, int parado = 0) {
    ImGuiIO &io = ImGui::GetIO();
    io.AddMousePosEvent(de.x, de.y); run(3);
    io.AddMouseButtonEvent(0, true); run(2);
    for (int i = 1; i <= 4; i++) { io.AddMousePosEvent(de.x + (para.x - de.x) * (float)i / 4, de.y + (para.y - de.y) * (float)i / 4); run(1); }
    run(2);
    for (int i = 0; i < parado; i++) { run(1); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
  }
  void solta() { ImGui::GetIO().AddMouseButtonEvent(0, false); run(3); }
  void arrasta_e_solta(const std::string &de, const std::string &para) { arrasta(onde(de), onde(para)); solta(); }
};

// O DS sintético tem, na caixa 1: 1, 412, 25, 493, 550, 151, 649, 29, 500, Kyurem fundido; na caixa 2: um ovo e a 201
void run_transfer(const std::string &root, const std::string &synth) {
  sandbox(root);
  std::string dir = J(root, "jogos");
  pkn_mkdir_p(dir.c_str());
  std::error_code ec;
  for (auto &e : fs::directory_iterator(fs::u8path(synth), ec)) fs::copy_file(e.path(), fs::u8path(dir) / e.path().filename(), fs::copy_options::overwrite_existing, ec);
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  Gfx gx;
  if (!gfx_init(gx, 1320, 780)) return;
  g_real = true;
  app.theme_pref = 1;
  {
    View view(app, gx.win, gx.ren);
    UiTr ui{gx, app, view};
    Transfer &tr = view.tr;
    // sem nenhuma build, a aba explica o que falta
    ui.run(3);
    ui.click_on("aba:transferir");
    CHECK(view.tab == 1 && tr.side[0].gi < 0 && tr.side[1].gi < 0);
    int kind;
    CHECK(tr.note(0, &kind).find("Crie na aba Jogos") != std::string::npos && !tracked("de:0", nullptr));
    ui.click_on("aba:jogos");
    CHECK(view.tab == 0);
    CHECK(monta_transferencia(app, dir), "lista.txt em %s", dir.c_str());
    ui.key(ImGuiKey_2, true);
    CHECK(view.tab == 1, "Ctrl+2 abre a aba");
    ui.espera();
    int bk = app.find("Black"), w2 = app.find("White2"), y = app.find("Y"), moon = app.find("Moon");
    CHECK(tr.side[0].gi == bk && tr.side[1].gi == y && tr.ready(0) && tr.ready(1), "lados %d e %d", tr.side[0].gi, tr.side[1].gi);
    {  // os desenhos de frente: a ROM sintética do Black não tem (ficam os ícones), a do Gold tem, e o que sai cabe no espaço pedido
      Fronts fr(gx.ren);
      Fronts::Tex t;
      auto gb = std::make_shared<TrRom>();
      char e[300] = "";
      if (PknRom *r = pkn_rom_open(J(dir, "g.gbc").c_str(), e, sizeof e)) {
        gb->ok = pkn_tables_load(r, &gb->tab, e, sizeof e) == 0 && pkn_view_load(r, &gb->tab, &gb->view, e, sizeof e) == 0;
        gb->has_front = gb->ok && pkn_front_load(r, &gb->front) == 0;
        pkn_rom_close(r);
      }
      PknMonInfo m{};
      m.species = 2;
      CHECK(gb->has_front && !tr.side[0].rom->has_front && fr.get(tr.side[0].rom, m, 80, 80, &t) == Fronts::St::None, "%s", e);
      for (float b : {30.0f, 80.0f, 240.0f}) {
        Fronts::St st = Fronts::St::Wait;
        for (int i = 0; i < 1000 && st == Fronts::St::Wait; i++) { fr.frame(); if ((st = fr.get(gb, m, b, b, &t)) == Fronts::St::Wait) { CHECK(fr.busy() || fr.get(gb, m, b, b, &t) != Fronts::St::Wait); std::this_thread::sleep_for(std::chrono::milliseconds(2)); } }
        CHECK(st == Fronts::St::Ready && t.id && t.w > b * 0.4f && t.w <= b && t.h <= b, "%.0f: %.0f x %.0f", (double)b, (double)t.w, (double)t.h);
      }
      m.species = 999;
      for (int i = 0; i < 1000 && fr.get(gb, m, 80, 80, &t) == Fronts::St::Wait; i++) std::this_thread::sleep_for(std::chrono::milliseconds(2));
      CHECK(fr.get(gb, m, 80, 80, &t) == Fronts::St::None && !fr.busy() && !view.drawing());
      for (int i = 1; i < 200; i++) { m.species = i; fr.frame(); fr.get(gb, m, 80, 80, &t); }  // sai no meio do trabalho: o destrutor espera as threads
    }
    CHECK(tr.side[0].nboxes == 24 && tr.side[1].nboxes == 31 && tr.side[0].count(0) == 10 && tr.side[0].count(1) == 2 && tr.side[0].names[0] == "Cxa");
    CHECK(tr.cell(0, 9)->why == PKN_WHY_FUSED && tr.cell(0, 30)->why == PKN_WHY_EGG && tr.cell(0, 0)->why == PKN_WHY_OK);

    // arrastar um: fica separado, nada é gravado
    std::vector<uint8_t> ds0 = read_all(tr.side[0].s.path), d30 = read_all(tr.side[1].s.path);
    ui.arrasta(ui.onde("de:0"), ui.onde("para:4"));
    CHECK(view.animating());
    ui.solta();
    CHECK(tr.staged.size() == 1 && tr.staged_to(4) == 0 && tr.staged_from(0) == 0 && tr.sel.empty(), "separados %zu", tr.staged.size());
    CHECK(read_all(tr.side[0].s.path) == ds0 && read_all(tr.side[1].s.path) == d30, "arrastar não grava");
    // o que está indo não se arrasta de novo; quem não pode ir também não
    ui.arrasta_e_solta("de:0", "para:8");
    ui.arrasta_e_solta("de:9", "para:8");
    CHECK(tr.staged.size() == 1);
    ui.click_on("de:9");
    CHECK(tr.focus_side == 0 && tr.focus_pos == 9 && tr.sel.empty(), "o que não vai mostra o motivo no cartão e não se escolhe");
    // o clique troca o escolhido; com Ctrl ele soma, ou tira quem já estava. Quem não pode ir larga os escolhidos no clique e não mexe neles com Ctrl
    ui.click_on("de:3");
    ui.click_on("de:1");
    CHECK(tr.sel == std::vector<int>{1} && tr.focus_pos == 1);
    ui.click_on("de:1");
    CHECK(tr.sel == std::vector<int>{1}, "clicar de novo mantém");
    ui.ctrl_click("de:3");
    CHECK((tr.sel == std::vector<int>{1, 3}) && tr.focus_pos == 3);
    ui.ctrl_click("de:9");
    CHECK(tr.sel.size() == 2 && tr.focus_pos == 9);
    ui.ctrl_click("de:1");
    CHECK(tr.sel == std::vector<int>{3});
    ui.ctrl_click("de:1");
    ui.click_on("de:9");
    CHECK(tr.sel.empty() && tr.focus_pos == 9);
    // vários de uma vez: Ctrl + clique em três e arrastar um deles leva os três, na ordem da caixa, a partir da vaga
    ui.click_on("de:3");
    ui.ctrl_click("de:1");
    ui.ctrl_click("de:2");
    CHECK(tr.sel.size() == 3);
    ui.arrasta_e_solta("de:3", "para:3");
    CHECK(tr.staged.size() == 4 && tr.staged_to(3) >= 0 && tr.staged_to(5) >= 0 && tr.staged_to(6) >= 0 && tr.staged[1].from_slot == 1 && tr.staged[3].from_slot == 3, "separados %zu", tr.staged.size());
    // rearrumar no 3DS, trocar de lugar e devolver arrastando
    ui.arrasta_e_solta("para:4", "para:20");
    CHECK(tr.staged_to(4) < 0 && tr.staged_to(20) == 0);
    ui.arrasta_e_solta("para:20", "para:3");
    CHECK(tr.staged_to(3) == 0 && tr.staged_to(20) == 1);
    ui.arrasta_e_solta("para:20", "de:20");
    CHECK(tr.staged.size() == 3 && tr.staged_from(1) < 0);
    // soltar fora das caixas e Esc no meio do arrasto não fazem nada
    ui.arrasta(ui.onde("de:4"), ImVec2(660, 740));
    ui.solta();
    CHECK(tr.staged.size() == 3 && tr.sel.size() == 1);
    ui.arrasta(ui.onde("de:4"), ui.onde("para:10"));
    ui.key(ImGuiKey_Escape);
    ui.solta();
    CHECK(tr.staged.size() == 3, "Esc larga o arrasto");
    // o botão do meio: leva os escolhidos para a primeira vaga; com um recém-chegado em foco, devolve
    ui.click_on("tr:levar");
    CHECK(tr.staged.size() == 4 && tr.staged_to(0) == 3 && tr.sel.empty());
    ui.click_on("tr:levar");
    CHECK(tr.staged.size() == 3 && tr.staged_from(4) < 0, "devolver");
    // clicar numa vaga livre do 3DS põe os escolhidos ali
    ui.click_on("de:4");
    ui.click_on("para:29");
    CHECK(tr.staged.size() == 4 || tr.sel.size() <= 1);
    CHECK(tr.staged_to(29) == 3);
    // as setas das caixas dão a volta; segurar um arrasto sobre a seta vira a caixa
    ui.click_on("tr:para:antes");
    CHECK(tr.side[1].box == 30);
    ui.click_on("tr:para:depois");
    CHECK(tr.side[1].box == 0);
    ui.arrasta(ui.onde("de:5"), ui.onde("tr:para:depois"), 100);
    CHECK(tr.side[1].box >= 1, "a caixa virou com o arrasto em cima da seta");
    int bx = tr.side[1].box;
    ImVec2 alvo = ui.onde("para:" + std::to_string(bx * 30 + 7));
    ImGui::GetIO().AddMousePosEvent(alvo.x, alvo.y);
    ui.run(3);
    ui.solta();
    CHECK(tr.staged_to(bx * 30 + 7) == 4, "caixa %d", tr.side[1].box);
    // a caixa toda, e de novo para desfazer
    ui.click_on("Escolher a caixa toda");
    CHECK(tr.sel.size() == 4, "escolhidos %zu", tr.sel.size());  // 1, 6, 7 e 8: os outros já vão ou não podem
    ui.click_on("Escolher a caixa toda");
    CHECK(tr.sel.empty());
    // só com o teclado: a seta anda entre as vagas, Enter escolhe, e Delete devolve um recém-chegado
    tr.set_box(1, 0);
    ui.click_on("de:6");
    CHECK(tr.sel == std::vector<int>{6});
    ui.key(ImGuiKey_RightArrow);
    ui.key(ImGuiKey_Enter);
    CHECK(tr.sel.size() == 1 && tr.sel[0] == 7, "seta e Enter escolhem o vizinho");
    ui.key(ImGuiKey_LeftArrow);
    ui.key(ImGuiKey_Enter, true);
    CHECK((tr.sel == std::vector<int>{7, 6}), "Ctrl + Enter soma (%zu)", tr.sel.size());
    ui.click_on("de:7");
    ui.ctrl_click("de:7");
    CHECK(tr.sel.empty());
    ui.click_on("para:29");
    ui.key(ImGuiKey_LeftArrow);
    ui.key(ImGuiKey_RightArrow);
    ui.key(ImGuiKey_Delete);
    CHECK(tr.staged_to(29) < 0 && tr.staged.size() == 4, "Delete devolve");
    // trocar o perfil do 3DS desfaz a lista; no perfil 2 falta a Pokédex: avisa e não deixa separar
    ui.click_on("tr:para:perfil2");
    ui.espera();
    CHECK(tr.side[1].profile == 2 && tr.staged.empty() && tr.note(1, &kind) == pkn_why_text(PKN_WHY_NO_DEX) && kind == 2 && !tr.can_go(0));
    ui.arrasta_e_solta("de:0", "para:0");
    CHECK(tr.staged.empty());
    ui.click_on("tr:para:perfil3");
    CHECK(tr.side[1].profile == 2, "perfil sem save não se escolhe");
    ui.click_on("tr:para:perfil1");
    ui.espera();
    // outro jogo pela lista do campo
    ui.click_on("tr:para");
    ui.click_on("tr:para:Moon");
    ui.espera();
    CHECK(tr.side[1].gi == moon && tr.ready(1) && tr.side[1].nboxes == 32);
    ui.click_on("tr:de");
    ui.click_on("tr:de:White2");
    ui.espera();
    CHECK(tr.side[0].gi == w2 && tr.ready(0));
    CHECK(app.tr_game[0] == "White2" && app.tr_game[1] == "Moon", "a escolha fica guardada");

    // um jogo aberto no perfil: avisa e trava o botão
    Trava tv = segura_trava(tr.side[0].s.path + std::string(".lock"));
    CHECK(tv.h != nullptr);
    app.games[(size_t)w2].prof_time = -100;
    ui.run(2);
    CHECK(tr.blocked() && tr.note(0, &kind).find("aberto") != std::string::npos);
    solta_trava(tv);
    app.games[(size_t)w2].prof_time = -100;
    ui.run(2);
    CHECK(!tr.blocked() && tr.note(0, &kind).empty());
    // o save muda por fora: relê e desfaz a lista
    ui.arrasta_e_solta("de:0", "para:0");
    CHECK(tr.staged.size() == 1);
    {
      std::vector<uint8_t> v = read_all(tr.side[0].s.path);
      v[0x70000] ^= 1;
      write_all(tr.side[0].s.path, v.data(), v.size());
      fs::last_write_time(fs::u8path(tr.side[0].s.path), fs::file_time_type::clock::now() + std::chrono::seconds(5), ec);
      app.games[(size_t)w2].prof_time = -100;
      ui.run(3);
      CHECK(tr.staged.empty() && tr.ready(0) && !app.toast_text.empty(), "o save mudou por fora");
    }

    // com a janela baixa a lista de jogos não cabe inteira: ela fica dentro da janela, abre no escolhido e a roda chega ao último
    {
      std::vector<int> postos;
      for (Game &g : app.games) if (!g.built) { g.built = true; postos.push_back(g.idx); }  // todos os jogos, só para a lista
      resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));
      ui.click_on("tr:de");
      std::string ult = std::string("tr:de:") + app.games[(size_t)tr.choices(0).back()].g->key, pri = std::string("tr:de:") + app.games[(size_t)tr.choices(0)[0]].g->key;
      ImVec2 c;
      float alto = ImGui::GetIO().DisplaySize.y;
      if (tracked("tr:de", &c)) ImGui::GetIO().AddMousePosEvent(c.x, c.y + 80 * gx.scale);
      for (int i = 0; i < 20; i++) { ImGui::GetIO().AddMouseWheelEvent(0, 3); ui.run(1); }
      CHECK(tr.choices(0).size() > 15 && tracked(pri, &c) && c.y > 0 && c.y < alto && (!tracked(ult, &c) || c.y > alto), "o último não cabe: %.0f de %.0f, %zu jogos, %d %d", c.y, alto, tr.choices(0).size(), tracked(pri, nullptr), tracked(ult, nullptr));
      for (int i = 0; i < 30; i++) { ImGui::GetIO().AddMouseWheelEvent(0, -3); ui.run(1); }
      CHECK(tracked(ult, &c) && c.y > 0 && c.y < alto - 10, "a roda não chega ao último: %.0f de %.0f", c.y, alto);
      ui.key(ImGuiKey_Escape);
      for (int i : postos) app.games[(size_t)i].built = false;
      resize(gx, (int)(1320 * gx.scale), (int)(780 * gx.scale));
      ui.run(3);
    }

    // a transferência inteira: conferir, cancelar, conferir de novo, gravar, conferir o resultado
    ds0 = read_all(tr.side[0].s.path);
    d30 = read_all(tr.side[1].s.path);
    ui.click_on("de:3");
    ui.ctrl_click("de:4");
    ui.ctrl_click("de:8");
    ui.click_on("tr:levar");
    CHECK(tr.staged.size() == 3 && tr.items_back().size() == 2 && tr.items_back()[0] == "Item 300", "itens %zu", tr.items_back().size());
    CHECK(diz(tr.changes(3), "O item Item 300 volta para a mochila") && diz(tr.changes(3), "forma normal") && diz(tr.changes(3), "É só de ida") && diz(tr.changes(3), "A amizade recomeça: de 200 para 70"), "%s", tudo(tr.changes(3)).c_str());
    // quem veio da geração 4 tem o nome da espécie em maiúsculas no save: o aviso explica, porque o cartão só mostra o nome da espécie
    {
      std::string grande = tr.cell(0, 2)->m.name;
      CHECK(diz(tr.changes(2), ("O nome dele está gravado em maiúsculas (" + grande + "), como nos jogos mais antigos, e passa a ser ").c_str()) && !diz(tr.changes(2), "O nome passa de"), "%s", tudo(tr.changes(2)).c_str());
      CHECK(diz(tr.changes(0), "O nome passa de") && !diz(tr.changes(0), "maiúsculas"), "%s", tudo(tr.changes(0)).c_str());
      set_lang(Lang::En);
      CHECK(diz(tr.changes(2), ("Its name is stored in capitals (" + grande + "), as in the older games, and becomes ").c_str()), "%s", tudo(tr.changes(2)).c_str());
      set_lang(Lang::Pt);
    }
    ui.click_on("Transferir…");
    CHECK(view.dlg == View::Dlg::Transfer);
    ui.click_on("Cancelar");
    CHECK(view.dlg == View::Dlg::None && tr.staged.size() == 3 && read_all(tr.side[0].s.path) == ds0);
    ui.click_on("Transferir…");
    ui.key(ImGuiKey_Escape);
    CHECK(view.dlg == View::Dlg::None && tr.staged.size() == 3);
    ui.click_on("Transferir…");
    ui.click_on("Transferir agora");
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Done && tr.went.size() == 3 && tr.staged.empty(), "%s", tr.error.c_str());
    CHECK(tr.went.size() == 3 && tr.went[0].species == 493 && tr.went[2].species == 500);
    CHECK(tr.cell(0, 3)->st == 0 && tr.cell(0, 0)->st == 1 && tr.cell(1, 0)->st == 1 && tr.cell(1, 2)->m.species == 500);
    CHECK(read_all(tr.side[0].s.path) != ds0 && read_all(tr.side[1].s.path) != d30);
    int baks = 0;
    for (auto &e : fs::directory_iterator(fs::u8path(dir), ec)) if (e.path().extension() == ".bak") { std::vector<uint8_t> v = read_all(e.path().u8string()); baks += v == ds0 || v == d30; }
    CHECK(baks == 2, "as duas cópias de antes (%d)", baks);
    int antes = app.play_calls;
    ui.click_on("Jogar Moon");
    CHECK(app.play_calls == antes + 1 && view.dlg == View::Dlg::None && tr.phase == Transfer::Phase::Idle);
    app.games[(size_t)moon].prof_time = app.games[(size_t)w2].prof_time = -100;
    ui.run(3);
    CHECK(tr.ready(0) && tr.ready(1) && tr.cell(1, 0)->st == 1, "o save novo não conta como mudança de fora");
    // recusada na hora de gravar (o jogo abriu depois da última olhada): nada muda, a lista fica
    ui.arrasta_e_solta("de:0", "para:10");
    ds0 = read_all(tr.side[0].s.path);
    d30 = read_all(tr.side[1].s.path);
    ui.click_on("Transferir…");
    app.games[(size_t)moon].prof_time = clock_s() + 1000;
    tv = segura_trava(tr.side[1].s.path + std::string(".lock"));
    ui.click_on("Transferir agora");
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Failed && tr.error == pkn_transfer_text(PKN_TR_OPEN) && tr.staged.size() == 1, "%s", tr.error.c_str());
    solta_trava(tv);
    CHECK(read_all(tr.side[0].s.path) == ds0 && read_all(tr.side[1].s.path) == d30);
    ui.click_on("Fechar");
    CHECK(view.dlg == View::Dlg::None && tr.phase == Transfer::Phase::Idle);
    app.games[(size_t)moon].prof_time = -100;
    ui.run(3);
    ui.click_on("Devolver tudo");
    CHECK(tr.staged.empty());
    // a build some enquanto a aba está aberta
    app.games[(size_t)moon].built = false;
    ui.run(2);
    ui.espera();
    CHECK(tr.side[1].gi >= 0 && tr.side[1].gi != moon && tr.ready(1), "passa para outro jogo");
    // em inglês e na janela mínima, sem nomes repetidos e com tudo à vista
    set_lang(Lang::En);
    resize(gx, 1080, 660);
    ui.run(3);
    CHECK(tracked("para:" + std::to_string(tr.side[1].box * 30 + 29), nullptr) && tracked("Transfer…", nullptr));
    set_lang(Lang::Pt);
    resize(gx, 1320, 780);
    // os jogos de GBA e da geração 4: cada origem só oferece os destinos que ela tem, e o destino que não serve é trocado sozinho
    CHECK(monta_transferencia(app, dir, "lista-velhos.txt"));
    ui.run(3);
    int esm = app.find("Emerald"), prl = app.find("Pearl"), ss = app.find("SoulSilver"), pt = app.find("Platinum");
    CHECK(tr.choices(0).size() == 10 && tr.choices(1).size() == 5, "%zu origens e %zu destinos", tr.choices(0).size(), tr.choices(1).size());
    ui.click_on("tr:de");
    ui.click_on("tr:de:Emerald");
    ui.espera();
    CHECK(tr.side[0].gi == esm && tr.side[0].nboxes == 14 && tr.side[0].count(0) == 10 && tr.choices(1).size() == 5 && tr.side[1].gi != moon && tr.ready(1) && tr.side[1].nboxes == 18, "destino %d", tr.side[1].gi);
    CHECK(tr.cell(0, 9)->why == PKN_WHY_MOVE && tr.cell(0, 30)->why == PKN_WHY_EGG && tr.cell(0, 0)->why == PKN_WHY_OK && tr.cell(0, 3)->m.form == 3);
    {  // o ovo: o ícone de quem está nele, no cartão
      ImVec2 c;
      tr.set_box(0, 1);
      ui.click_on("de:30");
      CHECK(tr.cell(0, 30)->m.species == 133 && !strcmp(tr.species(0, tr.cell(0, 30)->m), "Ovo") && tracked("ovo:especie", &c));
      PknMonInfo m = tr.cell(0, 30)->m;
      CHECK(m.hatch == m.friendship && !m.hatched);
      m.hatch = 0;
      CHECK(Transfer::hatch_steps(m) == "Quase chocando");
      m.hatch = 1;
      CHECK(Transfer::hatch_steps(m) == "Uns 300 passos", "%s", Transfer::hatch_steps(m).c_str());
      m.hatch = 20;
      CHECK(Transfer::hatch_steps(m) == "Uns 5.100 passos", "%s", Transfer::hatch_steps(m).c_str());
      tr.set_box(0, 0);
      ui.click_on("de:0");
      CHECK(!tracked("ovo:especie", &c));
      ui.click_on("de:0");
    }
    ui.click_on("tr:para");
    ui.click_on("tr:para:SoulSilver");
    ui.espera();
    ui.click_on("tr:para:perfil2");  // sem a Pokédex Nacional: avisa e ninguém vai
    ui.espera();
    CHECK(tr.side[1].gi == ss && tr.side[1].profile == 2 && tr.note(1, &kind) == pkn_why_text(PKN_WHY_NO_NATIONAL) && !tr.can_go(0) && tr.cell(0, 0)->why == PKN_WHY_OK);
    ui.click_on("tr:para:perfil1");
    ui.espera();
    tr.set_box(1, 4);
    ui.run(2);
    ui.arrasta_e_solta("de:2", "para:122");
    CHECK(tr.staged.size() == 1 && tr.items_back().empty() && tr.items_kept().size() == 1 && tr.items_kept()[0] == "ITEM 200" && diz(tr.changes(2), "O item Item 190 vai junto") && diz(tr.changes(2), "Pal Park, com a data de hoje") && tr.keeps(2).find("IVs") != std::string::npos, "%s\n%s", tudo(tr.changes(2)).c_str(), tr.keeps(2).c_str());
    {
      const PknMonInfo &m = tr.cell(0, 2)->m;
      CHECK(m.ball == 4 && tr.met_place(0, m) == "LUGAR 88" && Transfer::met_detail(m) == "Nível 7" && tr.keeps(2).find("Poké Ball") != std::string::npos, "%s / %s", tr.met_place(0, m).c_str(), Transfer::met_detail(m).c_str());
      PknMonInfo x = m;
      x.met = PKN_MET_NONE;
      CHECK(tr.met_place(0, x) == "Sem registro" && Transfer::met_detail(x).empty());
      x.met = PKN_MET_PLACE;
      x.place = 87 + 300;  // um lugar que a ROM não conhece: fica a região do jogo de origem
      CHECK(tr.met_place(0, x) == "Região de Hoenn");
      x.origin = 15;
      CHECK(tr.met_place(0, x) == "Lugar distante");
    }
    ui.click_on("Transferir…");
    ui.click_on("Transferir agora");
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Done && tr.went.size() == 1 && tr.went[0].species == 25 && tr.cell(0, 2)->st == 0 && tr.cell(1, 122)->st == 1 && tr.cell(1, 122)->m.item == 190, "%s", tr.error.c_str());
    CHECK(tr.cell(1, 122)->m.ball == 4 && tr.met_place(1, tr.cell(1, 122)->m) == "Região de Hoenn" && !Transfer::met_detail(tr.cell(1, 122)->m).compare(0, 8, "Pal Park"), "%s", Transfer::met_detail(tr.cell(1, 122)->m).c_str());
    ui.click_on("Transferir mais");
    // o mesmo jogo é destino de um e origem do outro
    ui.click_on("tr:de");
    ui.click_on("tr:de:SoulSilver");
    ui.espera();
    CHECK(tr.side[0].gi == ss && tr.side[0].nboxes == 18 && tr.choices(1).size() == 5 && tr.ready(1) && tr.side[1].nboxes == 24 && tr.cell(0, 122)->m.species == 25);
    CHECK(tr.cell(0, 9)->why == PKN_WHY_PICHU);
    tr.set_box(1, 9);
    ui.run(2);
    ui.arrasta_e_solta("de:3", "para:270");
    CHECK(tr.staged.size() == 1 && tr.items_back().size() == 1 && tr.items_kept().empty() && diz(tr.changes(3), "volta para a mochila") && diz(tr.changes(3), "forma normal") && diz(tr.changes(3), "Poké Transfer, com a data de hoje"), "%s", tudo(tr.changes(3)).c_str());
    ui.click_on("Transferir…");
    {  // o cartão continua na tela enquanto a thread grava: o que ele lê não pode mudar por baixo
      std::vector<std::string> antes = tr.changes(3);
      const uint8_t *m0 = tr.side[0].s.save.m, *m1 = tr.side[1].s.save.m;
      tr.start();
      while (!tr.written()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
      CHECK(tr.busy() && tr.side[0].s.save.m == m0 && tr.side[1].s.save.m == m1);
      CHECK(!antes.empty() && tr.changes(3) == antes);
    }
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Done && tr.went.size() == 1 && tr.went[0].species == 493 && tr.went[0].form == 0, "%s", tr.error.c_str());
    ui.click_on("Transferir mais");
    // sem destino de outra geração com build, vem o outro jogo da mesma; sem ele, o próprio jogo, noutro perfil
    app.games[(size_t)prl].built = app.games[(size_t)ss].built = app.games[(size_t)pt].built = false;
    ui.click_on("tr:de");
    ui.click_on("tr:de:Emerald");
    ui.espera();
    ui.run(2);
    int fr = app.find("FireRed");
    CHECK(tr.side[0].gi == esm && tr.side[1].gi == fr && tr.ready(1) && tr.side[1].profile == 1 && tr.note(1, &kind).empty() && tr.choices(1).size() == 2);
    tr.set_box(0, 1);
    tr.set_box(1, 3);
    ui.run(2);
    CHECK(tr.can_go(30) && tr.can_go(9) && diz(tr.changes(0), "Nada: ele só passa") && !diz(tr.changes(0), "É só de ida") && diz(tr.changes(3), "A forma passa a ser a deste jogo"), "%s", tudo(tr.changes(3)).c_str());
    ui.arrasta_e_solta("de:30", "para:95");  // o ovo, que entre jogos da mesma geração pode ir
    ui.click_on("Transferir…");
    ui.click_on("Transferir agora");
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Done && tr.went.size() == 1 && tr.went[0].egg && tr.cell(1, 95)->m.species == 133 && !tr.cell(0, 30)->st, "%s", tr.error.c_str());
    ui.click_on("Transferir mais");
    app.games[(size_t)fr].built = false;
    ui.run(2);
    ui.espera();
    CHECK(tr.side[0].gi == esm && tr.side[1].gi == esm && tr.side[0].profile == 1 && tr.side[1].profile == 2 && tr.taken(1, 1) && !tr.taken(1, 3) && tr.note(1, &kind) == pkn_why_text(PKN_WHY_NO_DEX), "perfis %d e %d", tr.side[0].profile, tr.side[1].profile);
    ui.click_on("tr:para:perfil1");  // o da origem: a aba está apagada
    ui.run(2);
    tr.set_profile(1, 1);
    tr.set_profile(0, 2);
    CHECK(tr.side[0].profile == 1 && tr.side[1].profile == 2 && tr.ready(0) && tr.ready(1));
    tr.set_box(0, 0);
    tr.set_box(1, 0);
    // Game Boy: caixas de 20 em lista, nos dois sentidos, com a evolução por troca
    CHECK(monta_transferencia(app, dir, "lista-gb.txt"));
    ui.run(3);
    int red = app.find("Red"), gld = app.find("Gold"), cry = app.find("Crystal");
    ui.click_on("tr:de");
    ui.click_on("tr:de:Red");
    ui.espera();
    CHECK(tr.side[0].gi == red && tr.side[0].nboxes == 12 && tr.side[0].slots == 20 && tr.side[0].count(0) == 10 && tr.side[0].count(1) == 2 && tr.choices(1).size() == 5 && (tr.side[1].gi == gld || tr.side[1].gi == cry) && tr.ready(1), "destino %d", tr.side[1].gi);
    CHECK(!tr.cell(0, 20) && !tr.cell(0, 29) && tr.cell(0, 30)->why == PKN_WHY_UNKNOWN && tr.cell(0, 9)->why == PKN_WHY_BAD && tr.cell(0, 3)->why == PKN_WHY_OK);
    tr.set_box(0, 0);
    tr.set_box(1, 2);
    ui.run(2);
    CHECK(tracked("de:19", nullptr) && !tracked("de:20", nullptr) && tracked("para:79", nullptr) && !tracked("para:80", nullptr));
    CHECK(diz(tr.changes(3), "GB 68") && diz(tr.changes(3), "Chega segurando ITEM 3") && diz(tr.changes(3), "HP de ") && diz(tr.changes(3), "A amizade começa em 70") && !diz(tr.changes(3), "É só de ida") && tr.keeps(3).find("DVs") != std::string::npos, "%s\n%s", tudo(tr.changes(3)).c_str(), tr.keeps(3).c_str());
    ui.arrasta_e_solta("de:3", "para:75");  // numa vaga do meio: ao gravar ele sobe para o começo da lista
    ui.arrasta_e_solta("de:7", "para:79");
    CHECK(tr.staged.size() == 2 && tr.staged[0].to_slot == 15 && tr.staged[1].to_slot == 19, "%zu separados", tr.staged.size());
    ui.click_on("Transferir…");
    ui.click_on("Transferir agora");
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Done && tr.went.size() == 2 && tr.went[0].species == 68 && tr.went[1].species == 29 && tr.cell(1, 60)->m.species == 68 && tr.cell(1, 61)->m.species == 29 && !tr.cell(1, 75)->st && tr.side[0].count(0) == 8 && !tr.cell(0, 8)->st, "%s", tr.error.c_str());
    ui.click_on("Transferir mais");
    ui.click_on("tr:de");  // e a volta: o destino passa a ser um da geração 1
    ui.click_on(tr.side[1].gi == gld ? "tr:de:Gold" : "tr:de:Crystal");
    ui.espera();
    CHECK(tr.ready(0) && tr.ready(1) && tr.side[1].nboxes == 12 && tr.cell(0, 60)->m.species == 68 && tr.cell(0, 60)->why == PKN_WHY_OK && tr.cell(0, 9)->why == PKN_WHY_MAIL && tr.cell(0, 30)->why == PKN_WHY_EGG);
    CHECK(diz(tr.changes(60), "O item ITEM 3 vai escondido") && diz(tr.changes(60), "A amizade se perde"), "%s", tudo(tr.changes(60)).c_str());
    // da geração 2 para a 3: o item que existe lá vai junto, com o nome novo; o TM volta para a mochila
    ui.click_on("tr:para");
    ui.click_on("tr:para:Emerald");
    ui.espera();
    CHECK(tr.side[1].gi == app.find("Emerald") && tr.ready(1) && tr.cell(0, 60)->why == PKN_WHY_OK && tr.cell(0, 9)->why == PKN_WHY_MAIL && tr.cell(0, 2)->m.item == 200, "destino %d", tr.side[1].gi);
    std::vector<std::string> muda3 = tr.changes(60), tm3 = tr.changes(2);
    CHECK(diz(muda3, "O item ITEM 3 vai junto e vira ITEM 179") && diz(muda3, "Ganha a natureza") && diz(muda3, "o dobro mais 1: HP ") && diz(muda3, "Os EVs voltam a zero") && diz(muda3, "como Pokémon de troca") && diz(muda3, "É só de ida") && tr.keeps(60).find("experiência") != std::string::npos, "%s\n%s", tudo(muda3).c_str(), tr.keeps(60).c_str());
    CHECK(diz(tm3, "O item ITEM 200 volta para a mochila") && diz(tm3, "ou para o PC") && tr.keeps(2).find("brilho") != std::string::npos, "%s\n%s", tudo(tm3).c_str(), tr.keeps(2).c_str());
    ui.arrasta_e_solta("de:2", "para:" + std::to_string(tr.side[1].box * 30 + 28));
    tr.set_box(0, 2);
    ui.run(2);
    ui.arrasta_e_solta("de:60", "para:" + std::to_string(tr.side[1].box * 30 + 29));
    CHECK(tr.staged.size() == 2 && tr.items_back().size() == 1 && tr.items_back()[0] == "ITEM 200" && tr.items_kept().size() == 1 && tr.items_kept()[0] == "ITEM 3", "%zu e %zu", tr.items_back().size(), tr.items_kept().size());
    tr.staged.clear();
    tr.set_box(0, 0);
    // e do Virtual Console para a geração 7: a natureza nova aparece antes, e é a que chega
    ui.click_on("tr:para");
    ui.click_on("tr:para:UltraSun");
    ui.espera();
    CHECK(tr.side[1].gi == app.find("UltraSun") && tr.ready(1) && tr.cell(0, 60)->why == PKN_WHY_OK && diz(tr.changes(60), "O item ITEM 3 volta para a mochila") && tr.cell(0, 9)->why == PKN_WHY_MAIL && tr.cell(0, 0)->why == PKN_WHY_OK && tr.items_back().empty(), "destino %d", tr.side[1].gi);
    std::vector<std::string> muda7 = tr.changes(0);
    int vaga7 = tr.side[1].box * 30 + 29;
    CHECK(diz(muda7, "Natureza 16") && diz(muda7, "Habilidade 2") && diz(muda7, "3 deles em 31: HP ") && diz(muda7, "HP de ") && diz(muda7, "região de Johto") && diz(muda7, "começo do nível") && diz(muda7, "É só de ida") && tr.keeps(0).find("IVs") == std::string::npos, "%s", tudo(muda7).c_str());  // 0x155 = 341, e 341 mod 25 = 16
    CHECK(!tr.cell(1, vaga7)->st);
    ui.arrasta_e_solta("de:0", "para:" + std::to_string(vaga7));
    ui.click_on("Transferir…");
    ui.click_on("Transferir agora");
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Done && tr.went.size() == 1 && tr.cell(1, vaga7)->st == 1 && tr.cell(1, vaga7)->m.nature == 16 && tr.cell(1, vaga7)->m.species == 1, "%s", tr.error.c_str());
    ui.click_on("Transferir mais");
    ui.key(ImGuiKey_1, true);
    CHECK(view.tab == 0);
  }
  gfx_done(gx);
  g_real = false;
}

// as capturas da aba; com PKN_TRANSF_REAL=<pasta> são as de cópias de verdade (só para olhar: nada delas entra no repositório)
void run_transfer_shots(const std::string &root, const std::string &src, const std::string &out) {
  std::string dir = J(root, "jogos-transferir");
  pkn_mkdir_p(dir.c_str());
  std::error_code ec;
  for (auto &e : fs::directory_iterator(fs::u8path(src), ec)) fs::copy_file(e.path(), fs::u8path(dir) / e.path().filename(), fs::copy_options::overwrite_existing, ec);
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  { const char *sl = getenv("PKN_SHOTS_LANG"); set_lang(sl && !strcmp(sl, "en") ? Lang::En : Lang::Pt); }
  app.no_spawn = true;
  Gfx gx;
  if (!gfx_init(gx, 1320, 780)) return;
  g_real = true;
  app.theme_pref = 1;
  {
    View view(app, gx.win, gx.ren);
    UiTr ui{gx, app, view};
    Transfer &tr = view.tr;
    view.set_tab(1);
    shot(gx, app, view, out, "30-transferir-sem-jogos.png");
    CHECK(monta_transferencia(app, dir));
    app.tr_game[0] = "White2";
    app.tr_game[1] = "Moon";
    ui.run(2);
    ui.espera();
    if (const char *d = getenv("PKN_TRANSF_DE")) tr.set_game(0, app.find(d));
    if (const char *p = getenv("PKN_TRANSF_PARA")) tr.set_game(1, app.find(p));
    ui.espera();
    for (int b = 0; b < tr.side[0].nboxes && !tr.side[0].count(tr.side[0].box); b++) tr.set_box(0, b + 1);
    int b0 = tr.side[0].box * 30;
    shot(gx, app, view, out, "31-transferir.png");
    size_t n = getenv("PKN_TRANSF_N") ? (size_t)atoi(getenv("PKN_TRANSF_N")) : 2;  // quantos separar
    std::vector<int> v;
    for (int i = 0; i < 30 && v.size() < n + 3; i++) if (tr.can_go(b0 + i)) v.push_back(b0 + i);
    std::vector<int> dois(v.begin(), v.begin() + (long)std::min(n, v.size()));
    tr.stage(dois, 3);
    for (size_t i = n; i < v.size(); i++) tr.click(0, v[i], true);
    shot(gx, app, view, out, "32-transferir-separados.png");
    app.theme_pref = 2;
    shot(gx, app, view, out, "33-transferir-escuro.png");
    app.theme_pref = 1;
    if (v.size() > n + 1) { ui.arrasta(ui.onde("de:" + std::to_string(v[n + 1])), ui.onde("para:" + std::to_string(tr.side[1].box * 30 + 14))); shot(gx, app, view, out, "34-transferir-arrastando.png"); ui.solta(); }
    ui.click_on("tr:para");
    shot(gx, app, view, out, "35-transferir-lista.png");
    ui.key(ImGuiKey_Escape);
    for (int i = 0; i < 720; i++) if (tr.cell(0, i) && tr.cell(0, i)->why != PKN_WHY_OK) { tr.set_box(0, i / 30); tr.click(0, i); break; }
    resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));
    shot(gx, app, view, out, "36-transferir-minima.png");
    Lang l = g_lang;
    set_lang(Lang::En);
    shot(gx, app, view, out, "37-transferir-minima-ingles.png");
    set_lang(l);
    resize(gx, (int)(1920 * gx.scale), (int)(1080 * gx.scale));
    shot(gx, app, view, out, "38-transferir-grande.png");
    // o mouse parado em cima de um que não pode ir e de um com item (o que houver na caixa), a lista de origem na janela mínima e o fim do cartão
    auto paira = [&](int pos, const char *nome) {
      tr.set_box(0, pos / 30);
      ui.run(3);
      ImVec2 c;
      if (!tracked("de:" + std::to_string(pos), &c)) return;
      ImGui::GetIO().AddMousePosEvent(c.x, c.y);
      for (int i = 0; i < 40; i++) { SDL_Delay(15); ui.run(1); }
      shot(gx, app, view, out, nome);
    };
    resize(gx, (int)(1320 * gx.scale), (int)(780 * gx.scale));
    int mal = -1, bom = -1;
    for (int i = 0; i < 720; i++) if (const TrCell *c = tr.cell(0, i)) if (c->st == 1 && tr.staged_from(i) < 0) {
      if (mal < 0 && c->why != PKN_WHY_OK) mal = i;
      if (c->why == PKN_WHY_OK && (bom < 0 || (c->m.item && !tr.cell(0, bom)->m.item))) bom = i;
    }
    if (mal >= 0) paira(mal, "41-transferir-mouse-bloqueado.png");
    for (int i = 0; i < 720; i++) if (const TrCell *c = tr.cell(0, i)) if (c->m.egg) { tr.set_box(0, i / 30); tr.click(0, i); paira(i, "47-transferir-ovo.png");
      ImVec2 e;  // e o nome da espécie, com o mouse no ícone do cartão
      if (tracked("ovo:especie", &e)) { ImGui::GetIO().AddMousePosEvent(e.x, e.y); ui.run(3); shot(gx, app, view, out, "48-transferir-ovo-especie.png"); }
      break;
    }
    if (bom >= 0) {
      paira(bom, "42-transferir-mouse.png");
      ui.click_on("de:" + std::to_string(bom));
      ImGui::GetIO().AddMousePosEvent(660 * gx.scale, 500 * gx.scale);
      ui.run(2);
      shot(gx, app, view, out, "43-transferir-cartao.png");
      for (int i = 0; i < 30; i++) { ImGui::GetIO().AddMouseWheelEvent(0, -3); ui.run(1); }
      shot(gx, app, view, out, "44-transferir-cartao-fim.png");
    }
    resize(gx, (int)(1080 * gx.scale), (int)(660 * gx.scale));
    ui.click_on("tr:de");
    shot(gx, app, view, out, "45-transferir-lista-origem.png");
    { ImVec2 c; if (tracked("tr:de", &c)) ImGui::GetIO().AddMousePosEvent(c.x, c.y + 120 * gx.scale); }  // a roda chega ao último jogo
    for (int i = 0; i < 30; i++) { ImGui::GetIO().AddMouseWheelEvent(0, -3); ui.run(1); }
    shot(gx, app, view, out, "46-transferir-lista-fim.png");
    ui.key(ImGuiKey_Escape);
    resize(gx, (int)(1320 * gx.scale), (int)(780 * gx.scale));
    if (!tr.staged.empty()) {
      view.open_dialog(View::Dlg::Transfer);
      ui.run(20);
      shot(gx, app, view, out, "39-transferir-conferir.png");
      tr.start();
      ui.espera();
      CHECK(tr.phase == Transfer::Phase::Done, "%s", tr.error.c_str());
      shot(gx, app, view, out, "40-transferir-pronto.png");
    }
  }
  gfx_done(gx);
  g_real = false;
}

// ---------------------------------------------------------------- o controle

struct UiPad : UiTr {  // um controle de mentira da SDL: o caminho inteiro é o de um controle de verdade, do botão ao que a tela faz
  SDL_JoystickID id = 0;
  SDL_Joystick *js = nullptr;
  UiPad(Gfx &g, App &a, View &v) : UiTr(g, a, v) {}
  ~UiPad() { desliga(); }
  bool liga() {
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    d.name = "controle do teste";
    id = SDL_AttachVirtualJoystick(&d);
    js = id ? SDL_OpenJoystick(id) : nullptr;
    if (js) { SDL_SetJoystickVirtualAxis(js, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768); SDL_SetJoystickVirtualAxis(js, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768); }
    run(3);
    return js != nullptr;
  }
  void desliga() {
    if (js) SDL_CloseJoystick(js);
    if (id) SDL_DetachVirtualJoystick(id);
    js = nullptr;
    id = 0;
  }
  void aperta(SDL_GamepadButton b) { SDL_SetJoystickVirtualButton(js, b, true); }
  void larga(SDL_GamepadButton b) { SDL_SetJoystickVirtualButton(js, b, false); }
  void bt(SDL_GamepadButton b) { aperta(b); run(2); larga(b); run(4); }
  void eixo(SDL_GamepadAxis a, float v) { SDL_SetJoystickVirtualAxis(js, a, (Sint16)(v * 32767)); }
  void gatilho(SDL_GamepadAxis a) { eixo(a, 1); run(2); eixo(a, -1); run(4); }
  std::string foco() { return ImGui::GetIO().NavVisible ? focused_name() : ""; }
  // a espessura do contorno do foco, em pixels, à esquerda do item e a meia altura: um segundo traço ao lado do primeiro a aumenta
  int espessura() {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    if (!g.NavWindow) return -1;
    ImRect r = ImGui::WindowRectRelToAbs(g.NavWindow, g.NavWindow->NavRectRel[0]);
    SDL_Surface *s = SDL_RenderReadPixels(gx.ren, nullptr);
    if (!s) return -1;
    int n = 0;
    ImVec4 fg = ImGui::ColorConvertU32ToFloat4(theme().fg);
    for (int x = (int)r.Min.x - 8; x < (int)r.Min.x; x++) {
      float cr = 0, cg = 0, cb = 0, ca = 0;
      SDL_ReadSurfacePixelFloat(s, x, (int)r.GetCenter().y, &cr, &cg, &cb, &ca);
      n += fabsf(cr - fg.x) + fabsf(cg - fg.y) + fabsf(cb - fg.z) < 0.6f;
    }
    SDL_DestroySurface(s);
    return n;
  }
  // o que as setas alcançam, partindo de um item: o contorno tem de chegar a tudo o que se clica
  std::string inalcancaveis(const std::string &de, const std::vector<std::string> &todos) {
    const SDL_GamepadButton dir[4] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
    std::vector<std::string> fila{de};
    struct Cego { Cego() { g_blind = true; } ~Cego() { g_blind = false; } } cego;
    for (size_t i = 0; i < fila.size(); i++)
      for (auto d : dir) {
        focus_on(fila[i]);
        run(3);
        if (foco() != fila[i]) return "(o foco não foi para " + fila[i] + ": está em \"" + foco() + "\")";
        bt(d);
        std::string f = foco();
        if (f.empty()) return "(o contorno sumiu a partir de " + fila[i] + ")";
        if (std::find(fila.begin(), fila.end(), f) == fila.end()) fila.push_back(f);
      }
    if (std::find(fila.begin(), fila.end(), "busca") != fila.end()) return "(o contorno parou na busca, que é do teclado)";
    std::string r;
    for (auto &t : todos) if (std::find(fila.begin(), fila.end(), t) == fila.end()) r += (r.empty() ? "" : ", ") + t;
    return r;
  }
};

void run_pad(const std::string &dir, const char *synth) {
  sandbox(dir);
  pkn_mkdir_p(dir.c_str());
  std::error_code ec;
  for (auto &e : fs::directory_iterator(fs::u8path(synth), ec)) fs::copy_file(e.path(), fs::u8path(dir) / e.path().filename(), fs::copy_options::overwrite_existing, ec);
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  Gfx gx;
  if (!gfx_init(gx, 1320, 780)) return;
  g_real = true;
  app.theme_pref = 1;
  {
    View view(app, gx.win, gx.ren);
    view.force_builtin = true;
    UiPad ui{gx, app, view};
    CHECK(monta_transferencia(app, dir));
    int bk = app.find("Black"), red = app.find("Red"), w2 = app.find("White2"), y = app.find("Y");
    Game &gb = app.games[(size_t)bk], &gr = app.games[(size_t)red];
    view.select(bk);
    ui.run(4);
    const auto CIMA = SDL_GAMEPAD_BUTTON_DPAD_UP, BAIXO = SDL_GAMEPAD_BUTTON_DPAD_DOWN, DIREITA = SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ESQUERDA = SDL_GAMEPAD_BUTTON_DPAD_LEFT, OK = SDL_GAMEPAD_BUTTON_SOUTH, VOLTA = SDL_GAMEPAD_BUTTON_EAST,
               TERCEIRO = SDL_GAMEPAD_BUTTON_WEST, LB = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, RB = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, START = SDL_GAMEPAD_BUTTON_START;
    const auto LT = SDL_GAMEPAD_AXIS_LEFT_TRIGGER, RT = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, EX = SDL_GAMEPAD_AXIS_LEFTX, EY = SDL_GAMEPAD_AXIS_LEFTY, RY = SDL_GAMEPAD_AXIS_RIGHTY;
    CHECK(!view.pad.present() && !view.pad.update(true), "sem iniciar, o controle não existe");
    CHECK(view.pad.init(true), "%s", SDL_GetError());
    if (!ui.liga()) { CHECK(false, "controle virtual: %s", SDL_GetError()); gfx_done(gx); return; }
    CHECK(view.pad.present());

    // o primeiro toque só mostra o contorno, no jogo escolhido; o segundo anda
    CHECK(ui.foco().empty(), "contorno antes de tocar no controle: %s", ui.foco().c_str());
    ui.bt(OK);
    CHECK(ui.foco() == "card:Black" && app.play_calls == 0, "primeiro toque: foco em \"%s\"", ui.foco().c_str());
    ui.bt(DIREITA);
    CHECK(ui.foco() == "card:White", "direita: foco em \"%s\"", ui.foco().c_str());
    ui.bt(ESQUERDA);
    CHECK(ui.foco() == "card:Black" && app.selected == bk);
    // o analógico anda igual, repete enquanto está inclinado e uma direção por vez
    ui.eixo(EX, 0.9f); ui.eixo(EY, 0.5f); ui.run(2);
    ui.eixo(EX, 0); ui.eixo(EY, 0); ui.run(4);
    CHECK(ui.foco() == "card:White", "analógico: foco em \"%s\"", ui.foco().c_str());
    ui.eixo(EX, -0.3f); ui.run(4); ui.eixo(EX, 0); ui.run(2);
    CHECK(ui.foco() == "card:White", "uma inclinação pequena não anda");
    ui.eixo(EY, -1); ui.run(60); ui.eixo(EY, 0); ui.run(4);
    CHECK(ui.foco().compare(0, 5, "card:") != 0 || ui.foco() == "card:Red" || ui.foco() == "card:Blue" || ui.foco() == "card:Yellow", "segurar para cima repete até o alto: foco em \"%s\"", ui.foco().c_str());
    // o de baixo escolhe o jogo e leva ao Jogar; de novo, joga; segurado, joga uma vez só
    focus_on("card:Black"); ui.run(3);
    ui.bt(OK);
    CHECK(app.selected == bk && ui.foco() == "Jogar", "escolher: foco em \"%s\"", ui.foco().c_str());
    ui.aperta(OK); ui.run(60); ui.larga(OK); ui.run(3);
    CHECK(app.play_calls == 1, "jogou %d vezes", app.play_calls);
    // o da direita volta para o jogo na lista
    ui.bt(VOLTA);
    CHECK(ui.foco() == "card:Black", "voltar: foco em \"%s\"", ui.foco().c_str());
    // LT e RT trocam o perfil, dão a volta e pulam o que está aberto
    gb.prof_time = 1e9;
    int p0 = gb.profile;
    CHECK(p0 == 1, "perfil %d", p0);
    ui.gatilho(RT);
    CHECK(gb.profile == 2, "RT: perfil %d", gb.profile);
    ui.gatilho(LT); ui.gatilho(LT);
    CHECK(gb.profile == 4, "LT dá a volta: perfil %d", gb.profile);
    gb.prof[0].open = true;
    ui.gatilho(RT);
    CHECK(gb.profile == 2, "RT pula o perfil aberto: perfil %d", gb.profile);
    gb.prof[0].open = false;
    ui.gatilho(LT);
    CHECK(gb.profile == 1);
    // Start joga o do contorno; o de um jogo sem build só avisa
    ui.bt(START);
    CHECK(app.play_calls == 2 && app.selected == bk, "Start: %d", app.play_calls);
    focus_on("card:White2"); ui.run(3);
    ui.bt(START);
    CHECK(app.play_calls == 3 && app.selected == w2, "Start no jogo do contorno: escolhido %d, %d vezes", app.selected, app.play_calls);
    focus_on("card:Red"); ui.run(3);
    ui.bt(START);
    CHECK(app.play_calls == 3 && app.selected == red && app.toast_text.find("Crie a build") != std::string::npos, "Start sem build: \"%s\"", app.toast_text.c_str());
    // sem ROM, escolher o jogo leva ao primeiro botão do painel; com ela, ao de criar a build; pronta a build, ao Jogar
    ui.bt(OK);
    CHECK(app.selected == red && !ui.foco().empty() && ui.foco().compare(0, 5, "card:") != 0, "jogo sem ROM: foco em \"%s\"", ui.foco().c_str());
    {
      auto rr = synth_rom(&pkn_games[red], 21);
      std::string rom = J(dir, "Pokemon - Red Version.gb");
      write_all(rom, rr.data(), rr.size());
      app.pick_rom(red, rom);
      wait_for(app, [&] { return !gr.val; });
      ui.run(3);
      ui.bt(VOLTA);
      ui.bt(OK);
      CHECK(ui.foco() == "Criar build", "com a ROM: foco em \"%s\"", ui.foco().c_str());
      ui.bt(OK);
      wait_for(app, [&] { return gr.build != Build::Building; });
      ui.run(10);
      CHECK(gr.build == Build::Ready && ui.foco() == "Jogar", "build pronta: foco em \"%s\" (%s)", ui.foco().c_str(), gr.err.c_str());
    }
    // da lista ao painel e de volta, com as setas
    ui.bt(ESQUERDA);
    CHECK(ui.foco().compare(0, 5, "card:") == 0, "esquerda do Jogar: foco em \"%s\"", ui.foco().c_str());
    for (int i = 0; i < 12 && ui.foco().compare(0, 5, "card:") == 0; i++) ui.bt(DIREITA);
    CHECK(!ui.foco().empty() && ui.foco().compare(0, 5, "card:") != 0, "direita da lista: foco em \"%s\"", ui.foco().c_str());
    // o contorno chega a tudo o que se clica na tela de um jogo pronto, menos à busca (digitar é com o teclado)
    view.select(bk);
    view.open_section(bk, View::SecConfig, true);
    view.open_section(bk, View::SecGroup, true);
    ui.run(4);
    {
      std::vector<std::string> t{"aba:jogos", "aba:transferir", "##tema", "##menu", "Sobre", "Ajuda", "Jogar", "tab:1", "tab:2", "tab:3", "tab:4", "Trocar ROM…", "Explorar arquivos", "sec:config", "sec:grupo", "Recriar build", "Remover…"};
      for (auto &g : app.games) t.push_back(std::string("card:") + g.g->key);
      std::string f = ui.inalcancaveis("card:Black", t);
      CHECK(f.empty(), "o controle não chega a: %s", f.c_str());
      resize(gx, 1080, 660);  // a janela mínima, onde os perfis e os botões mudam de lugar
      ui.run(6);
      f = ui.inalcancaveis("card:Black", t);
      CHECK(f.empty(), "na janela mínima o controle não chega a: %s", f.c_str());
      resize(gx, 1320, 780);
      ui.run(6);
      ui.click_on("busca");
      CHECK(ImGui::GetIO().WantTextInput);
      ui.bt(DIREITA); ui.bt(DIREITA);  // para os lados é o campo que manda, enquanto o cursor está nele
      CHECK(!ImGui::GetIO().WantTextInput && !ui.foco().empty() && ui.foco() != "busca", "com o cursor na busca, o controle volta a andar: foco em \"%s\"", ui.foco().c_str());
    }
    // o contorno é uma linha só, nos dois temas (a ImGui desenha o dela junto, se deixarem: dá 4 pixels); são 2, ou 3 porque o renderizador por software arredonda para fora
    for (int tema = 1; tema <= 2; tema++) {
      app.theme_pref = tema;
      for (const char *n : {"Jogar", "card:Black", "tab:2", "##menu", "aba:transferir", "sec:config", "Trocar ROM…"}) {
        focus_on(n); ui.run(4);
        if (gx.scale == 1) CHECK(ui.foco() == n && ui.espessura() >= 2 && ui.espessura() <= 3, "contorno de %s no tema %d: %d pixels de espessura", n, tema, ui.espessura());
      }
    }
    app.theme_pref = 1;
    ui.run(2);
    // o analógico direito rola o painel (com o foco nele) ou a lista
    focus_on("Jogar"); ui.run(3);
    ui.eixo(RY, -1); ui.run(60); ui.eixo(RY, 0); ui.run(3);
    ImVec2 c0 = ui.onde("sec:config");
    ui.eixo(RY, 1); ui.run(20); ui.eixo(RY, 0); ui.run(3);
    CHECK(ui.onde("sec:config").y < c0.y - 20, "rolar o painel: de %.0f para %.0f", c0.y, ui.onde("sec:config").y);
    focus_on("card:Red"); ui.run(3);
    c0 = ui.onde("card:Red");
    ui.eixo(RY, 1); ui.run(20); ui.eixo(RY, 0); ui.run(3);
    CHECK(ui.onde("card:Red").y < c0.y - 20, "rolar a lista");
    ui.eixo(RY, -1); ui.run(120); ui.eixo(RY, 0); ui.run(3);
    CHECK(ui.onde("card:Red").y > c0.y - 1.5f, "e de volta ao alto");

    // o menu do launcher: abre, anda, marca e fecha; o foco volta para onde estava e os botões de baixo não valem
    focus_on("##menu"); ui.run(3);
    ui.bt(OK);
    CHECK(tracked("Sobre e ajuda", nullptr) && !ui.foco().empty(), "menu: foco em \"%s\"", ui.foco().c_str());
    bool mini = app.minimize_on_play;
    ui.bt(OK);
    CHECK(app.minimize_on_play != mini, "marcar no menu (foco em \"%s\")", ui.foco().c_str());
    ui.bt(OK);
    ui.bt(RB); ui.bt(START);
    CHECK(view.tab == 0 && app.play_calls == 3, "com o menu aberto, RB e Start não valem");
    ui.bt(VOLTA);
    CHECK(!tracked("Sobre e ajuda", nullptr) && ui.foco() == "##menu", "fechar o menu: foco em \"%s\"", ui.foco().c_str());
    // o Sobre e as licenças
    focus_on("Sobre"); ui.run(3);
    ui.bt(OK);
    ui.run(4);
    CHECK(view.dlg == View::Dlg::About && !ui.foco().empty(), "Sobre: foco em \"%s\"", ui.foco().c_str());
    {
      std::string f = ui.inalcancaveis("Fechar", {"Fechar", "Ver os textos das licenças"});
      CHECK(f.empty(), "no Sobre o controle não chega a: %s", f.c_str());
    }
    focus_on("Ver os textos das licenças"); ui.run(3);
    ui.bt(OK);
    ui.run(3);
    CHECK(tracked("Voltar", nullptr) && ui.foco() == "Voltar", "o link sumiu e o contorno passa ao que ficou no diálogo: \"%s\"", ui.foco().c_str());
    {
      auto rolagem = [] { for (ImGuiWindow *w : ImGui::GetCurrentContext()->Windows) if (strstr(w->Name, "##licencas")) return w->Scroll.y; return -1.0f; };
      float r0 = rolagem();
      ui.eixo(RY, 1); ui.run(30); ui.eixo(RY, 0); ui.run(2);
      float r1 = rolagem();
      ui.aperta(CIMA); ui.run(10); ui.larga(CIMA); ui.run(2);
      CHECK(r0 == 0 && r1 > 50 && rolagem() < r1 && rolagem() >= 0, "rolar as licenças: %.0f, %.0f, %.0f", r0, r1, rolagem());
    }
    ui.bt(VOLTA);
    ui.run(3);
    CHECK(view.dlg == View::Dlg::About && !tracked("Voltar", nullptr) && !ui.foco().empty(), "voltar das licenças fica no Sobre, com o contorno em \"%s\"", ui.foco().c_str());
    ui.bt(VOLTA);
    CHECK(view.dlg == View::Dlg::None);
    ui.run(2);
    ui.bt(BAIXO);
    CHECK(!ui.foco().empty(), "depois do diálogo o contorno continua na tela");
    // remover: cancelar com o da direita; o campo de confirmação é do teclado
    view.select(red);
    view.open_section(red, View::SecConfig, true);
    ui.run(4);
    focus_on("Remover…"); ui.run(3);
    ui.bt(OK);
    CHECK(view.dlg == View::Dlg::Remove);
    ui.bt(VOLTA);
    CHECK(view.dlg == View::Dlg::None && gr.built, "voltar cancela a remoção");
    ui.run(2);
    CHECK(ui.foco() == "Remover…", "e o foco volta ao botão: \"%s\"", ui.foco().c_str());
    // o botão que abriu o diálogo não vale nele enquanto não for solto, nem o que o fechou vale na tela de baixo
    ui.aperta(OK); ui.run(60);
    CHECK(view.dlg == View::Dlg::Remove && gr.built, "segurar o botão só abre o diálogo");
    ui.larga(OK); ui.run(4);
    CHECK(view.dlg == View::Dlg::Remove && !ui.foco().empty(), "soltar não aperta nada: foco em \"%s\"", ui.foco().c_str());
    ui.desliga(); ui.run(4);  // o controle some e volta com o diálogo aberto
    CHECK(view.dlg == View::Dlg::Remove && ui.liga() && !ui.foco().empty(), "o diálogo espera o controle voltar: foco em \"%s\"", ui.foco().c_str());
    focus_on("Cancelar"); ui.run(3);
    ui.aperta(OK); ui.run(60); ui.larga(OK); ui.run(4);
    CHECK(view.dlg == View::Dlg::None && gr.built && ui.foco() == "Remover…", "cancelar com o botão segurado não reabre: foco em \"%s\"", ui.foco().c_str());
    // trocar o idioma com o menu aberto: os itens mudam de nome e o contorno fica onde estava
    focus_on("##menu"); ui.run(3);
    ui.bt(OK);
    for (int i = 0; i < 12 && ui.foco() != "English"; i++) ui.bt(BAIXO);
    ui.bt(OK);
    CHECK(g_lang == Lang::En && ui.foco() == "English", "idioma pelo controle: foco em \"%s\"", ui.foco().c_str());
    ui.bt(BAIXO); ui.bt(BAIXO);
    CHECK(ui.foco() == "About and help", "e continua andando: \"%s\"", ui.foco().c_str());
    ui.bt(VOLTA);
    CHECK(ui.foco() == "##menu");
    set_lang(Lang::Pt); app.refresh_texts(); ui.run(3);
    // o explorador de arquivos fica para o mouse, mas quem o abriu pelo controle sai dele com o de voltar
    view.select(app.find("Crystal")); ui.run(4);
    focus_on("Escolher ROM…"); ui.run(3);
    ui.bt(OK); ui.run(6);
    CHECK(view.br.open, "o botão abre o explorador");
    ui.bt(RB); ui.bt(START);
    CHECK(view.br.open && view.tab == 0 && app.play_calls == 3, "com ele aberto, RB e Start não valem");
    ui.bt(VOLTA); ui.run(3);
    CHECK(!view.br.open && ui.foco() == "Escolher ROM…", "sair do explorador: foco em \"%s\"", ui.foco().c_str());
    // uma lista de jogos (a do cartucho de GBA, a do grupo) abre, anda e escolhe: vista na aba Transferir

    // fora de uso o launcher não ouve; o botão que já vinha apertado só vale depois de solto
    view.select(bk);
    focus_on("Jogar"); ui.run(3);
    int antes = app.play_calls;
    g_focus = false; ui.run(2);
    CHECK(!view.pad.present(), "sem foco o controle é solto");
    ui.bt(OK); ui.bt(START);
    CHECK(app.play_calls == antes, "com o jogo na frente o launcher não ouve o controle");
    ui.aperta(OK);
    g_focus = true; ui.run(10);
    CHECK(view.pad.present() && app.play_calls == antes, "um botão que já vinha apertado não vale");
    ui.larga(OK); ui.run(3);
    ui.bt(OK);
    CHECK(app.play_calls == antes + 1 && ui.foco() == "Jogar", "e depois de solto vale (%d, foco em \"%s\")", app.play_calls - antes, ui.foco().c_str());
    // o mouse volta: o contorno some, e o próximo toque só o traz de volta, onde estava
    ui.move(300, 300); ui.move(340, 330);
    CHECK(ui.foco().empty(), "o mouse apaga o contorno: \"%s\"", ui.foco().c_str());
    antes = app.play_calls;
    ui.bt(OK);
    CHECK(ui.foco() == "Jogar" && app.play_calls == antes, "o primeiro toque traz o contorno: \"%s\"", ui.foco().c_str());

    // a aba Transferir
    ui.bt(LB);
    CHECK(view.tab == 0);
    ui.bt(RB);
    CHECK(view.tab == 1);
    ui.espera();
    Transfer &tr = view.tr;
    CHECK(tr.side[0].gi == bk && tr.side[1].gi == y && tr.ready(0) && tr.ready(1), "lados %d e %d", tr.side[0].gi, tr.side[1].gi);
    ui.bt(VOLTA);
    CHECK(ui.foco() == "de:0", "começo da aba: foco em \"%s\"", ui.foco().c_str());
    {
      std::vector<std::string> t{"aba:jogos", "aba:transferir", "##tema", "##menu", "tr:de", "tr:para", "tr:de:antes", "tr:de:depois", "tr:para:antes", "tr:para:depois", "tr:levar", "Escolher a caixa toda", "Devolver tudo", "Transferir…"};
      for (int i = 0; i < 30; i++) { t.push_back("de:" + std::to_string(i)); t.push_back("para:" + std::to_string(i)); }
      std::string f = ui.inalcancaveis("de:0", t);
      CHECK(f.empty(), "na aba Transferir o controle não chega a: %s", f.c_str());
      resize(gx, 1080, 660);
      ui.run(6);
      f = ui.inalcancaveis("de:0", t);
      CHECK(f.empty(), "na aba Transferir e na janela mínima o controle não chega a: %s", f.c_str());
      resize(gx, 1320, 780);
      ui.run(6);
    }
    // escolher um a um: cada um entra ou sai; o terceiro botão leva todos, e em cima de um recém-chegado o devolve
    focus_on("de:0"); ui.run(3);
    ui.bt(OK); ui.bt(DIREITA); ui.bt(OK);
    CHECK((tr.sel == std::vector<int>{0, 1}), "escolhidos %zu", tr.sel.size());
    ui.bt(OK);
    CHECK((tr.sel == std::vector<int>{0}), "e sai da escolha");
    ui.bt(OK);
    ui.bt(TERCEIRO);
    CHECK(tr.staged.size() == 2 && tr.sel.empty() && tr.staged_to(0) == 0 && tr.staged_to(1) == 1 && ui.foco() == "de:1", "levar: %zu, foco em \"%s\"", tr.staged.size(), ui.foco().c_str());
    ui.bt(TERCEIRO);
    CHECK(tr.staged.size() == 1 && tr.staged_from(1) < 0, "devolver a partir da origem");
    ui.bt(DIREITA); ui.bt(TERCEIRO);
    CHECK(tr.staged.size() == 2 && tr.staged_from(2) >= 0, "o terceiro botão leva o do contorno sem escolher antes");
    focus_on("para:0"); ui.run(3);
    ui.bt(TERCEIRO);
    CHECK(tr.staged.size() == 1 && tr.staged_to(0) < 0, "devolver a partir do destino");
    // quem não pode ir não vai: mostra o motivo no cartão
    focus_on("de:9"); ui.run(3);
    ui.bt(TERCEIRO);
    CHECK(tr.staged.size() == 1 && tr.focus_side == 0 && tr.focus_pos == 9);
    // o de voltar desfaz a escolha antes de ir ao começo
    focus_on("de:4"); ui.run(3);
    ui.bt(OK);
    CHECK(tr.sel.size() == 1);
    ui.bt(VOLTA);
    CHECK(tr.sel.empty() && ui.foco() == "de:4");
    // com alguém escolhido, uma vaga livre do destino o recebe
    ui.bt(OK);
    focus_on("para:29"); ui.run(3);
    ui.bt(OK);
    CHECK(tr.staged_to(29) >= 0, "a vaga livre recebe o escolhido");
    // LT e RT viram a caixa do lado do contorno, que fica na mesma vaga
    ui.gatilho(RT);
    CHECK(tr.side[1].box == 1 && tr.side[0].box == 0 && ui.foco() == "para:59", "RT à direita: caixas %d e %d, foco em \"%s\"", tr.side[0].box, tr.side[1].box, ui.foco().c_str());
    ui.gatilho(LT);
    focus_on("de:0"); ui.run(3);
    ui.gatilho(RT);
    CHECK(tr.side[0].box == 1 && tr.side[1].box == 0 && ui.foco() == "de:30", "RT à esquerda: foco em \"%s\"", ui.foco().c_str());
    ui.gatilho(LT);
    // trocar o jogo do destino pela lista
    focus_on("tr:para"); ui.run(3);
    ui.bt(OK);
    ui.run(3);
    CHECK(tracked("tr:para:Moon", nullptr) && !ui.foco().empty(), "a lista de jogos: foco em \"%s\"", ui.foco().c_str());
    for (int i = 0; i < 12 && ui.foco() != "tr:para:Moon"; i++) ui.bt(BAIXO);
    for (int i = 0; i < 12 && ui.foco() != "tr:para:Moon"; i++) ui.bt(CIMA);
    CHECK(ui.foco() == "tr:para:Moon", "foco em \"%s\"", ui.foco().c_str());
    ui.bt(OK);
    ui.espera();
    CHECK(tr.side[1].gi == app.find("Moon") && ui.foco() == "tr:para", "o jogo escolhido na lista (foco em \"%s\")", ui.foco().c_str());
    // conferir e gravar, só com o controle
    focus_on("de:0"); ui.run(3);
    ui.bt(TERCEIRO);
    CHECK(tr.staged.size() == 1);
    focus_on("Transferir…"); ui.run(3);
    ui.bt(OK);
    CHECK(view.dlg == View::Dlg::Transfer && !ui.foco().empty(), "conferir: foco em \"%s\"", ui.foco().c_str());
    ui.bt(VOLTA);
    CHECK(view.dlg == View::Dlg::None && tr.staged.size() == 1 && ui.foco() == "Transferir…", "voltar não grava (foco em \"%s\")", ui.foco().c_str());
    ui.bt(OK);
    for (int i = 0; i < 6 && ui.foco() != "Transferir agora"; i++) ui.bt(DIREITA);
    CHECK(ui.foco() == "Transferir agora", "foco em \"%s\"", ui.foco().c_str());
    ui.bt(OK);
    ui.espera();
    CHECK(tr.phase == Transfer::Phase::Done && tr.went.size() == 1, "gravar: %s", tr.error.c_str());
    ui.run(4);
    CHECK(ui.foco() == "Transferir mais", "o botão apertado sumiu e o contorno passa ao resultado: \"%s\"", ui.foco().c_str());
    ui.bt(DIREITA);
    CHECK(ui.foco() == "Jogar Moon", "no resultado as setas andam: \"%s\"", ui.foco().c_str());
    ui.bt(ESQUERDA);
    ui.bt(OK);
    CHECK(view.dlg == View::Dlg::None && tr.phase == Transfer::Phase::Idle, "e o botão do resultado vale");
    // a falha também se fecha pelo controle
    tr.error = "erro de teste";
    tr.phase = Transfer::Phase::Failed;
    ui.run(6);
    CHECK(view.dlg == View::Dlg::Transfer && ui.foco() == "Fechar", "a falha: foco em \"%s\"", ui.foco().c_str());
    ui.bt(OK);
    CHECK(view.dlg == View::Dlg::None && tr.phase == Transfer::Phase::Idle);
    ui.bt(LB);
    CHECK(view.tab == 0);
    ui.run(4);
    CHECK(ui.foco().compare(0, 5, "card:") == 0, "de volta aos jogos: foco em \"%s\"", ui.foco().c_str());

    // tirar o controle no meio de um aperto não deixa nada preso
    ui.aperta(BAIXO); ui.run(2);
    ui.desliga(); ui.run(3);
    CHECK(!view.pad.present() && view.pad.down == 0);
    std::string f = ui.foco();
    ui.run(60);
    CHECK(ui.foco() == f, "o contorno não anda sozinho");
    CHECK(ui.liga() && view.pad.present(), "e volta quando é ligado de novo");
    ui.bt(CIMA);
    CHECK(!ui.foco().empty());
  }
  gfx_done(gx);
  g_real = false;
}

// Tudo o que se clica com o mouse, em cada tela e estado do launcher, tem de receber o contorno pelas setas e ficar à vista. A lista não é escrita à mão: é o que a tela registrou neste quadro.
// largura = 0: os dois tamanhos de janela; 1320 ou 1080: só esse (para rodar as duas metades ao mesmo tempo)
void run_pad_tudo(const std::string &dir, const char *synth, Lang lang, int largura = 0) {
  sandbox(dir);
  pkn_mkdir_p(dir.c_str());
  std::error_code ec;
  for (auto &e : fs::directory_iterator(fs::u8path(synth), ec)) fs::copy_file(e.path(), fs::u8path(dir) / e.path().filename(), fs::copy_options::overwrite_existing, ec);
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(lang);
  app.no_spawn = true;
  Gfx gx;
  if (!gfx_init(gx, 1320, 780)) return;
  app.theme_pref = 1;
  {
    View view(app, gx.win, gx.ren);
    view.force_builtin = true;
    UiPad ui{gx, app, view};
    const auto CIMA = SDL_GAMEPAD_BUTTON_DPAD_UP, BAIXO = SDL_GAMEPAD_BUTTON_DPAD_DOWN, DIREITA = SDL_GAMEPAD_BUTTON_DPAD_RIGHT, ESQUERDA = SDL_GAMEPAD_BUTTON_DPAD_LEFT, OK = SDL_GAMEPAD_BUTTON_SOUTH, VOLTA = SDL_GAMEPAD_BUTTON_EAST;
    CHECK(monta_transferencia(app, dir));
    for (const char *k : {"Red", "Gold", "Emerald", "Platinum", "HeartGold", "Black", "White2", "X", "Y"}) {
      Game &g = app.games[(size_t)app.find(k)];
      if (!g.built) { g.built = true; g.built_exe = J(dir, "g.gbc"); g.built_saves_dir = g.built_data_dir = dir; }
      g.build = Build::Ready;
      for (auto &p : g.prof) p.exists = true;
      g.prof_time = 1e9;
    }
    CHECK(view.pad.init(true) && ui.liga(), "%s", SDL_GetError());
    ui.bt(BAIXO);  // o primeiro toque só mostra o contorno
    int telas = 0, itens = 0;
    // o que se clica agora; com um menu ou um diálogo aberto, só o que está nele
    auto clicaveis = [&] {
      ImGuiContext &c = *ImGui::GetCurrentContext();
      std::vector<Live> v;
      for (auto &l : track_live()) if (!c.OpenPopupStack.Size || (c.OpenPopupStack.back().Window && l.win->RootWindow == c.OpenPopupStack.back().Window)) v.push_back(l);
      return v;
    };
    // as setas têm de chegar a tudo, a partir de onde a pessoa entra na tela, e cada parada tem de estar à vista
    auto varre = [&](std::vector<std::string> fila, const std::string &estado) {
      telas++;
      ui.run(4);
      std::string orfaos = track_orphans(), erro, falta;
      std::vector<std::string> todos;
      for (auto &l : clicaveis()) todos.push_back(l.name);
      itens += (int)todos.size();
      if (fila.empty()) { ui.bt(BAIXO); fila.push_back(ui.foco()); }
      g_blind = true;
      bool lista = false;
      for (size_t i = 0; i < fila.size() && erro.empty(); i++) {
        if (!fila[i].compare(0, 5, "card:")) { if (lista && i) continue; lista = true; }  // a lista por dentro é conferida em run_pad
        for (auto d : {CIMA, BAIXO, ESQUERDA, DIREITA}) {
          focus_on(fila[i]);
          ui.run(3);
          if (ui.foco() != fila[i]) { erro = "o foco não foi para " + fila[i]; break; }
          ui.bt(d);
          std::string f = ui.foco();
          if (f.empty()) { erro = "o contorno sumiu a partir de " + fila[i]; break; }
          bool vista = false;
          for (auto &l : clicaveis()) vista |= l.name == f && l.visible;
          if (!vista) { erro = "de " + fila[i] + " foi para " + f + ", fora da vista"; break; }
          if (std::find(fila.begin(), fila.end(), f) == fila.end()) fila.push_back(f);
        }
      }
      g_blind = false;
      for (auto &t : todos) if (t.compare(0, 5, "card:") && std::find(fila.begin(), fila.end(), t) == fila.end()) falta += (falta.empty() ? "" : ", ") + t;
      CHECK(!todos.empty() && orfaos.empty() && falta.empty() && erro.empty(), "%s: o controle não chega a: %s %s %s", estado.c_str(), falta.c_str(), erro.c_str(), orfaos.c_str());
    };
    auto abre = [&](int gi, int m) { for (int s = 0; s < View::SecCount; s++) view.open_section(gi, s, (m >> s) & 1); };
    auto cheio = [&](int gi) {
      Game &g = app.games[(size_t)gi];
      for (int k = 0; k < 3; k++) app.set_group_game(gi, k, g.g->key);
      if (app.supports_gba_slot(g)) app.set_slot2(gi, "Emerald");
      if (app.supports_capsule(g)) app.set_capsule_game(gi, "Gold");
    };
    const int cry = app.find("Crystal"), red = app.find("Red"), pt = app.find("Platinum");
    auto rr = synth_rom(&pkn_games[cry], 71), ro = synth_rom(&pkn_games[red], 72);
    std::string rom_c = J(dir, "Pokemon - Crystal Version.gbc"), rom_r = J(dir, "outro.gb");
    write_all(rom_c, rr.data(), rr.size());
    write_all(rom_r, ro.data(), ro.size());

    struct Tam { int w, h; };
    for (Tam tam : {Tam{1320, 780}, Tam{1080, 660}}) {
      if (largura && tam.w != largura) continue;
      if (lang == Lang::En && tam.w != 1080) continue;  // em inglês só muda a largura dos textos: basta a janela em que eles mais apertam
      resize(gx, tam.w, tam.h);
      std::string ts = (lang == Lang::En ? "em inglês, " : "") + std::to_string(tam.w) + "x" + std::to_string(tam.h) + " ";
      // jogo pronto: cada combinação de seções abertas e fechadas, com e sem as escolhas que fazem aparecer os perfis
      for (const char *key : {"Red", "Platinum", "Black", "X"}) {
        int gi = app.find(key);
        Game &g = app.games[(size_t)gi];
        view.select(gi);
        for (int k = 0; k < 3; k++) if (app.supports_group(g)) app.set_group_game(gi, k, "");
        if (app.supports_gba_slot(g)) app.set_slot2(gi, "");
        if (app.supports_capsule(g)) app.set_capsule_game(gi, "");
        for (int c = 0; c < 2; c++) {
          if (c && !app.supports_group(g)) continue;
          if (c) cheio(gi);
          for (int m = 0; m < 64; m++) {
            if ((m & 1 && !app.supports_group(g)) || (m & 2 && !app.supports_gba_slot(g)) || (m & 8 && !(m & 2)) || (m & 16 && !app.supports_capsule(g)) || (m & 32 && (m & 27 || !app.supports_group(g)))) continue;  // a rede (32): sozinha e com a configuração, porque dobrar as combinações dobraria o tempo
            abre(gi, m);
            varre({std::string("card:") + key, T("Jogar", "Play")}, ts + key + (c ? " com grupo" : "") + ", seções " + std::to_string(m));
          }
        }
      }
      // os menus que se abrem por cima
      view.select(pt);
      abre(pt, 7);
      ui.run(4);
      for (const char *n : {"##menu", "janela", "cartucho", "grupo:janela2"}) {
        focus_on(n); ui.run(3);
        ui.bt(OK);
        CHECK(ImGui::GetCurrentContext()->OpenPopupStack.Size == 1, "%s%s não abriu", ts.c_str(), n);
        varre({}, ts + "menu " + n);
        ui.bt(VOLTA);
        CHECK(ImGui::GetCurrentContext()->OpenPopupStack.Size == 0 && ui.foco() == n, "%s%s não fechou, ou o foco se perdeu: \"%s\"", ts.c_str(), n, ui.foco().c_str());
      }
      for (auto d : {View::Dlg::Remove, View::Dlg::Migrate, View::Dlg::About}) {
        view.open_dialog(d);
        ui.run(6);
        varre({}, ts + "diálogo " + std::to_string((int)d));
        ui.bt(VOLTA);
        CHECK(view.dlg == View::Dlg::None, "%so diálogo %d não fechou", ts.c_str(), (int)d);
        ui.run(3);
      }
      // remover com os saves junto, que abre o campo de confirmação, e os textos das licenças: o diálogo muda por dentro
      view.open_dialog(View::Dlg::Remove);
      ui.run(6);
      const std::string caixa = clicaveis()[0].name;
      focus_on(caixa); ui.run(3);
      ui.bt(OK);
      varre({}, ts + "remover com os saves");
      focus_on(caixa); ui.run(3);
      ui.bt(OK);  // desmarca: o próximo diálogo começa como o anterior começou
      ui.bt(VOLTA);
      view.open_dialog(View::Dlg::About);
      ui.run(6);
      focus_on(T("Ver os textos das licenças", "View the license texts")); ui.run(3);
      ui.bt(OK); ui.run(3);
      varre({}, ts + "licenças");
      ui.bt(VOLTA); ui.bt(VOLTA);
      CHECK(view.dlg == View::Dlg::None);
      // jogo sem build: sem ROM, com a ROM de outro jogo (o aviso tem um atalho para ele), com a ROM certa; e com outra pasta
      view.select(cry);
      Game &g = app.games[(size_t)cry];
      const std::string cc = "card:Crystal";
      for (int p = 0; p < 2; p++) {
        app.set_custom(cry, p == 1);
        std::string ps = p ? ", outra pasta" : "";
        g.has_rom = false;
        varre({cc}, ts + "sem ROM" + ps);
        pick_and_wait(app, cry, rom_r);
        CHECK(g.rom.verdict == PKN_ROM_OTHER_GAME, "veredito %s", pkn_verdict_name(g.rom.verdict));
        varre({cc}, ts + "ROM de outro jogo" + ps);
        pick_and_wait(app, cry, rom_c);
        varre({cc}, ts + "ROM certa" + ps);
      }
      app.set_custom(cry, false);
      // a build em andamento, com erro e desatualizada; o jogo pronto com a ROM aceita com aviso
      g.job = std::make_unique<BuildJob>();
      g.build = Build::Building;
      g.job->step = 1;
      varre({cc}, ts + "criando a build");
      g.job->step = 3;
      varre({cc}, ts + "conferindo a build");
      g.job.reset();
      g.build = Build::Error;
      g.err = "erro de teste";
      varre({cc, T("Tentar de novo", "Try again")}, ts + "build com erro");
      g.err.clear();
      g.built = true; g.built_exe = J(dir, "g.gbc"); g.built_saves_dir = g.built_data_dir = dir;
      g.build = Build::Outdated;
      varre({cc, T("Atualizar build", "Update build")}, ts + "build desatualizada");
      g.build = Build::Ready;
      abre(cry, 4);
      CHECK(g.rom.verdict == PKN_ROM_RECOGNIZED);
      varre({cc, T("Jogar", "Play")}, ts + "ROM com aviso");
      // o que o mouse parado mostra aparece também com o contorno
      for (const char *n : {"aviso:rom", "##tema"}) {
        focus_on(n); ui.run(60);
        bool dica = false;
        for (ImGuiWindow *w : ImGui::GetCurrentContext()->Windows) dica |= (w->Flags & ImGuiWindowFlags_Tooltip) && w->Active && !w->Hidden;
        CHECK(dica, "%s%s não mostra o texto com o contorno nele", ts.c_str(), n);
      }
      g.built = false; g.build = Build::None; g.has_rom = false; g.built_exe.clear();
    }

    // o caminho de verdade, só com os botões: da lista ao painel, cada seção fechada abre e fecha por conta própria, e as outras não se mexem
    resize(gx, 1320, 780);
    view.select(pt);
    abre(pt, 0);
    ui.run(4);
    focus_on("card:Platinum"); ui.run(3);
    ui.bt(OK);
    CHECK(ui.foco() == T("Jogar", "Play"), "A no jogo da lista leva ao Jogar: \"%s\"", ui.foco().c_str());
    const char *secs[3] = {"sec:grupo", "sec:conexao", "sec:config"};
    for (int s = 0; s < 3; s++) {
      for (int i = 0; i < 40 && ui.foco() != T("Jogar", "Play"); i++) ui.bt(BAIXO);
      for (int i = 0; i < 40 && ui.foco() != secs[s]; i++) ui.bt(CIMA);
      CHECK(ui.foco() == secs[s], "subindo do Jogar até %s: \"%s\"", secs[s], ui.foco().c_str());
      ui.bt(OK);
      for (int k = 0; k < 3; k++) CHECK(view.section_open(pt, k) == (k == s), "abrir %s mexeu na seção %d", secs[s], k);
      CHECK(ui.foco() == secs[s], "o foco fica no título: \"%s\"", ui.foco().c_str());
      ui.bt(BAIXO);
      CHECK(ui.foco() != secs[s] && ui.foco().compare(0, 4, "sec:") != 0, "para baixo entra em %s: \"%s\"", secs[s], ui.foco().c_str());
      ui.bt(CIMA);
      ui.bt(OK);
      for (int k = 0; k < 3; k++) CHECK(!view.section_open(pt, k), "fechar %s: a seção %d ficou aberta", secs[s], k);
    }
    // da lista para a direita também se chega ao painel, e para a esquerda se volta ao jogo
    focus_on("card:Platinum"); ui.run(3);
    for (int i = 0; i < 6 && !ui.foco().compare(0, 5, "card:"); i++) ui.bt(DIREITA);
    CHECK(ui.foco().compare(0, 5, "card:") != 0, "direita da lista: \"%s\"", ui.foco().c_str());
    for (int i = 0; i < 6 && ui.foco().compare(0, 5, "card:"); i++) ui.bt(ESQUERDA);
    CHECK(ui.foco() == "card:Platinum", "esquerda do painel: \"%s\"", ui.foco().c_str());
    // a direção segurada anda sozinha, e para quando é solta
    focus_on("card:Red"); ui.run(3);
    ui.aperta(BAIXO); ui.run(40); ui.larga(BAIXO); ui.run(3);
    std::string f = ui.foco();
    CHECK(f != "card:Red" && f != "card:Gold" && !f.empty(), "segurar para baixo: \"%s\"", f.c_str());
    ui.run(40);
    CHECK(ui.foco() == f, "soltou e continuou andando: \"%s\"", ui.foco().c_str());

    // a aba Transferir, com os perfis à vista, a conferência e o resultado
    for (auto &g : app.games) { g.built = false; g.build = Build::None; for (auto &p : g.prof) p.exists = false; }
    CHECK(monta_transferencia(app, dir));
    g_real = true;
    view.select(app.find("Black"));
    view.set_tab(1);
    ui.run(4);
    ui.espera();
    varre({"de:0"}, "Transferir");
    focus_on("tr:para"); ui.run(3);
    ui.bt(OK);
    varre({}, "Transferir, lista de jogos");
    ui.bt(VOLTA);
    focus_on("de:0"); ui.run(3);
    ui.bt(SDL_GAMEPAD_BUTTON_WEST);
    CHECK(view.tr.staged.size() == 1);
    varre({"de:0"}, "Transferir, com um a caminho");
    focus_on(T("Transferir…", "Transfer…")); ui.run(3);
    ui.bt(OK);
    CHECK(view.dlg == View::Dlg::Transfer);
    varre({}, "Transferir, conferência");
    focus_on(T("Transferir agora", "Transfer now")); ui.run(3);
    ui.bt(OK);
    ui.espera();
    CHECK(view.tr.phase == Transfer::Phase::Done, "%s", view.tr.error.c_str());
    varre({}, "Transferir, resultado");
    ui.bt(VOLTA);
    g_real = false;
    const bool uma = lang == Lang::En || largura;
    CHECK(telas > (uma ? 50 : 100) && itens > (uma ? 2500 : 5000), "a varredura encolheu: %d telas, %d itens", telas, itens);
  }
  gfx_done(gx);
}

// a mesma coisa pela tela: abrir a seção, escolher o jogo e o perfil, os botões, e o atalho para a aba Transferir
void run_capsule_ui(const std::string &root) {
  sandbox(root);
  std::string roms = J(root, "roms");
  pkn_mkdir_p(roms.c_str());
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  app.no_spawn = true;
  int red = app.find("Red"), blu = app.find("Blue"), cry = app.find("Crystal"), rub = app.find("Ruby");
  if (red < 0 || blu < 0 || cry < 0 || rub < 0) return;
  const struct { int gi; const char *ext; } J4[] = {{red, "gb"}, {blu, "gb"}, {cry, "gbc"}, {rub, "gba"}};
  for (const auto &x : J4) {
    auto r = synth_rom(&pkn_games[x.gi], 90 + x.gi);
    std::string p = J(roms, std::string(pkn_games[x.gi].key) + "." + x.ext);
    write_all(p, r.data(), r.size());
    pick_and_wait(app, x.gi, p);
    CHECK(build_and_wait(app, x.gi));
  }
  Gfx gx;
  if (!gfx_init(gx, 1320, 780)) return;
  {
    View view(app, gx.win, gx.ren);
    Ui ui{gx, app, view};
    Game &g = app.games[(size_t)red];
    view.select(red);
    ui.run(4);
    CHECK(tracked("sec:grupo", nullptr) && tracked("sec:rede", nullptr) && tracked("sec:capsula", nullptr) && tracked("sec:config", nullptr) && !tracked("Abrir Time Capsule", nullptr) && !tracked("Jogar em grupo", nullptr) && !tracked("Jogar em rede", nullptr), "o Red pronto tem as quatro seções, fechadas");
    // o grupo pelo cabo: uma lista só
    ui.click_on("sec:grupo");
    CHECK(tracked("grupo:janela2", nullptr) && !tracked("grupo:janela3", nullptr) && !tracked("grupo:janela4", nullptr), "pelo cabo há só a janela 2");
    ui.click_on("grupo:janela2");
    CHECK(tracked("grupo:janela2:Blue", nullptr) && tracked("grupo:janela2:Red", nullptr) && !tracked("grupo:janela2:Crystal", nullptr), "a lista: Red e Blue, sem o Crystal");
    ui.click_on("grupo:janela2:Blue");
    app.group_log.clear();
    ui.click_on("Jogar em grupo");
    CHECK(app.group_log.size() == 2 && tem(app.group_log[1], "--link") && !tem(app.group_log[1], "--link-sock"), "o botão do grupo (%zu)", app.group_log.size());
    app.group_log.clear();
    ui.click_on("Em grupo · 2 janelas");
    CHECK(app.group_log.size() == 2, "o do rodapé faz o mesmo (%zu)", app.group_log.size());
    ui.click_on("sec:grupo");
    // em rede: abre só este jogo
    ui.click_on("sec:rede");
    app.group_log.clear();
    CHECK(tracked("Jogar em rede", nullptr) && tracked("Time Capsule em rede", nullptr) && !tracked("Poké Transfer em rede", nullptr), "os botões da rede no Red");
    ui.click_on("Jogar em rede");
    CHECK(app.group_log.size() == 1 && tem(app.group_log[0], "--lan"), "o botão da rede (%zu)", app.group_log.size());
    ui.click_on("Time Capsule em rede");
    CHECK(app.group_log.size() == 2 && tem(app.group_log[1], "--time-capsule"), "a Time Capsule em rede (%zu)", app.group_log.size());
    ui.click_on("sec:rede");
    // a Time Capsule
    ui.click_on("sec:capsula");
    CHECK(view.section_open(red, View::SecCapsule) && !view.section_open(red, View::SecGroup) && tracked("capsula:janela2", nullptr));
    app.group_log.clear();
    ui.click_on("Abrir Time Capsule");
    CHECK(app.group_log.empty(), "sem escolha o botão está apagado");
    ui.click_on("capsula:janela2");
    CHECK(tracked("capsula:janela2:Crystal", nullptr) && !tracked("capsula:janela2:Blue", nullptr) && !tracked("capsula:janela2:Ruby", nullptr), "a lista: só a geração 2");
    ui.click_on("capsula:janela2:Crystal");
    ui.click_on("capsula:janela2:perfil4");
    CHECK(g.capsula.key == "Crystal" && g.capsula.profile == 4 && g.grupo[0].key == "Blue", "%s no %d; o grupo continua com %s", g.capsula.key.c_str(), g.capsula.profile, g.grupo[0].key.c_str());
    ui.click_on("Abrir Time Capsule");
    CHECK(app.group_log.size() == 2 && app.group_log[1][1] == "4" && tem(app.group_log[0], "--link-sock") && tem(app.group_log[1], "--link-sock"), "o botão abre os dois (%zu): %s", app.group_log.size(), g.play_msg.c_str());
    // o atalho leva os dois jogos para a aba Transferir
    ui.click_on("Levar pela aba Transferir");
    ui.run(3);
    CHECK(view.tab == 1 && view.tr.side[0].gi == red && view.tr.side[1].gi == cry, "aba %d, de %d para %d", view.tab, view.tr.side[0].gi, view.tr.side[1].gi);
    view.set_tab(0);
    // um jogo de GBA tem o grupo, mas não a Time Capsule
    view.select(rub);
    ui.run(4);
    CHECK(tracked("sec:grupo", nullptr) && !tracked("sec:capsula", nullptr), "o Ruby não tem Time Capsule");
    // e tudo cabe na janela mínima, nos dois idiomas
    view.select(red);
    view.open_section(red, View::SecGroup, true);
    view.open_section(red, View::SecLan, true);
    for (Lang l : {Lang::Pt, Lang::En}) {
      set_lang(l);
      resize(gx, 1080, 660);
      ui.run(6);
      ImVec2 c;
      for (const char *n : {T("Abrir Time Capsule", "Open Time Capsule"), T("Levar pela aba Transferir", "Use the Transfer tab instead"), T("Jogar em grupo", "Play in a group"), T("Jogar em rede", "Play over the network"), T("Time Capsule em rede", "Time Capsule over the network")}) CHECK(tracked(n, &c) && c.x > 0 && c.x < 1080, "%s em x = %.0f", n, c.x);
      resize(gx, 1320, 780);
    }
    set_lang(Lang::Pt);
  }
  gfx_done(gx);
}

// ---------------------------------------------------------------- um par de verdade (launcher/tests/par_real.sh): ROMs reais, builds reais e os cliques na interface; os jogos abrem mesmo
// PKN_PAR_REAL = duas linhas "JOGO|ROM|SAVE|PERFIL|ARQUIVO_DE_ARGUMENTOS" separadas por ';'. A primeira é a janela 1. O save é copiado para o perfil na pasta de testes; o que está no arquivo
// (--headless, --press...) vai depois do que o launcher passou. PKN_PAR_MODO: a seção (grupo ou capsula) ou, pela rede local, rede, rede-capsula ou rede-transfer (o 2º jogo envia). PKN_PAR_SEG: quanto esperar os jogos saírem; PKN_PAR_ATRASO: ms entre as duas aberturas.

static std::vector<std::vector<std::string>> g_par_extra;
static size_t g_par_n = 0;
static int g_par_atraso = 0;
static PknProc *open_par(const char *exe, const char *const *args, const char *workdir, char *err, size_t errn) {
  if (g_par_n && g_par_atraso) std::this_thread::sleep_for(std::chrono::milliseconds(g_par_atraso));
  printf("abre %s", exe);
  std::vector<const char *> av;
  for (; args && *args; args++) { av.push_back(*args); printf(" %s", *args); }
  putchar(0x0A);
  fflush(stdout);
  if (g_par_n < g_par_extra.size()) for (const auto &s : g_par_extra[g_par_n]) av.push_back(s.c_str());
  g_par_n++;
  av.push_back(nullptr);
  return pkn_spawn(exe, av.data(), workdir, err, errn);
}

static std::vector<std::string> split(const std::string &s, char c) {
  std::vector<std::string> v;
  size_t a = 0;
  for (size_t b; (b = s.find(c, a)) != std::string::npos; a = b + 1) v.push_back(s.substr(a, b - a));
  v.push_back(s.substr(a));
  return v;
}

void run_par_real(const std::string &root, const std::string &par) {
  sandbox(root);
  App app;
  char err[300] = "";
  CHECK(app.init(err, sizeof err), "%s", err);
  set_lang(Lang::Pt);
  const std::string modo = getenv("PKN_PAR_MODO") ? getenv("PKN_PAR_MODO") : "grupo";
  const double seg = getenv("PKN_PAR_SEG") ? atof(getenv("PKN_PAR_SEG")) : 60;
  g_par_atraso = getenv("PKN_PAR_ATRASO") ? atoi(getenv("PKN_PAR_ATRASO")) : 0;
  CHECK(modo.compare(0, 4, "rede") == 0 || J(root, "localappdata").size() <= 60, "a pasta de testes é longa demais: o motor recusa o ponto de encontro do cabo (make_path em link.c)");
  auto lados = split(par, ';');
  CHECK(lados.size() == 2);
  if (lados.size() != 2) return;
  int gi[2], pf[2];
  for (int i = 0; i < 2; i++) {
    auto c = split(lados[(size_t)i], '|');
    CHECK(c.size() == 5, "lado %d: %zu campos", i, c.size());
    if (c.size() != 5) return;
    gi[i] = app.find(c[0].c_str());
    pf[i] = atoi(c[3].c_str());
    CHECK(gi[i] >= 0 && pf[i] >= 1 && pf[i] <= 4, "%s, perfil %s", c[0].c_str(), c[3].c_str());
    if (gi[i] < 0) return;
    Game &g = app.games[(size_t)gi[i]];
    if (!g.built) {
      pick_and_wait(app, gi[i], c[1]);
      CHECK(g.rom.verdict == PKN_ROM_VERIFIED && build_and_wait(app, gi[i]), "a build do %s: %s %s", c[0].c_str(), pkn_verdict_name(g.rom.verdict), g.err.c_str());
    }
    char sv[2048];
    pkn_mkdir_p(g.built_saves_dir.c_str());
    pkn_profile_save_path(g.built_saves_dir.c_str(), g.g->id, pf[i], sv, sizeof sv);
    CHECK(pkn_copy_file(c[2].c_str(), sv) == 0, "copiar %s para %s", c[2].c_str(), sv);
    printf("save%d=%s\n", i + 1, sv);
    write_all(J(g.built_data_dir, "settings.cfg"), "volume=10\n", 10);  // o som do teste sai no computador de quem está trabalhando
    g.prof_time = -100;
    std::vector<std::string> ex;
    if (FILE *f = c[4].empty() ? nullptr : pkn_fopen(c[4].c_str(), "rb")) {
      char w[512];
      while (fscanf(f, "%511s", w) == 1) ex.push_back(w);
      fclose(f);
    }
    g_par_extra.push_back(ex);
  }
  Gfx gx;
  if (!gfx_init(gx, 1320, 780)) return;
  {
    View view(app, gx.win, gx.ren);
    Ui ui{gx, app, view};
    open_fn = open_par;
    for (int i = 0; i < 2; i++) if (const char *t = getenv(i ? "PKN_PAR_JANELA2" : "PKN_PAR_JANELA1")) app.set_window(gi[i], t);  // o tamanho da janela escolhido para cada jogo
    if (g_show) {
      SDL_SetWindowTitle(gx.win, "ROM Capsule");
      SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
      SDL_ShowWindow(gx.win);
    }
    view.select(gi[0]);
    ui.run(g_show ? 60 : 4);
    const std::string k2 = app.games[(size_t)gi[1]].g->key, lista = modo + ":janela2";
    ui.click_on("tab:" + std::to_string(pf[0]));
    if (modo.compare(0, 4, "rede") == 0) {  // cada jogo abre sozinho, como em dois aparelhos (POKE_LAN_LOCAL=1 deixa os dois se acharem no mesmo computador)
      const char *botao[2] = {"Jogar em rede", "Jogar em rede"};
      if (modo == "rede-capsula") botao[0] = botao[1] = "Time Capsule em rede";
      if (modo == "rede-transfer") botao[1] = "Poké Transfer em rede";
      for (int i = 0; i < 2; i++) {
        if (i) { view.select(gi[1]); ui.run(4); ui.click_on("tab:" + std::to_string(pf[1])); }
        if (!view.section_open(gi[i], View::SecLan)) ui.click_on("sec:rede");
        if (!i) save_png(gx, J(root, "painel.png"));
        ui.click_on(botao[i]);
        CHECK(wait_for(app, [&] { return !app.opening(); }, 30) && g_par_n == (size_t)i + 1, "em rede: abriu %zu: %s", g_par_n, app.games[(size_t)gi[i]].play_msg.c_str());
      }
    } else {
    ui.click_on("sec:" + modo);
    ui.click_on(lista);
    ui.click_on(lista + ":" + k2);
    const bool cap = modo == "capsula";
    if ((cap ? app.capsule_profile(app.games[(size_t)gi[0]]) : app.games[(size_t)gi[0]].grupo[0].profile) != pf[1]) ui.click_on(lista + ":perfil" + std::to_string(pf[1]));
    save_png(gx, J(root, "painel.png"));
    if (g_show) ui.run(90);
    ui.click_on(cap ? "Abrir Time Capsule" : "Jogar em grupo");
    CHECK(wait_for(app, [&] { return !app.opening(); }, 30) && g_par_n == 2, "abriu %zu janelas: %s", g_par_n, app.games[(size_t)gi[0]].play_msg.c_str());
    }
    if (g_show) { ui.run(40); SDL_MinimizeWindow(gx.win); }  // como o launcher faz quando os jogos aparecem
    bool sairam = wait_for(app, [&] { if (g_show) SDL_PumpEvents(); return !app.running(); }, seg);
    printf("%s\n", sairam ? "os dois jogos sairam" : "o tempo acabou com jogo aberto");
    for (int i = 0; i < 2; i++) {
      Game &g = app.games[(size_t)gi[i]];
      if (g.proc) pkn_proc_kill(g.proc);
      for (PknProc *p : g.extras) pkn_proc_kill(p);
    }
    open_fn = pkn_spawn;
  }
  gfx_done(gx);
}

}  // namespace


int run_selftest(const char *dir, bool shots) {
  set_lang(Lang::Pt);  // os testes conferem os textos em português (os rótulos dos botões são o nome com que se clica neles); o padrão do launcher é o inglês
  g_show = getenv("PKN_PAR_REAL") && getenv("PKN_PAR_VISIVEL");
  if (g_show) allow_system_font = true;  // o que o usuário vê
  if (!g_show) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError()); return 2; }
  std::string root = dir;
  if (shots) {
    std::string sb = J(root, "sandbox");
    sandbox(sb);
    allow_system_font = true;  // as capturas mostram o que o usuário vê: a fonte do sistema
    const char *tr = getenv("PKN_TRANSF_REAL") ? getenv("PKN_TRANSF_REAL") : getenv("PKN_TRANSF_SYNTH");
    if (!getenv("PKN_TRANSF_REAL")) run_shots(sb, J(root, "capturas"));
    if (tr) run_transfer_shots(sb, tr, J(root, "capturas"));
  } else if (const char *par = getenv("PKN_PAR_REAL")) {
    run_par_real(root, par);
  } else {
    // PKN_SELFTEST_PARTES=logica,grupo,...: só essas partes (o Makefile as roda em processos separados, ao mesmo tempo); sem a variável, todas
    auto parte = [](const char *n) { const char *v = getenv("PKN_SELFTEST_PARTES"); return !v || !*v || (std::string(",") + v + ",").find(std::string(",") + n + ",") != std::string::npos; };
    sandbox(root);
    if (parte("logica")) run_logic(root);
    if (parte("slot2")) run_gba_slot(J(root, "slot2"));
    if (parte("grupo")) run_group(J(root, "grupo"));
    if (parte("cabo")) run_cable(J(root, "cabo"));
    if (parte("capsula")) { run_capsule(J(root, "capsula")); run_capsule_ui(J(root, "capsula-ui")); }
    if (parte("ui")) run_interaction(J(root, "ui"));
    if (const char *tr = getenv("PKN_TRANSF_SYNTH")) {
      if (parte("transferir")) run_transfer(J(root, "transferir"), tr);
      if (parte("controle")) run_pad(J(root, "controle"), tr);
      if (parte("controle-tudo-1320")) run_pad_tudo(J(root, "controle-tudo-1320"), tr, Lang::Pt, 1320);
      if (parte("controle-tudo-1080")) run_pad_tudo(J(root, "controle-tudo-1080"), tr, Lang::Pt, 1080);
      if (parte("controle-tudo-en")) run_pad_tudo(J(root, "controle-tudo-en"), tr, Lang::En);
      set_lang(Lang::Pt);
    }
#ifdef _WIN32
    if (getenv("PKN_SELFTEST_DIALOGO")) {  // abre de verdade o seletor moderno do Windows por um instante (e o fecha): só quando pedido
      std::string rel;
      bool ok = winnative_selftest(rel);
      printf("seletor do Windows:%s", rel.c_str());
      putchar(0x0A);
      CHECK(ok, "%s", rel.c_str());
    }
#endif
  }
  SDL_Quit();
  printf("%d verificações, %d falhas\n", g_checks, g_fails);
  return g_fails ? 1 : 0;
}
