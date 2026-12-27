#include "transfer.hpp"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "lang.hpp"
#include "types.hpp"

int TrSide::count(int b) const {
  int n = 0;
  for (int i = 0; i < slots; i++) { size_t p = (size_t)(b * PKN_BOX_SLOTS + i); if (p < cells.size() && cells[p].st) n++; }
  return n;
}

Transfer::~Transfer() {
  if (th.joinable()) th.join();  // nunca larga uma gravação no meio
  close(FROM);
  close(TO);
  for (auto &w : work) pkn_side_close(&w);
}

static bool save_changed(const PknProfileInfo &a, const PknProfileInfo &b) { return a.exists != b.exists || a.size != b.size || a.mtime != b.mtime; }

std::vector<int> Transfer::choices(int k) const {
  std::vector<int> v;
  PknGroup from = side[FROM].gi >= 0 ? pkn_group_of_game(app.games[(size_t)side[FROM].gi].g->id) : PKN_G_NONE;
  for (auto &g : app.games) {
    PknGroup me = pkn_group_of_game(g.g->id);
    if (g.built && me != PKN_G_NONE && (k == FROM || (from != PKN_G_NONE && pkn_route(from, me)))) v.push_back(g.idx);  // de qualquer um se sai: há sempre os da mesma geração
  }
  return v;
}

void Transfer::close(int k) {
  TrSide &s = side[k];
  if (s.loaded) pkn_side_close(&s.s);
  s.loaded = false;
  s.cells.clear();
  s.names.clear();
  s.nboxes = 0;
  staged.clear();
  if (k == FROM) sel.clear();
  if (focus_side == k || focus_side == TO) focus_side = focus_pos = -1;
}

void Transfer::remember() {
  for (int k = 0; k < 2; k++) {
    app.tr_game[k] = side[k].gi >= 0 ? app.games[(size_t)side[k].gi].g->key : "";
    app.tr_profile[k] = side[k].profile;
  }
  app.save_state();
}

// o mesmo jogo pode estar dos dois lados, em perfis diferentes
bool Transfer::taken(int k, int p) const { return side[k].gi >= 0 && side[k].gi == side[1 - k].gi && side[1 - k].profile == p; }

void Transfer::set_game(int k, int gi) {
  if (busy() || (side[k].gi == gi && side[k].rom)) return;
  close(k);
  if (k == FROM && gi >= 0 && side[TO].gi == gi) {  // o jogo que estava no destino virou a origem: o destino é escolhido de novo (poll)
    close(TO);
    side[TO].gi = -1;
    side[TO].rom.reset();
  }

  TrSide &s = side[k];
  s.gi = gi;
  s.box = 0;
  s.rom.reset();
  if (gi < 0) return;
  const Game &g = app.games[(size_t)gi];
  // o perfil: o escolhido no jogo; se ele não tem save ou já está do outro lado, o primeiro que servir
  s.profile = g.profile;
  if (!g.prof[s.profile - 1].exists || taken(k, s.profile)) {
    if (taken(k, s.profile)) s.profile = s.profile == 1 ? 2 : 1;
    for (int p = 4; p >= 1; p--) if (g.prof[p - 1].exists && !taken(k, p)) s.profile = p;
  }
  for (auto &r : roms) if (r->exe == g.built_exe && !(r->done && !r->ok)) s.rom = r;
  if (!s.rom) {
    auto r = std::make_shared<TrRom>();
    r->exe = g.built_exe;
    std::thread([r] {
      char e[400] = "";
      if (PknRom *rom = pkn_rom_open(r->exe.c_str(), e, sizeof e)) {
        r->ok = pkn_tables_load(rom, &r->tab, e, sizeof e) == 0 && pkn_view_load(rom, &r->tab, &r->view, e, sizeof e) == 0;
        r->has_front = r->ok && pkn_front_load(rom, &r->front) == 0;
        pkn_rom_close(rom);
      }
      r->err = e;
      r->done = true;
    }).detach();
    roms.erase(std::remove_if(roms.begin(), roms.end(), [&](auto &x) { return x->exe == r->exe; }), roms.end());
    roms.push_back(r);
    s.rom = r;
  }
  if (!first) remember();
}

void Transfer::set_profile(int k, int p) {
  if (busy() || p < 1 || p > 4 || side[k].profile == p || taken(k, p)) return;
  close(k);
  side[k].profile = p;
  side[k].box = 0;
  remember();
}

void Transfer::set_box(int k, int b) {
  int n = side[k].nboxes;
  if (n > 0) side[k].box = ((b % n) + n) % n;
}

bool Transfer::loading() const {
  for (auto &s : side) if (s.gi >= 0 && !s.loaded && s.rom && !(s.rom->done && !s.rom->ok)) return true;
  return false;
}

void Transfer::open(int k) {
  TrSide &s = side[k];
  const Game &g = app.games[(size_t)s.gi];
  char p[2048];
  pkn_profile_save_path(g.built_saves_dir.c_str(), g.g->id, s.profile, p, sizeof p);
  s.seen = g.prof[s.profile - 1];
  pkn_side_open(&s.s, p, &s.rom->tab);
  s.loaded = true;
  if (s.s.status == PKN_SV_OK) {
    s.nboxes = s.s.save.boxes;
    for (int b = 0; b < s.nboxes; b++) { char n[80]; pkn_save_box_name(&s.s.save, b, n, sizeof n); s.names.push_back(n); }
    if (s.box >= s.nboxes) s.box = 0;
  }
}

void Transfer::fill() {
  for (int k = 0; k < 2; k++) {
    TrSide &s = side[k];
    s.cells.clear();
    if (!ready(k)) continue;
    s.slots = s.s.save.slots;
    s.cells.resize((size_t)(s.nboxes * PKN_BOX_SLOTS));
    for (size_t i = 0; i < s.cells.size(); i++) {
      uint8_t u[PKN_MON67];
      if ((int)i % PKN_BOX_SLOTS >= s.slots) { s.cells[i].st = -2; continue; }
      const uint8_t *e = pkn_save_slot(&s.s.save, (int)i / PKN_BOX_SLOTS, (int)i % PKN_BOX_SLOTS);
      TrCell &c = s.cells[i];
      c.st = !e ? -1 : pkn_mon_open(s.s.save.group, e, u);
      if (c.st == 1) pkn_mon_info(u, s.s.tab, &c.m);
      if (k == FROM && c.st == -1) c.why = PKN_WHY_BAD;
    }
  }
  if (ready(FROM) && ready(TO))
    for (size_t i = 0; i < side[FROM].cells.size(); i++) {
      TrCell &c = side[FROM].cells[i];
      if (c.st != 1) continue;
      c.why = pkn_transfer_check(&side[FROM].s, &side[TO].s, (int)i / PKN_BOX_SLOTS, (int)i % PKN_BOX_SLOTS);
      if (c.why == PKN_WHY_NO_DEX || c.why == PKN_WHY_NO_NATIONAL) c.why = PKN_WHY_OK;
    }
}

void Transfer::poll() {
  if (busy()) {
    if (!th_done) return;
    th.join();
    for (int k = 0; k < 2; k++) {  // só aqui, na thread da tela, os saves dela passam a ser os gravados
      if (result == PKN_TR_OK) std::swap(side[k].s, work[k]);
      pkn_side_close(&work[k]);
    }
    if (result == PKN_TR_OK) {
      std::vector<int> onde;  // onde cada um está depois de gravado: na caixa em lista (Game Boy) os de baixo sobem
      for (auto &m : staged) {
        int p = m.to_box * PKN_BOX_SLOTS, q = p + m.to_slot;
        if (side[TO].slots < PKN_BOX_SLOTS) for (int i = q - 1, base = p; i >= base; i--) q -= !cell(TO, i)->st && staged_to(i) < 0;
        onde.push_back(q);
      }
      fill();
      went.clear();
      for (int p : onde) if (const TrCell *c = cell(TO, p)) went.push_back(c->m);
      staged.clear();
      sel.clear();
      focus_side = focus_pos = -1;
      phase = Phase::Done;
    } else {
      error = pkn_transfer_text(result);
      if (result == PKN_TR_REFUSED && detail.why) error += std::string(" ") + pkn_why_text(detail.why);
      if (result == PKN_TR_DAMAGED) { std::string p = detail.backup_to; error += " " + p.substr(p.find_last_of("/\\") + 1); }
      if (result == PKN_TR_DUPLICATED || result == PKN_TR_CHANGED || result == PKN_TR_DAMAGED) { close(FROM); close(TO); }  // os dois saves mudaram: relê tudo do disco
      phase = Phase::Failed;
    }
    for (int k = 0; k < 2; k++) if (side[k].gi >= 0) {  // o save novo é o nosso: não conta como mudança de fora
      Game &g = app.games[(size_t)side[k].gi];
      pkn_profile_info(g.built_saves_dir.c_str(), g.g->id, side[k].profile, &g.prof[side[k].profile - 1]);
      if (result == PKN_TR_OK) side[k].seen = g.prof[side[k].profile - 1];
    }
    return;
  }
  for (int k = 0; k < 2; k++) {
    std::vector<int> v = choices(k);
    if (side[k].gi >= 0 && (std::find(v.begin(), v.end(), side[k].gi) == v.end() || !side[k].rom || side[k].rom->exe != app.games[(size_t)side[k].gi].built_exe)) {  // a build saiu ou foi refeita noutro lugar
      int gi = side[k].gi;
      close(k);
      side[k].gi = -1;
      side[k].rom.reset();
      if (std::find(v.begin(), v.end(), gi) != v.end()) set_game(k, gi);
    }
    if (side[k].gi < 0 && !v.empty()) {  // o da última vez; senão o primeiro com save
      int gi = first ? app.find(app.tr_game[k].c_str()) : -1;
      bool lembrado = std::find(v.begin(), v.end(), gi) != v.end();
      if (!lembrado) {
        gi = v[0];
        int melhor = 0;  // no destino, antes os de outra geração, depois os outros da mesma, e só então o próprio jogo da origem
        for (int x : v) {
          const Game &g = app.games[(size_t)x], *de = k == TO && side[FROM].gi >= 0 ? &app.games[(size_t)side[FROM].gi] : nullptr;
          bool salvo = std::any_of(g.prof, g.prof + 4, [](const PknProfileInfo &p) { return p.exists; });
          int nota = !salvo ? 0 : !de ? 1 : de->idx == x ? 1 : pkn_group_gen(pkn_group_of_game(de->g->id)) == pkn_group_gen(pkn_group_of_game(g.g->id)) ? 2 : 3;
          if (nota > melhor) { melhor = nota; gi = x; }
        }
      }
      int p = app.tr_profile[k];
      bool f = first;
      first = true;  // escolher sozinho não grava nada
      set_game(k, gi);
      first = f;
      if (lembrado && p >= 1 && p <= 4 && app.games[(size_t)gi].prof[p - 1].exists && !taken(k, p)) side[k].profile = p;
    }
  }
  first = false;
  bool mudou = false;
  for (int k = 0; k < 2; k++) {
    TrSide &s = side[k];
    if (s.gi < 0 || !s.rom || !s.rom->done || !s.rom->ok) continue;
    const PknProfileInfo &now = app.games[(size_t)s.gi].prof[s.profile - 1];
    if (s.loaded && save_changed(s.seen, now)) {
      uint8_t antes[32];
      memcpy(antes, s.s.hash, 32);
      PknSide n;
      pkn_side_open(&n, s.s.path, &s.rom->tab);
      bool igual = ready(k) && n.status == PKN_SV_OK && !memcmp(antes, n.hash, 32);
      pkn_side_close(&n);
      s.seen = now;
      if (igual) continue;
      bool havia = !staged.empty();
      int box = s.box;
      close(k);
      s.box = box;
      if (havia) app.toast(T("O save mudou fora daqui: reli as caixas e desfiz as escolhas.", "The save changed outside this screen: the boxes were read again and your choices were undone."));
    }
    if (!s.loaded) { open(k); mudou = true; }
  }
  if (mudou) fill();
}

std::string Transfer::note(int k, int *kind) const {
  const TrSide &s = side[k];
  *kind = 0;
  if (s.gi < 0) {
    if (k == FROM) return T("Crie na aba Jogos a build de um jogo.", "Create the build of a game in the Games tab.");
    return T("Escolha antes o jogo da esquerda.", "Choose the game on the left first.");
  }
  if (s.rom && s.rom->done && !s.rom->ok) { *kind = 3; return s.rom->err; }
  if (!s.loaded) return T("Lendo o jogo…", "Reading the game…");
  switch (s.s.status) {
    case PKN_SV_OK: break;
    case PKN_SV_NONE:
    case PKN_SV_EMPTY: return T("Este perfil ainda não tem um jogo salvo.", "This profile has no saved game yet.");
    case PKN_SV_DAMAGED: *kind = 3; return T("O save deste perfil está danificado ou não é deste jogo.", "This profile's save is damaged or is not from this game.");
    case PKN_SV_IO: *kind = 3; return T("Não consegui ler o save deste perfil.", "Could not read this profile's save.");
  }
  *kind = 2;
  if (app.games[(size_t)s.gi].prof[s.profile - 1].open) return T("Este perfil está aberto. Feche o jogo para transferir.", "This profile is open. Close the game to transfer.");
  if (k == TO && ready(FROM)) if (PknWhy w = pkn_transfer_ready(&side[FROM].s, &s.s)) return pkn_why_text(w);
  *kind = 0;
  return "";
}

const TrCell *Transfer::cell(int k, int pos) const { return pos >= 0 && pos < (int)side[k].cells.size() && side[k].cells[(size_t)pos].st != -2 ? &side[k].cells[(size_t)pos] : nullptr; }
int Transfer::staged_from(int pos) const { for (size_t i = 0; i < staged.size(); i++) if (staged[i].from_box * PKN_BOX_SLOTS + staged[i].from_slot == pos) return (int)i; return -1; }
int Transfer::staged_to(int pos) const { for (size_t i = 0; i < staged.size(); i++) if (staged[i].to_box * PKN_BOX_SLOTS + staged[i].to_slot == pos) return (int)i; return -1; }
bool Transfer::can_go(int pos) const {
  const TrCell *c = cell(FROM, pos);
  return c && c->st == 1 && c->why == PKN_WHY_OK && staged_from(pos) < 0 && ready(TO) && pkn_transfer_ready(&side[FROM].s, &side[TO].s) == PKN_WHY_OK;
}
bool Transfer::chosen(int pos) const { return std::find(sel.begin(), sel.end(), pos) != sel.end(); }

void Transfer::click(int k, int pos, bool add) {
  if (busy() || !cell(k, pos)) return;
  int dummy;
  if (k == TO && !info(k, pos, &dummy)) {
    if (!sel.empty()) stage(std::vector<int>(sel), pos);
    return;
  }
  if (!info(k, pos, &dummy) && cell(k, pos)->st == 0) return;
  focus_side = k;
  focus_pos = pos;
  if (k != FROM) return;
  if (!add) sel.clear();
  if (can_go(pos)) {
    auto it = std::find(sel.begin(), sel.end(), pos);
    if (it != sel.end()) sel.erase(it);
    else sel.push_back(pos);
  }
}

void Transfer::choose_box() {
  std::vector<int> v;
  for (int i = 0; i < PKN_BOX_SLOTS; i++) if (can_go(side[FROM].box * PKN_BOX_SLOTS + i)) v.push_back(side[FROM].box * PKN_BOX_SLOTS + i);
  bool todos = true;
  for (int p : v) todos &= chosen(p);
  for (int p : v) {
    auto it = std::find(sel.begin(), sel.end(), p);
    if (todos && it != sel.end()) sel.erase(it);
    else if (!todos && it == sel.end()) sel.push_back(p);
  }
}

int Transfer::stage(const std::vector<int> &from, int to_pos) {
  if (busy() || !ready(FROM) || !ready(TO)) return 0;
  int total = (int)side[TO].cells.size(), ok = 0, p = std::max(0, to_pos), last = -1;
  for (int f : from) {
    if (!can_go(f)) continue;
    int q = -1;
    for (int i = 0; i < total && q < 0; i++) { int t = (p + i) % total; if (!side[TO].cells[(size_t)t].st && staged_to(t) < 0) q = t; }
    if (q < 0) { app.toast(T("Não há mais vagas livres no jogo de destino.", "There are no free slots left in the destination game.")); break; }
    staged.push_back({f / PKN_BOX_SLOTS, f % PKN_BOX_SLOTS, q / PKN_BOX_SLOTS, q % PKN_BOX_SLOTS});
    int bad;
    PknWhy w = pkn_transfer_check_all(&side[FROM].s, &side[TO].s, staged.data(), (int)staged.size(), &bad);
    if (w) {  // só a mochila cheia depende dos outros que já vão
      staged.pop_back();
      focus_side = FROM;
      focus_pos = f;
      app.toast(pkn_why_text(w), 6);
      continue;
    }
    ok++;
    last = p = q;
    sel.erase(std::remove(sel.begin(), sel.end(), f), sel.end());
  }
  if (ok) {
    focus_side = TO;
    focus_pos = last;
    if (last / PKN_BOX_SLOTS != side[TO].box) {
      side[TO].box = last / PKN_BOX_SLOTS;
      app.toast(T("A caixa encheu: continuei na caixa ", "The box is full: continued in box ") + std::to_string(side[TO].box + 1) + ".");
    }
  }
  return ok;
}

void Transfer::move_staged(int i, int to_pos) {
  if (busy() || i < 0 || i >= (int)staged.size() || !cell(TO, to_pos) || cell(TO, to_pos)->st) return;
  int o = staged_to(to_pos);
  if (o >= 0) { std::swap(staged[(size_t)o].to_box, staged[(size_t)i].to_box); std::swap(staged[(size_t)o].to_slot, staged[(size_t)i].to_slot); }
  else { staged[(size_t)i].to_box = to_pos / PKN_BOX_SLOTS; staged[(size_t)i].to_slot = to_pos % PKN_BOX_SLOTS; }
  focus_side = TO;
  focus_pos = to_pos;
}
void Transfer::unstage(int i) {
  if (busy() || i < 0 || i >= (int)staged.size()) return;
  focus_side = FROM;
  focus_pos = staged[(size_t)i].from_box * PKN_BOX_SLOTS + staged[(size_t)i].from_slot;
  staged.erase(staged.begin() + i);
}
void Transfer::unstage_all() {
  if (busy()) return;
  staged.clear();
  if (focus_side == TO) focus_side = focus_pos = -1;
}

const PknMonInfo *Transfer::info(int k, int pos, int *from_side) const {
  *from_side = k;
  const TrCell *c = cell(k, pos);
  if (c && c->st == 1) return &c->m;
  int i = k == TO ? staged_to(pos) : -1;
  if (i < 0) return nullptr;
  *from_side = FROM;
  c = cell(FROM, staged[(size_t)i].from_box * PKN_BOX_SLOTS + staged[(size_t)i].from_slot);
  return c ? &c->m : nullptr;
}

const char *Transfer::text(int k, int kind, int i) const { return side[k].rom && side[k].rom->ok ? pkn_view_text(&side[k].rom->view, kind, i) : ""; }

static std::string fmt(const char *f, ...) {
  char b[600];
  va_list v;
  va_start(v, f);
  vsnprintf(b, sizeof b, f, v);
  va_end(v);
  return b;
}
const char *Transfer::species(int k, const PknMonInfo &m) const { return m.egg ? T("Ovo", "Egg") : text(k, PKN_TXT_SPECIES, m.species); }

const char *Transfer::region(int r) {
  static const char *const N[] = {"", "Kanto", "Johto", "Hoenn", "Sinnoh", "Unova", "Kalos", "Alola"};
  return r > 0 && r < (int)(sizeof N / sizeof *N) ? N[r] : "";
}

std::string Transfer::met_place(int k, const PknMonInfo &m) const {
  char n[64];
  if (m.met == PKN_MET_NONE) return T("Sem registro", "Not recorded");
  if (m.met == PKN_MET_GIFT) return T("Presente", "Gift");
  if (m.met == PKN_MET_TRADE) return T("Troca dentro do jogo", "In-game trade");
  if (m.met == PKN_MET_EVENT) return T("Evento", "Event");
  if (m.met == PKN_MET_PLACE && side[k].rom && side[k].rom->ok && !pkn_view_place(&side[k].rom->view, m.place, n, sizeof n)) return n;
  const char *r = region(pkn_region(m.origin));  // o número é da tabela de outro jogo: a ROM só saberia dizer a região
  return *r ? fmt(T("Região de %s", "%s region"), r) : T("Lugar distante", "A distant land");
}

std::string Transfer::met_detail(const PknMonInfo &m) {
  std::string s;
  auto mais = [&](const std::string &x) { s += (s.empty() ? "" : "\xC2\xA0· ") + x; };  // o espaço que não quebra deixa o ponto no fim da linha, e não no começo da outra
  if (m.met == PKN_MET_NONE) return s;
  if (m.met == PKN_MET_REGION && m.place == 55) mais("Pal Park");
  if (m.met == PKN_MET_REGION && m.place >= 30001 && m.origin && m.origin < 16) mais("Poké Transfer");
  if (m.met_level && !m.hatched) mais(fmt(T("Nível %d", "Level %d"), m.met_level));
  if (m.met_date[0]) {
    static const char *const MES[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int *d = m.met_date;
    mais(g_lang == Lang::En ? fmt("%s %d, %d", MES[d[1] - 1], d[0], d[2]) : fmt("%02d/%02d/%d", d[0], d[1], d[2]));
  }
  return s;
}

std::string Transfer::hatch_steps(const PknMonInfo &m) {
  int n = m.hatch * 256;  // a volta tem de 255 a 257 passos, conforme o jogo
  if (!n) return T("Quase chocando", "About to hatch");
  n = (n + 50) / 100 * 100;
  std::string s = std::to_string(n);
  if (n > 999) s.insert(s.size() - 3, g_lang == Lang::En ? "," : ".");
  return fmt(T("Uns %s passos", "About %s steps"), s.c_str());
}

const char *Transfer::stat(int i, bool gen1) {
  switch (i) {
    case 0: return "HP";
    case 1: return T("Ataque", "Attack");
    case 2: return T("Defesa", "Defense");
    case 3: return T("Velocidade", "Speed");
    case 4: return gen1 ? T("Especial", "Special") : T("Atq. Esp.", "Sp. Atk");
    default: return T("Def. Esp.", "Sp. Def");
  }
}

static std::string junta(const std::vector<std::string> &v) {  // "a, b e c"
  std::string s;
  for (size_t i = 0; i < v.size(); i++) s += (!i ? "" : i + 1 < v.size() ? ", " : T(" e ", " and ")) + v[i];
  return s;
}
static bool mesmas_letras(const char *a, const char *b) {  // "EXP.SHARE" e "EXP. SHARE"
  auto anda = [](const char *&p) { while (*p == ' ' || *p == '.') p++; };
  for (anda(a), anda(b); *a && *a == *b; anda(a), anda(b)) a++, b++;
  return *a == *b;
}
static bool so_maiusculas(const char *a, const char *b) {  // "METAPOD" e "Metapod": o mesmo nome, e só o primeiro todo em maiúsculas
  bool difere = false;
  for (; *a && *b; a++, b++) {
    if (*a == *b) continue;
    if (*b < 'a' || *b > 'z' || *a != *b - 'a' + 'A') return false;
    difere = true;
  }
  return difere && *a == *b;
}
static std::string tipos(const PknMonInfo &m) { return m.types[0] == m.types[1] ? type_name(m.types[0]) : std::string(type_name(m.types[0])) + "/" + type_name(m.types[1]); }

std::vector<std::string> Transfer::changes(int pos) const {
  std::vector<std::string> v, w;
  PknMonInfo a, b;
  if (!ready(FROM) || !ready(TO) || pkn_transfer_preview(&side[FROM].s, &side[TO].s, pos / PKN_BOX_SLOTS, pos % PKN_BOX_SLOTS, &a, &b)) return v;
  int gf = pkn_group_gen(side[FROM].s.tab->group), gt = pkn_group_gen(side[TO].s.tab->group);
  bool vc = gf < 3 && gt == 7;
  const char *de = app.games[(size_t)side[FROM].gi].short_name.c_str(), *para = app.games[(size_t)side[TO].gi].short_name.c_str();
  // quem ele é
  if (a.species != b.species) v.push_back(fmt(T("Evolui com a troca: chega como %s.", "Evolves when traded: arrives as %s."), species(TO, b)));
  else if (!a.egg && !a.nicknamed && so_maiusculas(a.name, b.name) && strcmp(a.name, species(FROM, a)))  // veio de um jogo anterior ao de origem: o cartão mostra "Metapod", mas o jogo o chama de METAPOD
    v.push_back(fmt(T("O nome dele está gravado em maiúsculas (%s), como nos jogos mais antigos, e passa a ser %s.", "Its name is stored in capitals (%s), as in the older games, and becomes %s."), a.name, b.name));
  else if (!a.egg && !a.nicknamed && strcmp(a.name, b.name)) v.push_back(fmt(T("O nome passa de %s para %s.", "Its name goes from %s to %s."), a.name, b.name));
  if (a.form != b.form) v.push_back(gf == gt ? T("A forma passa a ser a deste jogo.", "Its form becomes the one in this game.") : T("Volta à forma normal, porque o item não vai junto.", "Returns to its normal form, because the item doesn't go along."));
  if (!a.egg && a.species == b.species && a.form == b.form && (a.types[0] != b.types[0] || a.types[1] != b.types[1])) v.push_back(fmt(T("Neste jogo o tipo dele é %s, em vez de %s.", "In this game its type is %s instead of %s."), tipos(b).c_str(), tipos(a).c_str()));
  // o item
  const char *ia = text(FROM, PKN_TXT_ITEM, a.item), *ib = text(TO, PKN_TXT_ITEM, b.item);
  if (gt == 1 && a.item) v.push_back(fmt(T("O item %s vai escondido, porque este jogo não tem itens nos Pokémon, e reaparece se ele voltar.", "The item %s goes hidden, because this game has no held items, and shows up again if it comes back."), ia));
  else if (gf == 1 && b.item) v.push_back(fmt(T("Chega segurando %s.", "Arrives holding %s."), ib));
  else if (a.item && !b.item) v.push_back(fmt(gf == 2 ? T("O item %s volta para a mochila do %s, ou para o PC, se ela estiver cheia.", "The item %s goes back to the Bag in %s, or to the PC if it's full.") : T("O item %s volta para a mochila do %s.", "The item %s goes back to the Bag in %s."), ia, de));
  else if (gf == 2 && gt == 3 && a.item && !mesmas_letras(ia, ib)) v.push_back(fmt(T("O item %s vai junto e vira %s.", "The item %s goes along and becomes %s."), ia, ib));
  else if (a.item && b.item && (gf > 2 || gt > 2)) v.push_back(fmt(T("O item %s vai junto.", "The item %s goes along."), ib));
  // natureza, habilidade, IVs, EVs e stats
  if (a.nature < 0 && b.nature >= 0) v.push_back(fmt(T("Ganha a natureza %s, que sai da experiência dele, e a habilidade %s.", "Gets the %s nature, which comes from its experience, and the %s Ability."), text(TO, PKN_TXT_NATURE, b.nature), text(TO, PKN_TXT_ABILITY, b.ability)));
  else if (b.ability >= 0 && a.ability != b.ability) v.push_back(fmt(T("A habilidade passa a ser %s.", "The Ability becomes %s."), text(TO, PKN_TXT_ABILITY, b.ability)));
  if (vc) {
    for (int i : {0, 1, 2, 4, 5, 3}) w.push_back(fmt("%s %d", stat(i, false), b.iv[i]));
    v.push_back(fmt(T("Os DVs viram IVs novos, %d deles em 31: %s.", "Its DVs become new IVs, %d of them at 31: %s."), a.species == 151 || a.species == 251 ? 5 : 3, junta(w).c_str()));
    if (std::any_of(a.ev, a.ev + 6, [](int e) { return e > 0; })) v.push_back(T("Os EVs voltam a zero.", "Its EVs go back to zero."));
  } else if (gf == 2 && gt == 3) {
    for (int i : {0, 1, 2, 4, 5, 3}) w.push_back(fmt("%s %d", stat(i, false), b.iv[i]));
    v.push_back(fmt(T("Os DVs viram IVs, o dobro mais 1: %s.", "Its DVs become IVs, doubled plus 1: %s."), junta(w).c_str()));
    if (std::any_of(a.ev, a.ev + 6, [](int e) { return e > 0; })) v.push_back(T("Os EVs voltam a zero.", "Its EVs go back to zero."));
  } else if (gf > 2) {
    w.clear();
    for (int i : {0, 1, 2, 4, 5, 3}) if (a.ev[i] != b.ev[i]) w.push_back(fmt(T("%s de %d para %d", "%s from %d to %d"), stat(i, false), a.ev[i], b.ev[i]));
    if (!w.empty()) v.push_back(fmt(T("Os EVs são cortados no limite deste jogo: %s.", "Its EVs are capped at this game's limit: %s."), junta(w).c_str()));
  }
  w.clear();
  for (int i : {0, 1, 2, 4, 5, 3}) if (!a.egg && a.stats[i] != b.stats[i] && !(gt == 1 && i == 5)) w.push_back(fmt(T("%s de %d para %d", "%s from %d to %d"), stat(i, gt == 1), a.stats[i], b.stats[i]));
  if (!w.empty()) v.push_back(fmt(T("Os stats mudam: %s.", "Its stats change: %s."), junta(w).c_str()));
  // golpes
  w.clear();
  bool cheios = false;
  for (int i = 0, k = 0; i < 4; i++) {
    if (!a.moves[i]) continue;
    while (k < 4 && b.moves[k] != a.moves[i]) k++;
    if (k == 4) break;
    if (b.pp[k] != a.pp[i]) cheios = true;
    if (a.move_type[i] != b.move_type[k]) w.push_back(fmt(T("%s (%s)", "%s (%s)"), text(TO, PKN_TXT_MOVE, b.moves[k]), type_name(b.move_type[k])));
  }
  if (!w.empty()) v.push_back(fmt(w.size() == 1 ? T("Neste jogo este golpe é de outro tipo: %s.", "In this game this move has another type: %s.") : T("Neste jogo estes golpes são de outro tipo: %s.", "In this game these moves have another type: %s."), junta(w).c_str()));
  if (cheios) v.push_back(T("Os PP dos golpes voltam cheios.", "Its moves' PP are refilled."));
  // o resto do resumo
  if (a.exp != b.exp) v.push_back(fmt(T("A experiência volta ao começo do nível: de %u para %u.", "Its experience goes back to the start of the level: from %u to %u."), (unsigned)a.exp, (unsigned)b.exp));
  if (!a.egg) {
    if (b.friendship < 0 && a.friendship >= 0) v.push_back(T("A amizade se perde, porque este jogo não a guarda.", "Its friendship is lost, because this game doesn't keep it."));
    else if (a.friendship < 0) v.push_back(fmt(T("A amizade começa em %d.", "Its friendship starts at %d."), b.friendship));
    else if (a.friendship != b.friendship) v.push_back(fmt(T("A amizade recomeça: de %d para %d.", "Its friendship starts over: from %d to %d."), a.friendship, b.friendship));
  }
  if (a.pokerus && !b.pokerus) v.push_back(T("O Pokérus não vai junto.", "Its Pokérus doesn't go along."));
  if (b.memories) v.push_back(T("As fitas de concurso e da Battle Tower viram uma fita de cada, com a contagem.", "Its contest and Battle Tower ribbons become one of each, with a count."));
  if (gf == 3 && gt == 4) v.push_back(fmt(T("O lugar do encontro passa a ser o Pal Park, com a data de hoje e o nível %d.", "Its met location becomes Pal Park, with today's date and level %d."), b.level));
  if (gf == 4 && gt == 5) v.push_back(fmt(T("O lugar do encontro passa a ser o Poké Transfer, com a data de hoje e o nível %d.", "Its met location becomes the Poké Transfer, with today's date and level %d."), b.level));
  if ((gf > 4 || gf == gt) && a.met == PKN_MET_PLACE && b.met == PKN_MET_REGION) v.push_back(fmt(T("O lugar do encontro passa a aparecer só como a região de %s.", "Its met location is shown only as the %s region."), region(pkn_region(a.origin))));
  if (gf < 3 && !vc && a.met && !b.met) v.push_back(T("O registro de onde ele foi capturado se perde.", "The record of where it was caught is lost."));
  if (gf == 2 && gt == 3) v.push_back(fmt(T("Chega numa Poké Ball, como Pokémon de troca, no nível %d.", "Arrives in a Poké Ball, as a traded Pokémon, at level %d."), b.level));
  if (vc) v.push_back(fmt(T("Chega numa Poké Ball, com o encontro na região de %s, na data de hoje e no nível %d.", "Arrives in a Poké Ball, met in the %s region, with today's date and level %d."), gf == 1 ? "Kanto" : "Johto", b.level));
  if (v.empty()) v.push_back(T("Nada: ele só passa para o outro jogo.", "Nothing: it just moves to the other game."));
  if (!pkn_route(side[TO].s.tab->group, side[FROM].s.tab->group)) v.push_back(fmt(T("É só de ida: do %s ele não volta para o %s.", "It's one way: from %s it can't go back to %s."), para, de));
  return v;
}

std::string Transfer::keeps(int pos) const {
  std::vector<std::string> w;
  PknMonInfo a, b;
  if (!ready(FROM) || !ready(TO) || pkn_transfer_preview(&side[FROM].s, &side[TO].s, pos / PKN_BOX_SLOTS, pos % PKN_BOX_SLOTS, &a, &b)) return "";
  auto se = [&](bool sim, const char *s) { if (sim) w.push_back(s); };
  bool gb = pkn_group_gen(side[TO].s.tab->group) < 3;
  if (!a.egg) {
    se(a.nicknamed && !strcmp(a.name, b.name), T("apelido", "nickname"));
    se(a.level == b.level, T("nível", "level"));
    se(a.exp == b.exp, T("experiência", "experience"));
    se(a.gender < 2 && a.gender == b.gender, T("gênero", "gender"));
    se(a.shiny && b.shiny, T("brilho", "shininess"));
  }
  se(a.nature >= 0 && a.nature == b.nature, T("natureza", "nature"));
  se(a.ability >= 0 && a.ability == b.ability, T("habilidade", "Ability"));
  int ma[4], mb[4];
  std::copy(a.moves, a.moves + 4, ma);
  std::copy(b.moves, b.moves + 4, mb);
  std::sort(ma, ma + 4);
  std::sort(mb, mb + 4);
  se(std::equal(ma, ma + 4, mb), T("golpes", "moves"));
  se(std::equal(a.iv, a.iv + 6, b.iv), gb ? "DVs" : "IVs");
  se(std::equal(a.ev, a.ev + 6, b.ev), "EVs");
  se(a.ball && a.ball == b.ball, T("Poké Ball", "Poké Ball"));
  se(!strcmp(a.ot, b.ot), T("treinador original", "original Trainer"));
  return w.empty() ? "" : T("Continuam iguais: ", "Stay the same: ") + junta(w) + ".";
}

std::vector<std::string> Transfer::items(bool back) const {
  std::vector<std::string> v;
  const PknRoute *r = ready(FROM) && ready(TO) ? pkn_route(side[FROM].s.tab->group, side[TO].s.tab->group) : nullptr;
  if (!r) return v;
  bool g7 = pkn_group_gen(side[FROM].s.tab->group) == 7;
  for (auto &m : staged)
    if (const TrCell *c = cell(FROM, m.from_box * PKN_BOX_SLOTS + m.from_slot)) if (c->m.item && (pkn_item_returns(r, c->m.item) || (g7 && pkn_is_z_crystal(c->m.item))) == back) v.push_back(text(FROM, PKN_TXT_ITEM, c->m.item));
  return v;
}
std::vector<std::string> Transfer::items_back() const { return items(true); }
std::vector<std::string> Transfer::items_kept() const { return items(false); }

bool Transfer::blocked() const {
  if (!ready(FROM) || !ready(TO)) return true;
  for (auto &s : side) if (app.games[(size_t)s.gi].prof[s.profile - 1].open) return true;
  return false;
}

void Transfer::start() {
  if (busy() || staged.empty() || !ready(FROM) || !ready(TO)) return;
  error.clear();
  for (int k = 0; k < 2; k++) {
    PknSave c;
    if (pkn_save_copy(&side[k].s.save, &c)) {  // sem memória: nada foi tocado
      for (auto &w : work) pkn_side_close(&w);
      error = pkn_transfer_text(PKN_TR_IO);
      phase = Phase::Failed;
      return;
    }
    work[k] = side[k].s;
    work[k].save = c;
  }
  phase = Phase::Running;
  th_done = false;
  th = std::thread([this, lista = staged] {
    result = pkn_transfer_commit(&work[FROM], &work[TO], lista.data(), (int)lista.size(), &detail, nullptr, nullptr);
    th_done = true;
  });
}
