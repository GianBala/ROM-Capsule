#!/bin/sh
# ci.sh: a bateria do repositório num comando, para uma integração contínua em Linux ou Windows (MSYS2 MINGW64). Roda TODAS as etapas e sai com 1 se alguma falhou
# (uma etapa que falha não esconde as seguintes), com o resumo no fim.
#   docs      verifica-docs.py (links, âncoras e tabelas)
#   testes    make test SYS=<sistema> (unidade, controles, conexão entre janelas)
#   roms      make test-roms SYS=<sistema> (ROMs de teste de terceiros; baixa na primeira vez)
#   relogio   make fuzz-clock SYS=<sistema> (fuzz do relógio e das configurações sob ASan e UBSan; só nos sistemas que o têm)
#   capturas  compila os jogos e compara as capturas sem janela com docs/referencia (precisa das ROMs; JOGOS="Red Yellow" restringe a esses)
#   reiniciar common/scripts/reiniciar.sh: o "Reiniciar o jogo" do menu (--restart) deixa o jogo como numa execução nova; junto com as capturas (usa os mesmos binários e ROMs)
#   perfil-auto common/scripts/perfil-auto.sh: --perfil auto abre no primeiro perfil livre (1 a 4) com processos vivos ao mesmo tempo, um jogo por sistema; junto com as capturas
#   pular-desenho common/scripts/pular-desenho.sh: o turbo não compõe a imagem dos quadros que o monitor não mostraria (GBA e DS); as imagens desenhadas e o save têm de sair
#             iguais ao de quem compôs todos (junto com as capturas; leva cerca de 15 minutos por causa das cenas do DS)
#   launcher  o launcher (launcher/PLANO.md): o núcleo (make launcher-test), os motores desta plataforma (make -j6 stubs-windows | stubs-linux: compila os 20 jogos) e a interface com o
#             autoteste sem janela (make launcher-ui-test; a SDL3 estática se compila na primeira vez, uns minutos). CI_LAUNCHER_PACOTE=1 também monta o que se entrega (o .exe no Windows,
#             o AppImage no Linux, com o .sha256, em build/launcher/); o AppImage precisa de curl para baixar o appimagetool uma vez
#   validacao docs/validacao-de-jogo/validar.py: os quatro sistemas contra o mGBA e o melonDS em jogo REAL (saves, passeio aleatório, estado de vídeo injetado na referência); só com
#             CI_VALIDACAO=<corpus.json> (veja docs/validacao-de-jogo/README.md: precisa das referências compiladas, dos binários instrumentados e dos saves); sai com 1 se um quadro diferir
#   mutacao   common/scripts/mutation-check.py <sistema>: LENTA (de dezenas de minutos a horas por sistema); só com CI_MUTACAO=1. MUT_SHARD=K/N divide entre processos.
#             Falha também se um mutante for RECUSADO (o texto trocado não existe mais): cinco estiveram assim de 3/11 a 11/11 sem ninguém ver.
# Variáveis: CI_SISTEMAS (padrão "gb gbc gba nds"; o 3DS fica de fora, está em construção), MAKE_ARGS (acrescenta argumentos ao make, por exemplo SDL="..." onde não há
#   pkg-config, no Windows; vale também para a mutação, por MUT_MAKE_ARGS), CI_SEM_ROMS=1, CI_SEM_RELOGIO=1, CI_SEM_CAPTURAS=1, CI_SEM_PULAR=1, CI_SEM_LAUNCHER=1 pulam etapas, CI_MUTACAO=1 liga a mutação,
#   PYTHON (padrão python3, ou python). Rode da raiz do repositório. Nunca toca nos saves reais: os testes e as capturas usam pastas próprias dentro de build/.
cd "$(dirname "$0")/../.." || exit 2
SISTEMAS=${CI_SISTEMAS:-"gb gbc gba nds"}
PY=${PYTHON:-$(command -v python3 || command -v python)}
falhas=""
etapa() { # nome comando...
  nome=$1; shift
  echo "== $nome"
  if "$@"; then echo "== $nome: ok"; else echo "== $nome: FALHOU"; falhas="$falhas $nome"; fi
}
mk() { eval "make --no-print-directory $MAKE_ARGS $*"; }
etapa docs "$PY" common/scripts/verifica-docs.py
for s in $SISTEMAS; do
  etapa "testes-$s" mk test SYS="$s"
  [ -z "$CI_SEM_ROMS" ] && etapa "roms-$s" mk test-roms SYS="$s"
  [ -z "$CI_SEM_RELOGIO" ] && case "$s" in gb|gbc|gba|nds) etapa "relogio-$s" mk fuzz-clock SYS="$s" ;; esac
done
if [ -z "$CI_SEM_CAPTURAS" ]; then
  if [ -n "$JOGOS" ]; then for g in $JOGOS; do etapa "build-$g" mk GAME="$g" build; done
  else etapa build-jogos mk all-games; fi
  etapa capturas sh common/scripts/capturas.sh build/ci-capturas docs/referencia
  etapa reiniciar sh common/scripts/reiniciar.sh build/ci-reiniciar
  etapa perfil-auto sh common/scripts/perfil-auto.sh build/ci-perfil-auto
  [ -z "$CI_SEM_PULAR" ] && etapa pular-desenho sh common/scripts/pular-desenho.sh build/ci-pular-desenho
fi
if [ -z "$CI_SEM_LAUNCHER" ]; then
  case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) LPLAT=windows ;; *) LPLAT=linux ;; esac
  etapa launcher-nucleo mk launcher-test
  etapa launcher-motores mk -j6 stubs-$LPLAT
  etapa launcher-interface mk launcher-ui-test
  [ -n "$CI_LAUNCHER_PACOTE" ] && etapa launcher-pacote mk launcher-pacote
fi
if [ -n "$CI_VALIDACAO" ]; then
  etapa validacao "$PY" docs/validacao-de-jogo/validar.py "$CI_VALIDACAO" --exigir --saida build/ci-validacao
fi
if [ -n "$CI_MUTACAO" ]; then
  export MUT_MAKE_ARGS="${MUT_MAKE_ARGS:-$MAKE_ARGS}"
  for s in $SISTEMAS; do etapa "mutacao-$s" "$PY" common/scripts/mutation-check.py "$s"; done
fi
if [ -n "$falhas" ]; then echo "FALHARAM:$falhas"; exit 1; fi
echo "TUDO OK"
