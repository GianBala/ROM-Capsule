/* Testes do núcleo do launcher (sem janela): hashes, montagem e leitura do trailer, 3DS, erros, cancelamento e caminhos com acento.
 * Uso: core_test [PASTA_TEMPORARIA]   (padrão: build/tmp/launcher-core, relativa à pasta atual) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

#include "../../common/src/packrun.h"
#include "../core/assets.h"
#include "../core/catalog.h"
#include "../core/hash.h"
#include "../core/lang.h"
#include "../core/pack.h"
#include "../core/paths.h"
#include "../core/plat.h"
#include "../core/romid.h"
#include "../core/saves.h"
#include "../core/shortcut.h"
#include "../core/spawn.h"
#include "../core/state.h"
#include "../core/stubs.h"
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#endif

static int g_falhas = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_falhas++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static char T[512]; /* pasta temporária (curta de propósito: os buffers derivados dela, de 1024 bytes, sempre cabem) */
static char *P(const char *nome) { static char b[8][2048]; static int i; i = (i + 1) & 7; snprintf(b[i], sizeof b[i], "%s/%s", T, nome); return b[i]; }

static void write_file(const char *path, const uint8_t *d, size_t n) {
  FILE *f = pkn_fopen(path, "wb");
  if (!f || fwrite(d, 1, n, f) != n) { printf("não consegui gravar %s\n", path); exit(2); }
  fclose(f);
}
static uint8_t *read_file(const char *path, size_t *n) {
  uint64_t sz;
  if (pkn_file_size(path, &sz) != 0) { *n = 0; return NULL; }
  uint8_t *b = malloc((size_t)sz + 1);
  FILE *f = pkn_fopen(path, "rb");
  *n = f ? fread(b, 1, (size_t)sz, f) : 0;
  if (f) fclose(f);
  b[*n] = 0; /* termina em NUL: os testes de texto usam strstr */
  return b;
}
static void fill(uint8_t *b, size_t n, uint32_t seed) { for (size_t i = 0; i < n; i++) { seed = seed * 1664525u + 1013904223u; b[i] = (uint8_t)(seed >> 24); } }
static int existe(const char *p) { uint64_t s; return pkn_file_size(p, &s) == 0; }

static void sha_hex(const char *msg, size_t reps, char s1[41], char s256[65]) {
  PknSha1 a; PknSha256 b; uint8_t d1[20], d2[32];
  pkn_sha1_init(&a); pkn_sha256_init(&b);
  for (size_t i = 0; i < reps; i++) { pkn_sha1_update(&a, msg, strlen(msg)); pkn_sha256_update(&b, msg, strlen(msg)); }
  pkn_sha1_final(&a, d1); pkn_sha256_final(&b, d2);
  pkn_hex(d1, 20, s1); pkn_hex(d2, 32, s256);
}

static void test_hash(void) {
  char a[41], b[65];
  sha_hex("", 1, a, b);
  CHECK(!strcmp(a, "da39a3ee5e6b4b0d3255bfef95601890afd80709"));
  CHECK(!strcmp(b, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
  sha_hex("abc", 1, a, b);
  CHECK(!strcmp(a, "a9993e364706816aba3e25717850c26c9cd0d89d"));
  CHECK(!strcmp(b, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  sha_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, a, b);
  CHECK(!strcmp(a, "84983e441c3bd26ebaae4aa1f95129e5e54670f1"));
  CHECK(!strcmp(b, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
  sha_hex("a", 1000000, a, b); /* um milhão de "a" */
  CHECK(!strcmp(a, "34aa973cd4c4daa4f61eeb2bdbad27316534016f"));
  CHECK(!strcmp(b, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));

  /* o resultado não pode depender de como os dados são fatiados (limites de 64 bytes e tamanhos tortos) */
  static uint8_t data[100003];
  fill(data, sizeof data, 7);
  PknSha1 s1; PknSha256 s2; uint8_t r1[20], r2[32], q1[20], q2[32];
  pkn_sha1_init(&s1); pkn_sha256_init(&s2);
  pkn_sha1_update(&s1, data, sizeof data); pkn_sha256_update(&s2, data, sizeof data);
  pkn_sha1_final(&s1, r1); pkn_sha256_final(&s2, r2);
  static const size_t cortes[] = {1, 63, 64, 65, 127, 1000, 4096};
  for (size_t c = 0; c < sizeof cortes / sizeof *cortes; c++) {
    pkn_sha1_init(&s1); pkn_sha256_init(&s2);
    for (size_t off = 0; off < sizeof data; off += cortes[c]) {
      size_t n = sizeof data - off < cortes[c] ? sizeof data - off : cortes[c];
      pkn_sha1_update(&s1, data + off, n); pkn_sha256_update(&s2, data + off, n);
    }
    pkn_sha1_final(&s1, q1); pkn_sha256_final(&s2, q2);
    CHECK(!memcmp(r1, q1, 20));
    CHECK(!memcmp(r2, q2, 32));
  }
}

static int g_chamadas, g_cancelar_na, g_ultimo_done;
static uint64_t g_total_visto;
static int cb(void *u, uint64_t done, uint64_t total) {
  (void)u;
  g_chamadas++;
  CHECK((int)done >= g_ultimo_done);
  g_ultimo_done = (int)done;
  g_total_visto = total;
  return g_cancelar_na && g_chamadas >= g_cancelar_na;
}

static PknBuildOpts opts(const char *stub, const char *rom, const char *ext, const char *out, int fmt) {
  PknBuildOpts o;
  memset(&o, 0, sizeof o);
  o.stub_path = stub; o.rom_path = rom; o.ext = ext; o.out_path = out; o.format = fmt;
  return o;
}

static void test_build_v1_e_v2(void) {
  enum { SN = 5000, RN = 70000 };
  static uint8_t stub[SN], rom[RN];
  fill(stub, SN, 1); fill(rom, RN, 2);
  write_file(P("motor.exe"), stub, SN);
  write_file(P("jogo.gb"), rom, RN);
  char err[256] = "", s1[41], s256[65];
  PknBuildResult r;

  PknBuildOpts o = opts(P("motor.exe"), P("jogo.gb"), "gb", P("saida1.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  CHECK(pkn_hash_file(P("jogo.gb"), s1, s256, NULL, NULL, err, sizeof err) == PKN_OK);
  CHECK(r.rom_size == RN && !strcmp(r.ext, "gb") && !strncmp(r.id, s256, 15) && r.id[15] == 0);
  size_t n;
  uint8_t *out = read_file(P("saida1.exe"), &n);
  CHECK(out && n == SN + RN + PKN_TRAILER_V1_SIZE && r.exe_size == n);
  CHECK(out && !memcmp(out, stub, SN) && !memcmp(out + SN, rom, RN));
  /* o trailer, byte a byte: "PKNPACK1", 70000 em u64 little-endian, "gb" + NULs, 15 dígitos do SHA-256 + NUL */
  uint8_t esperado[40] = {'P', 'K', 'N', 'P', 'A', 'C', 'K', '1', 0x70, 0x11, 0x01, 0, 0, 0, 0, 0, 'g', 'b'};
  memcpy(esperado + 24, s256, 15);
  CHECK(out && !memcmp(out + SN + RN, esperado, 40));
  free(out);
  PknPackInfo i;
#ifndef _WIN32
  CHECK(access(P("saida1.exe"), X_OK) == 0); /* o executável montado precisa abrir: o fopen cria 644 */
#endif
  CHECK(pkn_read_trailer(P("saida1.exe"), &i, err, sizeof err) == PKN_OK);
  CHECK(i.version == 1 && i.rom_size == RN && i.rom_offset == SN && !strcmp(i.ext, "gb") && !strncmp(i.id, s256, 15) && i.data_dir[0] == 0);
  CHECK(pkn_read_trailer(P("motor.exe"), &i, err, sizeof err) == 1); /* motor puro: sem ROM */

  o = opts(P("motor.exe"), P("jogo.gb"), "gb", P("saida2.exe"), 2);
  o.data_dir = "."; o.flags = PKN_FLAG_NO_SIDE_LNK | PKN_FLAG_NO_DESKTOP_INTEGRATION;
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  CHECK(pkn_read_trailer(P("saida2.exe"), &i, err, sizeof err) == PKN_OK);
  CHECK(i.version == 2 && i.rom_size == RN && i.rom_offset == SN && i.flags == 3 && !strcmp(i.data_dir, ".") && !strncmp(i.id, s256, 15));
  CHECK(i.file_size == SN + RN + 11 + PKN_TRAILER_V2_SIZE); /* "data_dir=.\n" tem 11 bytes */

  o = opts(P("motor.exe"), P("jogo.gb"), "gb", P("saida3.exe"), 2); /* v2 sem data_dir: conf vazia */
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  CHECK(pkn_read_trailer(P("saida3.exe"), &i, err, sizeof err) == PKN_OK && i.version == 2 && i.flags == 0 && i.data_dir[0] == 0 && i.file_size == SN + RN + PKN_TRAILER_V2_SIZE);

  /* refazer por cima: o arquivo antigo é trocado inteiro e não sobra .tmp */
  fill(rom, RN, 3);
  write_file(P("jogo.gb"), rom, RN);
  o = opts(P("motor.exe"), P("jogo.gb"), "gb", P("saida1.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  out = read_file(P("saida1.exe"), &n);
  CHECK(out && !memcmp(out + SN, rom, RN));
  free(out);
  CHECK(!existe(P("saida1.exe.tmp")));
}

static void test_erros(void) {
  char err[256];
  PknBuildResult r;
  static uint8_t d[2000];
  fill(d, sizeof d, 9);
  write_file(P("m.exe"), d, 1000);
  write_file(P("r.gb"), d, sizeof d);
  const char *ruins[] = {"", "GB", ".gb", "gb.", "muitolongo", "g b"};
  for (size_t k = 0; k < sizeof ruins / sizeof *ruins; k++) {
    PknBuildOpts o = opts(P("m.exe"), P("r.gb"), ruins[k], P("e1.exe"), 1);
    err[0] = 0;
    CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR && strstr(err, "extensão"));
  }
  PknBuildOpts o = opts(P("m.exe"), P("nao-existe.gb"), "gb", P("e2.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR && strstr(err, "ROM não encontrada"));
  o = opts(P("sem-motor.exe"), P("r.gb"), "gb", P("e3.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR && strstr(err, "motor"));
  o = opts(P("m.exe"), P("r.gb"), "gb", P("e4.exe"), 3);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR);
  o = opts(P("m.exe"), P("r.gb"), "gb", P("pasta-que-nao-existe/e5.exe"), 1); /* saída numa pasta inexistente */
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR && strstr(err, "criar"));
  CHECK(!existe(P("e1.exe")) && !existe(P("e2.exe")) && !existe(P("e3.exe")) && !existe(P("e4.exe")));

  /* trailer com o selo certo mas tamanho impossível */
  uint8_t ruim[100];
  memset(ruim, 0, sizeof ruim);
  memcpy(ruim + 60, "PKNPACK1", 8);
  ruim[68] = 0xFF; ruim[69] = 0xFF; /* rom_size = 65535, maior que o arquivo */
  write_file(P("ruim.exe"), ruim, 100);
  PknPackInfo i;
  CHECK(pkn_read_trailer(P("ruim.exe"), &i, err, sizeof err) == PKN_ERR && strstr(err, "inconsistente"));
  CHECK(pkn_read_trailer(P("nao-existe.exe"), &i, err, sizeof err) == PKN_ERR);
}

static void ncsd(uint8_t *h, const uint32_t part[8][2]) {
  memset(h, 0, 0x4000);
  memcpy(h + 0x100, "NCSD", 4);
  for (int k = 0; k < 8; k++) for (int b = 0; b < 4; b++) {
    h[0x120 + 8 * k + b] = (uint8_t)(part[k][0] >> (8 * b));
    h[0x124 + 8 * k + b] = (uint8_t)(part[k][1] >> (8 * b));
  }
}

static void test_3ds(void) {
  char err[256];
  PknBuildResult r;
  PknPackInfo i;
  enum { FILE_N = 60000 };
  static uint8_t img[FILE_N], stub[3000];
  fill(img, sizeof img, 4); fill(stub, sizeof stub, 5);
  write_file(P("m3.exe"), stub, sizeof stub);

  /* a última partição termina em (0x30 + 0x40) * 0x200 = 0xE000 = 57344, antes do fim do arquivo (60000): o resto é preenchimento e não entra */
  const uint32_t part[8][2] = {{0x20, 0x10}, {0x30, 0x40}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
  ncsd(img, part);
  write_file(P("x.3ds"), img, sizeof img);
  PknBuildOpts o = opts(P("m3.exe"), P("x.3ds"), "3ds", P("x.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  CHECK(r.rom_size == 57344);
  /* o id vem do SHA-256 do cabeçalho de 16 KiB seguido do tamanho em u64 (e não da imagem toda) */
  PknSha256 h; uint8_t d[32], sz[8] = {0x00, 0xE0, 0, 0, 0, 0, 0, 0}; char hex[65];
  pkn_sha256_init(&h); pkn_sha256_update(&h, img, 0x4000); pkn_sha256_update(&h, sz, 8); pkn_sha256_final(&h, d); pkn_hex(d, 32, hex);
  CHECK(!strncmp(r.id, hex, 15));
  CHECK(pkn_read_trailer(P("x.exe"), &i, err, sizeof err) == PKN_OK && i.rom_size == 57344 && !strcmp(i.ext, "3ds") && i.file_size == sizeof stub + 57344 + PKN_TRAILER_V1_SIZE);
  size_t n;
  uint8_t *out = read_file(P("x.exe"), &n);
  CHECK(out && !memcmp(out + sizeof stub, img, 57344));
  free(out);

  /* sem NCSD */
  fill(img, sizeof img, 4);
  write_file(P("y.3ds"), img, sizeof img);
  o = opts(P("m3.exe"), P("y.3ds"), "3ds", P("y.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR && strstr(err, "NCSD"));
  /* partição que passa do fim do arquivo (imagem truncada) */
  const uint32_t longa[8][2] = {{0x20, 0x1000}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
  ncsd(img, longa);
  write_file(P("z.3ds"), img, sizeof img);
  o = opts(P("m3.exe"), P("z.3ds"), "3ds", P("z.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR && strstr(err, "partições"));
  /* tabela vazia */
  const uint32_t vazia[8][2] = {{0, 0}};
  ncsd(img, vazia);
  write_file(P("w.3ds"), img, sizeof img);
  o = opts(P("m3.exe"), P("w.3ds"), "3ds", P("w.exe"), 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_ERR && strstr(err, "partições"));
  CHECK(!existe(P("y.exe")) && !existe(P("z.exe")) && !existe(P("w.exe")));
}

static void test_cancelar_e_progresso(void) {
  char err[256];
  PknBuildResult r;
  enum { RN = 3 << 20 };
  uint8_t *rom = malloc(RN), stub[4000];
  fill(rom, RN, 6); fill(stub, sizeof stub, 8);
  write_file(P("pm.exe"), stub, sizeof stub);
  write_file(P("pr.nds"), rom, RN);
  write_file(P("antigo.exe"), stub, 100);

  PknBuildOpts o = opts(P("pm.exe"), P("pr.nds"), "nds", P("antigo.exe"), 2);
  o.progress = cb;
  g_chamadas = 0; g_cancelar_na = 2; g_ultimo_done = 0;
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_CANCELED);
  CHECK(!existe(P("antigo.exe.tmp")));
  size_t n;
  uint8_t *antigo = read_file(P("antigo.exe"), &n);
  CHECK(antigo && n == 100 && !memcmp(antigo, stub, 100)); /* cancelar não destrói a build que já existia */
  free(antigo);

  g_chamadas = 0; g_cancelar_na = 0; g_ultimo_done = 0;
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  CHECK(g_chamadas >= 4); /* motor + 3 blocos de 1 MiB */
  CHECK(g_total_visto == sizeof stub + RN);
  CHECK(r.exe_size == sizeof stub + RN + 0 + PKN_TRAILER_V2_SIZE);
  free(rom);
}

static void test_utf8(void) {
  char err[256], dir[2200];
  PknBuildResult r;
  snprintf(dir, sizeof dir, "%s/ROM Capsule/ação", T);
  CHECK(pkn_mkdir_p(dir) == 0);
  CHECK(pkn_mkdir_p(dir) == 0); /* de novo: já existe */
  static uint8_t d[3000];
  fill(d, sizeof d, 11);
  char rom[2400], out[2400], stub[2400];
  snprintf(stub, sizeof stub, "%s/motor é.exe", dir);
  snprintf(rom, sizeof rom, "%s/Pokemon - Red Version (Édição).gb", dir);
  snprintf(out, sizeof out, "%s/PokemonRed.exe", dir);
  write_file(stub, d, 1000);
  write_file(rom, d, 2000);
  PknBuildOpts o = opts(stub, rom, "gb", out, 2);
  o.data_dir = dir; /* a pasta de dados também é UTF-8 e volta intacta */
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PknPackInfo i;
  CHECK(pkn_read_trailer(out, &i, err, sizeof err) == PKN_OK && !strcmp(i.data_dir, dir));
  CHECK(pkn_remove(out) == 0 && !existe(out));
}

/* ===================== F3: o que o motor faz com a ROM embutida (common/src/packrun.c) ===================== */

#ifdef _WIN32
#define TSEP '\\'
#else
#define TSEP '/'
#endif
static char *junta(char *out, size_t n, const char *dir, const char *nome) { snprintf(out, n, "%s%c%s", dir, TSEP, nome); return out; }
/* o mesmo com as entradas limitadas: o gcc prova que cabe em 2048 e não avisa de truncamento a cada encadeamento de pastas */
static char *jnt(char *out, size_t n, const char *dir, const char *nome) { snprintf(out, n, "%.1000s%c%.200s", dir, TSEP, nome); return out; }

static char **g_av_ultimo; /* o argv que o pack_run alocou por último: vale até a próxima chamada */
static int run_pack(const PackEnv *env, int *ac, char ***av, PknPackInfo *info, char *err, size_t en) {
  free(g_av_ultimo);
  g_av_ultimo = NULL;
  int r = pack_run(env, ac, av, info, err, en);
  if (r == 0) g_av_ultimo = *av;
  return r;
}

static void test_pack_run(void) {
  enum { SN = 2000, RN = 70000 };
  static uint8_t stub[SN], rom[RN], rom2[RN];
  fill(stub, SN, 21); fill(rom, RN, 22); fill(rom2, RN, 23);
  char motor[1024], a_gb[1024], b_gb[1024], exe[1024], dd[1024], rd[1024], cd[1024], pd[600], err[512], p1[2048], p2[2048], rn[64];
  snprintf(motor, sizeof motor, "%s/pr-motor.exe", T);
  snprintf(a_gb, sizeof a_gb, "%s/pr-a.gb", T);
  snprintf(b_gb, sizeof b_gb, "%s/pr-b.gb", T);
  snprintf(dd, sizeof dd, "%s/padrao/dados/pokered-native", T);
  snprintf(rd, sizeof rd, "%s/padrao/rom/pokered-native", T);
  write_file(motor, stub, SN); write_file(a_gb, rom, RN); write_file(b_gb, rom2, RN);
  PknPackInfo info;
  CHECK(pack_peek(motor, &info, err, sizeof err) == PKN_TRAILER_NONE); /* o motor sem ROM: executável de desenvolvimento */

  /* v1, caminho padrão: nada se extrai (a ROM fica onde está, dentro do executável); o motor recebe o próprio executável, o deslocamento e o tamanho, e o save vai para a pasta de dados */
  PknBuildResult r;
  snprintf(exe, sizeof exe, "%s/pr-v1.exe", T);
  PknBuildOpts o = opts(motor, a_gb, "gb", exe, 1);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PackEnv env = {exe, dd, rd, "pokemon-red", NULL};
  char *av0[] = {"prog", "--scale", "2", NULL};
  int ac = 3;
  char **av = av0;
  CHECK(run_pack(&env, &ac, &av, &info, err, sizeof err) == 0);
  char savp[2048], off[32], tam[32];
  junta(savp, sizeof savp, dd, "pokemon-red.sav");
  snprintf(off, sizeof off, "%d", SN); /* a ROM começa onde o motor termina */
  snprintf(tam, sizeof tam, "%d", RN);
  CHECK(ac == 10 && !strcmp(av[0], "prog") && !strcmp(av[1], exe) && !strcmp(av[2], "--rom-offset") && !strcmp(av[3], off) && !strcmp(av[4], "--rom-size") && !strcmp(av[5], tam) &&
        !strcmp(av[6], "--save") && !strcmp(av[7], savp) && !strcmp(av[8], "--scale") && !strcmp(av[9], "2") && !av[10]);
  CHECK(info.version == 1 && info.rom_size == RN && info.rom_offset == SN && info.flags == 0);
  CHECK(pkn_is_dir(dd) && !pkn_is_dir(rd)); /* a pasta de dados nasce; a da ROM extraída nunca mais */
  char *av1[] = {"prog", NULL};
  ac = 1; av = av1;
  CHECK(run_pack(&env, &ac, &av, NULL, err, sizeof err) == 0 && ac == 8); /* prog, exe, --rom-offset, N, --rom-size, M, --save, save */

  /* o que as versões anteriores extraíram sai (era uma cópia a mais no disco); outros arquivos da pasta ficam */
  PackEnv envn = {exe, dd, rd, "pokemon-red", "Pok\xC3\xA9mon Red"};
  CHECK(pkn_mkdir_p(rd) == 0);
  write_file(junta(p1, sizeof p1, rd, "rom-antigo.gb"), stub, 10);
  write_file(junta(p2, sizeof p2, rd, "outra.txt"), stub, 10);
  char nomeada[2048], marcador[2048];
  junta(nomeada, sizeof nomeada, rd, "Pok\xC3\xA9mon Red.gb");
  junta(marcador, sizeof marcador, rd, ".rom-id");
  write_file(nomeada, rom, RN);
  write_file(marcador, (const uint8_t *)"abc", 3);
  ac = 1; av = av1;
  CHECK(run_pack(&envn, &ac, &av, NULL, err, sizeof err) == 0);
  CHECK(!existe(p1) && !existe(nomeada) && !existe(marcador) && existe(p2));
  /* uma ROM com o nome do jogo mas sem o marcador não é nossa: fica */
  write_file(nomeada, rom, RN);
  ac = 1; av = av1;
  CHECK(run_pack(&envn, &ac, &av, NULL, err, sizeof err) == 0 && existe(nomeada));

  /* outra ROM = outro id, e continua sem extrair nada */
  char exe_b[1024];
  snprintf(exe_b, sizeof exe_b, "%s/pr-v1b.exe", T);
  PknBuildResult rb;
  o = opts(motor, b_gb, "gb", exe_b, 1);
  CHECK(pkn_build(&o, &rb, err, sizeof err) == PKN_OK && strcmp(rb.id, r.id) != 0);
  PackEnv envb = {exe_b, dd, rd, "pokemon-red", NULL};
  ac = 1; av = av1;
  CHECK(run_pack(&envb, &ac, &av, NULL, err, sizeof err) == 0 && ac == 8 && !strcmp(av[1], exe_b));
  snprintf(rn, sizeof rn, "rom-%s.gb", rb.id);
  CHECK(!existe(junta(p1, sizeof p1, rd, rn)));

  /* v2 com pasta escolhida (com acento): o save e o settings.cfg ficam juntos, e o caminho padrão não é usado */
  snprintf(cd, sizeof cd, "%s/custom/ROM Capsule/pokered-native/", T); /* a barra no fim é aceita */
  char cd_limpo[1024];
  snprintf(cd_limpo, sizeof cd_limpo, "%s/custom/ROM Capsule/pokered-native", T);
  char exe2[1024];
  snprintf(exe2, sizeof exe2, "%s/pr-v2.exe", T);
  o = opts(motor, a_gb, "gb", exe2, 2);
  o.data_dir = cd; o.flags = PKN_FLAG_NO_SIDE_LNK;
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PackEnv env2 = {exe2, "", "", "pokemon-red", NULL}; /* sem pastas padrão: se tentasse usá-las, falharia */
  ac = 1; av = av1;
  CHECK(run_pack(&env2, &ac, &av, &info, err, sizeof err) == 0);
  char c_sav[2048], c_cfg[2048];
  junta(c_sav, sizeof c_sav, cd_limpo, "pokemon-red.sav");
  junta(c_cfg, sizeof c_cfg, cd_limpo, "settings.cfg");
  CHECK(ac == 10 && !strcmp(av[1], exe2) && !strcmp(av[2], "--rom-offset") && !strcmp(av[3], off) && !strcmp(av[4], "--rom-size") && !strcmp(av[5], tam) && !strcmp(av[6], "--save") &&
        !strcmp(av[7], c_sav) && !strcmp(av[8], "--config") && !strcmp(av[9], c_cfg) && !av[10]);
  CHECK(info.version == 2 && info.flags == PKN_FLAG_NO_SIDE_LNK && pkn_is_dir(cd_limpo));
  snprintf(rn, sizeof rn, "rom-%s.gb", r.id);
  CHECK(!existe(junta(p1, sizeof p1, cd_limpo, rn))); /* nenhuma ROM extraída ao lado do save */

  /* v2 portátil ("."): a pasta do próprio executável */
  snprintf(pd, sizeof pd, "%s/portatil", T);
  CHECK(pkn_mkdir_p(pd) == 0);
  char exe3[1024];
  snprintf(exe3, sizeof exe3, "%s/Jogo.exe", pd);
  o = opts(motor, a_gb, "gb", exe3, 2);
  o.data_dir = ".";
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PackEnv env3 = {exe3, "", "", "pokemon-red", NULL};
  ac = 1; av = av1;
  CHECK(run_pack(&env3, &ac, &av, NULL, err, sizeof err) == 0);
  snprintf(rn, sizeof rn, "rom-%s.gb", r.id);
  CHECK(ac == 10 && !strcmp(av[1], exe3) && !strcmp(av[7], junta(p2, sizeof p2, pd, "pokemon-red.sav")) && !strcmp(av[9], junta(p2, sizeof p2, pd, "settings.cfg")) && !existe(junta(p1, sizeof p1, pd, rn)));

  /* organizado (flag SUBFOLDERS, modo portátil): saves/ ao lado do settings.cfg e do executável, sem rom/ (a ROM não se extrai); as outras flags não mexem nisto */
  char pd2[2048], exe6[2048], sd[2048], rdd[2048], p3[2048];
  snprintf(pd2, sizeof pd2, "%s/organizado/Pok\xC3\xA9mon Red", T);
  CHECK(pkn_mkdir_p(pd2) == 0);
  snprintf(exe6, sizeof exe6, "%.1000s/PokemonRed.exe", pd2);
  o = opts(motor, a_gb, "gb", exe6, 2);
  o.data_dir = ".";
  o.flags = PKN_FLAG_SUBFOLDERS;
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PackEnv env6 = {exe6, "", "", "pokemon-red", "Pok\xC3\xA9mon Red"};
  jnt(sd, sizeof sd, pd2, "saves");
  jnt(rdd, sizeof rdd, pd2, "rom");
  /* uma pasta rom/ de uma versão anterior (a ROM com o nome do jogo e o marcador) é limpa, e a pasta some quando fica vazia */
  CHECK(pkn_mkdir_p(rdd) == 0);
  write_file(jnt(p1, sizeof p1, rdd, "Pok\xC3\xA9mon Red.gb"), rom, RN);
  write_file(jnt(p2, sizeof p2, rdd, ".rom-id"), (const uint8_t *)"abc", 3);
  write_file(jnt(p3, sizeof p3, pd2, "rom-intocada.gb"), (const uint8_t *)"x", 1); /* fora de rom/: não é da conta dele */
  ac = 1; av = av1;
  CHECK(run_pack(&env6, &ac, &av, &info, err, sizeof err) == 0 && info.flags == PKN_FLAG_SUBFOLDERS);
  CHECK(ac == 10 && !strcmp(av[1], exe6) && !strcmp(av[3], off) && !strcmp(av[5], tam) && !strcmp(av[7], jnt(p2, sizeof p2, sd, "pokemon-red.sav")) && !strcmp(av[9], jnt(p2, sizeof p2, pd2, "settings.cfg")));
  CHECK(pkn_is_dir(sd) && !pkn_is_dir(rdd) && existe(p3)); /* saves/ nasce; rom/ e o que tinha dentro saem */
  CHECK(!existe(jnt(p1, sizeof p1, rdd, "Pok\xC3\xA9mon Red.gb")) && !existe(jnt(p2, sizeof p2, rdd, ".rom-id")));
  /* a ROM de uma pasta rom/ com arquivo do usuário dentro não é apagada nem a pasta removida */
  CHECK(pkn_mkdir_p(rdd) == 0);
  write_file(jnt(p1, sizeof p1, rdd, "minha-nota.txt"), (const uint8_t *)"x", 1);
  ac = 1; av = av1;
  CHECK(run_pack(&env6, &ac, &av, NULL, err, sizeof err) == 0 && existe(p1) && pkn_is_dir(rdd));
  /* a pasta dos saves não pode ser criada (já existe um arquivo com o nome): erro com mensagem */
  char pd3[2048], exe7[2048];
  snprintf(pd3, sizeof pd3, "%s/organizado/bloqueado", T);
  CHECK(pkn_mkdir_p(pd3) == 0);
  write_file(jnt(p2, sizeof p2, pd3, "saves"), (const uint8_t *)"x", 1);
  snprintf(exe7, sizeof exe7, "%.1000s/PokemonRed.exe", pd3);
  o = opts(motor, a_gb, "gb", exe7, 2);
  o.data_dir = ".";
  o.flags = PKN_FLAG_SUBFOLDERS;
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PackEnv env7 = {exe7, "", "", "pokemon-red", NULL};
  ac = 1; av = av1;
  CHECK(run_pack(&env7, &ac, &av, NULL, err, sizeof err) == -1 && strstr(err, "saves") && ac == 1 && av == av1);

  /* 3DS: o motor recebe o próprio executável, o deslocamento onde a imagem começa e o tamanho dela (a mesma regra dos outros sistemas) */
  enum { IMG = 60000 };
  static uint8_t img[IMG];
  fill(img, sizeof img, 24);
  const uint32_t part[8][2] = {{0x20, 0x10}, {0x30, 0x40}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
  ncsd(img, part);
  char x3ds[1024], exe4[1024];
  snprintf(x3ds, sizeof x3ds, "%s/pr-x.3ds", T);
  snprintf(exe4, sizeof exe4, "%s/pr-3ds.exe", T);
  write_file(x3ds, img, sizeof img);
  o = opts(motor, x3ds, "3ds", exe4, 2);
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PackEnv env4 = {exe4, dd, rd, "pokemon-x", NULL};
  ac = 1; av = av1;
  CHECK(run_pack(&env4, &ac, &av, &info, err, sizeof err) == 0);
  CHECK(ac == 8 && !strcmp(av[1], exe4) && !strcmp(av[2], "--rom-offset") && !strcmp(av[3], "2000") && !strcmp(av[4], "--rom-size") && !strcmp(av[5], "57344") && !strcmp(av[6], "--save"));
  snprintf(rn, sizeof rn, "rom-%s.3ds", r.id);
  CHECK(!existe(junta(p1, sizeof p1, rd, rn)));

  /* a pasta dos dados não pode ser criada (o caminho passa por um arquivo): erro com mensagem, sem deixar a linha de comando pela metade */
  char bloqueio[1024], bad[1024], exe5[1024];
  snprintf(bloqueio, sizeof bloqueio, "%s/bloqueio", T);
  write_file(bloqueio, stub, 10);
  snprintf(bad, sizeof bad, "%s/bloqueio/sub", T);
  snprintf(exe5, sizeof exe5, "%s/pr-v2bad.exe", T);
  o = opts(motor, a_gb, "gb", exe5, 2);
  o.data_dir = bad;
  CHECK(pkn_build(&o, &r, err, sizeof err) == PKN_OK);
  PackEnv env5 = {exe5, "", "", "pokemon-red", NULL};
  ac = 1; av = av1;
  CHECK(run_pack(&env5, &ac, &av, NULL, err, sizeof err) == -1 && strstr(err, "criar") && ac == 1 && av == av1);
  free(g_av_ultimo);
  g_av_ultimo = NULL;
}

/* ===================== F2: catálogo e identificação de ROM ===================== */

static const uint8_t LOGO_GB[48] = {0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
                                    0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E};

static uint16_t crc16_t(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int b = 0; b < 8; b++) c = (c & 1) ? (uint16_t)((c >> 1) ^ 0xA001) : (uint16_t)(c >> 1); }
  return c;
}
static void gb_checksum(uint8_t *r) { uint8_t x = 0; for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - r[i] - 1); r[0x14D] = x; }
static void gba_checksum(uint8_t *r) { uint8_t x = 0; for (int i = 0xA0; i <= 0xBC; i++) x = (uint8_t)(x - r[i]); r[0xBD] = (uint8_t)(x - 0x19); }
static void nds_crc(uint8_t *r) { uint16_t c = crc16_t(r, 0x15E); r[0x15E] = (uint8_t)c; r[0x15F] = (uint8_t)(c >> 8); }

/* uma ROM sintética com cabeçalho VÁLIDO do jogo (código e checksums de verdade, conteúdo aleatório: o SHA-1 não está em nenhum catálogo) */
static uint8_t *rom_sintetica(const PknGame *g, size_t *n, uint32_t seed) {
  const int gb = !strcmp(g->system, "gb") || !strcmp(g->system, "gbc");
  uint8_t *r;
  if (gb) {
    const int cod = (!strcmp(g->key, "Gold") || !strcmp(g->key, "Silver") || !strcmp(g->key, "Crystal")) ? 6 : 5; /* 2 MiB nos do Color, 1 MiB nos outros */
    *n = (size_t)(32u << 10) << cod;
    r = malloc(*n); fill(r, *n, seed);
    memcpy(r + 0x104, LOGO_GB, 48);
    memset(r + 0x134, 0, 15);
    memcpy(r + 0x134, g->rom_code, strlen(g->rom_code));
    if (!strcmp(g->key, "Crystal")) memcpy(r + 0x134 + 11, "BYTE", 4); /* "PM_CRYSTAL", NUL, "BYTE": o NUL no meio é real */
    else if (!strcmp(g->key, "Gold") || !strcmp(g->key, "Silver")) r[0x134 + strlen(g->rom_code)] = 'E';
    r[0x143] = 0x80; r[0x147] = 0x13; r[0x148] = (uint8_t)cod; r[0x14A] = 1;
    gb_checksum(r);
  } else if (!strcmp(g->system, "gba")) {
    *n = 1u << 20; /* 1 MiB: o mínimo aceito (os de verdade têm 16) */
    r = malloc(*n); fill(r, *n, seed);
    r[4] = 0x24; r[5] = 0xFF; r[6] = 0xAE; r[7] = 0x51;
    memcpy(r + 0xAC, g->rom_code, 3); r[0xAF] = 'E'; r[0xB2] = 0x96;
    gba_checksum(r);
  } else if (!strcmp(g->system, "3ds")) { /* 32 KiB: a tabela de partições, o jogo em 0x4000 (até 0x7000) e o preenchimento do cartucho depois dela */
    *n = 0x8000;
    r = malloc(*n); fill(r, *n, seed);
    memcpy(r + 0x100, "NCSD", 4);
    memset(r + 0x120, 0, 64);
    r[0x120] = 0x20; r[0x124] = 0x18;
    memcpy(r + 0x4100, "NCCH", 4);
    memcpy(r + 0x4150, "CTR-P-", 6); memcpy(r + 0x4156, g->rom_code, 3); r[0x4159] = 'A';
    r[0x418F] = 4; /* sem criptografia */
  } else { /* nds: uma ROM "aparada" de 32 KiB com os programas em 0x4000 e 0x5000 */
    *n = 0x8000;
    r = malloc(*n); fill(r, *n, seed);
    memset(r, 0, 0x200);
    memcpy(r + 0x0C, g->rom_code, 3); r[0x0F] = 'O';
    r[0x14] = 0; /* cartão de 128 KiB */
    uint32_t v[] = {0x20, 0x4000, 0x2C, 0x1000, 0x30, 0x5000, 0x3C, 0x1000};
    for (int i = 0; i < 8; i += 2) for (int b = 0; b < 4; b++) r[v[i] + b] = (uint8_t)(v[i + 1] >> (8 * b));
    nds_crc(r);
  }
  return r;
}

static int idx_de(const char *key) { for (int i = 0; i < pkn_ngames; i++) if (!strcmp(pkn_games[i].key, key)) return i; return -1; }

static void test_catalogo(void) {
  CHECK(pkn_ngames > 0);
  int disp = 0;
  for (int i = 0; i < pkn_ngames; i++) {
    const PknGame *g = &pkn_games[i];
    if (i) CHECK(g->ordem > pkn_games[i - 1].ordem); /* ordenado e sem repetição */
    for (int j = 0; j < i; j++) CHECK(strcmp(g->key, pkn_games[j].key) != 0);
    CHECK(g->out_name[0] && !strchr(g->out_name, ' ') && g->dir[0] && g->id[0]);
    const char *pt = strrchr(g->rom_file, '.');
    CHECK(pt && !strcmp(pt + 1, g->rom_ext));
    if (g->soon) { CHECK(g->rom_code[0] == 0); continue; }
    disp++;
    CHECK(g->rom_code[0] != 0);
    CHECK(strlen(g->rom_sha1) >= 40 && strlen(g->rom_sha1) % 41 == 40); /* um ou mais SHA-1 de 40 dígitos separados por espaço */
    CHECK(!strcmp(g->system, "gb") || !strcmp(g->system, "gbc") || !strcmp(g->system, "gba") || !strcmp(g->system, "nds") || !strcmp(g->system, "3ds"));
  }
  CHECK(disp >= 28);
  int y = idx_de("Yellow");
  CHECK(y >= 0 && pkn_games[y].link_system && !strcmp(pkn_games[y].link_system, "gb")); /* o Yellow roda no motor do Color mas troca com a geração do Red e do Blue */
  CHECK(idx_de("Red") >= 0 && idx_de("X") >= 0 && !pkn_games[idx_de("X")].soon);
}

static void test_identificar_todos(void) {
  const int n = pkn_ngames; /* o catálogo cresce sozinho com as pastas Pokemon-*: nada de limite fixo aqui */
  PknGame *fx = malloc((size_t)n * sizeof *fx);
  char (*sha)[41] = malloc((size_t)n * sizeof *sha);
  char (*path)[2048] = malloc((size_t)n * sizeof *path);
  memcpy(fx, pkn_games, (size_t)n * sizeof *fx);
  for (int i = 0; i < n; i++) {
    const PknGame *g = &pkn_games[i];
    if (g->soon) continue;
    size_t sz;
    uint8_t *r = rom_sintetica(g, &sz, 1000u + (uint32_t)i);
    snprintf(path[i], sizeof path[i], "%s/syn-%s.%s", T, g->key, g->rom_ext);
    write_file(path[i], r, sz);
    free(r);
    char s256[65], err[64];
    CHECK(pkn_hash_file(path[i], sha[i], s256, NULL, NULL, err, sizeof err) == PKN_OK);
    fx[i].rom_sha1 = sha[i]; /* o catálogo de teste "conhece" a cópia sintética */
  }
  PknRomId id;
  for (int i = 0; i < n; i++) {
    if (pkn_games[i].soon) continue;
    CHECK(pkn_identify_rom(fx, n, i, path[i], &id, NULL, NULL) == PKN_OK);
    CHECK(id.verdict == PKN_ROM_VERIFIED && id.game == i && !strcmp(id.sha1, sha[i]));
    CHECK(pkn_identify_rom(fx, n, -1, path[i], &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_VERIFIED && id.game == i); /* sem jogo escolhido */
    CHECK(pkn_identify_rom(pkn_games, n, i, path[i], &id, NULL, NULL) == PKN_OK);               /* o catálogo real não conhece esta cópia: outra região ou revisão */
    CHECK(id.verdict == PKN_ROM_RECOGNIZED && id.game == i && strstr(id.detail, "não foi testada"));
    for (int j = 0; j < n; j++) {
      if (j == i || pkn_games[j].soon) continue;
      CHECK(pkn_identify_rom(fx, n, j, path[i], &id, NULL, NULL) == PKN_OK);
      CHECK(id.verdict == PKN_ROM_OTHER_GAME && id.game == i && strstr(id.detail, pkn_games[i].name) && strstr(id.detail, pkn_games[j].name) && id.sha1[0] == 0);
    }
  }
  free(fx); free(sha); free(path);
}

static void test_rom_danificada_e_afins(void) {
  PknRomId id;
  size_t n;
  const PknGame *red = &pkn_games[idx_de("Red")], *emerald = &pkn_games[idx_de("Emerald")], *dia = &pkn_games[idx_de("Diamond")], *px = &pkn_games[idx_de("X")];

  /* Game Boy */
  uint8_t *gb = rom_sintetica(red, &n, 1);
  CHECK(pkn_rom_header(gb, 0x4000, n, &id) == 1 && id.family == PKN_FAM_GB && !strcmp(id.code, "POKEMON RED"));
  CHECK(pkn_rom_header(gb, 0x4000, n / 2, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && id.expected_size == n && strstr(id.detail, "incompleta") && strstr(id.detail, "1 MiB") && strstr(id.detail, "512 KiB"));
  CHECK(pkn_rom_header(gb, 0x4000, n * 2, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && strstr(id.detail, "a mais"));
  gb[0x14D] ^= 0x55;
  CHECK(pkn_rom_header(gb, 0x4000, n, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && strstr(id.detail, "checksum"));
  gb[0x14D] ^= 0x55; gb[0x148] = 0x20; gb_checksum(gb);
  CHECK(pkn_rom_header(gb, 0x4000, n, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && strstr(id.detail, "inválido"));
  free(gb);

  /* Game Boy Advance */
  uint8_t *gba = rom_sintetica(emerald, &n, 2);
  CHECK(pkn_rom_header(gba, 0x4000, n, &id) == 1 && id.family == PKN_FAM_GBA && !strcmp(id.code, "BPEE"));
  CHECK(pkn_rom_header(gba, 0x4000, 100 << 10, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && strstr(id.detail, "fora do normal"));
  CHECK(pkn_rom_header(gba, 0x4000, 33u << 20, &id) == 0 && id.verdict == PKN_ROM_DAMAGED);
  { int l = pkn_lang; pkn_lang = 1; pkn_rom_header(gba, 0x4000, 100 << 10, &id); pkn_lang = l; CHECK(strstr(id.detail, "Unusual") && strstr(id.detail, "100 KiB")); }  // e em inglês
  gba[0xBD] ^= 1;
  CHECK(pkn_rom_header(gba, 0x4000, n, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && strstr(id.detail, "checksum"));
  free(gba);

  /* Nintendo DS */
  uint8_t *nds = rom_sintetica(dia, &n, 3);
  CHECK(pkn_rom_header(nds, n, n, &id) == 1 && id.family == PKN_FAM_NDS && !strcmp(id.code, "ADAO"));
  CHECK(pkn_rom_header(nds, n, 0x5000, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && strstr(id.detail, "incompleta"));  /* menor que o fim dos programas (0x6000) */
  CHECK(pkn_rom_header(nds, n, 0x30000, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && strstr(id.detail, "a mais"));     /* maior que o cartão de 128 KiB */
  nds[0x0C] ^= 1; /* mexer no cabeçalho sem refazer o CRC: deixa de ser reconhecido como DS */
  CHECK(pkn_rom_header(nds, n, n, &id) == 0 && id.verdict == PKN_ROM_UNKNOWN && id.family == PKN_FAM_NONE);
  free(nds);

  /* compactados, lixo e vazio */
  uint8_t zip[64] = {'P', 'K', 3, 4}, sz7[64] = {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C}, rar[64] = {'R', 'a', 'r', '!', 0x1A, 7};
  CHECK(pkn_rom_header(zip, sizeof zip, 5000000, &id) == 0 && id.verdict == PKN_ROM_ARCHIVE && strstr(id.detail, "compactado"));
  CHECK(pkn_rom_header(sz7, sizeof sz7, 5000000, &id) == 0 && id.verdict == PKN_ROM_ARCHIVE);
  CHECK(pkn_rom_header(rar, sizeof rar, 5000000, &id) == 0 && id.verdict == PKN_ROM_ARCHIVE);
  static uint8_t lixo[20000];
  fill(lixo, sizeof lixo, 42);
  CHECK(pkn_rom_header(lixo, sizeof lixo, sizeof lixo, &id) == 0 && id.verdict == PKN_ROM_UNKNOWN && id.family == PKN_FAM_NONE);
  CHECK(pkn_rom_header(lixo, 0, 0, &id) == 0 && id.verdict == PKN_ROM_UNKNOWN);

  /* Nintendo 3DS */
  uint8_t *ds3 = rom_sintetica(px, &n, 6);
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, n, &id) == 1 && id.family == PKN_FAM_3DS && !strcmp(id.code, "EKJA"));
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, 4ull << 30, &id) == 1); /* o cartucho inteiro, com o preenchimento */
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, 0x7000, &id) == 1);     /* aparada no fim da última partição */
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, 0x6FFF, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && id.expected_size == 0x7000 && strstr(id.detail, "incompleta"));
  ds3[0x120 + 8 * 7 + 2] = 0x60; /* a última das 8 partições conta: 0x600000 unidades = 3 GiB */
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, (uint64_t)5 << 29, &id) == 0 && id.verdict == PKN_ROM_DAMAGED && id.expected_size == (uint64_t)3 << 30 && strstr(id.detail, "3 GiB") && strstr(id.detail, "2,5 GiB"));
  ds3[0x120 + 8 * 7 + 2] = 0;
  ds3[0x418F] = 0xFB; /* todos os outros bits ligados: só o bit 2 diz que não há criptografia */
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, n, &id) == 0 && id.verdict == PKN_ROM_ENCRYPTED && !strcmp(id.code, "EKJA") && strstr(id.detail, "criptografada"));
  ds3[0x418F] = 4;
  CHECK(pkn_rom_header(ds3, 0x4000, n, &id) == 0 && id.verdict == PKN_ROM_DAMAGED); /* o cabeçalho do jogo não coube no que foi lido */
  CHECK(pkn_rom_header(ds3, 0x104, n, &id) == 0 && id.verdict == PKN_ROM_UNKNOWN);
  ds3[0x123] = 0xFF; /* a partição começa a terabytes daqui */
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, n, &id) == 0 && id.verdict == PKN_ROM_DAMAGED);
  ds3[0x123] = 0; ds3[0x4150] = 'X';
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, n, &id) == 0 && id.verdict == PKN_ROM_DAMAGED);
  ds3[0x4150] = 'C'; ds3[0x4100] = 'X';
  CHECK(pkn_rom_header(ds3, PKN_ROM_HDR_N, n, &id) == 0 && id.verdict == PKN_ROM_DAMAGED);
  free(ds3);
}

/* o que o conteúdo descriptografado tem de reconhecível: o ID do programa repetido no ExHeader, o ".code" no ExeFS e o "IVFC" no RomFS */
static void poe_conteudo_3ds(uint8_t *r) {
  memcpy(r + 0x4400, r + 0x4118, 8);
  static const uint32_t v[] = {0x41A0, 5, 0x41A4, 1, 0x41B0, 8, 0x41B4, 16}; /* em unidades de 512 bytes, a partir de 0x4000 */
  for (int i = 0; i < 8; i += 2) for (int b = 0; b < 4; b++) r[v[i] + b] = (uint8_t)(v[i + 1] >> (8 * b));
  memset(r + 0x4A00, 0, 0xA0);
  memcpy(r + 0x4A00, ".code", 5);
  memcpy(r + 0x5000, "IVFC", 4);
}

static void test_identificar_arquivos(void) {
  PknRomId id;
  char err[64];
  const PknGame *emerald = &pkn_games[idx_de("Emerald")];
  size_t n;

  /* cabeçalho de GBA válido, mas com um código que não é de nenhum jogo do projeto */
  uint8_t *r = rom_sintetica(emerald, &n, 5);
  memcpy(r + 0xAC, "ZZZE", 4);
  gba_checksum(r);
  write_file(P("estranha.gba"), r, n);
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, idx_de("Emerald"), P("estranha.gba"), &id, NULL, NULL) == PKN_OK);
  CHECK(id.verdict == PKN_ROM_UNKNOWN && id.game == -1 && strstr(id.detail, "ZZZE") && strstr(id.detail, "Game Boy Advance"));

  /* arquivo compactado de verdade, e um que não existe */
  uint8_t zip[200] = {'P', 'K', 3, 4};
  write_file(P("rom.zip"), zip, sizeof zip);
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, -1, P("rom.zip"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_ARCHIVE);
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, -1, P("nao-existe.gba"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_UNREADABLE);

  /* 3DS sem a marca de "sem criptografia" (0x418F): o conteúdo decide. Legível, é aceita; com o ExHeader, o ExeFS ou o RomFS cifrado, é recusada */
  size_t n3;
  const int px = idx_de("X");
  uint8_t *d3 = rom_sintetica(&pkn_games[px], &n3, 7);
  char sha_marcada[41];
  poe_conteudo_3ds(d3);
  write_file(P("marcada.3ds"), d3, n3);
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, px, P("marcada.3ds"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_RECOGNIZED);
  strcpy(sha_marcada, id.sha1);
  d3[0x418F] = 0;
  write_file(P("sem-marca.3ds"), d3, n3);
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, px, P("sem-marca.3ds"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_RECOGNIZED && id.game == px && !strcmp(id.code, "EKJA"));
  char sha_arquivo[41], sha256[65];
  CHECK(pkn_hash_file(P("sem-marca.3ds"), sha_arquivo, sha256, NULL, NULL, err, sizeof err) == PKN_OK && !strcmp(sha_arquivo, id.sha1) && strcmp(sha_marcada, id.sha1) != 0); /* o SHA-1 é o do arquivo como ele está */
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, idx_de("Y"), P("sem-marca.3ds"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_OTHER_GAME && id.game == px);
  static const int CIF[3] = {0x4400, 0x4A00, 0x5000}; /* o ID do programa no ExHeader, a lista do ExeFS e o começo do RomFS */
  for (int k = 0; k < 3; k++) {
    for (int i = 0; i < 0xA0; i++) d3[CIF[k] + i] ^= (uint8_t)(0x5A + 7 * i);
    write_file(P("cifrada.3ds"), d3, n3);
    CHECK(pkn_identify_rom(pkn_games, pkn_ngames, px, P("cifrada.3ds"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_ENCRYPTED && strstr(id.detail, "criptografada"));
    for (int i = 0; i < 0xA0; i++) d3[CIF[k] + i] ^= (uint8_t)(0x5A + 7 * i);
  }
  free(d3);

  /* Game Boy aparada (sem o espaço vazio do fim): a soma do cartucho (0x14E) prova que só falta isso, e a montagem devolve a ROM inteira; um corte no meio dos dados é recusado */
  for (int k = 0; k < 4; k++) {
    const int jg = idx_de(k & 2 ? "Crystal" : "Red");
    const uint8_t vazio = k & 1 ? 0xFF : 0x00;
    size_t ng, util;
    uint8_t *g = rom_sintetica(&pkn_games[jg], &ng, 11 + (uint32_t)k);
    util = ng - 300001;
    g[util - 1] = 0x77;
    memset(g + util, vazio, ng - util);
    unsigned soma = 0;
    for (size_t i = 0; i < ng; i++) if (i != 0x14E && i != 0x14F) soma += g[i];
    g[0x14E] = (uint8_t)(soma >> 8); g[0x14F] = (uint8_t)soma;
    const char *ext = k & 2 ? "gbc" : "gb";
    char sha_inteira[41], sha_exe[65], sha256b[65], e2[300];
    write_file(P("gb-inteira.gb"), g, ng);
    CHECK(pkn_identify_rom(pkn_games, pkn_ngames, jg, P("gb-inteira.gb"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_RECOGNIZED);
    strcpy(sha_inteira, id.sha1);
    write_file(P("gb-aparada.gb"), g, util);
    CHECK(pkn_identify_rom(pkn_games, pkn_ngames, jg, P("gb-aparada.gb"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_RECOGNIZED && id.game == jg && !strcmp(id.sha1, sha_inteira) && id.expected_size == 0);
    /* os dois executáveis saem iguais: o motor recebe a ROM inteira */
    write_file(P("gb-motor.exe"), g, 5000);
    PknBuildResult br;
    PknBuildOpts oi = opts(P("gb-motor.exe"), P("gb-inteira.gb"), ext, P("gb-i.exe"), 2), oa = opts(P("gb-motor.exe"), P("gb-aparada.gb"), ext, P("gb-a.exe"), 2);
    CHECK(pkn_build(&oi, &br, e2, sizeof e2) == PKN_OK && pkn_build(&oa, &br, e2, sizeof e2) == PKN_OK);
    CHECK(pkn_hash_file(P("gb-i.exe"), sha_inteira, sha_exe, NULL, NULL, e2, sizeof e2) == PKN_OK && pkn_hash_file(P("gb-a.exe"), sha_inteira, sha256b, NULL, NULL, e2, sizeof e2) == PKN_OK && !strcmp(sha_exe, sha256b));
    write_file(P("gb-cortada.gb"), g, util - 1); /* um byte de dados a menos */
    CHECK(pkn_identify_rom(pkn_games, pkn_ngames, jg, P("gb-cortada.gb"), &id, NULL, NULL) == PKN_OK && id.verdict == PKN_ROM_DAMAGED && id.expected_size == ng && strstr(id.detail, "incompleta"));
    free(g);
  }

  /* a leitura do SHA-1 pode ser cancelada (arquivo grande, com barra de progresso) */
  r[0xAC] = 'B'; r[0xAD] = 'P'; r[0xAE] = 'E'; gba_checksum(r);
  write_file(P("ok.gba"), r, n);
  g_chamadas = 0; g_cancelar_na = 1; g_ultimo_done = 0;
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, idx_de("Emerald"), P("ok.gba"), &id, cb, NULL) == PKN_CANCELED);
  g_chamadas = 0; g_cancelar_na = 0; g_ultimo_done = 0;
  CHECK(pkn_identify_rom(pkn_games, pkn_ngames, idx_de("Emerald"), P("ok.gba"), &id, cb, NULL) == PKN_OK && id.verdict == PKN_ROM_RECOGNIZED && g_chamadas >= 1);
  free(r);
  (void)err;
}

/* ===================== F5: caminhos, estado, saves, processos e atalhos ===================== */

static void set_env(const char *k, const char *v) { /* só valores ASCII: no Windows o _putenv_s usa a página de código ANSI */
#ifdef _WIN32
  _putenv_s(k, v ? v : "");
#else
  if (v) setenv(k, v, 1); else unsetenv(k);
#endif
}

static const char *self_path(void) {
  static char b[2048];
#ifdef _WIN32
  wchar_t w[2048];
  DWORD n = GetModuleFileNameW(NULL, w, 2048);
  if (n == 0 || n >= 2048 || !WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof b, NULL, NULL)) b[0] = 0;
#else
  ssize_t n = readlink("/proc/self/exe", b, sizeof b - 1);
  b[n > 0 ? n : 0] = 0;
#endif
  return b;
}

static void test_paths(void) {
  char ro[1024], lo[1024], hm[1024], buf[2048], esp[2048];
  snprintf(ro, sizeof ro, "%s/f5-guard/Roaming", T);
  snprintf(lo, sizeof lo, "%s/f5-guard/Local", T);
  snprintf(hm, sizeof hm, "%s/f5-guard/home", T);
  CHECK(pkn_mkdir_p(ro) == 0 && pkn_mkdir_p(lo) == 0 && pkn_mkdir_p(hm) == 0);
#ifdef _WIN32
  set_env("APPDATA", ro); set_env("LOCALAPPDATA", lo);
  CHECK(pkn_path_default_data_dir("pokered-native", buf, sizeof buf) == 0 && !strcmp(buf, junta(esp, sizeof esp, ro, "pokered-native")));
  CHECK(pkn_path_default_rom_dir("pokered-native", buf, sizeof buf) == 0 && !strcmp(buf, junta(esp, sizeof esp, lo, "pokered-native")));
  snprintf(esp, sizeof esp, "%s\\ROM-Capsule\\games", lo);
  CHECK(pkn_path_default_exe_dir(buf, sizeof buf) == 0 && !strcmp(buf, esp));
  CHECK(pkn_path_launcher_config_dir(buf, sizeof buf) == 0 && !strcmp(buf, junta(esp, sizeof esp, ro, "rom-capsule-launcher")));
  /* o ponto de encontro do cabo: a pasta do motor, criada aqui, e nunca mais longo do que cabe num socket (107 bytes) */
  char curta[1024], longa[1200], dir[1300];
  snprintf(curta, sizeof curta, "%s/Jos\xC3\xA9", T);
  pkn_mkdir_p(curta);
  wchar_t wc[1024];
  MultiByteToWideChar(CP_UTF8, 0, curta, -1, wc, 1024);
  SetEnvironmentVariableW(L"LOCALAPPDATA", wc); /* com acento: o set_env não serve */
  snprintf(dir, sizeof dir, "%s\\rom-capsule", curta);
  snprintf(esp, sizeof esp, "%s\\link-capsula.sock", dir);
  if (strlen(esp) <= 107) CHECK(!pkn_is_dir(dir) && pkn_path_link_sock("capsula", buf, sizeof buf) == 0 && !strcmp(buf, esp) && pkn_is_dir(dir));
  for (int i = 90; i <= 110; i++) { /* o limite exato, contado no caminho inteiro */
    int n = i - 12 - 18; /* "\\rom-capsule" e "\\link-capsula.sock" */
    if (n <= (int)strlen(T) + 1) continue;
    snprintf(longa, sizeof longa, "%s/", T);
    size_t l = strlen(longa);
    memset(longa + l, 'x', (size_t)n - l); longa[n] = 0;
    set_env("LOCALAPPDATA", longa);
    int r = pkn_path_link_sock("capsula", buf, sizeof buf);
    CHECK(i <= 107 ? r == 0 && (int)strlen(buf) == i : r == -1);
  }
  set_env("LOCALAPPDATA", NULL);
  CHECK(pkn_path_link_sock("capsula", buf, sizeof buf) == -1);
  set_env("LOCALAPPDATA", lo);
  set_env("APPDATA", NULL);
  CHECK(pkn_path_default_data_dir("x", buf, sizeof buf) == -1); /* sem APPDATA não há como saber */
  set_env("APPDATA", ro);
#else
  { /* o ponto de encontro do cabo: a pasta do motor, criada aqui, só do usuário (0700) */
    char run[64] = "/tmp/pkn-run-XXXXXX", dir[128];
    CHECK(mkdtemp(run) != NULL);
    set_env("XDG_RUNTIME_DIR", run);
    snprintf(dir, sizeof dir, "%s/rom-capsule", run);
    snprintf(esp, sizeof esp, "%s/link-capsula.sock", dir);
    struct stat st;
    CHECK(pkn_path_link_sock("capsula", buf, sizeof buf) == 0 && !strcmp(buf, esp) && stat(dir, &st) == 0 && (st.st_mode & 0777) == 0700);
    chmod(dir, 0755); /* aberta aos outros: o motor a recusaria, e aqui também */
    CHECK(pkn_path_link_sock("capsula", buf, sizeof buf) == -1);
    pkn_rmdir(dir); pkn_rmdir(run);
    set_env("XDG_RUNTIME_DIR", NULL);
    snprintf(esp, sizeof esp, "/tmp/rom-capsule-%u/link-capsula.sock", (unsigned)getuid());
    CHECK(pkn_path_link_sock("capsula", buf, sizeof buf) == 0 && !strcmp(buf, esp));
  }
  set_env("HOME", hm); set_env("XDG_DATA_HOME", NULL); set_env("XDG_CONFIG_HOME", NULL);
  snprintf(esp, sizeof esp, "%s/.local/share/pokered-native", hm);
  CHECK(pkn_path_default_data_dir("pokered-native", buf, sizeof buf) == 0 && !strcmp(buf, esp));
  CHECK(pkn_path_default_rom_dir("pokered-native", buf, sizeof buf) == 0 && !strcmp(buf, esp)); /* no Linux a ROM extraída fica junto dos saves */
  snprintf(esp, sizeof esp, "%s/.local/share/rom-capsule/games", hm);
  CHECK(pkn_path_default_exe_dir(buf, sizeof buf) == 0 && !strcmp(buf, esp));
  snprintf(esp, sizeof esp, "%s/.config/rom-capsule-launcher", hm);
  CHECK(pkn_path_launcher_config_dir(buf, sizeof buf) == 0 && !strcmp(buf, esp));
  set_env("PKN_MENU_DIR", NULL);
  snprintf(esp, sizeof esp, "%s/.local/share/applications", hm);
  CHECK(pkn_path_menu_dir(buf, sizeof buf) == 0 && !strcmp(buf, esp));
  /* XDG_DATA_HOME e XDG_CONFIG_HOME mandam */
  char xd[1024];
  snprintf(xd, sizeof xd, "%s/f5-guard/xdg", T);
  set_env("XDG_DATA_HOME", xd);
  snprintf(esp, sizeof esp, "%s/pokered-native", xd);
  CHECK(pkn_path_default_data_dir("pokered-native", buf, sizeof buf) == 0 && !strcmp(buf, esp));
  set_env("XDG_DATA_HOME", NULL);
  /* a área de trabalho: sem user-dirs.dirs é ~/Desktop; com ele, o que ele diz (aqui com acento e $HOME) */
  set_env("PKN_DESKTOP_DIR", NULL);
  snprintf(esp, sizeof esp, "%s/Desktop", hm);
  CHECK(pkn_path_desktop_dir(buf, sizeof buf) == 0 && !strcmp(buf, esp));
  snprintf(buf, sizeof buf, "%s/.config", hm);
  pkn_mkdir_p(buf);
  snprintf(buf, sizeof buf, "%s/.config/user-dirs.dirs", hm);
  const char *ud = "# comentario\nXDG_DOWNLOAD_DIR=\"$HOME/Downloads\"\nXDG_DESKTOP_DIR=\"$HOME/\xC3\x81rea de Trabalho\"\n";
  write_file(buf, (const uint8_t *)ud, strlen(ud));
  snprintf(esp, sizeof esp, "%s/\xC3\x81rea de Trabalho", hm);
  CHECK(pkn_path_desktop_dir(buf, sizeof buf) == 0 && !strcmp(buf, esp));
#endif
  /* nos dois: PKN_DESKTOP_DIR e PKN_MENU_DIR mandam, e um buffer pequeno demais é erro (nunca texto cortado) */
  set_env("PKN_DESKTOP_DIR", "/area/de/trabalho"); set_env("PKN_MENU_DIR", "/menu/dos/atalhos");
  CHECK(pkn_path_desktop_dir(buf, sizeof buf) == 0 && !strcmp(buf, "/area/de/trabalho"));
  CHECK(pkn_path_menu_dir(buf, sizeof buf) == 0 && !strcmp(buf, "/menu/dos/atalhos"));
  char pequeno[6];
  CHECK(pkn_path_default_data_dir("pokered-native", pequeno, sizeof pequeno) == -1);
  set_env("PKN_DESKTOP_DIR", NULL); set_env("PKN_MENU_DIR", NULL);
}

static void test_state(void) {
  char arq[2048];
  snprintf(arq, sizeof arq, "%s/f5-estado/pasta nova/launcher.ini", T);
  PknState *s = pkn_state_load(arq); /* o arquivo não existe: estado vazio */
  CHECK(s && !strcmp(pkn_state_get(s, "Red", "pasta", "padrão"), "padrão"));
  CHECK(pkn_state_set(s, "Red", "pasta", "D:\\Jogos\\ROM Capsule") == 0);
  CHECK(pkn_state_set(s, "Red", "exe", "D:\\Jogos\\ROM Capsule\\PokemonRed.exe") == 0);
  CHECK(pkn_state_set(s, "launcher", "tema", "escuro") == 0);
  CHECK(pkn_state_set(s, "Blue", "pasta", "/home/você/Jogos") == 0);
  CHECK(pkn_state_set(s, "Red", "conta", "a=b=c") == 0);                  /* o valor pode ter "=" */
  CHECK(pkn_state_set(s, "Red", "multi", "linha1\nlinha2\r\nlinha3") == 0); /* sem quebra de linha: vira espaço */
  CHECK(pkn_state_set(s, "Red", "tema", "x") == 0 && pkn_state_set(s, "Red", "tema", NULL) == 0); /* apagar uma chave */
  CHECK(pkn_state_save(s, arq) == 0 && existe(arq) && !existe(P("f5-estado/pasta nova/launcher.ini.tmp"))); /* cria a pasta; não sobra .tmp */
  pkn_state_free(s);

  s = pkn_state_load(arq);
  CHECK(!strcmp(pkn_state_get(s, "Red", "pasta", ""), "D:\\Jogos\\ROM Capsule"));
  CHECK(!strcmp(pkn_state_get(s, "Red", "exe", ""), "D:\\Jogos\\ROM Capsule\\PokemonRed.exe"));
  CHECK(!strcmp(pkn_state_get(s, "Blue", "pasta", ""), "/home/você/Jogos"));
  CHECK(!strcmp(pkn_state_get(s, "launcher", "tema", ""), "escuro"));
  CHECK(!strcmp(pkn_state_get(s, "Red", "conta", ""), "a=b=c"));
  CHECK(!strcmp(pkn_state_get(s, "Red", "multi", ""), "linha1 linha2  linha3"));
  CHECK(!strcmp(pkn_state_get(s, "Red", "tema", "nenhum"), "nenhum"));
  size_t n;
  uint8_t *txt = read_file(arq, &n);
  CHECK(txt && strstr((char *)txt, "[Red]") && strstr((char *)txt, "[Blue]") && strstr((char *)txt, "[Red]") < strstr((char *)txt, "[Blue]")); /* a ordem das seções se mantém */
  free(txt);
  pkn_state_del_section(s, "Red");
  CHECK(pkn_state_save(s, arq) == 0);
  pkn_state_free(s);
  s = pkn_state_load(arq);
  CHECK(!strcmp(pkn_state_get(s, "Red", "pasta", "sumiu"), "sumiu") && !strcmp(pkn_state_get(s, "Blue", "pasta", ""), "/home/você/Jogos"));
  pkn_state_free(s);

  /* leitura tolerante: BOM, CRLF, comentários, lixo, chave fora de seção, seção quebrada, chave repetida (vale a última) */
  const char *sujo = "\xEF\xBB\xBF# comentario\r\n; outro\r\nsolta=fora de secao\r\n[]\r\nx=y\r\n[Red\r\nz=w\r\n[Gold]\r\n=semchave\r\nlinha sem igual\r\npasta=C:\\um\r\npasta=C:\\dois\r\nvazia=\r\n[Silver]\r\nok=1";
  write_file(P("f5-sujo.ini"), (const uint8_t *)sujo, strlen(sujo));
  s = pkn_state_load(P("f5-sujo.ini"));
  CHECK(!strcmp(pkn_state_get(s, "Gold", "pasta", ""), "C:\\dois"));
  CHECK(!strcmp(pkn_state_get(s, "Gold", "vazia", "x"), ""));
  CHECK(!strcmp(pkn_state_get(s, "Silver", "ok", ""), "1"));
  CHECK(!strcmp(pkn_state_get(s, "", "x", "n"), "n") && !strcmp(pkn_state_get(s, "Red", "z", "n"), "n"));
  pkn_state_free(s);
}

typedef struct { void *h; } Trava;
static Trava segura_trava(const char *path) { /* uma trava como a do motor: um byte do arquivo, exclusiva e sem espera */
  Trava t = {NULL};
#ifdef _WIN32
  HANDLE h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  OVERLAPPED ov;
  memset(&ov, 0, sizeof ov);
  if (h != INVALID_HANDLE_VALUE && LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &ov)) t.h = h;
#else
  int fd = open(path, O_RDWR | O_CREAT, 0666);
  if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) == 0) t.h = (void *)(intptr_t)(fd + 1);
#endif
  return t;
}
static void solta_trava(Trava t) {
#ifdef _WIN32
  CloseHandle((HANDLE)t.h);
#else
  close((int)(intptr_t)t.h - 1);
#endif
}

static void test_saves(void) {
  char D[1024], N[1024], p1[2048], p2[2048], err[64];
  snprintf(D, sizeof D, "%s/f5-saves/dados", T);
  snprintf(N, sizeof N, "%s/f5-saves/novo/sub", T);
  CHECK(pkn_mkdir_p(D) == 0);
  static uint8_t cem[100], cinq[50];
  fill(cem, sizeof cem, 31); fill(cinq, sizeof cinq, 32);
  write_file(junta(p1, sizeof p1, D, "pokemon-red.sav"), cem, sizeof cem);
  write_file(junta(p1, sizeof p1, D, "pokemon-red-perfil3.sav"), cinq, sizeof cinq);
  write_file(junta(p1, sizeof p1, D, "settings.cfg"), cinq, 20);

  pkn_profile_save_path(D, "pokemon-red", 1, p1, sizeof p1);
  CHECK(!strcmp(p1, junta(p2, sizeof p2, D, "pokemon-red.sav")));
  pkn_profile_save_path(D, "pokemon-red", 2, p1, sizeof p1);
  CHECK(!strcmp(p1, junta(p2, sizeof p2, D, "pokemon-red-perfil2.sav")));
  PknProfileInfo pi;
  pkn_profile_info(D, "pokemon-red", 1, &pi);
  CHECK(pi.exists && pi.size == 100 && !pi.open && llabs((long long)(pi.mtime - (int64_t)time(NULL))) < 300);
  pkn_profile_info(D, "pokemon-red", 2, &pi);
  CHECK(!pi.exists && pi.size == 0 && !pi.open);

  /* a trava: livre sem arquivo e com arquivo solto; ocupada enquanto alguém a segura; livre de novo depois */
  char lock[2100];
  snprintf(lock, sizeof lock, "%s%cpokemon-red-perfil3.sav.lock", D, TSEP);
  CHECK(pkn_save_lock_busy(lock) == 0);
  write_file(lock, cinq, 0);
  CHECK(pkn_save_lock_busy(lock) == 0);
  Trava t = segura_trava(lock);
  CHECK(t.h != NULL);
  CHECK(pkn_save_lock_busy(lock) == 1);
  pkn_profile_info(D, "pokemon-red", 3, &pi);
  CHECK(pi.exists && pi.open);
  solta_trava(t);
  CHECK(pkn_save_lock_busy(lock) == 0);
  CHECK(pkn_save_lock_busy(junta(p1, sizeof p1, D, "nao-existe.lock")) == 0);
  CHECK(!existe(junta(p1, sizeof p1, D, "nao-existe.lock"))); /* espiar não cria o arquivo */

  /* a migração copia (nunca move), cria a pasta nova e pula o que o jogo não tem */
  PknMigrateResult r;
  int mrc = pkn_migrate_data(D, N, "pokemon-red", PKN_MIG_SKIP, &r);
  if (mrc != 0 || r.copied != 3 || r.conflicts != 0 || r.failed != 0) printf("  (migracao: rc=%d copiados=%d conflitos=%d falhas=%d)\n", mrc, r.copied, r.conflicts, r.failed);
  CHECK(mrc == 0 && r.copied == 3 && r.conflicts == 0 && r.failed == 0);
  size_t n;
  uint8_t *x = read_file(junta(p1, sizeof p1, N, "pokemon-red.sav"), &n);
  CHECK(x && n == 100 && !memcmp(x, cem, 100));
  free(x);
  CHECK(existe(junta(p1, sizeof p1, N, "pokemon-red-perfil3.sav")) && existe(junta(p1, sizeof p1, N, "settings.cfg")));
  CHECK(!existe(junta(p1, sizeof p1, N, "pokemon-red-perfil2.sav")) && !existe(junta(p1, sizeof p1, N, "pokemon-red-perfil4.sav")));
  CHECK(existe(junta(p1, sizeof p1, D, "pokemon-red.sav"))); /* a origem continua lá */

  /* com tudo já no destino: PULAR não toca em nada; SUBSTITUIR guarda cópia .bak-AAAAMMDD do que existia */
  write_file(junta(p1, sizeof p1, N, "pokemon-red.sav"), (const uint8_t *)"DIFERENTE", 9);
  CHECK(pkn_migrate_data(D, N, "pokemon-red", PKN_MIG_SKIP, &r) == 0 && r.copied == 0 && r.conflicts == 3 && !strcmp(r.conflict_names[0], "pokemon-red.sav"));
  x = read_file(junta(p1, sizeof p1, N, "pokemon-red.sav"), &n);
  CHECK(x && n == 9 && !memcmp(x, "DIFERENTE", 9));
  free(x);
  CHECK(pkn_migrate_data(D, N, "pokemon-red", PKN_MIG_OVERWRITE, &r) == 0 && r.copied == 3 && r.conflicts == 3);
  char stamp[16], bak[64];
  time_t agora = time(NULL);
  strftime(stamp, sizeof stamp, "%Y%m%d", localtime(&agora));
  snprintf(bak, sizeof bak, "pokemon-red.sav.bak-%s", stamp);
  x = read_file(junta(p1, sizeof p1, N, bak), &n);
  CHECK(x && n == 9 && !memcmp(x, "DIFERENTE", 9)); /* o que existia foi guardado */
  free(x);
  x = read_file(junta(p1, sizeof p1, N, "pokemon-red.sav"), &n);
  CHECK(x && n == 100 && !memcmp(x, cem, 100)); /* e o do destino agora é o da origem */
  free(x);
  /* destino impossível (o caminho passa por um arquivo): erro, sem copiar nada */
  char ruim[1024];
  snprintf(ruim, sizeof ruim, "%s/f5-saves/dados/pokemon-red.sav/sub", T);
  CHECK(pkn_migrate_data(D, ruim, "pokemon-red", PKN_MIG_SKIP, &r) == -1 && r.copied == 0 && r.failed > 0);
  (void)err;
}

/* abre o próprio teste como processo ajudante e espera ele sair: 0 saiu (code recebe o código), -1 não abriu, -2 não saiu em 15 s. O ASan do GCC 9 às vezes cai na partida com
 * o kernel novo do WSL2 (o filho morre por SIGSEGV, 128+11): outro sorteio de memória resolve, então esse código específico repete até 5 vezes. */
static int spawn_ate_sair(const char *const *args, int *code, char *err, size_t en) {
  for (int t = 0; t < 5; t++) {
    PknProc *p = pkn_spawn(self_path(), args, NULL, err, en);
    if (!p) return -1;
    int saiu = pkn_proc_wait(p, 15000, code) == 1;
    pkn_proc_close(p);
    if (saiu && *code == 139 && t < 4) continue;
    return saiu ? 0 : -2;
  }
  return -2;
}

static void test_pastas_organizadas(void) {
  char base[2048], de[2048], para[2048], dsav[2048], dcfg[2048], psav[2048], f[2048], g[2048];
  snprintf(base, sizeof base, "%s/f7-layout", T);
  jnt(de, sizeof de, base, "antigo");
  jnt(para, sizeof para, base, "novo");
  jnt(psav, sizeof psav, para, "saves");
  CHECK(pkn_mkdir_p(de) == 0);
  /* pkn_rmdir: só apaga pasta vazia, nunca o que há dentro */
  write_file(jnt(f, sizeof f, de, "x.txt"), (const uint8_t *)"x", 1);
  CHECK(pkn_rmdir(de) == -1 && pkn_is_dir(de) && existe(f));
  CHECK(pkn_remove(f) == 0 && pkn_rmdir(de) == 0 && !pkn_is_dir(de));
  CHECK(pkn_rmdir(de) == -1); /* já não existe */
  CHECK(pkn_mkdir_p(de) == 0);
  /* migração do layout antigo (tudo na mesma pasta) para o organizado (saves/ à parte) */
  const char *id = "pokemon-red";
  char s1[2048], s2[2048], cfg[2048];
  pkn_profile_save_path(de, id, 1, s1, sizeof s1);
  pkn_profile_save_path(de, id, 2, s2, sizeof s2);
  jnt(cfg, sizeof cfg, de, "settings.cfg");
  uint8_t a1[100], a2[50];
  memset(a1, 0xA1, sizeof a1);
  memset(a2, 0xB2, sizeof a2);
  write_file(s1, a1, sizeof a1);
  write_file(s2, a2, sizeof a2);
  write_file(cfg, (const uint8_t *)"cfg", 3);
  jnt(dsav, sizeof dsav, para, "settings.cfg");
  PknMigrateResult r;
  CHECK(pkn_migrate_layout(de, de, psav, para, id, PKN_MIG_SKIP, &r) == 0 && r.copied == 3 && r.conflicts == 0 && r.failed == 0);
  pkn_profile_save_path(psav, id, 1, f, sizeof f);
  pkn_profile_save_path(psav, id, 2, g, sizeof g);
  CHECK(existe(f) && existe(g) && existe(dsav));             /* os saves foram para saves/ e o settings.cfg para a pasta do jogo */
  CHECK(!existe(jnt(dcfg, sizeof dcfg, para, "pokemon-red.sav")));  /* e nada ficou solto ao lado */
  CHECK(existe(s1) && existe(s2) && existe(cfg));            /* copiar, nunca mover */
  /* conflito: o save do destino evoluiu; manter não mexe, substituir guarda .bak */
  uint8_t c1[100];
  memset(c1, 0xC3, sizeof c1);
  write_file(f, c1, sizeof c1);
  CHECK(pkn_migrate_layout(de, de, psav, para, id, PKN_MIG_SKIP, &r) == 0 && r.copied == 0 && r.conflicts == 3);
  CHECK(pkn_migrate_layout(de, de, psav, para, id, PKN_MIG_OVERWRITE, &r) == 0 && r.copied == 3 && r.conflicts == 3);
  {
    char stamp[16], bak[2300];
    time_t agora = time(NULL);
    strftime(stamp, sizeof stamp, "%Y%m%d", localtime(&agora));
    snprintf(bak, sizeof bak, "%s.bak-%s", f, stamp);
    uint64_t bs = 0;
    CHECK(pkn_file_size(bak, &bs) == 0 && bs == sizeof c1); /* a cópia .bak do save substituído */
  }
  /* o pkn_migrate_data de sempre (uma pasta só nos dois lados) segue igual */
  char outra[2048];
  jnt(outra, sizeof outra, base, "outra");
  CHECK(pkn_migrate_data(de, outra, id, PKN_MIG_SKIP, &r) == 0 && r.copied == 3);
  pkn_profile_save_path(outra, id, 1, f, sizeof f);
  CHECK(existe(f));

  /* o atalho adaptativo dentro da pasta do jogo (PKN_SC_FOLDER): "<Nome>.lnk" no Windows, "<Nome>.desktop" no Linux, com --perfil auto */
  char gdir[2048], gexe[2048], lnk[2048], alvo[2048], args[256], erro[256];
  jnt(gdir, sizeof gdir, base, "Pok\xC3\xA9mon Red");
  jnt(gexe, sizeof gexe, gdir, "PokemonRed.exe");
  CHECK(pkn_mkdir_p(gdir) == 0);
  write_file(gexe, (const uint8_t *)"MZ", 2);
  static const uint8_t png[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10, 1, 2, 3, 4};
  PknShortcut sc = {"Pok\xC3\xA9mon Red", "pokemon-red", gexe, "--perfil auto", "Pok\xC3\xA9mon Red", png, sizeof png, gdir};
#ifdef _WIN32
  char esperado[2048];
  snprintf(esperado, sizeof esperado, "%.1000s\\Pok\xC3\xA9mon Red.lnk", gdir);
#else
  char esperado[2048];
  snprintf(esperado, sizeof esperado, "%.1000s/Pok\xC3\xA9mon Red.desktop", gdir);
#endif
  CHECK(pkn_shortcut_create(&sc, PKN_SC_FOLDER, lnk, sizeof lnk, erro, sizeof erro) == 0);
  CHECK(!strcmp(lnk, esperado) && existe(lnk));
  CHECK(pkn_shortcut_read(lnk, alvo, sizeof alvo, args, sizeof args) == 0 && !strcmp(args, "--perfil auto"));
  sc.dir = NULL; /* sem a pasta, não há onde pôr */
  CHECK(pkn_shortcut_create(&sc, PKN_SC_FOLDER, lnk, sizeof lnk, erro, sizeof erro) == -1 && erro[0]);
  CHECK(pkn_shortcut_remove(esperado) == 0 && !existe(esperado));
}

static void test_spawn(void) {
  char err[256], eco[1024];
  int code = -1;
  const char *a7[] = {"--sai", "7", NULL};
  CHECK(spawn_ate_sair(a7, &code, err, sizeof err) == 0 && code == 7); /* sai sozinho, com o código dele */
  PknProc *p;

  const char *dorme[] = {"--dorme", "60000", NULL};
  int rodando = 0;
  p = NULL;
  for (int t = 0; t < 5 && !rodando; t++) { /* se o ajudante cair na partida (ASan do GCC 9 no kernel novo), tenta de novo */
    p = pkn_spawn(self_path(), dorme, NULL, err, sizeof err);
    if (!p) break;
    if (pkn_proc_wait(p, 300, &code) == 0) rodando = 1; /* ainda roda */
    else { pkn_proc_close(p); p = NULL; }
  }
  CHECK(p && pkn_proc_pid(p) > 0);
  CHECK(rodando);
#ifdef _WIN32
  CHECK(p && pkn_procs_front(&p, 1) == 0); /* ele não tem janela */
  { /* um com janela (fora da tela, sem tomar o foco): aparece sozinho, e só conta o conjunto quando todos têm a sua */
    const char *janela[] = {"--janela", "60000", NULL};
    PknProc *j = pkn_spawn(self_path(), janela, NULL, err, sizeof err);
    int r = 0;
    for (int t = 0; j && t < 200 && !r; t++) { r = pkn_procs_front(&j, 1); if (!r) Sleep(25); }
    CHECK(r == 1);
    PknProc *dois[2] = {j, p};
    CHECK(j && p && pkn_procs_front(dois, 2) == 0);
    if (j) { pkn_proc_kill(j); CHECK(pkn_proc_wait(j, 15000, &code) == 1); pkn_proc_close(j); }
  }
#else
  CHECK(p && pkn_procs_front(&p, 1) == -1);
#endif
  if (p) { pkn_proc_kill(p); CHECK(pkn_proc_wait(p, 15000, &code) == 1); pkn_proc_close(p); }

  const char *curto[] = {"--dorme", "400", NULL}; /* larga um processo que ainda roda: o pkn_reap recolhe quando ele terminar */
  p = pkn_spawn(self_path(), curto, NULL, err, sizeof err);
  CHECK(p);
  pkn_proc_close(p);
  pkn_reap();

  err[0] = 0;
  CHECK(pkn_spawn("nao-existe-mesmo-xyz", a7, NULL, err, sizeof err) == NULL && err[0]); /* programa inexistente: erro com mensagem */

  /* os argumentos chegam idênticos, mesmo os difíceis: espaço, aspas, acento, barra invertida no fim, vazio */
  snprintf(eco, sizeof eco, "%s/f5-eco.txt", T);
  pkn_remove(eco);
  const char *dif[] = {"--eco", eco, "a b", "\"aspas\"", "a\xC3\xA7\xC3\xA3o \xC3\xA9 Pok\xC3\xA9mon", "C:\\pasta com espaco\\", "x\\\"y", "", "--perfil", "auto", NULL};
  CHECK(spawn_ate_sair(dif, &code, err, sizeof err) == 0 && code == 0);
  size_t n;
  uint8_t *x = read_file(eco, &n);
  const char *esperado = "a b\n\"aspas\"\na\xC3\xA7\xC3\xA3o \xC3\xA9 Pok\xC3\xA9mon\nC:\\pasta com espaco\\\nx\\\"y\n\n--perfil\nauto\n";
  CHECK(x && n == strlen(esperado) && !memcmp(x, esperado, n));
  free(x);
}

static int mesmo_caminho(const char *a, const char *b) { /* o Windows normaliza barras e ignora maiúsculas */
#ifdef _WIN32
  for (; *a && *b; a++, b++) {
    char x = *a == '/' ? '\\' : *a, y = *b == '/' ? '\\' : *b;
    if (x >= 'A' && x <= 'Z') x += 32;
    if (y >= 'A' && y <= 'Z') y += 32;
    if (x != y) return 0;
  }
  return !*a && !*b;
#else
  return !strcmp(a, b);
#endif
}

static void test_shortcuts(void) {
  char desk[1024], menu[1024], exe[1024], out[2048], target[2048], args[512], err[256];
  snprintf(desk, sizeof desk, "%s/f5-desktop", T);
  snprintf(menu, sizeof menu, "%s/f5-menu", T);
  snprintf(exe, sizeof exe, "%s/f5-jogos/Pok\xC3\xA9mon Native/Jogo a\xC3\xA7\xC3\xA3o.exe", T);
  set_env("PKN_DESKTOP_DIR", desk);
  set_env("PKN_MENU_DIR", menu);
#ifndef _WIN32
  char xdg[1024];
  snprintf(xdg, sizeof xdg, "%s/f5-xdg-icones", T);
  set_env("XDG_DATA_HOME", xdg);
#endif
  char dir[1024];
  snprintf(dir, sizeof dir, "%s/f5-jogos/Pok\xC3\xA9mon Native", T);
  CHECK(pkn_mkdir_p(dir) == 0);
  write_file(exe, (const uint8_t *)"MZ", 2);
  char exe_rel[1024];
  snprintf(exe_rel, sizeof exe_rel, "%s", exe);
#ifdef _WIN32
  _fullpath(exe, exe_rel, sizeof exe); /* o launcher sempre passa o caminho absoluto do executável */
#else
  char resolvido[4096]; /* o realpath da glibc exige PATH_MAX */
  if (realpath(exe_rel, resolvido)) snprintf(exe, sizeof exe, "%.1000s", resolvido);
#endif
  static const uint8_t png[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10, 1, 2, 3, 4};
  PknShortcut sc = {"Pok\xC3\xA9mon Red", "pokemon-red", exe, "--perfil auto", "Pok\xC3\xA9mon Red rodando nativo", png, sizeof png, NULL};

  err[0] = 0;
  int src = pkn_shortcut_create(&sc, PKN_SC_DESKTOP, out, sizeof out, err, sizeof err);
  if (src != 0) printf("  (atalho: %s)\n", err);
  CHECK(src == 0 && existe(out));
  int rrc = pkn_shortcut_read(out, target, sizeof target, args, sizeof args);
  if (rrc != 0 || !mesmo_caminho(target, exe) || strcmp(args, "--perfil auto")) printf("  (lido: rc=%d alvo=[%s] args=[%s] esperado=[%s])\n", rrc, target, args, exe);
  CHECK(rrc == 0 && mesmo_caminho(target, exe) && !strcmp(args, "--perfil auto"));
  char desk_arq[2048];
  snprintf(desk_arq, sizeof desk_arq, "%s", out);
  CHECK(pkn_shortcut_create(&sc, PKN_SC_DESKTOP, out, sizeof out, err, sizeof err) == 0 && !strcmp(out, desk_arq)); /* de novo: atualiza o mesmo arquivo */
  char menu_arq[2048];
  CHECK(pkn_shortcut_create(&sc, PKN_SC_MENU, menu_arq, sizeof menu_arq, err, sizeof err) == 0 && existe(menu_arq) && strcmp(menu_arq, desk_arq) != 0);
  CHECK(pkn_shortcut_read(menu_arq, target, sizeof target, args, sizeof args) == 0 && mesmo_caminho(target, exe));
#ifndef _WIN32
  struct stat st;
  CHECK(stat(desk_arq, &st) == 0 && (st.st_mode & 0777) == 0755); /* executável: o GNOME e o KDE só abrem assim */
  size_t n;
  uint8_t *x = read_file(desk_arq, &n);
  CHECK(x && strstr((char *)x, "StartupWMClass=pokemon-red") && strstr((char *)x, "Icon=pokemon-red") && strstr((char *)x, "Actions=perfil1;perfil2;perfil3;perfil4;") &&
        strstr((char *)x, "[Desktop Action perfil4]") && strstr((char *)x, "Categories=Game;") && strstr((char *)x, "Terminal=false"));
  free(x);
  char icone[2048];
  snprintf(icone, sizeof icone, "%s/icons/hicolor/256x256/apps/pokemon-red.png", xdg);
  x = read_file(icone, &n);
  CHECK(x && n == sizeof png && !memcmp(x, png, sizeof png)); /* o PNG foi para o tema hicolor */
  free(x);
  /* um caminho com espaço, aspas, cifrão, crase, porcento e barra invertida volta idêntico (os dois escapes do Exec) */
  PknShortcut dificil = sc;
  dificil.exe = "/tmp/a b/$x\"y`z%w\\v/jogo";
  CHECK(pkn_shortcut_create(&dificil, PKN_SC_MENU, out, sizeof out, err, sizeof err) == 0);
  CHECK(pkn_shortcut_read(out, target, sizeof target, args, sizeof args) == 0 && !strcmp(target, dificil.exe) && !strcmp(args, "--perfil auto"));
#endif
  CHECK(pkn_shortcut_remove(desk_arq) == 0 && !existe(desk_arq));
  CHECK(pkn_shortcut_remove(desk_arq) == 0); /* já não existe: continua dando certo */
  CHECK(pkn_shortcut_remove(menu_arq) == 0 && !existe(menu_arq));
  set_env("PKN_DESKTOP_DIR", NULL);
  set_env("PKN_MENU_DIR", NULL);
}

/* ===================== F6: pacote de ícones, validação de pasta e URL de arquivo ===================== */

static size_t monta_assets(uint8_t *b, const char *const *chaves, const char *const *dados, int n) {
  size_t pos = 16 + 56 * (size_t)n;
  memcpy(b, "PKNASST1", 8);
  b[8] = (uint8_t)n; b[9] = b[10] = b[11] = 0; memset(b + 12, 0, 4);
  size_t corpo = pos;
  for (int i = 0; i < n; i++) {
    uint8_t *e = b + 16 + 56 * (size_t)i;
    memset(e, 0, 56);
    strncpy((char *)e, chaves[i], 39);
    size_t len = strlen(dados[i]);
    for (int k = 0; k < 8; k++) { e[40 + k] = (uint8_t)((uint64_t)corpo >> (8 * k)); e[48 + k] = (uint8_t)((uint64_t)len >> (8 * k)); }
    memcpy(b + corpo, dados[i], len);
    corpo += len;
  }
  return corpo;
}

static void test_assets(void) {
  static uint8_t b[4096];
  const char *chaves[] = {"Red", "FireRed", "_launcher"}, *dados[] = {"PNG-do-red", "PNG-do-firered!!", "PNG-do-launcher"};
  size_t n = monta_assets(b, chaves, dados, 3);
  PknAssets a;
  char err[200];
  CHECK(pkn_assets_open(&a, b, n, err, sizeof err) == 0 && a.count == 3);
  const uint8_t *d;
  size_t dn;
  CHECK(pkn_assets_get(&a, "FireRed", &d, &dn) == 0 && dn == 16 && !memcmp(d, "PNG-do-firered!!", 16));
  CHECK(pkn_assets_get(&a, "_launcher", &d, &dn) == 0 && dn == 15 && !memcmp(d, "PNG-do-launcher", 15));
  CHECK(pkn_assets_get(&a, "Blue", &d, &dn) == -1 && d == NULL && dn == 0);
  CHECK(pkn_assets_get(&a, "", &d, &dn) == -1);

  /* blocos inválidos */
  static uint8_t m[4096];
  memcpy(m, b, n); m[0] = 'X';
  CHECK(pkn_assets_open(&a, m, n, err, sizeof err) == -1 && strstr(err, "selo"));
  memcpy(m, b, n); m[8] = 0;
  CHECK(pkn_assets_open(&a, m, n, err, sizeof err) == -1);
  memcpy(m, b, n); m[8] = 200;                                   /* diz ter 200 arquivos: o índice não cabe */
  CHECK(pkn_assets_open(&a, m, n, err, sizeof err) == -1);
  CHECK(pkn_assets_open(&a, b, 10, err, sizeof err) == -1);      /* truncado no cabeçalho */
  CHECK(pkn_assets_open(&a, b, 16 + 56, err, sizeof err) == -1); /* truncado no índice */
  CHECK(pkn_assets_open(&a, NULL, 100, err, sizeof err) == -1);
  memcpy(m, b, n); m[16 + 39] = 'x';                             /* chave sem NUL no fim */
  CHECK(pkn_assets_open(&a, m, n, err, sizeof err) == -1);
  memcpy(m, b, n); m[16 + 40] = 1;                               /* o arquivo começaria dentro do índice */
  CHECK(pkn_assets_open(&a, m, n, err, sizeof err) == -1);
  memcpy(m, b, n); m[16 + 48] = 0xFF; m[16 + 49] = 0xFF;         /* tamanho maior que o bloco */
  CHECK(pkn_assets_open(&a, m, n, err, sizeof err) == -1);
  memcpy(m, b, n); memcpy(m + 16 + 56, "Red", 4);                /* chave repetida */
  CHECK(pkn_assets_open(&a, m, n, err, sizeof err) == -1 && strstr(err, "repetida"));
  /* qualquer corrupção: nunca estoura, e quando aceita todo ponteiro fica dentro do bloco */
  uint32_t semente = 12345;
  for (int it = 0; it < 4000; it++) {
    memcpy(m, b, n);
    for (int k = 0; k < 1 + it % 3; k++) { semente = semente * 1664525u + 1013904223u; m[(semente >> 8) % n] = (uint8_t)(semente >> 24); }
    size_t tam = (it % 7 == 0) ? (semente >> 5) % (n + 1) : n;
    if (pkn_assets_open(&a, m, tam, err, sizeof err) == 0) {
      for (int i = 0; i < 3; i++) {
        if (pkn_assets_get(&a, chaves[i], &d, &dn) == 0) CHECK(d >= m && d + dn <= m + tam);
      }
    }
  }
}

static void test_pathcheck(void) {
  PknPathCheck c;
  char base[1024], p[2048], buf[2200];
  snprintf(base, sizeof base, "%s/f6-pc", T);
  CHECK(pkn_mkdir_p(base) == 0);
  pkn_path_check("", 1000, &c);
  CHECK(c.kind == PKN_PC_EMPTY && c.blocks && c.msg[0]);
  pkn_path_check(NULL, 0, &c);
  CHECK(c.kind == PKN_PC_EMPTY && c.blocks);
  memset(p, 'a', 300); p[300] = 0;
  pkn_path_check(p, 0, &c);
  CHECK(c.kind == PKN_PC_TOO_LONG && c.blocks && strstr(c.msg, "200"));
#ifdef _WIN32
  pkn_path_check("C:\\Program Files\\Pok\xC3\xA9mon Native", 0, &c);
  CHECK(c.kind == PKN_PC_NEEDS_ADMIN && c.blocks);
  pkn_path_check("c:\\windows\\system32\\x", 0, &c); /* maiúsculas e minúsculas não importam */
  CHECK(c.kind == PKN_PC_NEEDS_ADMIN && c.blocks);
  pkn_path_check("C:\\Program Filesx\\a", 0, &c);    /* só o componente inteiro conta */
  CHECK(c.kind != PKN_PC_NEEDS_ADMIN);
#else
  pkn_path_check("/usr/local/share/jogos", 0, &c);
  CHECK(c.kind == PKN_PC_NEEDS_ADMIN && c.blocks);
  pkn_path_check("/opt/pokemon", 0, &c);
  CHECK(c.kind == PKN_PC_NEEDS_ADMIN && c.blocks);
  pkn_path_check("/usrx/jogos", 0, &c);
  CHECK(c.kind != PKN_PC_NEEDS_ADMIN);
#endif
  /* uma pasta que ainda não existe, dentro de uma que existe e é gravável: serve, e a conferência NÃO a cria */
  junta(p, sizeof p, base, "novo");
  junta(buf, sizeof buf, p, "sub");
  pkn_path_check(buf, 10u << 20, &c);
  CHECK(c.kind == PKN_PC_OK && !c.blocks && c.msg[0] == 0 && c.free_bytes > (10u << 20));
  CHECK(!pkn_is_dir(p) && !pkn_is_dir(buf));
  CHECK(!existe(junta(buf, sizeof buf, base, ".pkn-teste"))); /* o arquivo de teste de escrita some */
  /* espaço insuficiente */
  pkn_path_check(base, (uint64_t)1 << 62, &c);
  CHECK(c.kind == PKN_PC_LOW_SPACE && c.blocks && strstr(c.msg, "Espa\xC3\xA7o livre insuficiente"));
  /* parte do caminho é um arquivo: nunca daria para criar a pasta */
  write_file(junta(p, sizeof p, base, "arquivo"), (const uint8_t *)"x", 1);
  junta(buf, sizeof buf, p, "sub");
  pkn_path_check(buf, 0, &c);
  CHECK(c.kind == PKN_PC_NOT_WRITABLE && c.blocks);
  /* nuvem: só avisa */
  const char *nuvens[] = {"OneDrive/Jogos", "onedrive/Jogos", "Dropbox/x", "Google Drive/x", "OneDrive - Empresa/x"};
  for (size_t i = 0; i < sizeof nuvens / sizeof *nuvens; i++) {
    char rel[200];
    snprintf(rel, sizeof rel, "%s", nuvens[i]);
    junta(p, sizeof p, base, rel);
    pkn_path_check(p, 0, &c);
    CHECK(c.kind == PKN_PC_CLOUD && !c.blocks && c.msg[0]);
  }
  junta(p, sizeof p, base, "OneDriveX/Jogos"); /* parecido não é nuvem */
  pkn_path_check(p, 0, &c);
  CHECK(c.kind == PKN_PC_OK);
  /* espaço livre */
  uint64_t livre = 0;
  CHECK(pkn_disk_free(base, &livre) == 0 && livre > 0);
  junta(p, sizeof p, base, "nao/existe/ainda");
  CHECK(pkn_disk_free(p, &livre) == 0 && livre > 0); /* sobe até uma pasta que exista */
}

static void test_url_e_tamanhos(void) {
  char u[512], t[64];
#ifdef _WIN32
  CHECK(pkn_file_url("C:\\Users\\x\\Pok\xC3\xA9mon Native", u, sizeof u) == 0 && !strcmp(u, "file:///C:/Users/x/Pok%C3%A9mon%20Native"));
  CHECK(pkn_file_url("\\\\servidor\\pasta\\a b", u, sizeof u) == 0 && !strcmp(u, "file://servidor/pasta/a%20b"));
  CHECK(pkn_file_url("D:/misto\\barras", u, sizeof u) == 0 && !strcmp(u, "file:///D:/misto/barras"));
#else
  CHECK(pkn_file_url("/home/x y/\xC3\xA9", u, sizeof u) == 0 && !strcmp(u, "file:///home/x%20y/%C3%A9"));
#endif
  CHECK(pkn_file_url("/a#b?c%d&e", u, sizeof u) == 0 && strstr(u, "a%23b%3Fc%25d%26e"));
  CHECK(pkn_file_url("/aaaaaaaaaaaaaaaaaaaaaaaa", u, 12) == -1); /* buffer pequeno demais: erro, nunca texto cortado */
  pkn_fmt_bytes(0, t, sizeof t);                              CHECK(!strcmp(t, "0 B"));
  pkn_fmt_bytes(786u << 10, t, sizeof t);                     CHECK(!strcmp(t, "786 KiB"));
  pkn_fmt_bytes(1u << 20, t, sizeof t);                       CHECK(!strcmp(t, "1 MiB"));
  pkn_fmt_bytes((3u << 19), t, sizeof t);                     CHECK(!strcmp(t, "1,5 MiB"));
  pkn_fmt_bytes((uint64_t)1 << 30, t, sizeof t);              CHECK(!strcmp(t, "1,00 GiB"));
  pkn_fmt_bytes((uint64_t)1100 << 20, t, sizeof t);           CHECK(!strcmp(t, "1,07 GiB"));
  pkn_fmt_bytes(512u << 20, t, sizeof t);                     CHECK(!strcmp(t, "512 MiB"));
}

int main(int argc, char **argv) {
  /* modos de ajuda: o próprio teste é o "outro programa" que o test_spawn abre */
#ifdef _WIN32
  { /* os argumentos chegam na página de código ANSI; os testes querem UTF-8 */
    int wn;
    wchar_t **w = CommandLineToArgvW(GetCommandLineW(), &wn);
    if (w) {
      char **v = calloc((size_t)wn + 1, sizeof *v);
      for (int i = 0; i < wn; i++) {
        int len = WideCharToMultiByte(CP_UTF8, 0, w[i], -1, NULL, 0, NULL, NULL);
        v[i] = malloc((size_t)len);
        WideCharToMultiByte(CP_UTF8, 0, w[i], -1, v[i], len, NULL, NULL);
      }
      argv = v; argc = wn;
    }
  }
#endif
  if (argc >= 3 && !strcmp(argv[1], "--sai")) return atoi(argv[2]);
#ifdef _WIN32
  if (argc >= 3 && !strcmp(argv[1], "--janela")) {
    HWND h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, -32000, -32000, 8, 8, NULL, NULL, NULL, NULL);
    ShowWindow(h, SW_SHOWNOACTIVATE);
    Sleep((DWORD)atoi(argv[2]));
    return 0;
  }
#endif
  if (argc >= 3 && !strcmp(argv[1], "--dorme")) {
#ifdef _WIN32
    Sleep((DWORD)atoi(argv[2]));
#else
    usleep((useconds_t)atoi(argv[2]) * 1000);
#endif
    return 0;
  }
  if (argc >= 3 && !strcmp(argv[1], "--eco")) { /* escreve cada argumento restante, um por linha, em UTF-8 */
    FILE *f = fopen(argv[2], "wb");
    if (!f) return 3;
    for (int i = 3; i < argc; i++) fprintf(f, "%s\n", argv[i]);
    fclose(f);
    return 0;
  }
  snprintf(T, sizeof T, "%s", argc > 1 ? argv[1] : "build/tmp/launcher-core");
  if (pkn_mkdir_p(T) != 0) { printf("não consegui criar %s\n", T); return 2; }
  test_hash();
  test_build_v1_e_v2();
  test_erros();
  test_3ds();
  test_cancelar_e_progresso();
  test_utf8();
  test_pack_run();
  test_catalogo();
  test_identificar_todos();
  test_rom_danificada_e_afins();
  test_identificar_arquivos();
  test_paths();
  test_state();
  test_saves();
  test_spawn();
  test_shortcuts();
  test_pastas_organizadas();
  test_assets();
  test_pathcheck();
  test_url_e_tamanhos();
  printf("%d verificações, %d falhas\n", g_checks, g_falhas);
  return g_falhas ? 1 : 0;
}
