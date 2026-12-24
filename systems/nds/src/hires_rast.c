/* O desenho em alta resolução com o conjunto de instruções básico do compilador, e a escolha entre ele e o de AVX2. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "hires_rast.h"

#define OPS hires_ops_base
#define OPS_NAME "base"
#define OPS_LINK
#include "hires_rast.inc"

/* PN_SIMD=0 força a versão básica (as duas dão a mesma imagem; serve para conferir isso e para medir) */
const HrOps *hires_ops(void) {
  const HrOps *o = &hires_ops_base;
#if defined(__x86_64__) || defined(__i386__)
  const char *e = getenv("PN_SIMD");
  if (hires_ops_avx2 && !(e && *e == '0') && __builtin_cpu_supports("avx2")) o = hires_ops_avx2;
#endif
  return o;
}
