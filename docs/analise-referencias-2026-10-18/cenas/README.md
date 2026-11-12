# Cenas de jogo contra as referências

Scripts que rodam o **mesmo roteiro de entradas** no nosso jogo (sem janela) e na referência (mGBA ou melonDS) e comparam, para cada quadro nosso, o **melhor quadro da referência** numa janela de ±150 (DS, GBA) ou ±120 (Game Boy) quadros.
Foram feitos para ficar numa pasta `fid/` ao lado de `ref/` (mGBA, com `mref`) e `melon_ref/` (melonDS, com `mref_ds`); veja [../../revisao-fidelidade-2026-10-18/README.md](../../revisao-fidelidade-2026-10-18/README.md) para compilar os executores das referências.

| Script | Uso |
| --- | --- |
| `cmp_ds.sh JOGO QUADROS PASSO "--press F:BOTÃO..." --win 150` | cenas do DS contra o melonDS; `OURS_BIN=<binário>` compara um binário antigo (útil para saber se uma diferença já existia); `SAVE=<arquivo>` usa uma **cópia** do save nos dois lados |
| `cmp_game.sh JOGO gb\|gba QUADROS PASSO "--press..."` | cenas do Game Boy e do GBA contra o mGBA (para o Game Boy original passe `--dmg` ao `mref`) |
| `walkcmp.sh JOGO SISTEMA SAVE SEMENTE QUADROS` | passeio aleatório determinístico a partir de uma cópia do save (`walk.py`, `walkds.py` geram os apertos) |
| `newgame_ds.sh JOGO QUADROS` e `mash_ds.py` | roteiro de "jogo novo" do DS (Start e A apertados, toque em "sem informações") |
| `sbs.py JOGO QUADRO [saida.png]` | imagem lado a lado: nossa, da referência e a máscara de diferença |
| `frames_ours.c`, `frames_mgba.c` | Game Boy e Color: roda com **1 quadro por quadro mesmo com o LCD desligado**, como o mGBA (o `gb_run_frame` do produto leva 2), para a comparação por quadro cair no mesmo instante do jogo; só medição |
| `continuar_ds.sh JOGO PASTA [QUADROS]` | DS: continua um save nas **três combinações** (nosso grava e nosso lê, nosso grava e o melonDS lê, o melonDS grava e nosso lê) só com `A` e `Start`; `PASTA` tem `o_save.sav` e `m_save.sav`; precisa de `SCR` (a pasta com `melon_ref/`) |
| `salvar_hgss.sh JOGO` | HeartGold ou SoulSilver: jogo novo, sair do quarto, falar com a mãe, salvar pelo menu de toque nos dois motores e continuar nas três combinações |
| `mash2.py N [ATÉ]` | como `mash_ds.py`, mas o toque alterna entre pontos de botões da tela de baixo (Sim, Menino, Menina, OK do teclado e o centro); serviu ao Platinum |

| `calibrar.sh JOGO QUADROS PASSO "--press..."` e `montage.py PASTA c SAIDA.png COLUNAS ESCALA` | **Windows ou Linux**: rodam só o nosso jogo e geram uma folha de contato com um quadro a cada `PASSO` (ou nos de `SHOTLIST`); é assim que se acha o quadro de cada menu antes de fixar um roteiro (`KEEPSAV=1` mantém o save para calibrar o "continuar") |
| `salvar_continuar.sh JOGO gb\|gbc\|gba ARQ_CRIAR N ARQ_CONTINUAR N "QUADROS"` | Game Boy, Color e GBA: cada motor **cria o save pelo menu do jogo** com o mesmo roteiro, e o nosso jogo continua nos dois saves; compara a tela com a do mGBA lendo o mesmo save. Precisa de `SCR` (com `ref/mref` ou `ref/mref.exe`); grava em `WORK` (padrão `build/cenas`) |
| `roteiros/` | entradas calibradas: `red_criar.txt` (5.500 quadros) e `red_continuar.txt` (2.000; capturas 1250, 1400, 1650); `silver_criar.txt` (5.600) e `silver_continuar.txt` (1.500; capturas 900, 1100); `silver_pokegear.txt` continua o save do Silver, desce a escada, ouve a mãe e abre a Pokégear (capturar em 5050; `--clock` entra junto) |

| `roteiros/emerald_*.txt` | Emerald: `emerald_criar.txt` (12.600 quadros; só 161 apertos, abaixo do limite de 256, porque o `A` vai de 60 em 60 quadros; **pare o `A` antes do caminhão**, onde ele aciona as caixas em laço) cria o save na sala; `emerald_continuar.txt` (1.800; capturas 500 a 1500); `emerald_relogio.txt` continua o save, sobe a escada, acerta o relógio de parede e o reabre (capturar em 5500; use `--clock 2026-03-02T21:30` no nosso jogo e `mref --clock 1772497800` no mGBA) |

| `roteiros/firered_*.txt` | FireRed: `firered_criar.txt` (8.000 quadros; salva no quarto) e `firered_continuar.txt` (1.800). O **Sapphire** usa os mesmos `emerald_criar.txt` e `emerald_continuar.txt` (salva dentro do caminhão, onde o menu já abre) |

| `roteiros/sapphire_relogio.txt` | Sapphire: continua o save feito dentro do caminhão (o `emerald_criar.txt`), sai do caminhão, ouve a mãe, sobe, acerta o relógio de parede e o reabre (capturar em 8600; `--clock 2026-03-02T21:30` no nosso jogo e `mref --clock 1772497800`). Sem o `A` extra de 1.000, que reabre as caixas |
| `roteiros/crystal_relogio.txt` | Crystal: continua o save do `crystal_criar.txt`, desce a escada, anda até a porta para a mãe falar (no Crystal ela só fala aí, não ao pé da escada), segue a conversa e abre a Pokégear (capturar em 5850; `--clock 2026-03-02T21:30`) |
| `salvar_ds.sh JOGO ARQ_ENTRADAS QUADROS_CRIAR [QUADROS_CONTINUAR]` | DS, Linux ou Windows: o nosso motor e o melonDS criam o save pelo menu do jogo com as **mesmas entradas** e o save de cada um é continuado nas três combinações (A: nosso lê o nosso, B: melonDS lê o nosso, C: nosso lê o do melonDS); imprime a diferença de pixels A x B e A x C. Precisa de `SCR` com `melon_ref/`. É o `salvar_hgss.sh` sem o roteiro fixo do HeartGold |
| `roteiros/white_criar.txt` | White (34.000 quadros): jogo novo, **`down` depois do diálogo (11.500) para chegar à caixa da mesa**, escolha do inicial, o combate com o Cheren (~14.500 a 22.000) e com a Bianca (~24.400 a 28.500), `X`, toque em SAVE `(190,93)` e `A` para confirmar. Os quadros 15.500 a 21.500 são o combate para comparar com o melonDS |
| `roteiros/firered_batalha.txt` | FireRed (a partir do save do quarto, 15.500 quadros): escada (`left` sobre o degrau), porta, Pallet Town, grama ao norte (o Oak interrompe), laboratório, escolha do inicial, apelido, o rival e o combate (quadros 12.400 a 14.900). 244 apertos: no limite de 256 do executor |
| `roteiros/red_batalha.txt` | Red (a partir do save do quarto, 18.200 quadros): escada, porta, Pallet Town, grama do Oak, laboratório, Charmander (o `A` só depois de o diálogo fechar, senão o Oak repete a fala), apelido, o rival e o combate (quadros 14.000 a 17.000). O `down` para sair do laboratório se repete (13.700 a 14.700) porque o mGBA fica ~55 quadros atrás e o primeiro `down` cai com a caixa de texto aberta. 142 apertos |
| quais roteiros servem a quais jogos | **Blue**: `red_*`; **Yellow** (agora no motor do Color): `yellow_criar_gbc.txt` (5.800 quadros; o `A` para antes de 4.200, porque no Color o quarto aparece mais cedo e um `A` a mais abre o diálogo do SNES) e `yellow_continuar_gbc.txt` (apertos de **30 quadros**: com os de 4 do `red_continuar.txt` o mGBA ignora o `A@1300` e o menu aparece 2 a 4 quadros antes no nosso, o que dava 6,33% na tela do CONTINUE; use `JANELA=0`; o `yellow_criar.txt` de 6.200 quadros era do motor do Game Boy); **Gold**: `silver_*`; **Crystal**: `crystal_criar.txt` (6.600; a abertura pergunta a hora e o menu vem ~1.100 quadros depois) e `silver_continuar.txt`; **Ruby**: `emerald_*`; **LeafGreen**: `firered_*` |

O `mref` ganhou `--clock SEGUNDOS` (relógio fixo do console, `RTC_FIXED`, em segundos desde 1970): sem ele o mGBA lê a hora do computador e duas execuções nunca coincidem.

Red, Blue e Yellow agora saem **coloridos** (paleta do Color pelo título); o `cmp_game.sh` liga `POKE_DMG_GRAY=1` no nosso lado para comparar em tons de cinza com o mGBA do modo DMG (o `walkcmp.sh` usa o `cmp_game.sh`). Outras ferramentas que rodam o jogo do Game Boy original contra o mGBA devem fazer o mesmo.

**Nunca aponte para os saves reais**: sempre uma cópia (`SAVE=`). Rode `make all-games` antes, para o binário ser o do código atual.

Lições do salvar e continuar no DS (21/10/2026, [conformidade-2026-10-21.md](../../conformidade-2026-10-21.md#salvar-no-jogo-e-continuar-nos-jogos-de-ds)): apague o `.sav` de trabalho antes de cada tentativa; rode até o "Saving…" sumir; botões direcionais com 20 quadros e toques de 15 a 20; confira o quadro em que cada menu aparece com **as mesmas entradas** (cada `A` extra muda o resto da linha do tempo); no White 2 o nome com mais de 4 dígitos é recusado.
