#pragma once
// Abre uma pasta no gerenciador de arquivos do sistema, numa janela nova (o "Explorar arquivos" e os atalhos do menu).
// Windows: ShellExecute com o verbo "explore" e o caminho do próprio sistema (o SDL_OpenURL com um endereço file:// com %-códigos de UTF-8 falhava com pastas como "Pokémon Red").
// Linux: o SDL_OpenURL (portal XDG ou xdg-open) e, se ele falhar, o xdg-open e o gio open direto.
#include <string>

bool open_folder(const std::string &utf8_dir);
