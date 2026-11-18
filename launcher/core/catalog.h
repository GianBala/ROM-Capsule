#pragma once
/* O catálogo de jogos do launcher. Não é escrito à mão: launcher/tools/gen-catalog.py o gera (build/launcher/catalog.c) a partir dos game.conf de games/Pokemon-<Jogo>,
 * então uma pasta nova em games/ com o game.conf completo aparece no launcher na próxima compilação. */

typedef struct {
  const char *key;         /* "Red": a pasta é Pokemon-Red */
  const char *name;        /* "Pokémon Red" */
  const char *id;          /* ID da janela e do .desktop: "pokemon-red" */
  const char *dir;         /* pasta de dados: "pokered-native" */
  const char *bin;         /* nome do binário: "pokered" */
  const char *system;      /* "gb", "gbc", "gba", "nds" ou "3ds" */
  const char *link_system; /* o jogo roda no motor de `system` mas conecta na geração desse outro (Yellow: "gb"); NULL se não houver */
  int ordem;               /* geração = ordem / 100; a posição dentro dela é o resto */
  const char *rom_file;    /* nome da ROM no game.conf ("Pokemon - Red Version.gb") */
  const char *rom_ext;     /* extensão canônica, sem ponto e minúscula ("gb") */
  const char *out_name;    /* nome do executável sem extensão ("PokemonRed") */
  const char *rom_code;    /* prefixo do código no cabeçalho da ROM (vazio nos jogos em breve) */
  const char *rom_sha1;    /* SHA-1 das cópias verificadas, separados por espaço (vazio se nenhuma) */
  int soon;                /* 1 = "Em breve": aparece na lista, mas ainda não dá para montar */
} PknGame;

extern const PknGame pkn_games[]; /* ordenado por `ordem` */
extern const int pkn_ngames;
