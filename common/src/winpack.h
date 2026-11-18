#pragma once
/* Windows: o equivalente do AppRun do AppImage. Chamado no começo do main(). Se o .exe traz uma ROM embutida (common/scripts/windows.sh), troca a linha de
 * comando por <o próprio .exe> --rom-offset N --rom-size M --save <pasta de dados>\<ID>.sav <argumentos do usuário> (o motor lê a ROM de dentro do .exe, sem extrair) e cria o atalho "<Nome>.lnk" ao lado do .exe; sem ROM embutida
 * (executável de desenvolvimento) não faz nada além de ligar a saída ao terminal que o abriu. */
#ifdef _WIN32
void winpack_init(int *argc, char ***argv);
#endif
