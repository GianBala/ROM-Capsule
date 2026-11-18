#pragma once
/* O que vai DENTRO do executável do launcher (embed.c, por .incbin): os motores dos jogos, o pacote de ícones e o texto das licenças (a fonte é a do sistema: ui/fonts.cpp). Nada disto é lido de arquivo
 * em tempo de execução: o launcher é um arquivo só. Os caminhos de origem vêm do Makefile (embed_paths.h gerado em build/launcher/). */
#ifdef __cplusplus
extern "C" {
#endif
extern const unsigned char pkn_embed_stubs[], pkn_embed_stubs_end[];
extern const unsigned char pkn_embed_assets[], pkn_embed_assets_end[];
extern const unsigned char pkn_embed_licenses[], pkn_embed_licenses_end[];  // LICENSE + THIRD-PARTY-NOTICES.md (texto, para o launcher mostrar)
#ifdef __cplusplus
}
#endif
