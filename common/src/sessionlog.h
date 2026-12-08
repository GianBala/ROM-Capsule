#pragma once
/* O log da sessão, para quem relata um defeito. Um jogo montado pelo launcher (o executável com a ROM dentro) e aberto sem terminal (duplo clique, atalho, o próprio
 * launcher) não mostra a saída de erros em lugar nenhum: ela passa a ir para <save sem o .sav>.log, ao lado do save (a pasta que o "Explorar arquivos" do launcher abre),
 * refeito a cada sessão, um por perfil (pokemon-red.log, pokemon-red-perfil2.log). Aberto de um terminal, ou com a saída redirecionada para um arquivo ou um cano, nada muda. */
#include <SDL.h>
#include <stdbool.h>
#include <stddef.h>

bool session_log_path(const char *save, char *out, size_t n);           /* o caminho do log de um save: troca o .sav final por .log (ou acrescenta .log); false se não cabe */
const char *session_log_start(const char *save, const char *game);     /* começa o log (a primeira linha diz versão, jogo, data, sistema e SDL); o caminho, ou NULL se a saída ficou onde estava */
void session_log_env(SDL_Renderer *ren);                                /* com o log ativo, uma linha com o driver de vídeo, o renderizador e o driver de som */
