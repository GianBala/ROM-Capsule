#pragma once
// A fonte da interface: a do próprio sistema, lida do disco na hora de abrir (nenhum arquivo de fonte vai dentro do launcher, então não há fonte para licenciar nem para distribuir).
// Windows: Arial (a mais tradicional), com Segoe UI, Tahoma e Verdana de reserva. Linux: Liberation Sans (a Arial livre), depois DejaVu Sans, Noto Sans e Ubuntu e, por último, a
// "sans-serif" que o fontconfig indica (fc-match). Sem nenhuma delas, a fonte embutida da própria Dear ImGui (ProggyForever, MIT), que cobre o Latin-1: o launcher abre do mesmo jeito.
#include <string>

// Carrega regular e negrito em g_font e g_bold. allow_system = false usa só a fonte da ImGui (os testes, que não podem depender do que o computador tem).
// Devolve o nome do arquivo da fonte regular usada ("" para a da ImGui).
std::string load_fonts(bool allow_system);
