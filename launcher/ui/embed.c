/* Embute arquivos no executável com o .incbin do montador (GCC e MinGW): nada de converter megabytes em código C. Cada EMBED define pkn_embed_<nome> e
 * pkn_embed_<nome>_end (logo depois do último byte do arquivo: o tamanho é end - início; o byte zero que vem depois só impede o símbolo final de ficar sem dados). Compile com o diretório do projeto como pasta atual
 * (os caminhos de embed_paths.h são relativos a ela). */
#include "embed.h"
#include "embed_paths.h"

#ifdef _WIN32
#define EMBED_SECTION ".section .rdata,\"dr\"\n"
#define EMBED_NOSTACK ""
#else
#define EMBED_SECTION ".section .rodata\n"
#define EMBED_NOSTACK ".section .note.GNU-stack,\"\",%progbits\n"
#endif

#define EMBED(sym, path) \
  __asm__(EMBED_SECTION ".global " #sym "\n.balign 16\n" #sym ":\n.incbin \"" path "\"\n.global " #sym "_end\n" #sym "_end:\n.byte 0\n.text\n" EMBED_NOSTACK);

EMBED(pkn_embed_stubs, PKN_EMBED_STUBS)
EMBED(pkn_embed_assets, PKN_EMBED_ASSETS)
EMBED(pkn_embed_licenses, PKN_EMBED_LICENSES)
