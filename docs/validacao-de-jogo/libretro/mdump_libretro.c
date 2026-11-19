/* mdump_libretro: estratégia E6 (docs/validacao-de-jogo/README.md), um SEGUNDO ÁRBITRO: roda qualquer núcleo libretro já instalado (RetroArch: gambatte, sameboy, mgba, vba_next, gpsp,
 * desmume, melonds...) com o mesmo jogo, save e entradas, e grava as telas. Onde dois árbitros concordam e o nosso motor difere, o defeito é nosso; onde os dois árbitros discordam entre
 * si, o ponto fica marcado como incerto (nenhum deles é o aparelho).
 *
 * Uso: mdump_libretro NUCLEO.dll ROM --frames N [--save ARQ.sav] [--sys PASTA] [--opt chave=valor]... [--press F:botao[:dur]]... [--shot F:arq.ppm]... [--info]
 *   --save: o conteúdo é copiado para a memória de save do núcleo depois de carregar o jogo (a mesma cópia do save que se dá ao nosso motor; nunca o original).
 *   --sys:  pasta de sistema (BIOS e firmware, para os núcleos que pedem); padrão ".".
 *   --opt:  opção do núcleo (o padrão já desliga a BIOS de inicialização do Gambatte, que não acompanha o programa; sem ela o núcleo recusa a ROM).
 *   As telas saem como o núcleo as entrega (o DS, com as duas telas empilhadas: 256x384 no disposição padrão de cima e de baixo).
 * Só entradas de botão (o toque do DS depende da disposição das telas de cada núcleo e não é coberto). Compilar: build_libretro.sh. */
#ifdef _WIN32
#include <windows.h>
#define DLOPEN(p) LoadLibraryA(p)
#define DLSYM(h, n) ((void *)GetProcAddress((HMODULE)(h), n))
#else
#include <dlfcn.h>
#define DLOPEN(p) dlopen(p, RTLD_NOW)
#define DLSYM(h, n) dlsym(h, n)
#endif
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RETRO_ENV_GET_CAN_DUPE = 3, RETRO_ENV_SET_PIXEL_FORMAT = 10, RETRO_ENV_SET_INPUT_DESCRIPTORS = 11, RETRO_ENV_GET_VARIABLE = 15, RETRO_ENV_SET_VARIABLES = 16,
       RETRO_ENV_GET_VARIABLE_UPDATE = 17, RETRO_ENV_SET_SUPPORT_NO_GAME = 18, RETRO_ENV_GET_LOG_INTERFACE = 27, RETRO_ENV_GET_SAVE_DIRECTORY = 31, RETRO_ENV_SET_GEOMETRY = 37,
       RETRO_ENV_GET_SYSTEM_DIRECTORY = 9, RETRO_ENV_GET_CORE_ASSETS_DIRECTORY = 30, RETRO_ENV_SET_CONTROLLER_INFO = 35, RETRO_ENV_SET_SYSTEM_AV_INFO = 32,
       RETRO_ENV_GET_LANGUAGE = 39, RETRO_ENV_SET_CORE_OPTIONS = 54 };
enum { PF_0RGB1555 = 0, PF_XRGB8888 = 1, PF_RGB565 = 2 };
struct retro_game_info { const char *path; const void *data; size_t size; const char *meta; };
struct retro_system_info { const char *library_name, *library_version, *valid_extensions; bool need_fullpath, block_extract; };
struct retro_game_geometry { unsigned base_width, base_height, max_width, max_height; float aspect_ratio; };
struct retro_system_timing { double fps, sample_rate; };
struct retro_system_av_info { struct retro_game_geometry geometry; struct retro_system_timing timing; };

static int g_fmt = PF_0RGB1555;
static char g_sys[1024] = ".";
static unsigned g_w, g_h;
static uint8_t *g_rgb;
static int g_keys;
static int g_have_frame;

static int bool_env(unsigned cmd, void *data) {
  switch (cmd) {
  case RETRO_ENV_SET_PIXEL_FORMAT: g_fmt = *(int *)data; return 1;
  case RETRO_ENV_GET_SYSTEM_DIRECTORY: case RETRO_ENV_GET_SAVE_DIRECTORY: case RETRO_ENV_GET_CORE_ASSETS_DIRECTORY: *(const char **)data = g_sys; return 1;
  case RETRO_ENV_GET_CAN_DUPE: *(unsigned char *)data = 1; return 1;
  case RETRO_ENV_SET_INPUT_DESCRIPTORS: case RETRO_ENV_SET_VARIABLES: case RETRO_ENV_SET_SUPPORT_NO_GAME: case RETRO_ENV_SET_GEOMETRY: case RETRO_ENV_SET_SYSTEM_AV_INFO:
  case RETRO_ENV_SET_CONTROLLER_INFO: return 1;
  case RETRO_ENV_GET_VARIABLE_UPDATE: *(unsigned char *)data = 0; return 1;
  case RETRO_ENV_GET_LANGUAGE: *(unsigned *)data = 0; return 1; /* inglês */
  default: return 0;
  }
}
static int g_log;
static void log_cb(int level, const char *fmt, ...) {
  if (!g_log) return;
  va_list ap; va_start(ap, fmt); fprintf(stderr, "[núcleo %d] ", level); vfprintf(stderr, fmt, ap); va_end(ap);
}
struct retro_variable { const char *key, *value; };
static struct { char k[96], v[96]; } g_opt[32] = {{"gambatte_gb_bootloader", "disabled"}};
static int g_nopt = 1;
static int env_cb(unsigned cmd, void *data) {
  if (cmd == RETRO_ENV_GET_LOG_INTERFACE) { *(void (**)(int, const char *, ...))data = log_cb; return 1; }
  if (cmd == RETRO_ENV_GET_VARIABLE) {
    struct retro_variable *rv = data;
    for (int i = 0; i < g_nopt; i++) if (!strcmp(rv->key, g_opt[i].k)) { rv->value = g_opt[i].v; return 1; }
    return 0;
  }
  return bool_env(cmd, data);
}
static void video_cb(const void *data, unsigned w, unsigned h, size_t pitch) {
  if (!data) return;
  if (w != g_w || h != g_h) { g_w = w; g_h = h; free(g_rgb); g_rgb = malloc((size_t)w * h * 3); }
  for (unsigned y = 0; y < h; y++) for (unsigned x = 0; x < w; x++) {
    uint8_t r, g, b;
    if (g_fmt == PF_XRGB8888) { uint32_t c = ((const uint32_t *)((const uint8_t *)data + y * pitch))[x]; r = c >> 16; g = c >> 8; b = c; }
    else if (g_fmt == PF_RGB565) { uint16_t c = ((const uint16_t *)((const uint8_t *)data + y * pitch))[x]; r = (uint8_t)(((c >> 11) & 31) * 255 / 31); g = (uint8_t)(((c >> 5) & 63) * 255 / 63); b = (uint8_t)((c & 31) * 255 / 31); }
    else { uint16_t c = ((const uint16_t *)((const uint8_t *)data + y * pitch))[x]; r = (uint8_t)(((c >> 10) & 31) * 255 / 31); g = (uint8_t)(((c >> 5) & 31) * 255 / 31); b = (uint8_t)((c & 31) * 255 / 31); }
    uint8_t *o = g_rgb + ((size_t)y * w + x) * 3; o[0] = r; o[1] = g; o[2] = b;
  }
  g_have_frame = 1;
}
static void audio_cb(int16_t l, int16_t r) { (void)l; (void)r; }
static size_t audio_batch_cb(const int16_t *d, size_t n) { (void)d; return n; }
static void poll_cb(void) {}
static int16_t input_cb(unsigned port, unsigned dev, unsigned idx, unsigned id) { (void)idx; return (port == 0 && dev == 1 && id < 16) ? (g_keys >> id) & 1 : 0; }

/* libretro: B=0 Y=1 SELECT=2 START=3 UP=4 DOWN=5 LEFT=6 RIGHT=7 A=8 X=9 L=10 R=11 */
static int rid(const char *n) {
  static const char *N[] = {"b", "y", "select", "start", "up", "down", "left", "right", "a", "x", "l", "r"};
  for (int i = 0; i < 12; i++) if (!strcmp(n, N[i])) return i;
  return -1;
}

int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "uso: %s NUCLEO.dll ROM --frames N [--save ARQ] [--sys PASTA] [--press F:botao[:dur]]... [--shot F:arq.ppm]...\n", argv[0]); return 2; }
  const char *core = argv[1], *rom = argv[2], *save = NULL;
  int frames = 100, np = 0, ns = 0, info = 0;
  static struct { int f, d, id; } press[4096];
  static struct { int f; const char *p; } shot[256];
  for (int i = 3; i < argc; i++) {
    if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--save")) save = argv[++i];
    else if (!strcmp(argv[i], "--sys")) snprintf(g_sys, sizeof g_sys, "%s", argv[++i]);
    else if (!strcmp(argv[i], "--info")) info = 1;
    else if (!strcmp(argv[i], "--log")) g_log = 1;
    else if (!strcmp(argv[i], "--opt") && g_nopt < 32) { char *kv = argv[++i], *e = strchr(kv, '='); if (e) { *e = 0; snprintf(g_opt[g_nopt].k, 96, "%s", kv); snprintf(g_opt[g_nopt++].v, 96, "%s", e + 1); } }
    else if (!strcmp(argv[i], "--press") && np < 4096) { char nm[16]; int f, d = 5; if (sscanf(argv[++i], "%d:%15[a-z]:%d", &f, nm, &d) >= 2 && rid(nm) >= 0) { press[np].f = f; press[np].d = d; press[np++].id = rid(nm); } }
    else if (!strcmp(argv[i], "--shot") && ns < 256) { char *a = argv[++i], *c = strchr(a, ':'); if (c) { *c = 0; shot[ns].f = atoi(a); shot[ns++].p = c + 1; } }
  }
  void *h = DLOPEN(core);
  if (!h) { fprintf(stderr, "não abriu o núcleo %s\n", core); return 2; }
#define SYM(ret, n, args) ret (*n) args = (ret (*) args)DLSYM(h, #n); if (!n) { fprintf(stderr, "falta %s\n", #n); return 2; }
  SYM(void, retro_set_environment, (int (*)(unsigned, void *)))
  SYM(void, retro_set_video_refresh, (void (*)(const void *, unsigned, unsigned, size_t)))
  SYM(void, retro_set_audio_sample, (void (*)(int16_t, int16_t)))
  SYM(void, retro_set_audio_sample_batch, (size_t (*)(const int16_t *, size_t)))
  SYM(void, retro_set_input_poll, (void (*)(void)))
  SYM(void, retro_set_input_state, (int16_t (*)(unsigned, unsigned, unsigned, unsigned)))
  SYM(void, retro_init, (void))
  SYM(void, retro_get_system_info, (struct retro_system_info *))
  SYM(int, retro_load_game, (const struct retro_game_info *))
  SYM(void, retro_run, (void))
  SYM(void *, retro_get_memory_data, (unsigned))
  SYM(size_t, retro_get_memory_size, (unsigned))
  retro_set_environment(env_cb); retro_set_video_refresh(video_cb); retro_set_audio_sample(audio_cb); retro_set_audio_sample_batch(audio_batch_cb);
  retro_set_input_poll(poll_cb); retro_set_input_state(input_cb);
  retro_init();
  struct retro_system_info si; retro_get_system_info(&si);
  if (info) { printf("%s %s (%s) caminho_completo=%d\n", si.library_name, si.library_version, si.valid_extensions, si.need_fullpath); return 0; }
  struct retro_game_info gi = {rom, NULL, 0, NULL};
  void *rb = NULL;
  if (!si.need_fullpath) {
    FILE *f = fopen(rom, "rb"); if (!f) { fprintf(stderr, "não abriu a ROM\n"); return 2; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); rb = malloc((size_t)n); if (fread(rb, 1, (size_t)n, f) != (size_t)n) return 2; fclose(f);
    gi.data = rb; gi.size = (size_t)n;
  }
  if (!retro_load_game(&gi)) { fprintf(stderr, "o núcleo recusou a ROM\n"); return 2; }
  if (save) {
    FILE *f = fopen(save, "rb");
    size_t sz = retro_get_memory_size(0); void *m = retro_get_memory_data(0);
    if (f && m && sz) { size_t n = fread(m, 1, sz, f); fprintf(stderr, "save: %zu bytes lidos para uma memória de %zu\n", n, sz); }
    else fprintf(stderr, "save: o núcleo não expõe memória de save (%zu)\n", sz);
    if (f) fclose(f);
  }
  for (int fr = 0; fr < frames; fr++) {
    g_keys = 0;
    for (int i = 0; i < np; i++) if (fr >= press[i].f && fr < press[i].f + press[i].d) g_keys |= 1 << press[i].id;
    retro_run();
    for (int i = 0; i < ns; i++) if (shot[i].f == fr && g_have_frame) {
      FILE *f = fopen(shot[i].p, "wb"); if (!f) continue;
      fprintf(f, "P6\n%u %u\n255\n", g_w, g_h); fwrite(g_rgb, 1, (size_t)g_w * g_h * 3, f); fclose(f);
    }
  }
  return 0;
}
