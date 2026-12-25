#include "fronts.hpp"

#include <algorithm>
#include <cmath>

#include "textures.hpp"

static constexpr int KEEP = 600;         // quadros sem aparecer até um desenho poder ser esquecido
static constexpr size_t MANY = 400;      // só se esquece quando há mais do que isto (umas treze caixas)

Fronts::~Fronts() {
  { std::lock_guard<std::mutex> l(mu); stop = true; }
  cv.notify_all();
  for (auto &t : th) t.join();
  for (auto &kv : tex) SDL_DestroyTexture(kv.second.t);
}

void Fronts::work() {
  std::unique_lock<std::mutex> l(mu);
  for (;;) {
    auto best = img.end();  // o que apareceu por último: quem passa depressa pelas caixas não espera as que ficaram para trás
    for (auto it = img.begin(); it != img.end(); ++it) if (it->second.st == St::Wait && !it->second.taken && (best == img.end() || it->second.seen > best->second.seen)) best = it;
    if (stop) return;
    if (best == img.end()) { cv.wait(l); continue; }
    Img &i = best->second;  // enquanto está `taken` ninguém o apaga, e a referência continua valendo
    i.taken = true;
    std::shared_ptr<TrRom> rom = i.rom;
    PknMonInfo m = i.m;
    int size = i.size;
    l.unlock();
    PknImg g{};
    bool ok = pkn_front_draw(&rom->front, &rom->view, &m, size, &g) == 0 && g.w > 0 && g.h > 0;
    std::vector<uint8_t> px;
    if (ok) px.assign(g.px, g.px + (size_t)g.w * (size_t)g.h * 4);
    int w = g.w, h = g.h;
    pkn_img_free(&g);
    rom.reset();
    l.lock();
    i.w = w; i.h = h;
    i.px = std::move(px);
    i.rom.reset();
    i.st = ok ? St::Ready : St::None;
    i.taken = false;
  }
}

bool Fronts::busy() {
  std::lock_guard<std::mutex> l(mu);
  for (auto &kv : img) if (kv.second.st == St::Wait && (kv.second.taken || kv.second.seen >= now - 1)) return true;
  return false;
}

void Fronts::frame() {
  std::lock_guard<std::mutex> l(mu);
  now++;
  for (auto it = img.begin(); it != img.end();) {
    Img &i = it->second;
    bool waiting = i.st == St::Wait && !i.taken && i.seen < now - 30, old = img.size() > MANY && !i.taken && i.seen < now - KEEP;  // o pedido que saiu da vista antes de ser atendido também sai da fila
    if (waiting || old) it = img.erase(it); else ++it;
  }
  for (auto it = tex.begin(); it != tex.end();) {
    if (tex.size() > MANY && it->second.seen < now - KEEP) { SDL_DestroyTexture(it->second.t); it = tex.erase(it); } else ++it;
  }
}

Fronts::St Fronts::get(const std::shared_ptr<TrRom> &rom, const PknMonInfo &m, float bw, float bh, Tex *out) {
  if (!rom || !rom->ok || !rom->has_front || bw < 8 || bh < 8) return St::None;
  int gen = pkn_group_gen(rom->view.group), size = 0;
  if (pkn_front_slow(&rom->front)) {  // um modelo é desenhado no degrau de cima do espaço que tem e reduzido
    static const int STEP[] = {64, 96, 128, 192, 256, 384, 512};
    size = 512;
    for (int s : STEP) if ((float)s >= std::max(bw, bh)) { size = s; break; }
  }
  char key[200];
  snprintf(key, sizeof key, "|%d:%d:%d:%d:%d:%d", m.species, m.form, m.gender == 1, m.egg, m.shiny, size);
  std::string k = rom->exe + key;
  std::lock_guard<std::mutex> l(mu);
  Img &i = img[k];
  i.seen = now;
  if (i.st == St::None) return St::None;
  if (i.st == St::Wait) {
    if (!i.rom && !i.taken) {
      i.rom = rom; i.m = m; i.size = size ? size : 128; i.t0 = SDL_GetTicks();
      if (th.empty()) for (unsigned n = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u); n; n--) th.emplace_back([this] { work(); });
      cv.notify_one();
    }
    out->late = SDL_GetTicks() - i.t0 > 250;
    return St::Wait;
  }
  // O tamanho. Até a geração 5 é desenho de pontos: aumenta só em vezes inteiras, as mesmas para todos os do jogo, e só quem não cabe é reduzido. No 3DS é uma imagem lisa: ocupa o espaço,
  // mas o desenho pronto (128 x 128, já na proporção de cada Pokémon) não é esticado além do que o quadro dele pede.
  float fit = std::min(bw / (float)i.w, bh / (float)i.h), s;
  if (gen < 6) {
    float canvas = gen < 3 ? 56.0f : gen == 3 ? 64.0f : gen == 4 ? 80.0f : 96.0f;
    float mult = std::max(1.0f, floorf(1.3f * std::min(bw, bh) / canvas));
    while (mult > 1 && mult > fit) mult -= 1;
    s = std::min(mult, fit);
  } else s = std::min(fit * 0.94f, std::max(1.0f, std::min(bw, bh) / 110.0f));
  int w = std::max(1, (int)lroundf((float)i.w * s)), h = std::max(1, (int)lroundf((float)i.h * s));
  bool small = w < i.w || h < i.h;
  std::string tk = small ? k + "#" + std::to_string(w) + "x" + std::to_string(h) : k;
  Scaled &t = tex[tk];
  t.seen = now;
  if (!t.t) {
    std::vector<uint8_t> red;
    if (small) red = shrink_rgba(i.px, i.w, i.h, w, h);
    t.w = small ? w : i.w;
    t.h = small ? h : i.h;
    t.t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, t.w, t.h);
    if (!t.t) { tex.erase(tk); return St::None; }
    SDL_UpdateTexture(t.t, nullptr, small ? red.data() : i.px.data(), t.w * 4);
    SDL_SetTextureBlendMode(t.t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t.t, gen < 6 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
  }
  out->id = (ImTextureID)(intptr_t)t.t;
  out->w = (float)w;
  out->h = (float)h;
  return St::Ready;
}
