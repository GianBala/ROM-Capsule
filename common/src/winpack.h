#pragma once
/* Windows: o equivalente do AppRun do AppImage. Chamado no começo do main(). Se o .exe traz uma ROM embutida (common/scripts/windows.sh), troca a linha de
 * comando por <ROM extraída> --save <pasta de dados>\<ID>.sav <argumentos do usuário> e cria o atalho "<Nome>.lnk" ao lado do .exe; sem ROM embutida
 * (executável de desenvolvimento) não faz nada além de ligar a saída ao terminal que o abriu. */
#ifdef _WIN32
void winpack_init(int *argc, char ***argv);
#endif
