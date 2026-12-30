# Roteiros da conexão pela rede local (gerações 1 a 3)

Ferramentas de teste, não rodam no `make test`: precisam das ROMs e de saves preparados, que não estão no repositório. Cada roteiro abre dois
jogos pelo piloto (`piloto.c`, o motor sem janela comandado por texto), aperta os botões, lê a tela e compara a memória dos dois lados.

## Preparar

Rode a partir de uma pasta de trabalho (ou aponte `RC_LAN_DIR` para ela) com:

- `bin/`: os pilotos (`compila.sh Red Blue ...`; `CBIN` escolhe outra pasta);
- `roms/`, ou `RC_LAN_ROMS`: as ROMs, em `GameBoy/`, `GameBoyColor/` e `GameBoyAdvance/`, com o nome `Pokemon - <Jogo> Version.gb` (`.gbc`, `.gba`);
- `saves0/<jogo>.sav`: um save por jogo, com seis Pokémon e o jogador diante do balcão do cabo. São copiados, nunca alterados.

| Variável | Para quê |
| --- | --- |
| `LAN=1` | os dois jogos neste computador, pelo caminho da rede local; sem ela, o cabo entre janelas |
| `REDE=porta` | o lado `a` roda noutro computador, por SSH; nunca use a mesma porta em dois testes ao mesmo tempo |
| `RC_LAN_HOST`, `RC_LAN_CHAVE`, `RC_LAN_IP` | `usuario@ip` do outro computador, a chave do SSH e o IP deste |
| `PBIN` | a pasta dos pilotos no outro computador, em `~/rc-lan-teste/pil/` (as ROMs ficam em `roms/`, ao lado) |
| `POKE_RITMO=1` | a velocidade real; use sempre 1 na rede, porque ritmos maiores escondem defeitos |
| `SOLUCO=quadro:segundos` | congela o jogo do outro computador naquele quadro (0 segundos: fecha à força) |
| `POKE_LAN_LAT_US`, `POKE_LAN_JIT_US` | atraso e oscilação injetados |

## Roteiros

Uso: `python <pasta>/trg3.py nome:Ruby:Emerald`. O resultado fica em `r/nome/`.

| Arquivo | O que faz |
| --- | --- |
| `tgb.py`, `ttc.py`, `trg3.py`, `evo.py` | troca das gerações 1 e 2, Time Capsule, troca da geração 3, troca que evolui |
| `um.py` (e `resumo.py nome`), `dupla.py`, `taca.py`, `torre.py` | batalha simples e o veredito dela, batalha em dupla, Colosseum 2 do Yellow, Battle Tower a dois |
| `record.py`, `mistura.py`, `cartao.py` | Record Corner, Berry Blender, Trainer Card |
| `resp.py`, `desemp.py` | tempo de resposta na sala da geração 3; quadros por segundo de um teste já feito |
| `lote.py MODO TAG SIMULTÂNEOS J1:J2...` | vários pares pela rede de verdade; a porta sai da TAG |
| `caos.sh`, `trava.sh`, `ifdown.sh` | Linux, como root: quedas e engasgos sorteados, um lado congelado, a interface de rede que cai |

O `trg3.py` lê o mapa e o menu de troca na memória, em vez de contar quadros: com `caos.sh`, um roteiro de horário fixo aperta o botão errado e parece defeito da conexão. Aceita `nome:J1:J2:evo` (evolução) e `nome:J1:J2:2` (duas trocas seguidas).

No Berry Blender, "VER" com sabores diferentes não é defeito: quando sai o Pokéblock preto, cada jogo sorteia os seus, e no cabo local é igual.
