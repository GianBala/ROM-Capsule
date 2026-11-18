#pragma once
/* Linux: o equivalente do winpack.c. Chamado no começo do main(). Se o executável traz uma ROM embutida (o ELF único que o launcher monta), troca a linha de comando por
 * <o próprio executável> --rom-offset N --rom-size M --save <pasta>/<ID>.sav <argumentos do usuário> (a pasta é ~/.local/share/<pasta do jogo>/, a mesma do AppImage):
 * o motor lê a ROM de dentro do ELF, sem extrair nada.
 * Sem ROM embutida (executável de desenvolvimento, ou o binário dentro de um AppImage, que recebe a ROM do AppRun) não faz nada. */
#ifdef __linux__
void linuxpack_init(int *argc, char ***argv);
#endif
