#pragma once
/* Idioma da interface (menu do Esc, avisos da conexão e título da janela): inglês é o padrão e português é a tradução.
 * TR(lang, inglês, português) escolhe o texto. Fica à parte do settings.h para o link.c e o dslink.c usarem sem puxar o SDL. */
enum { LANG_EN, LANG_PT, LANG_COUNT };
#define TR(lang, en, pt) ((lang) == LANG_PT ? (pt) : (en))
