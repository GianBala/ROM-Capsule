#pragma once
/* Os saves de um jogo vistos de fora do motor: o caminho de cada perfil, se existe e quando foi gravado, se o perfil está aberto em outra janela (a MESMA trava que o
 * motor usa: um byte do arquivo <save>.lock, LockFileEx no Windows e flock no Linux) e a migração dos dados para outra pasta. */
#include <stddef.h>
#include <stdint.h>

typedef struct {
  int exists;      /* o arquivo .sav existe */
  uint64_t size;
  int64_t mtime;   /* segundos desde 1970 da última gravação (0 se não existe) */
  int open;        /* o perfil está aberto agora em alguma janela */
} PknProfileInfo;

/* <pasta>/<ID>.sav no perfil 1 e <pasta>/<ID>-perfilN.sav nos outros (a regra de profile_path em common/src/frontend.c) */
void pkn_profile_save_path(const char *data_dir, const char *game_id, int profile, char *out, size_t n);

/* 1 = a trava está com outro processo (o perfil está aberto), 0 = livre ou sem arquivo de trava, -1 = não deu para saber. Nunca cria nem altera o arquivo. */
int pkn_save_lock_busy(const char *lock_path);
/* Pega a trava do perfil (criando o arquivo se faltar): enquanto estiver conosco, o motor recusa abrir esse perfil. NULL = está com outro processo ou não deu para criar. */
void *pkn_save_lock_take(const char *lock_path);
void pkn_save_lock_release(void *lock); /* aceita NULL */

void pkn_profile_info(const char *data_dir, const char *game_id, int profile, PknProfileInfo *out);

typedef enum { PKN_MIG_SKIP = 0, PKN_MIG_OVERWRITE = 1 } PknMigratePolicy; /* arquivo que já existe no destino: não mexe, ou guarda como <nome>.bak-AAAAMMDD e substitui */

typedef struct {
  int copied, conflicts, failed;
  char conflict_names[8][96]; /* os arquivos que já existiam no destino (com SKIP: ficaram como estavam) */
} PknMigrateResult;

/* Copia (nunca move) os saves dos 4 perfis e o settings.cfg de from_dir para to_dir. Quem chama confere antes que nenhum perfil da origem está aberto. */
int pkn_migrate_data(const char *from_dir, const char *to_dir, const char *game_id, PknMigratePolicy policy, PknMigrateResult *r);
/* O mesmo com as pastas dos saves e do settings.cfg separadas nos dois lados (a pasta organizada do jogo guarda os saves em <pasta>/saves). */
int pkn_migrate_layout(const char *from_saves, const char *from_cfg, const char *to_saves, const char *to_cfg, const char *game_id, PknMigratePolicy policy, PknMigrateResult *r);
