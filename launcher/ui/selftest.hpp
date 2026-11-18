#pragma once
// O autoteste do launcher: sem janela de verdade (driver de vídeo "dummy" e renderizador por software), tudo dentro de uma pasta de testes que o próprio teste cria,
// com APPDATA, LOCALAPPDATA, HOME e as pastas de atalhos apontadas para lá: nunca toca nos saves nem nos atalhos de quem roda.
// Percorre a máquina de estados com ROMs sintéticas (conferir, criar build, atalhos, trocar de pasta com migração, remover) e, com `shots`, grava as capturas de tela.
int run_selftest(const char *dir, bool shots);

// Grava o que o renderizador acabou de desenhar (a janela de verdade, pelo SDL_RenderReadPixels: lê só o que o próprio launcher desenhou, nunca a tela do usuário). true se gravou.
struct SDL_Renderer;
bool save_renderer_png(SDL_Renderer *ren, const char *path);
