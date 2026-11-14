/* pkn-pack: o núcleo do launcher em linha de comando. Usado pelos testes e pela CI (nenhuma janela envolvida).
 *   pkn-pack build --stub MOTOR --rom ROM --ext EXT --out SAIDA [--v1 | --v2] [--data-dir PASTA] [--flags N]
 *   pkn-pack info ARQUIVO       mostra o trailer (ROM embutida) de um executável de jogo
 *   pkn-pack hash ARQUIVO       SHA-1 e SHA-256 do arquivo inteiro
 *   pkn-pack identify [--game CHAVE] ROM   o veredito da ROM contra o catálogo (CHAVE: Red, FireRed...; sem ela, identifica qualquer jogo)
 *   pkn-pack stubs list BLOCO | stubs extract BLOCO CHAVE SAIDA   o bloco de motores (launcher/tools/pack-stubs.py) que o launcher leva dentro
 * Códigos de saída: 0 ok (identify: VERIFIED ou RECOGNIZED), 1 sem ROM embutida (info) ou ROM bloqueada (identify), 2 erro. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/catalog.h"
#include "../core/pack.h"
#include "../core/plat.h"
#include "../core/romid.h"
#include "../core/stubs.h"

#ifdef _WIN32
#include <windows.h>
/* os argumentos chegam na página de código ANSI; o núcleo quer UTF-8 */
static char **utf8_argv(int *argc) {
  int n;
  wchar_t **w = CommandLineToArgvW(GetCommandLineW(), &n);
  if (!w) return NULL;
  char **v = calloc((size_t)n + 1, sizeof *v);
  for (int i = 0; i < n; i++) {
    int len = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, NULL, 0, NULL, NULL);
    v[i] = malloc((size_t)len);
    WideCharToMultiByte(CP_UTF8, 0, w[i], -1, v[i], len, NULL, NULL);
  }
  LocalFree(w);
  *argc = n;
  return v;
}
#endif

static uint8_t *ler_arquivo(const char *path, size_t *n) {
  uint64_t sz;
  if (pkn_file_size(path, &sz) != 0) return NULL;
  uint8_t *b = malloc((size_t)sz + 1);
  FILE *f = b ? pkn_fopen(path, "rb") : NULL;
  if (!f) { free(b); return NULL; }
  *n = fread(b, 1, (size_t)sz, f);
  fclose(f);
  return b;
}

static int usage(void);

/* stubs list BLOCO | stubs extract BLOCO CHAVE SAIDA (o buffer do bloco é liberado em todos os caminhos de saída) */
static int cmd_stubs(int argc, char **argv) {
  char err[512];
  size_t bn = 0;
  uint8_t *blob = ler_arquivo(argv[3], &bn);
  if (!blob) { fprintf(stderr, "erro: não foi possível ler %s\n", argv[3]); return 2; }
  PknStubs st;
  int rc = 2;
  if (pkn_stubs_open(&st, blob, bn, err, sizeof err) != 0) {
    fprintf(stderr, "erro: %s\n", err);
  } else if (!strcmp(argv[2], "list") && argc == 4) {
    for (int k = 0; k < pkn_stubs_count(&st); k++) printf("%s\t%llu\n", pkn_stubs_key(&st, k), (unsigned long long)pkn_stubs_size(&st, k));
    rc = 0;
  } else if (!strcmp(argv[2], "extract") && argc == 6) {
    int k = pkn_stubs_find(&st, argv[4]);
    if (k < 0) fprintf(stderr, "erro: o bloco não tem o motor de %s\n", argv[4]);
    else if (pkn_stub_write(&st, k, argv[5], err, sizeof err) != 0) fprintf(stderr, "erro: %s\n", err);
    else { printf("OK %s (%llu bytes)\n", argv[5], (unsigned long long)pkn_stubs_size(&st, k)); rc = 0; }
  } else {
    rc = usage();
  }
  free(blob);
  return rc;
}

static int usage(void) {
  fputs("uso:\n"
        "  pkn-pack build --stub MOTOR --rom ROM --ext EXT --out SAIDA [--v1 | --v2] [--data-dir PASTA] [--flags N]\n"
        "  pkn-pack info ARQUIVO\n"
        "  pkn-pack hash ARQUIVO\n"
        "  pkn-pack identify [--game CHAVE] ROM\n"
        "  pkn-pack stubs list BLOCO\n"
        "  pkn-pack stubs extract BLOCO CHAVE SAIDA\n", stderr);
  return 2;
}

static int progress(void *user, uint64_t done, uint64_t total) {
  (void)user;
  if (total) fprintf(stderr, "\r%3d%%", (int)(done * 100 / total));
  return 0;
}

int main(int argc, char **argv) {
#ifdef _WIN32
  char **u = utf8_argv(&argc);
  if (u) argv = u;
#endif
  if (argc < 2) return usage();
  char err[512] = "";

  if (!strcmp(argv[1], "build")) {
    PknBuildOpts o;
    memset(&o, 0, sizeof o);
    o.format = 2;
    for (int i = 2; i < argc; i++) {
      const char *a = argv[i];
      if (!strcmp(a, "--v1")) o.format = 1;
      else if (!strcmp(a, "--v2")) o.format = 2;
      else if (i + 1 >= argc) return usage();
      else if (!strcmp(a, "--stub")) o.stub_path = argv[++i];
      else if (!strcmp(a, "--rom")) o.rom_path = argv[++i];
      else if (!strcmp(a, "--ext")) o.ext = argv[++i];
      else if (!strcmp(a, "--out")) o.out_path = argv[++i];
      else if (!strcmp(a, "--data-dir")) o.data_dir = argv[++i];
      else if (!strcmp(a, "--flags")) o.flags = (uint32_t)strtoul(argv[++i], NULL, 0);
      else return usage();
    }
    if (!o.stub_path || !o.rom_path || !o.ext || !o.out_path) return usage();
    if (getenv("PKN_PROGRESS")) o.progress = progress;
    PknBuildResult r;
    int rc = pkn_build(&o, &r, err, sizeof err);
    if (o.progress) fputc('\n', stderr);
    if (rc != PKN_OK) { fprintf(stderr, "erro: %s\n", err); return 2; }
    printf("OK %s (%llu bytes; ROM %llu bytes, extensão %s, id %s)\n", o.out_path, (unsigned long long)r.exe_size, (unsigned long long)r.rom_size, r.ext, r.id);
    return 0;
  }

  if (!strcmp(argv[1], "info") && argc == 3) {
    PknPackInfo i;
    int rc = pkn_read_trailer(argv[2], &i, err, sizeof err);
    if (rc == PKN_ERR) { fprintf(stderr, "erro: %s\n", err); return 2; }
    if (rc == 1) { printf("sem ROM embutida (%llu bytes)\n", (unsigned long long)i.file_size); return 1; }
    printf("versão: %d\narquivo: %llu bytes\nROM: %llu bytes a partir de %llu\nextensão: %s\nid: %s\n", i.version, (unsigned long long)i.file_size,
           (unsigned long long)i.rom_size, (unsigned long long)i.rom_offset, i.ext, i.id);
    if (i.version == 2) printf("flags: 0x%x\ndata_dir: %s\n", i.flags, i.data_dir[0] ? i.data_dir : "(padrão)");
    return 0;
  }

  if (!strcmp(argv[1], "stubs")) { /* stubs list BLOCO | stubs extract BLOCO CHAVE SAIDA: o bloco de motores que o launcher leva dentro */
    if (argc < 4) return usage();
    return cmd_stubs(argc, argv);
  }

  if (!strcmp(argv[1], "catalog")) { /* chave, em breve, sistema, extensão, arquivo da ROM e nome, separados por TAB (os testes leem isto) */
    for (int k = 0; k < pkn_ngames; k++) {
      const PknGame *g = &pkn_games[k];
      printf("%s\t%d\t%s\t%s\t%s\t%s\n", g->key, g->soon, g->system, g->rom_ext, g->rom_file, g->name);
    }
    return 0;
  }

  if (!strcmp(argv[1], "identify")) {
    /* identify [--game CHAVE] ROM: o veredito da ROM contra o catálogo (CHAVE = a pasta sem "Pokemon-": Red, FireRed...) */
    const char *rom = NULL, *chave = NULL;
    for (int i = 2; i < argc; i++) {
      if (!strcmp(argv[i], "--game") && i + 1 < argc) chave = argv[++i];
      else if (!rom) rom = argv[i];
      else return usage();
    }
    if (!rom) return usage();
    int sel = -1;
    if (chave) {
      for (int k = 0; k < pkn_ngames; k++) if (!strcmp(pkn_games[k].key, chave)) sel = k;
      if (sel < 0) { fprintf(stderr, "erro: jogo desconhecido: %s\n", chave); return 2; }
    }
    PknRomId id;
    if (pkn_identify_rom(pkn_games, pkn_ngames, sel, rom, &id, getenv("PKN_PROGRESS") ? progress : NULL, NULL) != PKN_OK) return 2;
    printf("verdict=%s\nfamily=%d\ngame=%s\ncode=%s\nsize=%llu\nsha1=%s\ndetail=%s\n", pkn_verdict_name(id.verdict), (int)id.family,
           id.game >= 0 ? pkn_games[id.game].key : "-", id.code, (unsigned long long)id.size, id.sha1[0] ? id.sha1 : "-", id.detail);
    return (id.verdict == PKN_ROM_VERIFIED || id.verdict == PKN_ROM_RECOGNIZED) ? 0 : 1;
  }

  if (!strcmp(argv[1], "hash") && argc == 3) {
    char s1[41], s256[65];
    if (pkn_hash_file(argv[2], s1, s256, NULL, NULL, err, sizeof err) != PKN_OK) { fprintf(stderr, "erro: %s\n", err); return 2; }
    printf("sha1   %s\nsha256 %s\n", s1, s256);
    return 0;
  }
  return usage();
}
