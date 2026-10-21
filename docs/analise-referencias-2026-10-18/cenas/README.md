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

**Nunca aponte para os saves reais**: sempre uma cópia (`SAVE=`). Rode `make all-games` antes, para o binário ser o do código atual.
