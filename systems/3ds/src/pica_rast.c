/* O rasterizador com o conjunto de instruções básico do compilador, e a escolha entre ele e o de AVX2. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#if defined(__SSE2__)
#include <immintrin.h>
#endif

#include "pica_rast.h"

#define OPS pica_rast_base
#define OPS_NAME "base"
#define OPS_LINK
#include "pica_rast.inc"

/* PN_SIMD=0 força a versão básica (as duas dão a mesma imagem; serve para conferir isso e para medir) */
const RastOps *pica_rast_ops(void) {
  static const RastOps *ops;
  if (ops) return ops;
  const RastOps *o = &pica_rast_base;
#if defined(__x86_64__) || defined(__i386__)
  const char *e = getenv("PN_SIMD");
  if (pica_rast_avx2 && !(e && *e == '0') && __builtin_cpu_supports("avx2")) o = pica_rast_avx2;
#endif
  ops = o;
  return o;
}
