# Equivalência do motor do DS (mudança de desempenho de 13/11/2026)

Ferramentas que provam que uma mudança só de desempenho no motor do DS (`systems/nds/src`) **não altera a saída**. Foram feitas para a mudança descrita em
[../../desempenho-do-ds-2026-11-13.md](../../desempenho-do-ds-2026-11-13.md) e servem para qualquer outra otimização do mesmo tipo.

| Arquivo | O que faz |
| --- | --- |
| `dsdigest.c` | Roda uma ROM por N quadros com uma entrada determinística (um "macaco" de semente fixa que aperta botões e toca a tela) e com o relógio fixo (`clock_now`), e faz o hash, a cada quadro, das **duas telas, do som e dos registradores das duas CPUs**. Imprime o hash a cada 1000 quadros e no fim |
| `comparar.sh` | Compila o `dsdigest` contra duas pastas de código (ou o mesmo código com flags diferentes), roda as 9 ROMs de DS e a `rockwrestler` e confere se os 10 resultados são idênticos |
| `provas/provas.sh` | Quatro provas direcionadas desta mudança (abaixo) |

## Como usar

```sh
make GAME=HeartGold build                       # gera build/gen/HeartGold/game.h (e precisa das ROMs em Pokemon-<Jogo>/rom/)
mkdir -p build/equiv-ds/base && git archive f79868c systems/nds | tar -x -C build/equiv-ds/base   # o código de ANTES
docs/analise-referencias-2026-10-18/equivalencia-ds/comparar.sh build/equiv-ds/base/systems/nds/src systems/nds/src 6000 -O2 -O3
docs/analise-referencias-2026-10-18/equivalencia-ds/provas/provas.sh build/equiv-ds/base/systems/nds/src
```

`comparar.sh` leva uns 2 a 3 minutos por lado (5 jogos em paralelo). Dois resultados iguais querem dizer que, nos 6000 quadros de cada jogo, a imagem, o som e o estado das duas CPUs
foram os mesmos em **todos** os quadros, não só em três capturas.

## O que as provas cobrem (e o que não)

1. **`prova_decode.c`**: o guarda `((op >> 25) & 7) == 0` de `arm_exec` escolhe o mesmo ramo que a cadeia antiga de máscaras, por força bruta nas 2^32 instruções, no ARM9 e no ARM7.
2. **`prova_composite.c`**: com `(bldcnt & 0x3F3F) == 0`, `composite()` devolve `c1` para qualquer `f1`, `f2` (0 a 255), máscara de janela e coeficiente.
3. **`fuzz_text.c`**: `draw_text` novo contra o antigo (extraído do código de antes, não copiado à mão) em milhões de linhas aleatórias: 16 e 256 cores, paleta estendida, página de VRAM não mapeada,
   linhas de tile vazias e cheias, espelhamentos, tamanhos de fundo e rolagem.
4. **`fuzz_compose.c`**: `compose_line` novo contra o bloco antigo, com camadas, objetos, máscara de janela variável, 3D e mistura aleatórios, metade dos casos em cada caminho.

**Limite conhecido:** nos 6000 quadros de abertura dos 9 jogos nenhum usa janela do 2D (a cobertura medida deu `com_janela=0`); a máscara de janela só é exercitada pela prova 4. E o corpus é a
abertura e o começo do jogo, não uma partida longa.

As provas 3 e 4 dependem do código de antes (commit `f79868c`) e foram escritas para esta mudança: numa próxima otimização das mesmas funções, extraia de novo o "antigo" do commit
que valer como ponto de partida.
