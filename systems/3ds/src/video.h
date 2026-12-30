#pragma once
/* Os vídeos de batalha que os jogos publicam pelo Vs. Recorder, e as notícias do BuzzNav, que usam o mesmo armazém: a ficha e o arquivo de cada um, guardados neste computador num arquivo por geração (o do GTS, com "-videos" no nome). */
#include "gts.h"
#include "nex.h"

enum { VIDEO_BODY = 65536, VIDEO_FIRST = 1 << 28 }; /* o maior arquivo aceito; o primeiro número, longe dos do GTS, que nascem em 1 */

extern const ShelfKind VIDEO_KIND;
bool video_ready(const void *rec);                            /* já chegou inteiro? */
bool video_only_rates(const void *a, const void *b);          /* os dois só diferem nas notas e nas vezes em que foi baixado? */
bool video_method(uint32_t method, const Rd *r, bool headers); /* este pedido do armazenamento comum é sobre um vídeo? */
uint32_t video_call(N3DS *n, uint32_t method, Rd *r, Wr *o);
/* O arquivo em si vai e vem por http:C, no endereço que o servidor deu. */
#define VIDEO_PAGE "/video/"
bool video_put(N3DS *n, uint64_t id, const uint8_t *d, uint32_t len);
uint8_t *video_get(N3DS *n, uint64_t id, uint32_t *len);       /* NULL = não há; quem chama libera */
