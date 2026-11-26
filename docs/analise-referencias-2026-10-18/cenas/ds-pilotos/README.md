# Pilotos do DS: dois processos reais com `--link`

Ferramentas de **teste** (código nosso) que sobem **dois executáveis de verdade** de jogos do DS, conectados pelo `dslink` (lockstep), em modo remoto
(`--headless --remote PASTA`), e os dirigem como um jogador: apertam botões, tocam na tela e leem a imagem para saber em que cena estão. Servem para provar,
em jogo real, as etapas F2.7, F3 e F4 do plano (`docs/plano-conexao-ds-2026-11-17.md`): ver o outro jogador, trocar e batalhar, nas gerações 4 e 5.

| Arquivo | O que faz |
| --- | --- |
| `par_ds.sh TIPO ID PAR...` | porta de entrada: `troca4`, `troca5`, `batalha4` ou `batalha5` para pares `JOGOA-JOGOB`; resultado em `$DS_WORK/res/<TIPO>_lote.txt`, que termina com `FIM<ID>` |
| `live.py` | sobe o par (`serve`) e traduz os comandos (`run`, `key`, `tap`, `shot`, `save`, `info`, `quit`); copia os saves (nunca abre o original) |
| `lv.py` | classe `Live`: a mesma coisa como biblioteca Python |
| `g4.py`, `g4trade.py`, `g4hg.py`, `run_g4.py`, `run_g4trade.py`, `matriz_g4.py` | geração 4 (Diamond, Pearl, Platinum, HeartGold, SoulSilver): contato, troca e batalha pelo Coliseu |
| `g5.py`, `g5t_live.py`, `rot.py`, `run_g5trade2.py`, `run_g5trade_all.py`, `run_g5bat_all.py` | geração 5 (Black, White, Black 2, White 2): Union Room, troca e batalha na arena (juiz, posições, escolha dos Pokémon, FIGHT, KO ou desistência) |
| `ir_par.py JOGO_A JOGO_B trade|battle|friend|feeling|wireless` | o menu de infravermelho do C-Gear da geração 5 (`docs/plano-infravermelho-gen5-2026-11-26.md`): troca (por bytes), batalha, Friend Code, Feeling Check até o Results e o menu Wireless; `par_ds.sh irtroca|irbatalha|iramigo|irfeeling` roda os 16 pares |
| `hp_dump.py PASTA HP_A HP_B` | F3.4: o HP dos dois lados de uma batalha lido da **memória** pela `dump` do modo remoto (não pela imagem), antes e depois do primeiro turno |
| `f05_inventario.py JOGO=PASTA[:a|b]...` | F0.5: resume o registro `POKE_WIFI_LOG=1` (`WLOG=1` nos pilotos) de cada jogo e lista os registradores do chip fora da tabela da ficha |
| `medir_cpu.py`, `vel.py` | velocidade (x do tempo real) e CPU por modo de cada processo; `vel.py` compara executáveis na inicialização |
| `tmpl_talk.png`, `tmpl_check.png`, `tm_leader_dp.png`, `tm_leader_hg.png` | **não versionados** (ver "Os recortes de tela" abaixo): recortes da tela dos jogos que os pilotos procuram na imagem |
| `dspaths.py` | caminhos do ambiente, por variável (`DS_REPO`, `DS_WORK`, `DS_ROMS`, `DS_SAVES`, `DS_SDL2`) |

A prova de que uma troca aconteceu é **por bytes**: `../save45.py compare ANTES DEPOIS` lista os Pokémon que saíram e entraram em cada save (use `--max 649` na geração 5).

## O que precisa existir
- Os motores compilados (`games/Pokemon-<Jogo>/build/<bin>.exe`, por `build_ds_win.sh` ou `make`); com `DBG_EXE_DIR=pasta` o `live.py` usa `<bin>_dbg.exe` dessa pasta.
- As ROMs e os saves do desenvolvedor (não estão no repositório): `DS_ROMS` e `DS_SAVES`. Os pilotos supõem o personagem diante da atendente da Union Room (geração 5) ou do
  Coliseu (geração 4) no save de origem.
- Python com `numpy`, `scipy` e `Pillow`.

## Os recortes de tela (não estão no repositório)
Os quatro PNG são pedaços minúsculos da tela dos próprios jogos (arte da Nintendo), então o `.gitignore` os deixa de fora, como as ROMs e os saves. Quem for rodar os pilotos refaz
cada um com uma captura do próprio jogo (`live.py PASTA shot` grava `PASTA/shots/a_NNNN.png`, a tela de cima seguida da de baixo, 256x192 cada), salvando o recorte em RGB nesta pasta:

| Arquivo | Tamanho | O que é | Quem usa |
| --- | --- | --- | --- |
| `tmpl_talk.png` | 86x22 | o rótulo **TALK** do botão do canto inferior direito da tela de toque, que aparece quando o mundo carregou (recorte `(170, 360, 256, 382)` de uma captura de 256x384, tela de cima e de baixo empilhadas) | `lv.py` (`label` e `espera_mundo`: decide se o botão diz TALK ou CHECK) |
| `tmpl_check.png` | 86x22 | o mesmo botão quando diz **CHECK** (mesmo recorte) | `lv.py` |
| `tm_leader_dp.png` | 85x46 | as três linhas do menu do líder do Coliseu da geração 4 da família Diamond, Pearl e Platinum (**JOIN GROUP**, **BECOME LEADER**, **EXIT**) | `g4.py` |
| `tm_leader_hg.png` | 245x145 | o mesmo menu no HeartGold e no SoulSilver (com a linha selecionada em vermelho) | `g4.py` |

Sem eles o `lv.py` e o `g4.py` nem carregam (abrem os arquivos ao importar).

## Cuidados
- **Determinismo:** com o relógio de partida fixo, cada combinação de saves repete o mesmo resultado. Para amostras independentes, varie `CLOCK` (minuto). Os pares do mesmo
  jogo partem de cópias do mesmo save (o lado B oferece outro Pokémon).
- **Máquina carregada:** a velocidade medida cai bastante se outros programas usam a CPU; compare só medidas do mesmo lote.
- **Sessão:** dê sempre `quit` antes de subir outra do mesmo par; um processo esquecido segura o ponto de encontro.
- **Build de ensaio:** o `build_ds_win.sh` só recompila o que mudou e reaproveita `build/dsobj/<Jogo>-x`; ao trocar o `CFX` apague essa pasta, ou o executável fica com objetos do `POKE_TRACE` (muito mais lento).
