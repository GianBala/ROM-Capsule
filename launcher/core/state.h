#pragma once
/* O estado do launcher (launcher.ini): seções "[Chave do jogo]" com linhas chave=valor, em UTF-8, uma por jogo mais a "[launcher]" das opções gerais.
 * Leitura tolerante (linha inválida é ignorada, arquivo ausente é estado vazio, como o settings.cfg do motor) e gravação atômica (.tmp e troca). Nunca guarda a ROM.
 * Um valor não tem quebra de linha (vira espaço): um caminho do Windows ou do Linux nunca precisa de uma. */

typedef struct PknState PknState;

PknState *pkn_state_load(const char *path); /* nunca NULL (a não ser sem memória) */
const char *pkn_state_get(const PknState *s, const char *section, const char *key, const char *def);
int pkn_state_set(PknState *s, const char *section, const char *key, const char *value); /* value NULL apaga a chave; 0 ok, -1 sem memória */
void pkn_state_del_section(PknState *s, const char *section);
int pkn_state_save(const PknState *s, const char *path); /* cria a pasta se faltar; 0 ok, -1 erro */
void pkn_state_free(PknState *s);
