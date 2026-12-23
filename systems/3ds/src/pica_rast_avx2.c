/* O rasterizador compilado para AVX2, escolhido em tempo de execução por pica_rast_ops. Sem FMA de propósito: os resultados são iguais aos da versão básica, bit a bit.
 * No MinGW o GCC não alinha a pilha em 32 bytes (defeito 54412 do GCC) e um vetor guardado nela derruba o programa; o montador resolve isso com -muse-unaligned-vector-move, e o Makefile
 * define PICA_AVX2_OK quando o aceita. Sem ele, no Windows, fica só a versão básica. */
#include "pica_rast.h"

#if defined(__x86_64__) && defined(__GNUC__) && (!defined(__MINGW32__) || defined(PICA_AVX2_OK))
#include <immintrin.h>
#include <math.h>
#include <string.h>
#pragma GCC push_options
#pragma GCC target("avx2")
#pragma GCC optimize("fp-contract=off")
#define OPS rast_avx2
#define OPS_NAME "avx2"
#define OPS_LINK static
#ifndef __AVX2__
#error "o compilador não aceitou o alvo avx2"
#endif
#include "pica_rast.inc"
#pragma GCC pop_options
const RastOps *const pica_rast_avx2 = &rast_avx2;
#else
const RastOps *const pica_rast_avx2 = NULL;
#endif
