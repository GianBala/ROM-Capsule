#pragma once
// O seletor de arquivos e de pastas do Windows na versão mais moderna do sistema: o Common Item Dialog (IFileOpenDialog), o mesmo do Explorador de Arquivos atual (acesso rápido,
// busca, painel de navegação). O SDL3 usado aqui ainda abre o estilo antigo ("Procurar Pasta") para pastas, então no Windows o launcher chama este direto.
// Em outros sistemas não existe: winnative_available() é false e a interface usa o SDL (portal XDG ou zenity) com o navegador próprio de reserva.
#include <functional>
#include <string>

enum class DlgResult { Chosen, Canceled, Failed };

bool winnative_available();

// Abre o diálogo numa thread própria (a interface continua desenhando; o diálogo bloqueia só a janela dona) e chama done(resultado, caminho em UTF-8) nessa thread.
// hwnd: a janela dona (HWND, ou nullptr). folder: escolhe uma pasta. filter_name e filter_ext (ex.: "ROM de Pokémon Red" e "gb") valem só para arquivos; start_dir pode ser vazio.
void winnative_open(void *hwnd, bool folder, const std::string &title, const std::string &filter_name, const std::string &filter_ext, const std::string &all_files_label,
                    const std::string &start_dir, std::function<void(DlgResult, std::string)> done);

// Teste (Windows): abre o diálogo de arquivo e o de pasta, confere que são as janelas modernas (a classe DirectUIHWND dentro de #32770) com o título pedido e as fecha com WM_CLOSE
// na própria janela (do próprio processo, sem mouse nem teclado). Devolve true se tudo bateu; report diz o que viu.
bool winnative_selftest(std::string &report);
