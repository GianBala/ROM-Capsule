#pragma once
/* O que um motor de jogo faz no começo do main() quando o executável traz a ROM embutida (o equivalente do AppRun do AppImage): acha as pastas de dados e troca a linha de
 * comando por <o próprio executável> --rom-offset N --rom-size M --save <pasta>/<ID>.sav [--config <pasta>/settings.cfg] <argumentos do usuário>: o motor lê a ROM de dentro
 * do executável, sem extrair nada (common/src/romsrc.h). É comum ao Windows (winpack.c) e ao Linux
 * (linuxpack.c); só usa a libc e a API de arquivos do sistema (no Windows, as funções "wide": os caminhos são UTF-8 e funcionam com ou sem o manifesto de UTF-8). */
#include "packfmt.h"

typedef struct {
  const char *exe;      /* o caminho do próprio executável, em UTF-8 */
  const char *data_dir; /* a pasta dos saves e das configurações no caminho padrão do sistema, sem barra no fim (pode ser vazia se o trailer traz data_dir) */
  const char *rom_dir;  /* a pasta onde versões anteriores extraíam a ROM no caminho padrão, sem barra no fim: só para apagar o que ficou lá */
  const char *game_id;  /* o save é <game_id>.sav */
  const char *game_name; /* o nome do jogo ("Pokémon Red"): as versões anteriores extraíam a ROM como <nome>.<ext> (com o marcador .rom-id ao lado) e o motor apaga essa cópia; NULL = só as rom-<id> */
} PackEnv;

/* Lê o trailer do próprio executável: PKN_TRAILER_OK, PKN_TRAILER_NONE (executável de desenvolvimento, sem ROM embutida) ou PKN_TRAILER_BAD (err diz o que houve). */
int pack_peek(const char *exe, PknPackInfo *info, char *err, size_t errn);

/* Com ROM embutida: cria as pastas dos dados, apaga a ROM que versões anteriores extraíram (uma cópia a mais no disco) e reescreve argc/argv.
 *   data_dir do trailer ausente -> as pastas padrão de `env`; "." -> a pasta do próprio executável (modo portátil); outro valor -> essa pasta.
 *   Fora do caminho padrão o save e o settings.cfg ficam na pasta dos dados (com SUBFOLDERS, o save em saves/) e o --config é passado.
 *   Em todos os sistemas nada se extrai: passa o próprio executável com --rom-offset e --rom-size, e o motor lê a ROM de dentro dele.
 * Devolve 0 (info recebe o trailer) ou -1 (err diz o que houve; argc e argv não mudam). Os argumentos do usuário vêm depois dos injetados, então valem em vez deles.
 * O novo argv é um único bloco de malloc (o vetor e as strings injetadas): o motor o deixa viver até o fim do processo, e os testes o liberam com free(argv). */
int pack_run(const PackEnv *env, int *argc, char ***argv, PknPackInfo *info, char *err, size_t errn);
