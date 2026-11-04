/* Só para o modo armadilha do UBSan no Windows (veja ubsan.sh): imprime o endereço onde uma armadilha parou o programa, para o addr2line traduzir em arquivo e linha.
 * Compile com -Wl,--disable-dynamicbase para o endereço bater com o do executável. */
#include <windows.h>
#include <stdio.h>

static LONG WINAPI handler(EXCEPTION_POINTERS *e) {
  fprintf(stderr, "[trap] excecao %08lX em %p (imagem em %p)\n", (unsigned long)e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void *)GetModuleHandle(NULL));
  fflush(stderr);
  return EXCEPTION_EXECUTE_HANDLER;
}

__attribute__((constructor)) static void trap_init(void) { SetUnhandledExceptionFilter(handler); }
