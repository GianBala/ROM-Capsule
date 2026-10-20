# Ferramentas da análise de referências (18/10/2026)

Executores usados em [../analise-melonds-2026-10-18.md](../analise-melonds-2026-10-18.md) e [../analise-mgba-2026-10-18.md](../analise-mgba-2026-10-18.md). **Não fazem parte do produto**: são diagnóstico.
A ideia é um **teste diferencial**: a mesma sequência de escritas nos registradores de vídeo vai para o emulador de referência e para o nosso motor (rodando uma ROM ociosa, que só gira
num laço), e as imagens são comparadas. Cada semente é um estado de vídeo diferente (modo, camadas, janelas, mistura, mosaico, sprites; no DS 3D, polígonos, texturas, luzes, névoa...).

## Layout e compilação

```
W/ref/           mgba/ (clone do mGBA) e build/ (cmake, ver ../revisao-fidelidade-2026-10-18/README.md)
W/melon_ref/     src/ (clone do melonDS) e build/ (cmake -DBUILD_QT_SDL=OFF ..., ninja core teakra)
```

```sh
MGBA=W/ref MELON=W/melon_ref ./build.sh      # compila os executores em ./bin e gera as ROMs ociosas (mk_idle.py)
./run_all.sh 60                              # 60 sementes por família; imprime a tabela (o resultado de referência está em resultados-fuzz.txt)
```

`build.sh` usa o código do projeto em `~/Documents/Code/Pokemon-Native` (`PN=` para outro caminho). Os executores do nosso motor são compilados **direto das fontes** de `systems/*/src`, então medem o que está no repositório.

## Como ler a saída

`iguais` conta as sementes em que menos de 0,1% dos pixels difere por mais de 8/255 em algum canal (o limiar `cmp.py` aceita outro: `cmp.py DIR SEMENTE0 N LIMIAR`; com 0 mede igualdade exata).
`média` e `pior` são a fração de pixels diferentes. As **famílias** são máscaras de bits que ligam recursos (ver os comentários de `run_all.sh` e os `enum` dos `*.h`); restringir as famílias é o que
isola a causa de uma diferença (por exemplo, sprites sem fundos, sem quebra de linha 2D, só 10 sprites para ficar abaixo do limite de ciclos).

## Arquivos

| Arquivo | O que é |
| --- | --- |
| `gba/ppufuzz.h`, `gba/fuzz_mgba.c`, `gba/fuzz_ours.c` | GBA: gerador de estados, executor do mGBA e do nosso motor (`PF_LAYERS=0xN` força as camadas de fundo) |
| `gb/gbfuzz.h`, `gb/fuzz_mgba_gb.c`, `gb/fuzz_ours_gb.c` | Game Boy e Color (modelo DMG ou CGB conforme a família) |
| `ds/dsfuzz2d.h`, `ds/dsfuzz3d.h`, `ds/fuzz_ds_mel.cpp`, `ds/fuzz_ds_ours.c` | DS: 2D do motor A e 3D (comandos de geometria); o executor do melonDS implementa a camada `Platform` mínima |
| `mooneye_mgba.c` | roda ROMs Mooneye no mGBA (modelo DMG ou CGB) e diz passou ou falhou pelos registradores (3, 5, 8, 13, 21 e 34 em `ld b,b`) |
| `mk_idle.py` | gera as ROMs ociosas (`idle.gba`, `idle_dmg.gb`, `idle_cgb.gb`, `idle.nds`) |
| `cmp.py` | compara as imagens `m_N.ppm` (referência) e `o_N.ppm` (nosso) |
| `resultados-fuzz.txt`, `resultados-mooneye.txt`, `resultados-blargg.txt` | resultados de referência desta análise |

## Cuidados

- O executor do melonDS escreve no FIFO de geometria e **roda quadros no meio** para o FIFO de 256 entradas esvaziar (o CPU real esperaria); o nosso motor executa os comandos na hora.
- O viewport precisa ser definido (o gerador 3D já o faz): sem ele o melonDS não desenha nada.
- Estados degenerados (mapa de BG de texto cruzando os 64 KB da VRAM do GBA, quadriláteros côncavos no 3D) dão diferenças que nenhum jogo exercita; os geradores já os evitam.
- Os testes Mooneye e Blargg vêm de `make test-roms` (pasta `build/gbc-tests/`).
