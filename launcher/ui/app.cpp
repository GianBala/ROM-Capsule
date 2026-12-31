#include "lang.hpp"
#include "app.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <thread>

#include "embed.h"
#include "openfolder.hpp"

#ifdef _WIN32
#define EXE_SUFFIX ".exe"
#else
#define EXE_SUFFIX ""
#endif

// ---------------------------------------------------------------- utilidades

std::string path_join(const std::string &a, const std::string &b) {
  if (a.empty()) return b;
  char last = a.back();
  if (last == '/' || last == '\\') return a + b;
  return a + PKN_SEP + b;
}

std::string path_dir(const std::string &p) {
  size_t k = p.find_last_of("/\\");
  return k == std::string::npos ? std::string() : p.substr(0, k);
}

std::string trim(const std::string &s) {
  size_t a = 0, b = s.size();
  while (a < b && (unsigned char)s[a] <= ' ') a++;
  while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
  return s.substr(a, b - a);
}

std::string fmt_time(int64_t t) {
  time_t tt = (time_t)t;
  struct tm v;
#ifdef _WIN32
  localtime_s(&v, &tt);
#else
  localtime_r(&tt, &v);
#endif
  char b[40];
  snprintf(b, sizeof b, "%02d/%02d/%04d %02d:%02d", v.tm_mday, v.tm_mon + 1, v.tm_year + 1900, v.tm_hour, v.tm_min);
  return b;
}

// a pasta que o usuário digitou: sem espaços nas pontas e sem barra no fim (menos a raiz)
static std::string norm_folder(const std::string &s) {
  std::string f = trim(s);
  while (f.size() > 1 && (f.back() == '/' || f.back() == '\\') && !(f.size() == 3 && f[1] == ':')) f.pop_back();
  return f;
}

static std::string sget(const PknState *s, const char *sec, const char *k) {
  const char *v = pkn_state_get(s, sec, k, "");
  return v ? v : "";
}
static void sset(PknState *s, const char *sec, const char *k, const std::string &v) { pkn_state_set(s, sec, k, v.empty() ? nullptr : v.c_str()); }

static std::string hex32(const uint8_t *p) {
  static const char H[] = "0123456789abcdef";
  std::string s;
  if (!p) return s;
  for (int i = 0; i < 32; i++) { s += H[p[i] >> 4]; s += H[p[i] & 15]; }
  return s;
}

static bool verdict_ok(PknRomVerdict v) { return v == PKN_ROM_VERIFIED || v == PKN_ROM_RECOGNIZED; }

// ---------------------------------------------------------------- atalhos (usado pela tarefa de build e pelas caixas do passo 3)

// o nome da pasta do jogo (e, em builds de antes, da ROM extraída): o nome do jogo ("Pokémon Red"), sem os caracteres que um nome de arquivo não aceita (a mesma regra do packrun.c)
static std::string clean_name(const char *name) {
  std::string s = name;
  for (auto &c : s) if (strchr("<>:\"/\\|?*", c)) c = '-';
  return s;
}

static bool create_shortcut(const PknGame *pg, const PknAssets *assets, const std::string &exe, PknShortcutWhere where, std::string &out, std::string &err) {
  const uint8_t *png = nullptr;
  size_t pn = 0;
  if (assets) pkn_assets_get(assets, pg->key, &png, &pn);
  std::string comment = std::string(pg->name) + T(" (ROM Capsule)", " (ROM Capsule)");
  PknShortcut s{};
  std::string folder = path_dir(exe);  // o atalho da pasta do jogo fica ao lado do executável
  s.dir = folder.c_str();
  s.name = pg->name;
  s.id = pg->id;
  s.exe = exe.c_str();
  s.args = "--perfil auto";
  s.comment = comment.c_str();
  s.icon_png = png;
  s.icon_len = pn;
  char path[2048], e[400] = "";
  if (pkn_shortcut_create(&s, where, path, sizeof path, e, sizeof e) != 0) { err = e; return false; }
  out = path;
  return true;
}

// ---------------------------------------------------------------- tarefas em segundo plano

static int val_progress(void *u, uint64_t done, uint64_t total) {
  auto *j = static_cast<ValJob *>(u);
  j->prog = total ? (float)((double)done / (double)total) : 0.f;
  return j->cancel ? 1 : 0;
}

static void val_main(ValJob *j) {
  j->rc = pkn_identify_rom(pkn_games, pkn_ngames, j->sel, j->path.c_str(), &j->id, val_progress, j);
  j->prog = 1.f;
  j->done = true;
}

static int build_progress(void *u, uint64_t done, uint64_t total) {
  auto *j = static_cast<BuildJob *>(u);
  float f = total ? (float)((double)done / (double)total) : 0.f;
  float hi = j->with_shortcuts ? 85.f : 90.f;
  j->prog = 15.f + (hi - 15.f) * f;
  return j->cancel ? 1 : 0;
}

OpenFn open_fn = pkn_spawn;
FrontFn front_fn = pkn_procs_front;

void OpenJob::start(const std::shared_ptr<OpenJob> &j) {
  std::thread([j] {
    for (const Item &it : j->items) {
      std::vector<const char *> av;
      for (const auto &s : it.args) av.push_back(s.c_str());
      av.push_back(nullptr);
      char e[400] = "";
      PknProc *p = open_fn(it.exe.c_str(), av.data(), path_dir(it.exe).c_str(), e, sizeof e);
      std::lock_guard<std::mutex> l(j->m);
      if (j->dropped) { if (p) { pkn_proc_kill(p); pkn_proc_close(p); } break; }
      if (!p) { j->err = *e ? e : "?"; break; }
      j->procs.push_back(p);
    }
    j->done = true;
  }).detach();
}

void OpenJob::discard() {
  std::lock_guard<std::mutex> l(m);
  dropped = true;
  for (PknProc *p : procs) { pkn_proc_kill(p); pkn_proc_close(p); }
  procs.clear();
}

// Abre o executável recém-criado com --integrate (o motor só refaz o atalho ao lado dele e sai, sem janela e sem tocar em saves): é ao abrir que o antivírus o verifica, e o resultado vale
// para as aberturas seguintes. A barra anda sem chegar ao fim, porque o Windows não diz quanto falta.
static void verify_build(BuildJob *j) {
  using clk = std::chrono::steady_clock;
  auto o = std::make_shared<OpenJob>();
  o->items.push_back({j->gi, 0, j->exe, {"--integrate"}});
  auto t0 = clk::now();
  auto secs = [&] { return std::chrono::duration<double>(clk::now() - t0).count(); };
  auto wait = [&] { j->prog = 88.f + 7.f * (float)(1.0 - exp(-secs() / 8.0)); std::this_thread::sleep_for(std::chrono::milliseconds(20)); };
  OpenJob::start(o);
  while (!o->done && !j->skip && !j->cancel) wait();
  if (o->done && !o->err.empty()) j->verify_warn = o->err;
  double aberto = secs();
  while (o->done && o->procs.size() && !j->skip && !j->cancel && secs() - aberto < 10 && !pkn_proc_wait(o->procs[0], 0, nullptr)) wait();  // sai sozinho em instantes
  o->discard();
}

static void build_main(BuildJob *j) {
  char err[600] = "";
  std::string stub = j->exe + ".motor";
  auto fail = [&](const std::string &m) {
    j->err = m;
    j->rc = PKN_ERR;
    pkn_remove(stub.c_str());
    j->done = true;
  };
  j->step = 0;
  j->prog = 0;
  std::string dir = path_dir(j->exe);
  if (pkn_mkdir_p(dir.c_str()) != 0) return fail(T("Não foi possível criar a pasta ", "Could not create the folder ") + dir + ".");
  PknPathCheck pc;
  pkn_path_check(dir.c_str(), j->need, &pc);
  if (pc.blocks) return fail(pc.msg);
  int idx = pkn_stubs_find(j->stubs, j->pg->key);
  if (idx < 0) return fail(std::string(T("Este launcher não tem o motor de ", "This launcher does not include the engine for ")) + j->pg->name + ".");
  if (pkn_stub_write(j->stubs, idx, stub.c_str(), err, sizeof err) != 0) return fail(err);
  if (j->cancel) { pkn_remove(stub.c_str()); j->rc = PKN_CANCELED; j->done = true; return; }

  j->step = 1;
  j->prog = 15;
  PknBuildOpts o{};
  o.stub_path = stub.c_str();
  o.rom_path = j->rom.c_str();
  o.ext = j->pg->rom_ext;
  o.out_path = j->exe.c_str();
  o.format = 2;
  o.data_dir = j->portable ? "." : nullptr;
  o.flags = j->portable ? PKN_FLAG_SUBFOLDERS : 0;  // sem NO_SIDE_LNK: o jogo mantém o atalho "<Nome>" (--perfil auto) ao lado do .exe a cada abertura
  o.progress = build_progress;
  o.user = j;
  if (j->portable) pkn_mkdir_p(j->saves_dir.c_str());  // a pasta já nasce organizada (a ROM não se extrai: o motor a lê de dentro do executável)
  int rc = pkn_build(&o, &j->res, err, sizeof err);
  pkn_remove(stub.c_str());
  if (rc == PKN_CANCELED) { j->rc = PKN_CANCELED; j->done = true; return; }
  if (rc != PKN_OK) return fail(err);

  j->step = 2;
  j->prog = j->with_shortcuts ? 85.f : 90.f;
  PknPackInfo info;
  if (pkn_read_trailer(j->exe.c_str(), &info, err, sizeof err) != PKN_OK || strcmp(info.id, j->res.id) != 0 || info.rom_size != j->res.rom_size ||
      (j->portable && strcmp(info.data_dir, ".") != 0))
    return fail(T("A conferência do executável falhou: o arquivo gravado não bate com o esperado. ", "The executable check failed: the file written does not match what was expected. ") + std::string(err));

  if (j->verify) {
    j->step = 3;
    verify_build(j);
  }

  {  // os atalhos: o da pasta do jogo (sempre) e, se pedidos, o da área de trabalho e o do menu
    j->step = 4;
    j->prog = 95;
    std::string e;
    if (!create_shortcut(j->pg, j->assets, j->exe, PKN_SC_FOLDER, j->lnk_game, e)) j->shortcut_warn = e;
    if (j->desk && !create_shortcut(j->pg, j->assets, j->exe, PKN_SC_DESKTOP, j->lnk_desk, e)) j->shortcut_warn = e;
    if (j->menu && !create_shortcut(j->pg, j->assets, j->exe, PKN_SC_MENU, j->lnk_menu, e)) j->shortcut_warn = e;
  }
  j->prog = 100;
  j->rc = PKN_OK;
  j->done = true;
}

// ---------------------------------------------------------------- App

App::App() {}

App::~App() {
  window_hook = nullptr;  // a janela está saindo
  changed = nullptr;
  while (open_job && !open_job->done) std::this_thread::sleep_for(std::chrono::milliseconds(10));  // o Jogar já foi pedido: o jogo abre mesmo com o launcher fechando
  if (open_job) apply_open();
  for (auto &g : games) {
    g.val.reset();
    g.job.reset();  // cancela e espera
    if (g.proc) pkn_proc_close(g.proc);  // o jogo continua aberto
    for (PknProc *x : g.extras) pkn_proc_close(x);
  }
  if (state) pkn_state_free(state);
}

std::string App::exe_name(const PknGame &g) { return std::string(g.out_name) + EXE_SUFFIX; }

int App::find(const char *key) const {
  for (size_t i = 0; i < games.size(); i++) if (!strcmp(games[i].g->key, key)) return (int)i;
  return -1;
}

const uint8_t *App::icon_png(const char *key, size_t *n) const {
  const uint8_t *d = nullptr;
  *n = 0;
  if (assets_ok) pkn_assets_get(&assets, key, &d, n);
  return d;
}

std::string App::stub_hex(int idx) const { return stubs_ok ? hex32(pkn_stubs_sha256(&stubs, idx)) : std::string(); }

void App::toast(const std::string &msg, double secs) {
  toast_text = msg;
  toast_until = now + secs;
  if (changed) changed();
}

bool App::init(char *err, size_t n) {
  char e[300] = "";
  assets_ok = pkn_assets_open(&assets, pkn_embed_assets, (size_t)(pkn_embed_assets_end - pkn_embed_assets), e, sizeof e) == 0;
  if (!assets_ok) snprintf(err, n, "%s", e);
  stubs_ok = pkn_stubs_open(&stubs, pkn_embed_stubs, (size_t)(pkn_embed_stubs_end - pkn_embed_stubs), e, sizeof e) == 0;
  if (!stubs_ok && assets_ok) snprintf(err, n, "%s", e);
  char dir[2048];
  if (pkn_path_launcher_config_dir(dir, sizeof dir) == 0) state_path = path_join(dir, "launcher.ini");
  games = std::vector<Game>((size_t)pkn_ngames);
  for (int i = 0; i < pkn_ngames; i++) {
    Game &g = games[(size_t)i];
    g.g = &pkn_games[i];
    g.idx = i;
    g.gen = pkn_games[i].ordem / 100;
    const char *sp = strchr(pkn_games[i].name, ' ');
    g.short_name = sp ? sp + 1 : pkn_games[i].name;
  }
  load_state();
  return assets_ok && stubs_ok;
}

void App::load_state() {
  state = pkn_state_load(state_path.c_str());
  minimize_on_play = sget(state, "launcher", "minimizar_ao_jogar") != "0";
  std::string t = sget(state, "launcher", "tema");
  theme_pref = t == "claro" ? 1 : t == "escuro" ? 2 : 0;
  last_game = sget(state, "launcher", "ultimo_jogo");
  set_lang(lang_from_code(sget(state, "launcher", "idioma")));  // sem a chave: o inglês, o padrão
  last_rom_dir = sget(state, "launcher", "ultima_pasta_rom");
  tr_game[0] = sget(state, "launcher", "transferir_de");
  tr_game[1] = sget(state, "launcher", "transferir_para");
  tr_profile[0] = atoi(sget(state, "launcher", "transferir_de_perfil").c_str());
  tr_profile[1] = atoi(sget(state, "launcher", "transferir_para_perfil").c_str());
  for (auto &g : games) {
    const char *sec = g.g->key;
    if (g.g->soon) { recompute(g); continue; }  // um jogo "em breve" não guarda nada, mas mostra onde o executável ficaria
    g.custom = sget(state, sec, "modo_dados") == "pasta";
    g.folder = sget(state, sec, "pasta");
    std::string v = sget(state, sec, "atalho_desktop");
    g.desk = v.empty() ? true : v == "1";
    g.menu = sget(state, sec, "atalho_menu") == "1";
    int pf = atoi(sget(state, sec, "ultimo_perfil").c_str());
    g.profile = pf >= 1 && pf <= 4 ? pf : 1;
    g.slot2 = sget(state, sec, "cartucho_gba");
    { std::string jm = sget(state, sec, "janela"); for (const auto &m : window_modes()) if (m.first == jm) g.window = jm; }
    { int sp = atoi(sget(state, sec, "cartucho_gba_perfil").c_str()); g.slot2_profile = sp >= 1 && sp <= 4 ? sp : 0; }
    for (int k = 0; k < 3; k++) {
      std::string nome = std::string("grupo_") + std::to_string(k + 1);
      g.grupo[k].key = sget(state, sec, nome.c_str());
      int gp = atoi(sget(state, sec, (nome + "_perfil").c_str()).c_str());
      g.grupo[k].profile = gp >= 1 && gp <= 4 ? gp : 0;
    }
    g.capsula.key = sget(state, sec, "capsula");
    { int cp = atoi(sget(state, sec, "capsula_perfil").c_str()); g.capsula.profile = cp >= 1 && cp <= 4 ? cp : 0; }
    // a ROM de origem (só se foi aceita; o SHA-1 não se recalcula a cada abertura)
    std::string rp = sget(state, sec, "rom_origem"), ver = sget(state, sec, "rom_veredito");
    PknRomVerdict vv = PKN_ROM_UNKNOWN;
    if (ver == pkn_verdict_name(PKN_ROM_VERIFIED)) vv = PKN_ROM_VERIFIED;
    else if (ver == pkn_verdict_name(PKN_ROM_RECOGNIZED)) vv = PKN_ROM_RECOGNIZED;
    if (!rp.empty() && verdict_ok(vv)) {
      g.has_rom = true;
      g.rom_path = rp;
      g.rom.verdict = vv;
      g.rom.game = g.idx;
      g.rom.size = strtoull(sget(state, sec, "rom_tamanho").c_str(), nullptr, 10);
      snprintf(g.rom.code, sizeof g.rom.code, "%s", sget(state, sec, "rom_codigo").c_str());
      snprintf(g.rom.sha1, sizeof g.rom.sha1, "%s", sget(state, sec, "rom_sha1").c_str());
      pkn_rom_detail(pkn_games, g.idx, vv, g.rom.code, g.rom.detail, sizeof g.rom.detail);  // o texto se refaz no idioma de agora
    }
    g.built_exe = sget(state, sec, "exe");
    g.built_motor = sget(state, sec, "motor_sha256");
    g.built_rom_sha1 = sget(state, sec, "build_rom_sha1");
    g.built_rom_id = sget(state, sec, "build_rom_id");
    g.built_data_dir = sget(state, sec, "dados_construidos");
    g.built_saves_dir = sget(state, sec, "saves_construidos");
    g.built_rom_dir = sget(state, sec, "rom_construida");
    g.lnk_game = sget(state, sec, "lnk_pasta");
    g.lnk_desk = sget(state, sec, "lnk_desktop");
    g.lnk_menu = sget(state, sec, "lnk_menu");
    g.built_at = atoll(sget(state, sec, "construido_em").c_str());
    load_trailer(g);
    recompute(g);
    refresh_profiles(g);
  }
}

// o executável montado ainda existe e é o que o estado diz?
void App::load_trailer(Game &g) {
  g.built = false;
  if (g.built_exe.empty()) return;
  PknPackInfo info;
  char e[300];
  if (pkn_read_trailer(g.built_exe.c_str(), &info, e, sizeof e) == PKN_OK && g.built_rom_id == info.id) {
    g.built = true;
    if (g.built_saves_dir.empty()) g.built_saves_dir = g.built_data_dir;  // estado de antes da pasta organizada: saves e configurações juntos
    return;
  }
  g.built_exe.clear(); g.built_motor.clear(); g.built_rom_sha1.clear(); g.built_rom_id.clear(); g.built_data_dir.clear(); g.built_saves_dir.clear(); g.built_rom_dir.clear();
  g.lnk_desk.clear(); g.lnk_menu.clear(); g.lnk_game.clear();
  g.built_at = 0;
}

void App::save_game(const Game &g) {
  if (!state || g.g->soon) return;
  const char *sec = g.g->key;
  if (!g.has_rom && !g.built && !g.custom && g.desk && !g.menu && g.folder.empty() && g.profile == 1 && g.slot2.empty() && g.grupo[0].key.empty() && g.grupo[1].key.empty() && g.grupo[2].key.empty() && g.capsula.key.empty()) {  // nada a lembrar: o jogo não tem seção no launcher.ini
    pkn_state_del_section(state, sec);
    return;
  }
  bool good = g.has_rom && !g.val && verdict_ok(g.rom.verdict);
  sset(state, sec, "rom_origem", good ? g.rom_path : std::string());
  sset(state, sec, "rom_veredito", good ? pkn_verdict_name(g.rom.verdict) : "");
  sset(state, sec, "rom_tamanho", good ? std::to_string((unsigned long long)g.rom.size) : "");
  sset(state, sec, "rom_codigo", good ? g.rom.code : "");
  sset(state, sec, "rom_sha1", good ? g.rom.sha1 : "");
  sset(state, sec, "modo_dados", g.custom ? "pasta" : "padrao");
  sset(state, sec, "pasta", g.folder);
  sset(state, sec, "atalho_desktop", g.desk ? "1" : "0");
  sset(state, sec, "atalho_menu", g.menu ? "1" : "0");
  sset(state, sec, "exe", g.built ? g.built_exe : "");
  sset(state, sec, "motor_sha256", g.built ? g.built_motor : "");
  sset(state, sec, "build_rom_sha1", g.built ? g.built_rom_sha1 : "");
  sset(state, sec, "build_rom_id", g.built ? g.built_rom_id : "");
  sset(state, sec, "dados_construidos", g.built ? g.built_data_dir : "");
  sset(state, sec, "saves_construidos", g.built ? g.built_saves_dir : "");
  sset(state, sec, "rom_construida", g.built ? g.built_rom_dir : "");
  sset(state, sec, "lnk_pasta", g.built ? g.lnk_game : "");
  sset(state, sec, "lnk_desktop", g.built ? g.lnk_desk : "");
  sset(state, sec, "lnk_menu", g.built ? g.lnk_menu : "");
  sset(state, sec, "construido_em", g.built ? std::to_string((long long)g.built_at) : "");
  sset(state, sec, "ultimo_perfil", std::to_string(g.profile));
  sset(state, sec, "cartucho_gba", g.slot2);
  sset(state, sec, "janela", g.window);
  sset(state, sec, "cartucho_gba_perfil", g.slot2.empty() || !g.slot2_profile ? std::string() : std::to_string(g.slot2_profile));
  for (int k = 0; k < 3; k++) {
    std::string nome = std::string("grupo_") + std::to_string(k + 1);
    sset(state, sec, nome.c_str(), g.grupo[k].key);
    sset(state, sec, (nome + "_perfil").c_str(), g.grupo[k].key.empty() || !g.grupo[k].profile ? std::string() : std::to_string(g.grupo[k].profile));
  }
  sset(state, sec, "capsula", g.capsula.key);
  sset(state, sec, "capsula_perfil", g.capsula.key.empty() || !g.capsula.profile ? std::string() : std::to_string(g.capsula.profile));
}

void App::save_state() {
  if (!state) return;
  sset(state, "launcher", "minimizar_ao_jogar", minimize_on_play ? "1" : "0");
  sset(state, "launcher", "tema", theme_pref == 1 ? "claro" : theme_pref == 2 ? "escuro" : "auto");
  sset(state, "launcher", "idioma", lang_code(g_lang));
  sset(state, "launcher", "ultimo_jogo", selected >= 0 ? games[(size_t)selected].g->key : last_game);
  sset(state, "launcher", "ultima_pasta_rom", last_rom_dir);
  sset(state, "launcher", "transferir_de", tr_game[0]);
  sset(state, "launcher", "transferir_para", tr_game[1]);
  sset(state, "launcher", "transferir_de_perfil", tr_profile[0] ? std::to_string(tr_profile[0]) : std::string());
  sset(state, "launcher", "transferir_para_perfil", tr_profile[1] ? std::to_string(tr_profile[1]) : std::string());
  for (auto &g : games) save_game(g);
  if (!state_path.empty()) pkn_state_save(state, state_path.c_str());
}

// onde fica (ou ficaria) a build com a configuração de agora, e se a que existe ainda vale
void App::recompute(Game &g) {
  char b[2048];
  std::string folder_name = clean_name(g.g->name);
  g.game_dir.clear(); g.exe_path.clear(); g.data_dir.clear(); g.saves_dir.clear(); g.rom_dir.clear();
  if (g.custom) {
    // pasta escolhida: uma pasta por jogo, tudo dentro dela (portátil): o executável (com a ROM dentro), o atalho, o settings.cfg e saves/; rom/ só existia em builds de antes
    std::string f = norm_folder(g.folder);
    if (!f.empty()) {
      g.game_dir = path_join(f, folder_name);
      g.exe_path = path_join(g.game_dir, exe_name(*g.g));
      g.data_dir = g.game_dir;
      g.saves_dir = path_join(g.game_dir, "saves");
      g.rom_dir = path_join(g.game_dir, "rom");
    }
  } else {
    // caminho padrão: o executável e o atalho numa pasta por jogo; os saves onde o motor sempre os pôs (os saves de quem já joga continuam valendo); rom_dir é onde builds de antes extraíam a ROM
    if (pkn_path_default_exe_dir(b, sizeof b) == 0) { g.game_dir = path_join(b, folder_name); g.exe_path = path_join(g.game_dir, exe_name(*g.g)); }
    if (pkn_path_default_data_dir(g.g->dir, b, sizeof b) == 0) { g.data_dir = b; g.saves_dir = b; }
    if (pkn_path_default_rom_dir(g.g->dir, b, sizeof b) == 0) g.rom_dir = b;
  }
  if (g.build == Build::Building || g.build == Build::Error) return;
  if (!g.built) { g.build = Build::None; return; }
  bool rom_same = !g.has_rom || (!g.val && g.rom.sha1[0] && g.built_rom_sha1 == g.rom.sha1);
  bool same = rom_same && g.built_exe == g.exe_path && g.built_data_dir == g.data_dir && g.built_saves_dir == g.saves_dir && g.built_motor == stub_hex(pkn_stubs_find(&stubs, g.g->key));
  g.build = same ? Build::Ready : Build::Outdated;
}

void App::refresh_texts() {
  for (auto &g : games)
    if (g.has_rom && !g.val && verdict_ok(g.rom.verdict) && g.rom.game >= 0) pkn_rom_detail(pkn_games, g.rom.game, g.rom.verdict, g.rom.code, g.rom.detail, sizeof g.rom.detail);
}

void App::refresh_profiles(Game &g) {
  const std::string &dir = g.built ? g.built_saves_dir : g.saves_dir;
  for (int p = 1; p <= 4; p++) {
    if (dir.empty()) { g.prof[p - 1] = PknProfileInfo{}; continue; }
    pkn_profile_info(dir.c_str(), g.g->id, p, &g.prof[p - 1]);
  }
}

uint64_t App::need_bytes(const Game &g) const {
  uint64_t rom = g.has_rom && g.rom.size ? g.rom.size : 0;
  if (!rom) {
    const char *s = g.g->system;
    rom = (!strcmp(s, "gb") || !strcmp(s, "gbc")) ? (2u << 20) : !strcmp(s, "gba") ? (16u << 20) : (!strcmp(g.g->key, "Black2") || !strcmp(g.g->key, "White2")) ? ((uint64_t)512 << 20) : !strcmp(s, "nds") ? ((uint64_t)128 << 20) : g.gen == 6 ? ((uint64_t)2 << 30) : ((uint64_t)4 << 30);
  }
  int idx = stubs_ok ? pkn_stubs_find(&stubs, g.g->key) : -1;
  uint64_t stub = idx >= 0 ? pkn_stubs_size(&stubs, idx) : (uint64_t)20 << 20;
  return rom + stub + ((uint64_t)16 << 20);  // o executável (o motor e a ROM dentro dele) e uma folga para os saves; a ROM não se extrai
}

std::string App::exe_label(const Game &g) const {
  if (g.custom) {
    std::string f = norm_folder(g.folder);
    return path_join(path_join(f.empty() ? std::string("…") : f, g.g->dir), exe_name(*g.g));
  }
  return g.exe_path;
}

void App::refresh_pathcheck(Game &g, double t, bool force) {
  if (!g.custom) { g.pc = PknPathCheck{}; g.pc_folder.clear(); return; }
  bool changed_text = g.folder != g.pc_folder;
  if (!force) {
    if (!changed_text && t - g.pc_time < 2.0) return;
    if (changed_text && t - g.pc_time < 0.35) return;  // quem digita não vê um teste de escrita a cada tecla
  }
  std::string f = norm_folder(g.folder);
  pkn_path_check(f.c_str(), need_bytes(g), &g.pc);
  g.pc_folder = g.folder;
  g.pc_time = t;
}

// ---------------------------------------------------------------- ações

void App::pick_rom(int gi, const std::string &path) {
  Game &g = games[(size_t)gi];
  if (g.g->soon || g.build == Build::Building) return;
  g.val.reset();
  if (g.build == Build::Error) { g.build = Build::None; g.err.clear(); }
  g.has_rom = true;
  g.rom_path = path;
  g.rom = PknRomId{};
  last_rom_dir = path_dir(path);
  g.val = std::make_unique<ValJob>();
  g.val->path = path;
  g.val->sel = gi;
  g.val->th = std::thread(val_main, g.val.get());
  recompute(g);
  if (changed) changed();
}

void App::apply_val(Game &g) {
  std::unique_ptr<ValJob> j = std::move(g.val);
  if (j->th.joinable()) j->th.join();
  if (j->rc == PKN_CANCELED) return;
  g.rom = j->id;
  g.rom_path = j->path;
  g.has_rom = true;
  recompute(g);
  save_game(g);
  save_state();
}

void App::set_custom(int gi, bool custom) {
  Game &g = games[(size_t)gi];
  if (g.build == Build::Building) return;
  g.custom = custom;
  if (g.build == Build::Error) { g.build = Build::None; g.err.clear(); }
  recompute(g);
  adopt_existing(g);  // o executável do caminho de agora já pode ser uma build deste jogo
  refresh_pathcheck(g, now, true);
  save_state();
}

void App::set_folder(int gi, const std::string &f) {
  Game &g = games[(size_t)gi];
  if (g.build == Build::Building) return;
  g.folder = f;
  if (g.build == Build::Error) { g.build = Build::None; g.err.clear(); }
  recompute(g);
  save_state();
}

// ---------------------------------------------------------------- escolher uma pasta que já tem o jogo: reconhecer a pasta do próprio jogo e adotar a build que estiver lá

// o nome de uma pasta é o do jogo? Exato (o nome faz parte do caminho que o launcher monta, "<pasta>/Pokémon Blue"); no Windows também sem diferença de maiúsculas, como o sistema de arquivos
static bool same_name(const std::string &a, const std::string &b) {
#ifdef _WIN32
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++)
    if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
  return true;
#else
  return a == b;
#endif
}

bool App::is_game_folder(const std::string &folder, const char *game_name) {
  std::string f = norm_folder(folder);
  size_t k = f.find_last_of("/\\");
  std::string last = k == std::string::npos ? f : f.substr(k + 1);
  return !last.empty() && same_name(last, clean_name(game_name));
}

// a pasta que contém `f`; vazio se não tiver (a raiz do disco conta como pasta)
static std::string parent_dir(const std::string &f) {
  size_t k = f.find_last_of("/\\");
  if (k == std::string::npos) return std::string();
  if (k == 0) return f.substr(0, 1);                 // "/jogo": a raiz
  if (k == 2 && f[1] == ':') return f.substr(0, 3);  // "E:\jogo": a raiz do disco
  return f.substr(0, k);
}

static int seek64(FILE *f, uint64_t pos) {
#ifdef _WIN32
  return _fseeki64(f, (long long)pos, SEEK_SET);
#else
  return fseeko(f, (off_t)pos, SEEK_SET);
#endif
}

// o SHA-256 dos `n` primeiros bytes do arquivo (o motor, que vem antes da ROM no executável), em hexadecimal; vazio se não leu tudo
static std::string hash_prefix(const std::string &path, uint64_t n) {
  FILE *f = pkn_fopen(path.c_str(), "rb");
  if (!f) return std::string();
  PknSha256 c;
  pkn_sha256_init(&c);
  std::vector<uint8_t> buf((size_t)1 << 20);
  uint64_t left = n;
  while (left > 0) {
    size_t want = (size_t)std::min<uint64_t>(left, buf.size());
    size_t got = fread(buf.data(), 1, want, f);
    if (got == 0) break;
    pkn_sha256_update(&c, buf.data(), got);
    left -= got;
  }
  fclose(f);
  if (left != 0) return std::string();
  uint8_t d[32];
  pkn_sha256_final(&c, d);
  return hex32(d);
}

// a ROM de dentro do executável é a que o usuário escolheu? Tamanho e os primeiros 64 KiB (o cabeçalho, com o código, o título e a versão do jogo)
static bool same_rom(const std::string &exe, const PknPackInfo &info, const std::string &rom, uint64_t rom_size) {
  if (!rom_size || info.rom_size != rom_size) return false;
  FILE *a = pkn_fopen(exe.c_str(), "rb");
  FILE *b = pkn_fopen(rom.c_str(), "rb");
  bool same = false;
  if (a && b && seek64(a, info.rom_offset) == 0) {
    size_t n = (size_t)std::min<uint64_t>(rom_size, 65536);
    std::vector<uint8_t> x(n), y(n);
    same = fread(x.data(), 1, n, a) == n && fread(y.data(), 1, n, b) == n && x == y;
  }
  if (a) fclose(a);
  if (b) fclose(b);
  return same;
}

// O executável do caminho de agora é uma build deste jogo? Então o launcher a registra como a build do jogo: o estado fica "pronto" ou "desatualizado" pelos motivos de sempre (motor, ROM, onde os saves ficam).
// O motor se reconhece pelo SHA-256 dos bytes antes da ROM (o motor entra no executável sem alteração); o layout dos dados é o que está gravado no trailer. A build antiga, se havia, continua no disco, sem ser apagada.
bool App::adopt_existing(Game &g) {
  if (g.build == Build::Building || g.g->soon || !stubs_ok || g.exe_path.empty()) return false;
  if (g.built && g.built_exe == g.exe_path) return false;  // já é a registrada
  PknPackInfo info;
  char e[300];
  if (pkn_read_trailer(g.exe_path.c_str(), &info, e, sizeof e) != PKN_OK) return false;  // sem arquivo, ou sem ROM embutida: não é uma build
  if (strcmp(info.ext, g.g->rom_ext) != 0) return false;
  int idx = pkn_stubs_find(&stubs, g.g->key);
  if (idx < 0) return false;
  std::string motor = hash_prefix(g.exe_path, info.rom_offset);
  if (motor.empty()) return false;
  bool rom_ok = g.has_rom && !g.val && g.rom.sha1[0] && same_rom(g.exe_path, info, g.rom_path, g.rom.size);
  // onde esta build guarda os saves: o que o trailer manda (vazio: o caminho padrão do sistema)
  std::string dir = path_dir(g.exe_path), dd, sd, rd;
  if (info.data_dir[0] == 0) {
    char b[2048];
    if (pkn_path_default_data_dir(g.g->dir, b, sizeof b) == 0) dd = sd = b;
    if (pkn_path_default_rom_dir(g.g->dir, b, sizeof b) == 0) rd = b;
  } else {
    std::string v = info.data_dir;
    bool abs = v[0] == '/' || v[0] == '\\' || (v.size() > 1 && v[1] == ':');
    dd = v == "." ? dir : abs ? v : path_join(dir, v);
    sd = (info.flags & PKN_FLAG_SUBFOLDERS) ? path_join(dd, "saves") : dd;
    rd = path_join(dd, "rom");
  }
  if (dd.empty()) return false;
  std::string antes = g.built ? path_dir(g.built_exe) : std::string();
  g.built = true;
  g.built_exe = g.exe_path;
  g.built_rom_id = info.id;
  g.built_rom_sha1 = rom_ok ? g.rom.sha1 : std::string();  // sem a ROM conferida o estado fica "desatualizado" (ROM): atualizar põe a escolhida
  g.built_motor = motor;
  g.built_data_dir = dd;
  g.built_saves_dir = sd;
  g.built_rom_dir = rd;
  int64_t mt = 0;
  g.built_at = pkn_file_mtime(g.exe_path.c_str(), &mt) == 0 ? mt : (int64_t)time(nullptr);
  g.lnk_desk.clear();  // os atalhos da build anterior eram dela
  g.lnk_menu.clear();
  g.lnk_game.clear();
#ifdef _WIN32
  std::string lnk = path_join(dir, std::string(g.g->name) + ".lnk");
  uint64_t sz = 0;
  if (pkn_file_size(lnk.c_str(), &sz) == 0) g.lnk_game = lnk;
#endif
  recompute(g);
  refresh_profiles(g);
  if (g.desk && g.lnk_desk.empty()) set_shortcut(g.idx, false, true);  // as caixas de atalho marcadas valem para a build adotada
  if (g.menu && g.lnk_menu.empty()) set_shortcut(g.idx, true, true);
  toast(T("Build encontrada nesta pasta e adotada.", "Build found in this folder and adopted.") + (antes.empty() || antes == dir ? std::string() : T(" A anterior continua em ", " The previous one is still in ") + antes + T(", mas o launcher deixou de cuidar dela.", ", but the launcher no longer manages it.")), 7.0);
  return true;
}

// A pasta foi escolhida (Procurar, ou o campo confirmado). Se é a pasta do próprio jogo, vale a pasta de cima (o launcher cria "<pasta>/<Jogo>" dentro da que se escolhe), mesmo vazia, para não nascer "<Jogo>/<Jogo>".
// Depois, a build que já estiver no lugar calculado é adotada.
void App::commit_folder(int gi) {
  Game &g = games[(size_t)gi];
  if (g.build == Build::Building || !g.custom) return;
  std::string f = norm_folder(g.folder), parent = parent_dir(f);
  if (!f.empty() && !parent.empty() && is_game_folder(f, g.g->name)) {
    g.folder = parent;
    toast(T("Essa é a pasta do próprio jogo: usei a pasta de cima (", "That is the game's own folder: using the folder above (") + parent + ").", 7.0);
  }
  if (g.build == Build::Error) { g.build = Build::None; g.err.clear(); }
  recompute(g);
  adopt_existing(g);
  refresh_pathcheck(g, now, true);
  save_state();
}

void App::set_shortcut(int gi, bool menu, bool on) {
  Game &g = games[(size_t)gi];
  (menu ? g.menu : g.desk) = on;
  std::string &lnk = menu ? g.lnk_menu : g.lnk_desk;
  if (g.built && g.build != Build::Building) {
    if (on) {
      std::string out, e;
      if (create_shortcut(g.g, assets_ok ? &assets : nullptr, g.built_exe, menu ? PKN_SC_MENU : PKN_SC_DESKTOP, out, e)) lnk = out;
      else toast(T("Não foi possível criar o atalho: ", "Could not create the shortcut: ") + e);
    } else if (!lnk.empty()) {
      pkn_shortcut_remove(lnk.c_str());
      lnk.clear();
    }
  }
  save_state();
}

bool App::can_build(const Game &g) const {
  return stubs_ok && !g.g->soon && g.has_rom && !g.val && verdict_ok(g.rom.verdict) && !path_blocks(g) && g.build != Build::Building && !g.opening && !g.exe_path.empty();
}

bool App::migration_conflicts(const Game &g) const {
  if (g.built_saves_dir.empty() || g.saves_dir.empty() || g.built_saves_dir == g.saves_dir) return false;
  for (int p = 1; p <= 4; p++) {
    PknProfileInfo a{}, b{};
    pkn_profile_info(g.built_saves_dir.c_str(), g.g->id, p, &a);
    pkn_profile_info(g.saves_dir.c_str(), g.g->id, p, &b);
    if (a.exists && b.exists) return true;
  }
  return false;
}

App::Req App::request_build(int gi) {
  Game &g = games[(size_t)gi];
  if (g.build == Build::Error) { g.build = Build::None; g.err.clear(); recompute(g); }
  refresh_pathcheck(g, now, true);
  if (!can_build(g)) return Req::Blocked;
  if (g.built) {
    refresh_profiles(g);
    for (int p = 0; p < 4; p++)
      if (g.prof[p].open) {
        g.build = Build::Error;
        g.err = T("O jogo está aberto (perfil ", "The game is open (profile ") + std::to_string(p + 1) + T("). Feche-o para atualizar a build.", "). Close it to update the build.");
        return Req::Blocked;
      }
  }
  bool migra = g.built && !g.built_saves_dir.empty() && (g.built_saves_dir != g.saves_dir || g.built_data_dir != g.data_dir) && pkn_is_dir(g.built_saves_dir.c_str());
  if (migra && migration_conflicts(g)) return Req::NeedsDecision;
  start_build(gi, PKN_MIG_SKIP);
  return Req::Started;
}

void App::start_build(int gi, PknMigratePolicy pol) {
  Game &g = games[(size_t)gi];
  if (!can_build(g)) return;
  std::string aviso;
  bool migra = g.built && !g.built_saves_dir.empty() && (g.built_saves_dir != g.saves_dir || g.built_data_dir != g.data_dir) && pkn_is_dir(g.built_saves_dir.c_str());
  if (migra) {
    PknMigrateResult r{};
    pkn_migrate_layout(g.built_saves_dir.c_str(), g.built_data_dir.c_str(), g.saves_dir.c_str(), g.data_dir.c_str(), g.g->id, pol, &r);
    if (r.failed) {
      g.build = Build::Error;
      g.err = T("Não foi possível copiar os saves para a pasta nova. Nada foi apagado da pasta antiga (", "Could not copy the saves to the new folder. Nothing was deleted from the old folder (") + g.built_saves_dir + ").";
      return;
    }
    if (r.copied) aviso = T("Saves copiados para a pasta nova. Os arquivos antigos continuam em ", "Saves copied to the new folder. The old files are still in ") + g.built_saves_dir + ".";
  }
  auto j = std::make_unique<BuildJob>();
  j->gi = gi;
  j->stubs = &stubs;
  j->assets = assets_ok ? &assets : nullptr;
  j->pg = g.g;
  j->rom = g.rom_path;
  j->rom_sha1 = g.rom.sha1;
  j->exe = g.exe_path;
  j->data_dir = g.data_dir;
  j->saves_dir = g.saves_dir;
  j->rom_dir = g.rom_dir;
  j->portable = g.custom;
  j->desk = g.desk;
  j->menu = g.menu;
  j->with_shortcuts = true;  // o atalho da pasta do jogo sempre se cria
  j->need = need_bytes(g);
#ifdef _WIN32
  j->verify = !no_spawn;
#endif
  g.err.clear();
  g.play_msg.clear();
  g.build = Build::Building;
  g.job = std::move(j);
  g.job->th = std::thread(build_main, g.job.get());
  if (!aviso.empty()) toast(aviso, 6.0);
  if (changed) changed();
}

void App::cancel_build(int gi) {
  Game &g = games[(size_t)gi];
  if (!g.job) return;
  if (g.job->step >= 3) g.job->skip = true;  // a build já está pronta: só não espera a verificação do Windows
  else g.job->cancel = true;
}

void App::apply_build(Game &g) {
  std::unique_ptr<BuildJob> j = std::move(g.job);
  if (j->th.joinable()) j->th.join();
  g.build = Build::None;
  if (j->rc == PKN_CANCELED) {
    recompute(g);
    toast(T("Build cancelada. O arquivo temporário foi apagado.", "Build canceled. The temporary file was deleted."));
    return;
  }
  if (j->rc != PKN_OK) {
    g.err = j->err + (g.built ? T(" A build anterior não foi alterada.", " The previous build was not changed.") : "");
    g.build = Build::Error;
    return;
  }
  // se o usuário já tinha uma build em outro lugar, a antiga sai (o executável e o atalho da pasta; os saves ficam, já foram copiados)
  if (g.built && g.built_exe != j->exe) {
    pkn_remove(g.built_exe.c_str());
    if (!g.lnk_game.empty()) pkn_shortcut_remove(g.lnk_game.c_str());
    pkn_rmdir(path_dir(g.built_exe).c_str());  // a pasta antiga, só se ficou vazia
  }
  // atalhos que a build anterior criou e a configuração de agora não quer
  if (!j->desk && !g.lnk_desk.empty()) { pkn_shortcut_remove(g.lnk_desk.c_str()); g.lnk_desk.clear(); }
  if (!j->menu && !g.lnk_menu.empty()) { pkn_shortcut_remove(g.lnk_menu.c_str()); g.lnk_menu.clear(); }
  if (!j->lnk_desk.empty()) g.lnk_desk = j->lnk_desk;
  if (!j->lnk_menu.empty()) g.lnk_menu = j->lnk_menu;
  g.lnk_game = j->lnk_game;
  g.built = true;
  g.built_exe = j->exe;
  g.built_rom_sha1 = j->rom_sha1;
  g.built_rom_id = j->res.id;
  g.built_data_dir = j->data_dir;
  g.built_saves_dir = j->saves_dir;
  g.built_rom_dir = j->rom_dir;
  g.built_motor = stub_hex(pkn_stubs_find(&stubs, g.g->key));
  g.built_at = (int64_t)time(nullptr);
  recompute(g);
  refresh_profiles(g);
  save_state();
  toast(T("Build pronta: ", "Build ready: ") + std::string(g.g->name) + "." + (j->shortcut_warn.empty() ? "" : T(" Mas não foi possível criar o atalho: ", " But the shortcut could not be created: ") + j->shortcut_warn) +
        (j->verify_warn.empty() ? "" : T(" Mas o Windows não deixou abrir o jogo: ", " But Windows did not let the game open: ") + j->verify_warn));
}

void App::set_profile(int gi, int p) {
  Game &g = games[(size_t)gi];
  if (p < 1 || p > 4 || g.prof[p - 1].open) return;
  g.profile = p;
  save_state();
}

// ---------------------------------------------------------------- DS de geração 4: cartucho de GBA (Pal Park) e Poké Transfer

bool App::supports_gba_slot(const Game &g) const { return !g.g->soon && !strcmp(g.g->system, "nds") && g.gen == 4; }

std::vector<int> App::gba_choices() const {
  std::vector<int> v;
  for (const auto &o : games) if (!strcmp(o.g->system, "gba") && o.built && o.build == Build::Ready) v.push_back(o.idx);
  return v;
}

void App::set_slot2(int gi, const std::string &key) {
  Game &g = games[(size_t)gi];
  if (!supports_gba_slot(g) || g.slot2 == key) return;
  g.slot2 = key;
  g.slot2_profile = 0;  // outro jogo de GBA: volta a seguir o perfil escolhido nele
  save_state();
}

void App::set_slot2_profile(int gi, int profile) {  // 0 = seguir o perfil escolhido no jogo de GBA; 1 a 4 só com save nesse perfil
  Game &g = games[(size_t)gi];
  if (!supports_gba_slot(g) || g.slot2.empty() || profile < 0 || profile > 4 || g.slot2_profile == profile) return;
  if (profile > 0) {  // sem save no perfil, o cartucho não tem Pokémon para migrar: não se escolhe
    int bi = find(g.slot2.c_str());
    if (bi < 0) return;
    Game &b = games[(size_t)bi];
    refresh_profiles(b);
    if (!b.prof[profile - 1].exists) return;
  }
  g.slot2_profile = profile;
  save_state();
}

int App::slot2_profile_of(const Game &g) const {
  int bi = g.slot2.empty() ? -1 : find(g.slot2.c_str());
  if (bi < 0) return 0;
  int p = g.slot2_profile;
  if (p < 1 || p > 4) p = games[(size_t)bi].profile;  // 0: o perfil escolhido no jogo de GBA
  return p >= 1 && p <= 4 ? p : 1;
}

void App::cycle_slot2(int gi, int dir) {
  Game &g = games[(size_t)gi];
  std::vector<int> ch = gba_choices();
  int cur = 0, n = (int)ch.size() + 1;  // 0 = "Nenhum"; 1... = os jogos de GBA com build pronta
  for (size_t i = 0; i < ch.size(); i++) if (g.slot2 == games[(size_t)ch[i]].g->key) cur = (int)i + 1;
  cur = (cur + (dir < 0 ? -1 : 1) + n) % n;
  set_slot2(gi, cur == 0 ? std::string() : std::string(games[(size_t)ch[(size_t)cur - 1]].g->key));
}

std::string App::slot2_note(const Game &g, int *kind) const {
  *kind = 0;
  std::vector<int> ch = gba_choices();
  if (g.slot2.empty()) {
    if (ch.empty()) return T("Nenhum jogo de GBA tem build pronta.", "No GBA game has a ready build.");
    return T("Sem cartucho, o jogo não oferece o Pal Park.", "Without a cartridge the game does not offer Pal Park.");
  }
  int bi = find(g.slot2.c_str());
  bool ok = false;
  for (int c : ch) if (c == bi) ok = true;
  if (!ok) { *kind = 2; return T("O jogo de GBA escolhido já não tem build pronta.", "The chosen GBA game no longer has a ready build."); }
  const Game &b = games[(size_t)bi];
  int sp = slot2_profile_of(g);
  const PknProfileInfo &pi = b.prof[sp - 1];
  char buf[400];
  if (pi.open) {
    *kind = 2;
    snprintf(buf, sizeof buf, T("%s está aberto no perfil %d: este jogo abre sem cartucho.", "%s is open in profile %d: this game opens without a cartridge."), b.short_name.c_str(), sp);
  } else if (!pi.exists) {
    *kind = 2;
    snprintf(buf, sizeof buf, T("%s ainda não tem save no perfil %d: salve nele antes de migrar.", "%s has no save in profile %d yet: save in it before migrating."), b.short_name.c_str(), sp);
  } else {
    *kind = 1;
    snprintf(buf, sizeof buf, T("Cartucho: %s, save do perfil %d (de %s).", "Cartridge: %s, profile %d save (from %s)."), b.short_name.c_str(), sp, fmt_time(pi.mtime).c_str());
  }
  return buf;
}

// Procura `needle` nos primeiros 16 MiB do arquivo, em blocos (o texto pode cair na emenda de dois blocos). O motor traz as opções na ajuda embutida: quem não tem o texto é uma build de antes da opção.
bool App::exe_knows(const std::string &path, const char *needle) {
  FILE *f = pkn_fopen(path.c_str(), "rb");
  if (!f) return false;
  const size_t n = strlen(needle), chunk = (size_t)1 << 20, limit = (size_t)16 << 20;
  if (n == 0) { fclose(f); return true; }
  std::vector<char> buf(chunk + n);
  size_t keep = 0, total = 0;
  bool found = false;
  while (!found && total < limit) {
    size_t got = fread(buf.data() + keep, 1, chunk, f);
    if (got == 0) break;
    total += got;
    size_t len = keep + got;
    found = std::search(buf.begin(), buf.begin() + (long)len, needle, needle + n) != buf.begin() + (long)len;
    keep = len >= n ? n - 1 : len;
    memmove(buf.data(), buf.data() + len - keep, keep);
  }
  fclose(f);
  return found;
}

std::vector<std::pair<std::string, std::string>> App::window_modes() {
  return {{"padrao", T("Padrão do jogo", "Game default")},
          {"ultimo", T("Último tamanho usado", "Last size used")},
          {"pequena", T("Pequena (metade da tela)", "Small (half the screen)")},
          {"media", T("Média (70% da tela)", "Medium (70% of the screen)")},
          {"grande", T("Grande (90% da tela)", "Large (90% of the screen)")},
          {"maximizada", T("Maximizada", "Maximized")},
          {"cheia", T("Tela cheia (F11 sai)", "Full screen (F11 exits)")}};
}

void App::set_window(int gi, const std::string &mode) {
  games[(size_t)gi].window = mode;
  save_state();
}

bool App::knows_window(Game &g) {
  if (!g.built) return true;
  std::string id = g.built_exe + "|" + g.built_motor + "|" + std::to_string((long long)g.built_at);
  if (id != g.window_known) { g.window_known = id; g.window_ok = exe_knows(g.built_exe, "--janela"); g.grid_ok = exe_knows(g.built_exe, "--grupo"); g.lan_ok = exe_knows(g.built_exe, "--lan-ip"); }  // lê o executável: uma vez por build
  return g.window_ok;
}

bool App::knows_grid(Game &g) { knows_window(g); return !g.built || g.grid_ok; }
bool App::knows_lan(Game &g) { knows_window(g); return !g.built || no_spawn || g.lan_ok; }  // procura --lan-ip: "--lan" sozinho casaria com o --lang do 3DS

std::string App::cable_grid_note(int gi, const std::string &outro) {
  int bi = outro.empty() ? -1 : find(outro.c_str());
  if (bi < 0 || !by_cable(games[(size_t)gi])) return "";
  std::string quais;
  for (int i = 0; i < (bi == gi ? 1 : 2); i++) {  // o mesmo jogo dos dois lados é uma build só
    int x = i ? bi : gi;
    if (knows_grid(games[(size_t)x])) continue;
    quais += (quais.empty() ? "" : T(" e ", " and ")) + games[(size_t)x].short_name;
  }
  return quais.empty() ? "" : std::string(T("Para as janelas abrirem lado a lado, atualize a build de ", "For the windows to open side by side, update the build of ")) + quais + ".";
}

bool App::play_args(int gi, int profile, bool receive, std::vector<std::string> &args, std::string &err, bool link, std::string *note) {
  Game &g = games[(size_t)gi];
  if (note) note->clear();
  args = {"--perfil", std::to_string(profile)};
  if (link && !receive) args.push_back("--link");  // jogar em grupo: o sem fio local (ou o cabo link) ligado
  if (lan_mode != Lan::Off) args.push_back(lan_mode == Lan::Capsule ? "--time-capsule" : "--lan");  // já liga a conexão; os outros jogos estão em outros aparelhos
  if (link && !link_sock.empty()) { args.push_back("--link-sock"); args.push_back(link_sock); }
  if (link && !receive && group_n >= 2 && group_pos >= 0 && (no_spawn || knows_grid(g))) { args.push_back("--grupo"); args.push_back(std::to_string(group_pos + 1) + "/" + std::to_string(group_n)); }  // o lugar desta janela na grade da tela (build antiga não tem a opção e fecharia com erro: abre sem grade)
  if ((!link || by_cable(g)) && !g.window.empty() && (no_spawn || knows_window(g))) { args.push_back("--janela"); args.push_back(g.window); }  // no grupo do DS e do 3DS, quem decide o tamanho é a grade; pelo cabo, cada janela fica com o seu, no lugar dela
  if (receive) {
    if (!supports_gba_slot(g)) { err = T("Só os jogos de geração 4 do DS recebem o Poké Transfer.", "Only generation 4 DS games can receive Poké Transfer."); return false; }
    args.push_back("--link");              // a conexão ligada: o distribuidor (geração 5) a procura
    args.push_back("--receber-download");  // a janela faz o papel do Download Play e roda o programa baixado com o cartão deste jogo
    return true;
  }
  if (g.slot2.empty() || !supports_gba_slot(g)) return true;
  int bi = find(g.slot2.c_str());
  std::vector<int> ch = gba_choices();
  bool ok = false;
  for (int c : ch) if (c == bi) ok = true;
  if (!ok) { err = T("O jogo de GBA escolhido não tem build pronta. Crie a build dele ou escolha outro cartucho.", "The chosen GBA game has no ready build. Build it or choose another cartridge."); return false; }
  Game &b = games[(size_t)bi];
  refresh_profiles(b);
  int sp = slot2_profile_of(g);
  bool entregue = false;
  for (const auto &t : cart_taken) entregue = entregue || (t.first == bi && t.second == sp);
  if (b.prof[sp - 1].open || entregue) {  // o save de GBA só abre numa janela: este jogo abre sem cartucho (recusar o jogo inteiro por causa do Pal Park era pior) e o aviso diz por quê
    if (note) *note = std::string(b.g->name) + T(" já está em uso no perfil ", " is already in use in profile ") + std::to_string(sp) + T(": ", ": ") + g.g->name + T(" abriu sem cartucho (o Pal Park não aparece nesta janela).", " opened without a cartridge (Pal Park is not offered in this window).");
    return true;
  }
  PknPackInfo info;
  char e[300] = "";
  if (pkn_read_trailer(b.built_exe.c_str(), &info, e, sizeof e) != PKN_OK) { err = T("Não foi possível ler a ROM embutida em ", "Could not read the ROM embedded in ") + b.built_exe; return false; }
  char sav[2048];
  pkn_profile_save_path(b.built_saves_dir.c_str(), b.g->id, sp, sav, sizeof sav);  // o save de verdade do jogo de GBA (o do perfil escolhido para o cartucho), com a mesma trava que o impede de abrir junto
  args.push_back("--slot2");
  args.push_back(b.built_exe);                                    // o executável do jogo de GBA traz a ROM no fim
  args.push_back("--slot2-offset");
  args.push_back(std::to_string((unsigned long long)info.rom_offset));
  args.push_back("--slot2-size");
  args.push_back(std::to_string((unsigned long long)info.rom_size));
  args.push_back("--slot2-save");
  args.push_back(sav);
  return true;
}

// ---------------------------------------------------------------- jogar em grupo: 2 a 4 janelas da mesma geração no DS e no 3DS (sem fio local), 2 no GB, GBC e GBA (cabo link)

bool App::by_cable(const Game &g) const { return !strcmp(g.g->system, "gb") || !strcmp(g.g->system, "gbc") || !strcmp(g.g->system, "gba"); }
int App::group_slots(const Game &g) const { return by_cable(g) ? 1 : 3; }
bool App::supports_group(const Game &g) const { return !g.g->soon && (by_cable(g) || (!strcmp(g.g->system, "nds") && (g.gen == 4 || g.gen == 5)) || (!strcmp(g.g->system, "3ds") && (g.gen == 6 || g.gen == 7))); }

std::vector<int> App::group_choices(const Game &g) const {
  std::vector<int> v;
  for (const auto &o : games)
    if (supports_group(o) && o.gen == g.gen && o.built && o.build == Build::Ready) v.push_back(o.idx);  // inclusive o próprio jogo: de novo, em outro perfil
  return v;
}

int App::group_profile(const Game &g, int slot) const {
  if (slot < 0 || slot >= group_slots(g) || g.grupo[slot].key.empty()) return 0;
  int bi = find(g.grupo[slot].key.c_str());
  if (bi < 0) return 0;
  int p = g.grupo[slot].profile;
  if (p < 1 || p > 4) p = games[(size_t)bi].profile;  // 0: o perfil escolhido nesse jogo
  return p >= 1 && p <= 4 ? p : 1;
}

bool App::group_profile_taken(const Game &g, int slot, const std::string &key, int profile) const {
  if (key == g.g->key && profile == g.profile) return true;  // a janela principal
  for (int k = 0; k < group_slots(g); k++)
    if (k != slot && !g.grupo[k].key.empty() && g.grupo[k].key == key && group_profile(g, k) == profile) return true;
  return false;
}

void App::set_group_game(int gi, int slot, const std::string &key) {
  Game &g = games[(size_t)gi];
  if (slot < 0 || slot >= group_slots(g) || !supports_group(g)) return;
  if (key.empty()) {
    g.grupo[slot] = GroupSlot();
    save_state();
    return;
  }
  int bi = find(key.c_str());
  bool ok = false;
  for (int c : group_choices(g)) ok = ok || c == bi;
  if (bi < 0 || !ok) return;
  Game &b = games[(size_t)bi];
  refresh_profiles(b);
  int pick = 0;
  for (int pass = 0; pass < 2 && !pick; pass++)  // 1ª volta: um perfil que não esteja aberto agora; 2ª: qualquer um livre no grupo
    for (int i = 0; i < 4 && !pick; i++) {
      int p = (b.profile - 1 + i) % 4 + 1;  // começa pelo escolhido nesse jogo
      if (group_profile_taken(g, slot, key, p)) continue;
      if (pass == 0 && b.prof[p - 1].open) continue;
      pick = p;
    }
  if (!pick) return;
  g.grupo[slot].key = key;
  g.grupo[slot].profile = pick;
  save_state();
}

void App::set_group_profile(int gi, int slot, int profile) {
  Game &g = games[(size_t)gi];
  if (slot < 0 || slot >= group_slots(g) || profile < 1 || profile > 4 || g.grupo[slot].key.empty()) return;
  if (group_profile_taken(g, slot, g.grupo[slot].key, profile)) return;
  g.grupo[slot].profile = profile;
  save_state();
}

int App::group_count(const Game &g) const {
  int n = 1;
  for (int k = 0; k < group_slots(g); k++) {
    int bi = g.grupo[k].key.empty() ? -1 : find(g.grupo[k].key.c_str());
    if (bi >= 0 && games[(size_t)bi].built && games[(size_t)bi].build == Build::Ready) n++;
  }
  return n;
}

bool App::group_conflict(const Game &g) const {
  for (int k = 0; k < group_slots(g); k++) {
    int p = group_profile(g, k);
    if (!p) continue;
    if (group_profile_taken(g, k, g.grupo[k].key, p)) return true;  // a principal ou outra extra já abre esse (jogo, perfil)
  }
  return false;
}

std::string App::group_note(const Game &g, int *kind) const {
  *kind = 0;
  int n = group_count(g);
  if (n == 1) return by_cable(g) ? T("Escolha o jogo da outra janela: os dois abrem com o cabo link já ligado.", "Choose the game of the other window: both open with the link cable already on.") : T("Escolha as janelas extras do grupo.", "Choose the extra windows of the group.");
  if (group_conflict(g)) { *kind = 3; return T("Duas janelas abririam o mesmo perfil do mesmo jogo: troque um deles.", "Two windows would open the same profile of the same game: change one of them."); }
  char buf[500];
  unsigned hw = std::thread::hardware_concurrency();
  snprintf(buf, sizeof buf, T("Abre %d janelas.", "Opens %d windows."), n);
  std::string s = buf;
  if (hw > 0 && hw < (unsigned)(2 * n)) {
    snprintf(buf, sizeof buf, T(" Este PC tem %u núcleos: com %d janelas pode ficar lento.", " This PC has %u cores: with %d windows it may run slowly."), hw, n);
    s += buf;
    *kind = 2;
  } else *kind = 1;
  return s;
}

void App::play_group(int gi, int profile) {
  Game &g = games[(size_t)gi];
  std::vector<std::pair<int, int>> m{{gi, profile}};  // (jogo, perfil)
  for (int k = 0; k < group_slots(g); k++) {
    if (g.grupo[k].key.empty()) continue;
    int bi = find(g.grupo[k].key.c_str());
    if (bi < 0) continue;
    int p = group_profile(g, k);
    for (auto &x : m)
      if (x.first == bi && x.second == p) { g.play_msg = T("Duas janelas abririam o mesmo perfil do mesmo jogo: troque o perfil de uma delas.", "Two windows would open the same profile of the same game: change the profile of one of them."); return; }
    Game &b = games[(size_t)bi];
    if (!b.built || b.build != Build::Ready) { g.play_msg = b.short_name + T(" não tem build pronta: crie a build dele ou tire-o do grupo.", " has no ready build: build it or take it out of the group."); return; }
    m.push_back({bi, p});
  }
  if (m.size() < 2) { g.play_msg = T("Escolha pelo menos uma janela extra para o grupo.", "Choose at least one extra window for the group."); return; }
  for (auto &x : m) {  // confere todos antes de abrir qualquer janela
    Game &b = games[(size_t)x.first];
    refresh_profiles(b);
    if (b.prof[x.second - 1].open) { g.play_msg = b.short_name + T(" já está aberto no perfil ", " is already open in profile ") + std::to_string(x.second) + T(": feche-o ou escolha outro perfil.", ": close it or choose another profile."); return; }
  }
  if (open_job) return;
  g.play_msg.clear();
  cart_taken.clear();
  grouping = true;
  group_n = (int)m.size();
  group_pos = 0;
  for (auto &x : m) {
    launch(x.first, x.second, false, true);
    group_pos++;
    if (!games[(size_t)x.first].play_msg.empty()) { g.play_msg = games[(size_t)x.first].play_msg; break; }
  }
  grouping = false;
  group_pos = -1;
  group_n = 0;
  cart_taken.clear();
  if (g.play_msg.empty()) start_open();
  else open_next.reset();  // uma das janelas não pode abrir: nenhuma abre
}

// ---------------------------------------------------------------- Time Capsule: um jogo da geração 1 com um da 2

bool App::supports_capsule(const Game &g) const { return !g.g->soon && (g.gen == 1 || g.gen == 2); }

std::vector<int> App::capsule_choices(const Game &g) const {
  std::vector<int> v;
  if (!supports_capsule(g)) return v;
  for (const auto &o : games)
    if (supports_capsule(o) && o.gen != g.gen && o.built && o.build == Build::Ready) v.push_back(o.idx);
  return v;
}

int App::capsule_profile(const Game &g) const {
  int bi = !supports_capsule(g) || g.capsula.key.empty() ? -1 : find(g.capsula.key.c_str());
  if (bi < 0) return 0;
  int p = g.capsula.profile;
  if (p < 1 || p > 4) p = games[(size_t)bi].profile;  // 0: o perfil escolhido nesse jogo
  return p >= 1 && p <= 4 ? p : 1;
}

void App::set_capsule_game(int gi, const std::string &key) {
  Game &g = games[(size_t)gi];
  if (!supports_capsule(g)) return;
  if (key.empty()) {
    g.capsula = GroupSlot();
    save_state();
    return;
  }
  int bi = find(key.c_str());
  bool ok = false;
  for (int c : capsule_choices(g)) ok = ok || c == bi;
  if (bi < 0 || !ok) return;
  Game &b = games[(size_t)bi];
  refresh_profiles(b);
  int pick = b.profile;
  for (int i = 0; i < 4; i++) {
    int p = (b.profile - 1 + i) % 4 + 1;  // começa pelo escolhido nesse jogo
    if (b.prof[p - 1].exists && !b.prof[p - 1].open) { pick = p; break; }
  }
  g.capsula.key = key;
  g.capsula.profile = pick;
  save_state();
}

void App::set_capsule_profile(int gi, int profile) {
  Game &g = games[(size_t)gi];
  if (!supports_capsule(g) || g.capsula.key.empty() || profile < 1 || profile > 4) return;
  g.capsula.profile = profile;
  save_state();
}

bool App::capsule_ready(const Game &g) const {
  int bi = !supports_capsule(g) || g.capsula.key.empty() ? -1 : find(g.capsula.key.c_str());
  return bi >= 0 && games[(size_t)bi].gen != g.gen && games[(size_t)bi].built && games[(size_t)bi].build == Build::Ready;
}

std::string App::capsule_note(const Game &g, int *kind) const {
  *kind = 0;
  char buf[500];
  int outra = g.gen == 1 ? 2 : 1;
  if (!capsule_ready(g)) {
    if (capsule_choices(g).empty()) snprintf(buf, sizeof buf, T("Nenhum jogo da geração %d com build pronta.", "No generation %d game with a ready build."), outra);
    else snprintf(buf, sizeof buf, T("Escolha o jogo da geração %d.", "Choose the generation %d game."), outra);
    return buf;
  }
  const Game &b = games[(size_t)find(g.capsula.key.c_str())];
  int p = capsule_profile(g);
  const Game *sem = !g.prof[g.profile - 1].exists ? &g : !b.prof[p - 1].exists ? &b : nullptr;
  if (sem) {
    *kind = 2;
    snprintf(buf, sizeof buf, T("%s no perfil %d ainda não tem save: a Time Capsule precisa de um jogo já avançado dos dois lados.", "%s in profile %d has no save yet: the Time Capsule needs a game well under way on both sides."), sem->short_name.c_str(), sem == &g ? g.profile : p);
    return buf;
  }
  *kind = 1;
  return T("Abre os dois jogos, já ligados pelo cabo.", "Opens both games, already linked by the cable.");
}

void App::play_capsule(int gi, int profile) {
  Game &g = games[(size_t)gi];
  if (!supports_capsule(g) || open_job) return;
  int bi = g.capsula.key.empty() ? -1 : find(g.capsula.key.c_str());
  if (bi < 0) { g.play_msg = T("Escolha o jogo da outra geração.", "Choose the game of the other generation."); return; }
  if (!capsule_ready(g)) { g.play_msg = games[(size_t)bi].short_name + T(" não tem build pronta: crie a build dele ou escolha outro.", " has no ready build: build it or choose another."); return; }
  const std::pair<int, int> par[2] = {{gi, profile}, {bi, capsule_profile(g)}};
  for (const auto &x : par) {  // confere os dois antes de abrir qualquer janela
    Game &b = games[(size_t)x.first];
    refresh_profiles(b);
    if (b.prof[x.second - 1].open) { g.play_msg = b.short_name + T(" já está aberto no perfil ", " is already open in profile ") + std::to_string(x.second) + T(": feche-o ou escolha outro perfil.", ": close it or choose another profile."); return; }
  }
  char s[512];
  if (pkn_path_link_sock("capsula", s, sizeof s) != 0) { g.play_msg = T("Não deu para preparar a conexão: a pasta do ponto de encontro não pode ser usada (o caminho é longo demais ou ela não é só sua).", "Could not prepare the connection: the meeting-point folder cannot be used (its path is too long, or it is not only yours)."); return; }
  g.play_msg.clear();
  link_sock = s;
  grouping = true;
  group_n = 2;
  group_pos = 0;
  for (const auto &x : par) {
    launch(x.first, x.second, false, true);
    group_pos++;
    if (!games[(size_t)x.first].play_msg.empty()) { g.play_msg = games[(size_t)x.first].play_msg; break; }
  }
  grouping = false;
  group_pos = -1;
  group_n = 0;
  link_sock.clear();
  if (g.play_msg.empty()) start_open();
  else open_next.reset();
}

// ---------------------------------------------------------------- jogar em rede: cada pessoa no próprio aparelho, só com o próprio jogo

std::string App::lan_partners(const Game &g) const {
  std::string s;
  for (const auto &o : games)
    if (supports_group(o) && o.gen == g.gen) s += (s.empty() ? "" : ", ") + o.short_name;
  return s;
}

void App::play_lan(int gi, int profile, Lan mode) {
  Game &g = games[(size_t)gi];
  if (mode == Lan::Off || !supports_group(g) || (mode == Lan::Capsule && !supports_capsule(g)) || (mode == Lan::Send && !supports_gba_slot(g)) || open_job) return;
  if (!knows_lan(g)) {  // uma build antiga recusaria a opção e fecharia com erro
    g.play_msg = T("Esta build é de antes do jogo em rede: recrie-a na Configuração do jogo (os saves ficam).", "This build is from before network play: rebuild it under Game settings (your saves are kept).");
    return;
  }
  lan_mode = mode;
  launch(gi, profile, mode == Lan::Send);
  lan_mode = Lan::Off;
  start_open();
}

void App::play(int gi, int profile) { launch(gi, profile, false); start_open(); }
void App::play_receive(int gi, int profile) { launch(gi, profile, true); start_open(); }

void App::launch(int gi, int profile, bool receive, bool link) {
  Game &g = games[(size_t)gi];
  if (!g.built || g.build != Build::Ready || open_job) return;
  refresh_profiles(g);
  if (g.prof[profile - 1].open) { g.play_msg = T("O perfil ", "Profile ") + std::to_string(profile) + T(" já está aberto em outra janela.", " is already open in another window."); return; }
  std::vector<std::string> args;
  std::string aerr, note;
  if (!play_args(gi, profile, receive, args, aerr, link, &note)) { g.play_msg = aerr; return; }
  if (grouping && !g.slot2.empty()) {  // o cartucho que esta janela leva não vai para a seguinte do grupo
    bool leva = false;
    for (const auto &s : args) leva = leva || s == "--slot2";
    int bi = find(g.slot2.c_str());
    if (leva && bi >= 0) cart_taken.push_back({bi, slot2_profile_of(g)});
  }
  last_note = note;
  if (no_spawn) { play_calls++; last_args = args; group_log.push_back(args); g.play_msg.clear(); if (!grouping) g.profile = profile; if (!note.empty()) toast(note, 9.0); return; }
  if (!open_next) open_next = std::make_shared<OpenJob>();
  open_next->items.push_back({gi, profile, g.built_exe, args});
  if (!note.empty()) open_next->note = note;
  g.play_msg.clear();
  if (!grouping) g.profile = profile;  // no grupo cada jogo mantém o perfil escolhido nele; só o Jogar comum lembra o que abriu
}

// As janelas que launch preparou abrem numa thread, uma depois da outra; poll recebe o resultado.
void App::start_open() {
  if (!open_next) return;
  open_job = std::move(open_next);
  open_next.reset();
  open_job->t0 = now;
  for (const auto &it : open_job->items) games[(size_t)it.gi].opening = true;
  save_state();
  OpenJob::start(open_job);
  if (changed) changed();
}

void App::apply_open() {
  std::shared_ptr<OpenJob> j = std::move(open_job);
  open_job.reset();
  for (const auto &it : j->items) games[(size_t)it.gi].opening = false;
  for (size_t i = 0; i < j->procs.size(); i++) {
    Game &g = games[(size_t)j->items[i].gi];
    if (g.proc) g.extras.push_back(g.proc);  // o mesmo jogo abre de novo (outro perfil, no grupo): a anterior continua sendo acompanhada
    g.proc = j->procs[i];
    g.proc_start = now;
    g.proc_profile = j->items[i].profile;
    g.prof_time = -100;
  }
  if (!j->err.empty()) {
    games[(size_t)j->items[j->procs.size()].gi].play_msg = j->err;
    games[(size_t)j->items[0].gi].play_msg = j->err;  // no grupo, o motivo aparece no jogo em que se clicou
  }
  if (!j->note.empty() && !j->procs.empty()) toast(j->note, 9.0);  // só depois de a janela abrir: o aviso diz que ela abriu sem o cartucho
  awaited.insert(awaited.end(), j->procs.begin(), j->procs.end());
  if (changed) changed();
}

// O launcher só se minimiza com a janela do jogo já na tela: antes disso o Windows passaria a vez ao programa que estava atrás dele, e o jogo abriria por baixo.
void App::tick_window() {
  if (awaited.empty() || !front_fn(awaited.data(), (int)awaited.size())) return;
  awaited.clear();
  if (minimize_on_play && window_hook) { window_hook(true); minimized = true; }
}

// um processo de jogo acabou
void App::end_proc(PknProc *p) {
  awaited.erase(std::remove(awaited.begin(), awaited.end(), p), awaited.end());
  pkn_proc_close(p);
}

void App::restore_window() {
  if (running() || !minimized) return;
  minimized = false;
  if (minimize_on_play && window_hook) window_hook(false);
}

void App::tick_proc(Game &g) {
  int code = 0;
  if (pkn_proc_wait(g.proc, 0, &code) != 1) return;
  if (now - g.proc_start < 3.0 && code != 0) g.play_msg = T("O jogo fechou com erro (código ", "The game closed with an error (code ") + std::to_string(code) + ").";
  end_proc(g.proc);
  g.proc = nullptr;
  g.prof_time = -100;
  restore_window();
  if (changed) changed();
}

bool App::running() const {
  for (const auto &o : games)
    if (o.proc || !o.extras.empty()) return true;
  return false;
}

void App::explore(int gi) {
  Game &g = games[(size_t)gi];
  const std::string &dir = g.built ? g.built_data_dir : g.data_dir;
  if (dir.empty()) return;
  pkn_mkdir_p(dir.c_str());
  if (!open_folder(dir)) toast(T("Não foi possível abrir o gerenciador de arquivos. A pasta é: ", "Could not open the file manager. The folder is: ") + dir, 8.0);
}

void App::open_game_folder(int gi) {
  Game &g = games[(size_t)gi];
  std::string dir = g.built ? path_dir(g.built_exe) : g.game_dir;
  if (dir.empty()) return;
  pkn_mkdir_p(dir.c_str());
  if (!open_folder(dir)) toast(T("Não foi possível abrir o gerenciador de arquivos. A pasta é: ", "Could not open the file manager. The folder is: ") + dir, 8.0);
}

static std::string norm_dir(std::string p) {
  for (auto &c : p) if (c == '\\') c = '/';
  while (p.size() > 1 && p.back() == '/') p.pop_back();
#ifdef _WIN32
  for (auto &c : p) c = (char)tolower((unsigned char)c);  // o Windows não diferencia maiúsculas
#endif
  return p;
}

bool App::game_folder_separate(int gi) const {
  const Game &g = games[(size_t)gi];
  std::string exe_dir = g.built ? path_dir(g.built_exe) : g.game_dir;
  const std::string &data = g.built ? g.built_data_dir : g.data_dir;
  return !exe_dir.empty() && norm_dir(exe_dir) != norm_dir(data);
}

void App::remove_build(int gi, bool also_saves) {
  Game &g = games[(size_t)gi];
  if (!g.built || g.build == Build::Building || g.opening) return;
  refresh_profiles(g);
  for (int p = 0; p < 4; p++)
    if (g.prof[p].open) { toast(T("O jogo está aberto (perfil ", "The game is open (profile ") + std::to_string(p + 1) + T("). Feche-o para remover.", "). Close it to remove.")); return; }
  if (pkn_remove(g.built_exe.c_str()) != 0) {
    uint64_t sz;
    if (pkn_file_size(g.built_exe.c_str(), &sz) == 0) { toast(T("Não foi possível remover ", "Could not remove ") + g.built_exe + T(". O jogo está aberto?", ". Is the game open?")); return; }
  }
  if (!g.lnk_desk.empty()) pkn_shortcut_remove(g.lnk_desk.c_str());
  if (!g.lnk_menu.empty()) pkn_shortcut_remove(g.lnk_menu.c_str());
  if (!g.lnk_game.empty()) pkn_shortcut_remove(g.lnk_game.c_str());
  // a ROM que builds de antes extraíram (com o nome do jogo e o marcador .rom-id; o nome mais antigo, rom-<id>): o motor novo já a apaga sozinho, e aqui se limpa o que sobrou das pastas
  char b[2048];
  std::string rdir = g.built_rom_dir;
  if (rdir.empty()) {
    rdir = g.built_data_dir;
    if (pkn_path_default_data_dir(g.g->dir, b, sizeof b) == 0 && g.built_data_dir == b && pkn_path_default_rom_dir(g.g->dir, b, sizeof b) == 0) rdir = b;
  }
  if (!rdir.empty()) {
    pkn_remove(path_join(rdir, clean_name(g.g->name) + "." + g.g->rom_ext).c_str());
    pkn_remove(path_join(rdir, ".rom-id").c_str());
    if (!g.built_rom_id.empty()) pkn_remove(path_join(rdir, "rom-" + g.built_rom_id + "." + g.g->rom_ext).c_str());
  }
  if (also_saves && !g.built_saves_dir.empty()) {
    for (int p = 1; p <= 4; p++) {
      pkn_profile_save_path(g.built_saves_dir.c_str(), g.g->id, p, b, sizeof b);
      pkn_remove(b);
      pkn_remove((std::string(b) + ".lock").c_str());
    }
    pkn_remove(path_join(g.built_data_dir, "settings.cfg").c_str());
  }
  // as pastas só se estiverem vazias (nunca apaga o que o usuário pôs lá)
  if (g.built_rom_dir.size() && g.built_rom_dir != g.built_data_dir) pkn_rmdir(g.built_rom_dir.c_str());
  if (g.built_saves_dir != g.built_data_dir) pkn_rmdir(g.built_saves_dir.c_str());
  pkn_rmdir(path_dir(g.built_exe).c_str());
  g.built = false;
  g.built_exe.clear(); g.built_motor.clear(); g.built_rom_sha1.clear(); g.built_rom_id.clear(); g.built_data_dir.clear(); g.built_saves_dir.clear(); g.built_rom_dir.clear();
  g.lnk_desk.clear(); g.lnk_menu.clear(); g.lnk_game.clear();
  g.built_at = 0;
  g.build = Build::None;
  g.err.clear();
  recompute(g);
  refresh_profiles(g);
  save_state();
  toast(also_saves ? T("Build removida, com os saves e as configurações. A ROM original foi mantida.", "Build removed, with the saves and settings. The original ROM was kept.") : T("Build removida. A ROM original e os saves foram mantidos.", "Build removed. The original ROM and the saves were kept."));
}

void App::poll(double t) {
  now = t;
  if (open_job && open_job->done) apply_open();
  tick_window();
  for (auto &g : games) {
    if (g.val && g.val->done) apply_val(g);
    if (g.job && g.job->done) apply_build(g);
    if (g.proc) tick_proc(g);
    for (size_t i = 0; i < g.extras.size();) {  // as janelas anteriores do mesmo jogo
      int code = 0;
      if (pkn_proc_wait(g.extras[i], 0, &code) == 1) {
        end_proc(g.extras[i]);
        g.extras.erase(g.extras.begin() + (long)i);
        g.prof_time = -100;
        restore_window();
        if (changed) changed();
      } else i++;
    }
    if ((g.built || g.idx == selected) && !g.g->soon && t - g.prof_time > 1.5) {  // os perfis abertos e os saves novos aparecem sem o usuário fazer nada
      refresh_profiles(g);
      g.prof_time = t;
    }
  }
  if (selected >= 0 && selected < (int)games.size()) refresh_pathcheck(games[(size_t)selected], t);
  pkn_reap();
  if (!toast_text.empty() && t > toast_until) toast_text.clear();
}

const char *App::status_chip(const Game &g, int *kind) const {
  *kind = 0;
  if (g.g->soon) return T("Em breve", "Coming soon");
  if (g.build == Build::Building) { *kind = 4; return T("Construindo…", "Building…"); }
  if (g.build == Build::Ready) { *kind = 1; return T("Pronto para jogar", "Ready to play"); }
  if (g.build == Build::Outdated) { *kind = 2; return T("Build desatualizada", "Build out of date"); }
  if (g.build == Build::Error) { *kind = 3; return T("Erro na build", "Build error"); }
  if (!g.has_rom) return T("Falta escolher a ROM", "Choose a ROM");
  if (g.val) { *kind = 4; return T("Conferindo a ROM…", "Checking the ROM…"); }
  if (g.rom.verdict == PKN_ROM_VERIFIED) { *kind = 1; return T("ROM verificada", "Verified ROM"); }
  if (g.rom.verdict == PKN_ROM_RECOGNIZED) { *kind = 2; return T("ROM reconhecida", "Recognized ROM"); }
  *kind = 3;
  return T("ROM bloqueada", "ROM blocked");
}
