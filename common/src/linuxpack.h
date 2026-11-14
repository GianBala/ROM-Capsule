#pragma once
/* Linux: o equivalente do winpack.c. Chamado no começo do main(). Se o executável traz uma ROM embutida (o ELF único que o launcher monta), extrai a ROM para a pasta de
 * dados (~/.local/share/<pasta do jogo>/, a mesma do AppImage) e troca a linha de comando por <ROM extraída> --save <pasta>/<ID>.sav <argumentos do usuário>.
 * Sem ROM embutida (executável de desenvolvimento, ou o binário dentro de um AppImage, que recebe a ROM do AppRun) não faz nada. */
#ifdef __linux__
void linuxpack_init(int *argc, char ***argv);
#endif
