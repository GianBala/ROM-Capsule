# Ficha de comportamento do chip Wi-Fi do Nintendo DS

Ficha do papel **Especificador** (sala limpa, seção 2.2 do [plano da conexão do DS](../../plano-conexao-ds-2026-11-17.md)), escrita em 18/11/2026 para a
fase **F1** (chip Wi-Fi numa instância) e usada também na F2 e na F3. O implementador (Sonnet) escreve o controlador do chip a partir **desta ficha, do
GBATEK e dos vetores medidos no oráculo**, sem abrir o código do melonDS. Esta ficha foi escrita em palavras próprias; os ponteiros para o melonDS
(commit `906e9eb`) servem só ao revisor e ao especificador. **Nenhum vetor foi medido ainda**: toda afirmação marcada [M] fica para depois da F0.2/F1.1.

## 1. Escopo e convenções

**O que cobre.** O controlador do chip sem fio do DS (identificação `1440h`) e do DS Lite (`C340h`; o nosso motor se apresenta como DS Lite), visto pelo
ARM7 na janela `0x04800000`–`0x0480FFFF` (só com `POWCNT2.1` ligado): registradores, RAM de 8 KiB, banda base (BB) e rádio (RF) indiretos, energia,
interrupções, contador de microssegundos, transmissão, recepção, beacon, o ciclo multijogador (MP) do pai e do filho, o canal, e a escrita em `VCOUNT`
que a biblioteca usa para alinhar o vídeo. O alvo é o que a biblioteca sem fio local do NitroSDK (WM, no ARM7 do jogo) usa nos jogos de Pokémon das
gerações 4 e 5.

**O que não cobre.** WEP e WPA (os bits são aceitos e guardados, nada é cifrado); o modo DSi e o chip do DSi; o acesso à internet (o ponto de acesso
simulado do melonDS, `WifiAP.cpp`, fica fora); potência, ruído, RSSI realista, perda de quadro; o ACK e a retransmissão do 802.11 de verdade (ver 3.d,
"aproximação"); o receptor do Download Play (F6, ficha própria).

**Marcação de fontes.** Toda afirmação leva a fonte:

| Marca | Significado |
| --- | --- |
| [G] | GBATEK, seções "DS Wifi ..." e "DS Firmware Wifi Calibration Data" (cópia lida em 18/11/2026 de problemkaputt.de) |
| [L] | lido no melonDS, commit `906e9eb`; o ponteiro "(L: Wifi.cpp:NNN)" é só para o revisor; o implementador **não** abre o arquivo |
| [M] | medido no oráculo ou no aparelho; **nenhum ainda** (os itens "a medir" estão na seção 6) |
| [R] | lido no nosso repositório, incluindo o log do inventário da F0.5 (`build/ds-work/inv/hg_log.txt`, HeartGold, 5.000 quadros, fora do git) |
| [H] | hipótese ainda não verificada |

**Unidades e endereços.**

- Deslocamentos de registrador são a partir de `0x04808000` (o mesmo vale para `0x04800000`, ver 2.3). A RAM do chip fica nos deslocamentos
  `0x4000`–`0x5FFF`. Um **endereço de meia-palavra** (usado em `W_TXBUF_*`, `W_RXBUF_WRCSR`, `W_RXBUF_READCSR`, `W_RXBUF_WR_ADDR`, `W_RXTX_ADDR`) é
  `(deslocamento de byte − 0x4000) / 2`, de `0x000` a `0xFFF`. `W_RXBUF_BEGIN`, `W_RXBUF_END`, `W_RXBUF_RD_ADDR`, `W_RXBUF_GAP`, `W_TXBUF_WR_ADDR` e
  `W_TXBUF_GAP` são **endereços de byte** (só os bits 1–12 contam) [G].
- O "milissegundo" do chip (`W_BEACON_COUNT`, `W_POST_BEACON`, `W_BEACONINT`, `W_US_COMPARE`) é a virada dos 10 bits baixos de `W_US_COUNT`, isto é,
  **1.024 µs** (a TU do 802.11) [G].
- O contador de microssegundos anda com um oscilador próprio de 22 MHz dividido por 22 (1 MHz exato), não com o relógio de 33,51 MHz [G]. No motor,
  o tempo é o ciclo do ARM9 (67.027.964 Hz) [R]. Conversão: `ciclos = µs × 67.027.964 / 1.000.000`. **Sempre converter a partir de uma base absoluta**
  (instante em µs desde a base vezes a razão, com aritmética de 128 bits ou dividida), nunca somando passos arredondados.

| µs | ciclos do ARM9 | onde aparece |
| --- | --- | --- |
| 1 | 67,03 | resolução do contador |
| 4 / 8 | 268,1 / 536,2 | tempo de ar de 1 byte a 2 / 1 Mbit/s |
| 10 | 670,3 | passo de `W_CMD_COUNT`; folga por filho no MP |
| 16 | 1.072,4 | folga antes da primeira resposta MP |
| 96 | 6.434,7 | preâmbulo curto |
| 192 | 12.869,4 | preâmbulo longo |
| 1.024 | 68.636,6 | um "ms" do chip |
| 2.048 | 137.273,3 | ligar o transceptor (L, ver 3.a) |

- Todos os registradores têm **16 bits**. Escrita de 8 bits (`STRB`) na janela do Wi-Fi é **ignorada** pelo aparelho [G] ("Wifi Registers & RAM
  cannot be written to by STRB opcodes"); o nosso `mem.c` hoje junta o byte com a metade vizinha [R]. Ver a divergência V1 (seção 7.2).

## 2. Mapa de registradores

### 2.1 Como ler a tabela

- **Ao ligar**: valor depois de ligar o Wi-Fi (`POWCNT2.1`), coluna `[Init]` do "DS Wifi I/O Map" [G]. Onde o melonDS ou o nosso `wifi.c` usam outro
  valor, a coluna diz.
- **Bits R/W**: máscara dos bits que guardam o que se escreve [G]. "R" = só leitura; "W" = só escrita (a leitura devolve outra coisa, dita na coluna
  Leitura). A biblioteca do jogo testa várias máscaras escrevendo `FFFF`, `5A5A`, `A5A5` e uma sequência própria (seção 5.2): a coluna "Máscara da WM"
  em 2.2 diz o que o jogo espera.
- **Prioridade**: **A** = tocado pelo HeartGold no inventário da F0.5 ([R], 90 registradores) e portanto pela WM; **B** = usado na transmissão,
  recepção, beacon ou MP (a WM usa na troca, que o inventário ainda não alcançou); **C** = o resto: **aceitar a escrita, guardar com a máscara e
  devolver na leitura**, sem efeito.
- **HG** na coluna de notas = quantas leituras (r) e escritas (w) o HeartGold fez em 5.000 quadros sem par, e os valores escritos [R].

### 2.2 Registradores (deslocamento a partir de `0x04808000`)

| Desl. | Nome [G] | Larg. | Ao ligar | Bits R/W | Leitura | Escrita (efeito colateral) | Pri. | Notas |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 000 | W_ID | 16 | `C340` (Lite) / `1440` (DS) | R | identificação | ignorada | A | HG r=1 |
| 004 | W_MODE_RST | 16 | 0000 | `9FFF` [G]; o melonDS guarda só o bit 0 (L: Wifi.cpp:2129) | o que foi guardado | bit 0: 0→1 e 1→0 mudam portas internas e o estado do transceptor (3.a); bit 13 e bit 14: reinícios de listas de registradores, só escrita (3.a) | A | HG w=184 (`0000`, `0001`) |
| 006 | W_MODE_WEP | 16 | 0000 | `007F` | guardado | bits 0–2 "modo de software" [G], que o melonDS trata como **modo de gestão de energia** (3.a); bits 3–5 tamanho da chave WEP | A | HG r=15 w=15 (`003F`, `001A`, `0025`, `0034` no teste; depois `0000`, `0002`, ...) |
| 008 | W_TXSTATCNT | 16 | 0000 | `FFFF` | guardado | bits 12–15 ligam `W_TXSTAT` e IRQ01 depois de REPLY, ACK do CMD, CMD e BEACON (3.d) | A | HG w=184 (só `0000` até agora) |
| 00A | W_X_00Ah | 16 | 0000 | `FFFF` | guardado | nenhum conhecido | A | HG w=184 (`0000`) |
| 010 | W_IF | 16 | 0000 | escrever 1 limpa | pedidos de interrupção | 1 limpa o bit (bits 4 e 5 só limpam com o bit 7 dos contadores em 0) | A | HG w=62 (`FFFF`) |
| 012 | W_IE | 16 | 0000 | `FFFF` | guardado | habilita; regra da borda do IF.24 (3.b) | A | HG r=60 w=244 (`0000`, `E0BF`, `E0FF`) |
| 018 | W_MACADDR_0 | 16 | 0000 [G]; `FFFF` no melonDS (L: Wifi.cpp:199) e no nosso `wifi.c` | `FFFF` | guardado | MAC deste aparelho (filtro de destino e resposta) | A | HG r=5 w=8 (teste e o MAC `0900`, ...) |
| 01A | W_MACADDR_1 | 16 | idem | `FFFF` | guardado | idem | A | HG r=5 w=8 |
| 01C | W_MACADDR_2 | 16 | idem | `FFFF` | guardado | idem | A | HG r=5 w=8 |
| 020 | W_BSSID_0 | 16 | 0000 [G]; `FFFF` [L][R] | `FFFF` | guardado | BSSID (filtros, bit 15 do cabeçalho de recepção) | A | HG r=5 w=65 |
| 022 | W_BSSID_1 | 16 | idem | `FFFF` | guardado | idem | A | HG r=5 w=65 |
| 024 | W_BSSID_2 | 16 | idem | `FFFF` | guardado | idem | A | HG r=5 w=65 |
| 028 | W_AID_LOW | 16 | 0000 | `000F` | guardado | ≠ 0 liga o modo filho do MP com esse número (1–15) (3.f) | A | HG w=62 (`0000`) |
| 02A | W_AID_FULL | 16 | 0000 | `07FF` | guardado | AID completo | A | HG r=5 w=67 |
| 02C | W_TX_RETRYLIMIT | 16 | 0707 | `FFFF` | guardado | bits 0–7 tentativas extras; decrementa a cada erro | A | HG w=3 (`0007`) |
| 02E | W_INTERNAL | 16 | 0000 | `0001` | guardado | — | C | |
| 030 | W_RXCNT | 16 | 0000 | `FF0E` | bits guardados | bit 0 (W): `W_RXBUF_WRCSR` ← `W_RXBUF_WR_ADDR`; bit 7 (W): `REPLY2` ← `REPLY1`, `REPLY1` ← 0; bit 15: liga a fila de recepção (e, no melonDS, é condição para transmitir, L: Wifi.cpp:759) | A | HG w=180 (`8000`, `8001`) |
| 032 | W_WEP_CNT | 16 | 0000 | `FFFF` | guardado | bit 15 liga o motor WEP; com 0, quadro com o bit WEP não é recebido | A | HG w=60 (`8000`) |
| 034 | W_INTERNAL | 16 | 0000 | R | bits 0–1 mudam com 004, 040, 1A0 [G]; o melonDS usa como estado do transceptor: 1 ligado, 2 desligando, 0 desligado (L: Wifi.cpp:473, 526–538) | ignorada | C | divergência V6 |
| 036 | W_POWER_US | 16 | **0001** | `0003` | guardado | bit 0 = 1 desliga o relógio do chip (contador de µs e portas da BB); 0 liga (3.a) | A | HG w=6 (`0000`, `0001`); o nosso `wifi.c` zera no reinício (deveria ser `0001`) |
| 038 | W_POWER_TX | 16 | 0003 | `0007` (bit 3 só escrita) | guardado | bit 0 acorda sozinho depois da IRQ15; bit 1 = 0 dorme sozinho na IRQ13 (3.a) | A | HG r=60 w=124 (`0000`, `000F`, `000D`) |
| 03C | W_POWERSTATE | 16 | 0200 | bits 0–1 (o 1 "nem sempre") | bit 8 pendente, bit 9 = 1 desligado | bit 1 = 1 pede para ligar o transceptor (IRQ11) (3.a) | A | HG r=60 w=60 (`0002`) |
| 040 | W_POWERFORCE | 16 | 0000 | `8001` | guardado | bit 15 aplica o bit 0 ao bit 9 de `W_POWERSTATE` (`8001` desliga na hora) | A | HG r=60 w=123 (`0000`, `8001`) |
| 044 | W_RANDOM | 16 | 0xxx | R | 11 bits de um gerador (3.c); espelhos ativos | ignorada | A | HG r=186 |
| 048 | W_POWER_? | 16 | 0000 | `0003` | guardado; o aparelho põe `0003` durante a transmissão [G] | o melonDS o trata como controle do desligamento: bit 0 impede, bit 1 força acordar (L: Wifi.cpp:495–516) | A | HG w=180 (`0003`, `0000`) |
| 050 | W_RXBUF_BEGIN | 16 | 4000 | `FFFF` (só bits 1–12 usados) | guardado | início do anel (byte) | A | HG r=5 w=65 (`4BFC`) |
| 052 | W_RXBUF_END | 16 | 4800 | `FFFF` | guardado | fim do anel (byte) | A | HG r=5 w=65 (`5F60`) |
| 054 | W_RXBUF_WRCSR | 16 | 0000 | R | cursor de escrita do aparelho (meia-palavra) | ignorada | B | |
| 056 | W_RXBUF_WR_ADDR | 16 | 0000 | `0FFF` [G] (a WM testa com `0FFE`) | guardado | valor que `W_RXCNT.0` copia para o WRCSR | A | HG r=5 w=65 (`05FE`) |
| 058 | W_RXBUF_RD_ADDR | 16 | 0000 | `1FFE` | guardado | endereço de leitura por `W_RXBUF_RD_DATA` | A | HG r=5 w=5 |
| 05A | W_RXBUF_READCSR | 16 | 0000 | `0FFF` [G] (a WM testa com `0FFE`) | guardado | cursor de leitura do programa (meia-palavra) | A | HG r=5 w=65 (`05FE`) |
| 05C | W_RXBUF_COUNT | 16 | 0000 | `0FFF` | guardado | decrementa a cada leitura de `RD_DATA`; IRQ09 ao chegar a 0, e para em 0 | A | HG r=5 w=5 |
| 060 | W_RXBUF_RD_DATA | 16 | xxxx | R | RAM em `RD_ADDR`; `RD_ADDR` += 2 com volta de END para BEGIN e o salto do GAP (3.e); `COUNT` −1; espelhos em 1060, 6060, 7060 são passivos (devolvem o último valor sem andar) | uma escrita acidental também decrementa `COUNT` [G] | B | |
| 062 | W_RXBUF_GAP | 16 | 0000 | `1FFE` | guardado | endereço do salto | A | HG r=5 w=65 (`5F5E`) |
| 064 | W_RXBUF_GAPDISP | 16 | 0000 | `0FFF` | guardado; no DS Lite vira 0 depois de usado [G] | deslocamento do salto (meias-palavras) | A | HG r=5 w=5 |
| 068 | W_TXBUF_WR_ADDR | 16 | 0000 | `1FFE` | guardado | endereço de escrita por `WR_DATA` | A | HG r=5 w=5 |
| 06C | W_TXBUF_COUNT | 16 | 0000 | `0FFF` | guardado | decrementa a cada escrita em `WR_DATA`; IRQ08 em 0 | A | HG r=5 w=5 |
| 070 | W_TXBUF_WR_DATA | 16 | — | W | DS: espelho de 060; Lite: espelho de 074 [G] | grava em `WR_ADDR`, `WR_ADDR` += 2; se igualar `W_TXBUF_GAP`, soma `GAPDISP×2`; `COUNT` −1 | B | |
| 074 | W_TXBUF_GAP | 16 | 0000 | `1FFE` | guardado | — | A | HG r=5 w=5 |
| 076 | W_TXBUF_GAPDISP | 16 | 0000 | `0FFF` | guardado; Lite zera depois de usado [G] | — | A | HG w=2 (`0000`) |
| 078 | W_INTERNAL | 16 | — | W | espelho de 068 (Lite: 074) | — | C | |
| 080 | W_TXBUF_BEACON | 16 | 0000 | `FFFF` | guardado | bit 15 liga o beacon a cada IRQ14; bits 0–11 endereço (3.g) | A | HG w=2 (`0000`) |
| 084 | W_TXBUF_TIM | 16 | 0000 | `00FF` | guardado | posição do TIM no corpo do beacon | B | |
| 088 | W_LISTENCOUNT | 16 | 0000 | `00FF` | guardado | decrementa a cada IRQ14 (recarga antes do decremento) | A | HG w=2 (`0000`) |
| 08C | W_BEACONINT | 16 | 0064 | `03FF` | guardado | recarga de `W_BEACON_COUNT` (ms do chip) | A | HG w=2 (`01F4`) |
| 08E | W_LISTENINT | 16 | 0000 | `00FF` | guardado | recarga de `W_LISTENCOUNT` | A | HG w=2 (`0001`) |
| 090 | W_TXBUF_CMD | 16 | 0000 | `FFFF` (bit 15 só com `W_CMD_COUNT` ≠ 0) | guardado | comando MP do pai (3.f) | B | |
| 094 | W_TXBUF_REPLY1 | 16 | 0000 | `FFFF` | guardado | próxima resposta MP do filho | B | |
| 098 | W_TXBUF_REPLY2 | 16 | 0000 | R | resposta MP corrente | ignorada | B | |
| 09C | W_INTERNAL | 16 | 0050 | `FFFF` | guardado | — | C | |
| 0A0 | W_TXBUF_LOC1 | 16 | 0000 | `FFFF` | guardado (bit 15 cai depois do envio) | bit 15 pedido; bits 0–11 endereço; bit 12 TXSTAT=07; bit 13 número de sequência da RAM (3.d) | B | |
| 0A4 | W_TXBUF_LOC2 | 16 | 0000 | `FFFF` | idem | idem | B | |
| 0A8 | W_TXBUF_LOC3 | 16 | 0000 | `FFFF` | idem | idem | B | |
| 0AC | W_TXREQ_RESET | 16 | — | W | DS: espelho de 09C; Lite: 0 [G] | limpa os bits 0–3 de `W_TXREQ_READ` | A | HG w=122 (`FFFF`) |
| 0AE | W_TXREQ_SET | 16 | — | W | idem | liga os bits 0–3 e pode iniciar a transmissão (3.d) | A | HG w=122 (`0008`, `000D`, `0002`) |
| 0B0 | W_TXREQ_READ | 16 | 0010 | R | bits 0–4 | ignorada | B | |
| 0B4 | W_TXBUF_RESET | 16 | — | W | DS: espelho de 0B6 | limpa o bit 15 de LOC1 (b0), CMD (b1), LOC2 (b2), LOC3 (b3), REPLY2 (b6), REPLY1 (b7) | A | HG w=124 (`FFFF`) |
| 0B6 | W_TXBUSY | 16 | 0000 | R | bits 0–4 (LOC1, CMD, LOC2, LOC3, BEACON) | ignorada | B | |
| 0B8 | W_TXSTAT | 16 | 0000 | R | resultado da última transmissão (3.d) | ignorada | B | |
| 0BA | W_INTERNAL | 16 | 0000 | — | — | — | C | |
| 0BC | W_PREAMBLE | 16 | 0001 | bits 0–1; bit 2 só escrita | **só os bits 0–1** (o bit 2 não volta na leitura) [G] (L: Wifi.cpp:2029) | bit 2 = 1: preâmbulo curto na transmissão a 2 Mbit/s | A | HG r=9 w=5 (`0001`, `0007`) |
| 0C0 | W_CMD_TOTALTIME | 16 | 0000 | `FFFF` | guardado | duração de todas as respostas (o chip não parece usar) | B | |
| 0C4 | W_CMD_REPLYTIME | 16 | 0000 | `FFFF` | guardado | duração de uma resposta, µs (janela por filho no pai) | B | |
| 0C8 | W_INTERNAL | 16 | 0000 | — | — | — | C | |
| 0D0 | W_RXFILTER | 16 | 0401 | `1FFF` | guardado | filtro de recepção (3.e) | A | HG r=60 w=120 (`0000`, `0581`, `0181`) |
| 0D4 | W_CONFIG_0D4h | 16 | 0001 | `0003` | guardado | — | A | HG w=2 (`0003`) |
| 0D8 | W_CONFIG_0D8h | 16 | 0004 | `0FFF` | guardado | afeta a recepção de algum modo não entendido (L: Wifi.cpp:1289) | A | HG w=2 (`0004`) |
| 0DA | W_RX_LEN_CROP | 16 | 0602 | `FFFF` | guardado | bits 0–7: meias-palavras tiradas do comprimento sem WEP; 8–15: com WEP | A | HG w=2 (`0602`) |
| 0E0 | W_RXFILTER2 | 16 | 0008 | `000F` | guardado | descarta quadros de dados pelos bits ToDS/FromDS (3.e) | A | HG w=60 (`000B`) |
| 0E8 | W_US_COUNTCNT | 16 | 0000 | `0001` | guardado | liga o contador de µs, `W_BEACON_COUNT` e `W_POST_BEACON` | A | HG w=184 |
| 0EA | W_US_COMPARECNT | 16 | 0000 | `0001`; bit 1 só escrita | guardado (bit 0) | bit 0 liga IRQ14/IRQ15; bit 1 força IRQ14 agora | A | HG w=184 |
| 0EC | W_CONFIG_0ECh | 16 | 3F03 | `3F1F` | guardado | — | A | HG w=2 (`3F03`) |
| 0EE | W_CMD_COUNTCNT | 16 | 0001 | `0001` | guardado | liga a contagem de `W_CMD_COUNT` | A | HG w=2 (`0001`) |
| 0F0 | W_US_COMPARE0 | 16 | FC00 | `FC00`; bit 0 só escrita | bits 10–15 | bit 0 = 1 bloqueia a IRQ14 do beacon até o comparador bater | B | |
| 0F2 | W_US_COMPARE1 | 16 | FFFF | `FFFF` | guardado | — | B | |
| 0F4 | W_US_COMPARE2 | 16 | FFFF | `FFFF` | guardado | — | B | |
| 0F6 | W_US_COMPARE3 | 16 | FFFF | `FFFF` | guardado | — | B | |
| 0F8 | W_US_COUNT0 | 16 | 0000 | `FFFF` | contador vivo, bits 0–15 | muda essa parte | B | |
| 0FA | W_US_COUNT1 | 16 | 0000 | `FFFF` | bits 16–31 | idem | B | |
| 0FC | W_US_COUNT2 | 16 | 0000 | `FFFF` | bits 32–47 | idem | B | |
| 0FE | W_US_COUNT3 | 16 | 0000 | `FFFF` | bits 48–63 | idem | B | |
| 100–106 | W_INTERNAL | 16 | 0000 | — | — | — | C | 4 registradores |
| 10C | W_CONTENTFREE | 16 | 0000 | `FFFF` | decrementa 1 por µs, sempre; para em 0 | guardado | C | |
| 110 | W_PRE_BEACON | 16 | 0000 | `FFFF` | guardado | antecedência da IRQ15, µs | A | HG w=2 (`0800`) |
| 118 | W_CMD_COUNT | 16 | 0000 | `FFFF` | restante, em passos de 10 µs | define o restante | B | |
| 11C | W_BEACON_COUNT | 16 | 0000 | `FFFF` | ms do chip até a IRQ14 | define | B | |
| 120 | W_CONFIG_120h | 16 | 0048 | `81FF` | guardado | — (do firmware 04Ch) | A | HG w=4 |
| 122 | W_CONFIG_122h | 16 | 4840 | `FFFF` | guardado | — (firmware 04Eh) | A | HG r=5 w=9 (teste) |
| 124 | W_CONFIG_124h | 16 | 0000 | `FFFF` | guardado | — (firmware 05Eh; depois `00C8`) | A | HG r=5 w=10 |
| 126 | W_INTERNAL | 16 | 0080 | — | — | — | C | |
| 128 | W_CONFIG_128h | 16 | 0000 | `FFFF` | guardado | — (firmware 060h; depois `07D0`) | A | HG r=5 w=10 |
| 12A | W_INTERNAL | 16 | 1000 | — | 12 bits baixos iguais a 128 | — | C | |
| 130 | W_CONFIG_130h | 16 | 0142 | `0FFF` | guardado | — (firmware 054h) | A | HG r=5 w=7 (`0146`) |
| 132 | W_CONFIG_132h | 16 | 8064 | `8FFF` | guardado | — (firmware 056h) | A | HG r=5 w=13 |
| 134 | W_POST_BEACON | 16 | FFFF | `FFFF` | ms do chip até a IRQ13 | define | A | HG r=5 w=65 |
| 140 | W_CONFIG_140h | 16 | 0000 | `FFFF` | guardado | — (firmware 058h; muda com taxa e preâmbulo) | A | HG r=5 w=17 (`A0A1`, ...) |
| 142 | W_CONFIG_142h | 16 | 2443 | `FFFF` | guardado | — (firmware 05Ah) | A | HG r=5 w=9 |
| 144 | W_CONFIG_144h | 16 | 0042 | `00FF` | guardado | — (firmware 052h) | A | HG w=4 |
| 146 | W_CONFIG_146h | 16 | 0016 | `00FF` | guardado | — (firmware 044h) | A | HG w=4 |
| 148 | W_CONFIG_148h | 16 | 0016 | `00FF` | guardado | — (firmware 046h) | A | HG w=4 |
| 14A | W_CONFIG_14Ah | 16 | 0016 | `00FF` | guardado | — (firmware 048h) | A | HG w=4 |
| 14C | W_CONFIG_14Ch | 16 | 162C | `FFFF` | guardado | — (firmware 04Ah) | A | HG w=4 |
| 150 | W_CONFIG_150h | 16 | 0204 | `FF3F` | guardado | — (firmware 062h; depois `0202`) | A | HG w=5 |
| 154 | W_CONFIG_154h | 16 | 0058 | `7A7F` | guardado | — (firmware 050h) | A | HG w=4 |
| 158 | W_BB_CNT | 16 | — | W | DS: espelho de 15C | bits 12–15 = 5 grava `W_BB_WRITE` em BB[índice]; = 6 lê BB[índice] para `W_BB_READ`; índice nos bits 0–7 (3.i) | A | HG w=2.253 |
| 15A | W_BB_WRITE | 16 | 0000 | W | 0 | byte a gravar | A | HG w=1.235 |
| 15C | W_BB_READ | 16 | 00B5 | R | byte lido na última transferência de leitura | — | A | HG r=1.018 |
| 15E | W_BB_BUSY | 16 | 0000 | R | bit 0 ocupado | — | A | HG r=2.253 |
| 160 | W_BB_MODE | 16 | 0100 | `4100` | guardado | — | A | HG w=1 (`0100`) |
| 168 | W_BB_POWER | 16 | 800D | `800F` | guardado | precisa ser 0 antes de acessar a BB | A | HG w=6 (`0000`, `800D`) |
| 16A | W_INTERNAL | 16 | 0001 | — | — | — | C | |
| 170–176 | W_INTERNAL | 16 | 0000 | — | — | — | C | 4 registradores |
| 178 | W_INTERNAL | 16 | 0800 | W | espelho de 17C | — | C | |
| 17C | W_RF_DATA2 | 16 | 0800 | `FFFF` | guardado | **escrever inicia a transferência do rádio**; tipo 3: bits 0–3 = 5 grava, 6 lê (3.i) | A | HG w=280 (`0005`) |
| 17E | W_RF_DATA1 | 16 | C008 | `FFFF` | tipo 3: depois de uma leitura, o dado nos bits 0–7 | tipo 3: bits 8–15 índice, 0–7 dado | A | HG w=280 |
| 180 | W_RF_BUSY | 16 | 0000 | R | bit 0 ocupado | — | A | HG r=280 |
| 184 | W_RF_CNT | 16 | 0018 | `413F` | guardado | — | A | HG w=4 (`0018`) |
| 190 | W_INTERNAL | 16 | 0000 | `FFFF` | guardado | — | C | |
| 194 | W_TX_HDR_CNT | 16 | 0000 | `0007` | guardado | desliga ajustes automáticos: b0 FC.12 e duração, b1 FCS, b2 número de sequência | B | |
| 198 | W_INTERNAL | 16 | 0000 | `000F` | guardado | — | C | |
| 19C | W_RF_PINS | 16 | **0004** | R | sinais do rádio (3.a, tabela de estados); **o HeartGold espera nele** (5.3) | ignorada | A | HG r=240.000 |
| 1A0 | W_X_1A0h | 16 | 0000 | `0933` | guardado | relacionado à energia | A | HG w=2 (`0000`) |
| 1A2 | W_X_1A2h | 16 | 0001 | `0003` | guardado | idem | A | HG w=2 (`0001`) |
| 1A4 | W_X_1A4h | 16 | 0000 | `FFFF` (só com certos valores de 1A0) | guardado | — | C | |
| 1A8 | W_RXSTAT_INC_IF | 16 | 0000 | R | estatísticas que subiram | — | C | |
| 1AA | W_RXSTAT_INC_IE | 16 | 0000 | `FFFF` | guardado | habilita IRQ02 por estatística | A | HG r=60 w=120 (`0400`, `0468`) |
| 1AC | W_RXSTAT_OVF_IF | 16 | 0000 | R | bit 7 de cada contador | — | C | |
| 1AE | W_RXSTAT_OVF_IE | 16 | 0000 | `FFFF` | guardado | habilita IRQ04 | A | HG w=60 (`1FFF`) |
| 1B0–1BE | W_RXSTAT | 16 | 0000 | por byte (ver [G]) | contadores de 8 bits; **zeram ao ler** (a leitura de 16 bits zera os dois bytes) | — | B | 8 registradores; podem ficar em 0 (aproximação) |
| 1C0 | W_TX_ERR_COUNT | 16 | 0000 | `00FF` | erros de transmissão; zera ao ler | — | B | |
| 1C4 | W_RX_COUNT | 16 | 0000 | R | recepções boas e com erro; zera ao ler | — | C | |
| 1D0–1DE | W_CMD_STAT | 16 | 0000 | por byte | bytes 1D1..1DF: respostas MP que faltaram por filho 1..15; zeram ao ler | — | B | 8 registradores (3.f) |
| 1F0 | W_INTERNAL | 16 | 0000 | `0003` | guardado | — | C | |
| 204, 208 | W_INTERNAL | 16 | 0000 | — | — | — | C | |
| 20C | W_INTERNAL | 16 | 0050 | W | espelho de 09C | — | C | |
| 210 | W_TX_SEQNO | 16 | 0000 | R | número de sequência de 12 bits (3.d) | ignorada | B | |
| 214 | W_RF_STATUS | 16 | **0009** | R | estado do transceptor 0–9 (3.a) | ignorada | A | HG r=60 |
| 21C | W_IF_SET | 16 | 0000 | W (`FBFF`) | espelho de 010 (Lite: 010 com outros bits somados) | liga bits de `W_IF` sem efeito colateral | B | útil nos testes |
| 220 | W_RAM_DISABLE | 16 | 0000 | `FFFF` | guardado | bits 0–1 travam a RAM; bit 5 para as atualizações em 5F6E–5F77 | C | |
| 224 | W_INTERNAL | 16 | 0003 | `0003` | guardado | — | C | |
| 228 | W_X_228h | 16 | 0000 | W | 0 | — | C | |
| 230 | W_INTERNAL | 16 | 0047 | `00FF` | guardado | — | C | |
| 234 | W_INTERNAL | 16 | 0EFF | `0EFF` | guardado | — | C | |
| 238 | W_INTERNAL | 16 | 0000 | `FFFF` | guardado | — | C | |
| 23C | W_INTERNAL | 16 | 0000 | — | — | — | C | |
| 244 | W_X_244h | 16 | 0000 | `FFFF` | guardado | o firmware liga e desliga os bits 6, 7 e 12 nas IRQ06, 07 e 12 | C | |
| 248 | W_INTERNAL | 16 | 0000 | `FFFF` | guardado | — | C | |
| 24C | W_INTERNAL | 16 | 0000 | R | MAC de origem do último quadro recebido [G] | o HeartGold escreve `FFFF`: aceitar e ignorar | A | HG w=60 |
| 24E | W_INTERNAL | 16 | 0000 | R | idem | idem | A | HG w=60 |
| 250 | W_INTERNAL | 16 | 0000 | R | idem | — | C | |
| 254 | W_CONFIG_254h | 16 | 0000 | W | Lite: `EEEE`; DS: `FFFF` | — | A | HG w=2 (`0000`) |
| 258–260 | W_INTERNAL | 16 | 0000, 0000, 0FEF | — | — | — | C | 3 registradores |
| 264 | W_INTERNAL | 16 | 0000 | R | — | — | C | |
| 268 | W_RXTX_ADDR | 16 | 0005 | R | meia-palavra sendo transmitida ou recebida (3.d, 3.e) | ignorada | B | |
| 270–27C | W_INTERNAL | 16 | 0000, 0001, 000F, 000A | — | 27C vale `0005` ou `000A` conforme `W_MODE_RST.0` | — | C | 4 registradores |
| 290 | W_X_290h | 16 | FFFF | desligado no aparelho de venda | lê como porta não usada | ignorada | A | HG w=4 (`0000`) |
| 298–2C8 | W_INTERNAL | 16 | vários | — | espelhos e diagnóstico [G] | — | C | 2C4 dá a taxa do último quadro (`000A`/`0014`) |
| 2D0 | W_INTERNAL | 16 | — | desligado | — | — | C | |
| 2F0–2F6 | W_INTERNAL | 16 | 0000 | `FFFF` | guardado | — | C | 4 registradores |

Toda porta de `000`–`FFF` fora da tabela é não usada: no DS lê `FFFF`; no DS Lite lê como espelho **passivo** de `W_RXBUF_RD_DATA` (exceto 188 e
2D8–2E6, que leem 0) [G]. O melonDS devolve o valor guardado (0) para elas (L: Wifi.cpp:2106). Prioridade C: devolver 0 está bom até um vetor dizer
o contrário.

### 2.3 Memória e janelas

| Deslocamento (de `0x04800000` ou `0x04808000`) | Conteúdo | Fonte |
| --- | --- | --- |
| `0000`–`0FFF` | registradores | [G] |
| `1000`–`1FFF` | espelho dos registradores (alguns espelhos são passivos: `1060` devolve o último `RD_DATA` sem andar; `W_RANDOM` é ativo) | [G] |
| `2000`–`3FFF` | não usado: DS lê `FFFF`; Lite lê o último valor lido da RAM (espelho passivo), com alguns endereços somados a portas | [G]; o melonDS devolve sempre `FFFF` (L: Wifi.cpp:2017) |
| `4000`–`5FFF` | RAM de 8 KiB (`W_MACMEM`): anel de recepção e quadros de transmissão; **não é zerada ao ligar** no aparelho (o melonDS zera) | [G], (L: Wifi.cpp:108) |
| `5F60`–`5F7F` | área reservada que o aparelho atualiza: `5F6E` = `0F00` (nada recebido) ou `0F01`; `5F70` MAC de origem aceito; `5F76` controle de sequência; `5F7E` próximo número no modo filho | [G] |
| `5F80`–`5FFF` | `W_WEPKEY_0..3` (32 bytes cada) | [G] |
| `6000`–`7FFF` | espelho dos registradores | [G] |
| `0x04810000`–`0x04FFFFFF` | não usado, lê 0 | [G] |

Os registradores ficam mais estáveis na janela `0x04808000` e a RAM na `0x04804000` [G]; para o motor as duas decodificam igual (máscara `0x7FFE`).
O nosso `wifi_read` hoje devolve 0 em `1000`–`1FFF` e `6000`–`7FFF` [R]; deve espelhar os registradores (prioridade C, salvo se a WM usar).

### 2.4 Banda base (BB) e rádio (RF), acesso indireto

**BB** (chip MM3155 no DS, MM3218 no Lite) [G]: 0x69 registradores de 8 bits, índice `00h`–`68h`; de `69h` a `FFh` leem 0.

| Índice | Comportamento [G] |
| --- | --- |
| 00h | só leitura, sempre `6Dh` (o Lite inicializa escrevendo `03h`, mas lê `6Dh`) |
| 01h–0Ch | R/W |
| 0Dh–12h | sempre 00h |
| 13h–15h | R/W |
| 16h–1Ah | sempre 00h |
| 1Bh–26h | R/W |
| 27h | sempre 00h |
| 28h–4Ch | R/W |
| 4Dh | só leitura, `00h` ou `BFh` conforme outros registradores |
| 4Eh–5Ch | R/W |
| 5Dh | só leitura, `01h` (o Lite lê `00h`) |
| 5Eh–61h | sempre 00h |
| 62h–63h | R/W |
| 64h | só leitura, `FFh` ou `3Fh` |
| 65h | R/W |
| 66h | sempre 00h (o Lite escreve `12h` e lê `00h`) |
| 67h–68h | R/W |

O nosso `wifi.c` marca também `09h`–`0Ch` e `14h`–`15h` como fixos em 0 [R], o que diverge do GBATEK e do melonDS (L: Wifi.cpp:119–145); ver V2.
Registradores com significado [G]: `01h` (bit 7 liga o sistema), `13h` (critério de CCA), `1Eh` (ganho por canal), `35h` (limiar de energia).

**RF tipo 3** (DS Lite; o nosso firmware diz tipo 3 em `firmware[040h]`) [G]: escrever `W_RF_DATA1` (bits 8–15 índice, 0–7 dado) e depois
`W_RF_DATA2` com o comando nos bits 0–3: **5 = gravar**, **6 = ler** (o dado volta nos bits 0–7 de `W_RF_DATA1`). Índices `00h`–`3Fh`; `40h`–`FFh`
são espelhos. **RF tipo 2** (DS original, RF9008): `W_RF_DATA2` bits 0–1 = 2 bits altos do dado de 18 bits, bits 2–6 índice, bit 7 = 1 leitura;
`W_RF_DATA1` = 16 bits baixos; registradores descritos em "DS Wifi RF9008 Registers" [G]. O nosso motor só precisa do tipo 3, mas o melonDS escolhe
pelo firmware (L: Wifi.cpp:1966–2003) e o oráculo tem de usar firmware do mesmo tipo (seção 6).

## 3. O modelo do chip

### 3.0 Interrupções (`W_IF`, `W_IE`, linha `IRQ_WIFI`)

| Bit | Nome [G] | Quando o chip liga | Usado pelo HG (`W_IE`) |
| --- | --- | --- | --- |
| 0 | Receive Complete | fim de uma recepção **aceita** e guardada no anel (3.e) | sim |
| 1 | Transmit Complete | fim de cada transmissão de LOC1–3 (sempre); de BEACON, CMD, ACK do CMD e REPLY só com o bit de `W_TXSTATCNT` (3.d) | sim |
| 2 | Receive Event Increment | uma estatística de `W_RXSTAT` subiu e está em `W_RXSTAT_INC_IE` | sim |
| 3 | Transmit Error Increment | `W_TX_ERR_COUNT` subiu (não para beacon) | sim |
| 4 | Receive Event Half-Overflow | bit 7 de uma estatística em `W_RXSTAT_OVF_IE` | sim |
| 5 | Transmit Error Half-Overflow | `W_TX_ERR_COUNT` > 7Fh | sim |
| 6 | Start Receive | fim do preâmbulo de um quadro que começa a ser recebido (3.e) | só em `E0FF` |
| 7 | Start Transmit | fim do preâmbulo de cada quadro transmitido, inclusive beacons, ACK do MP e retransmissões | sim |
| 8 | Txbuf Count Expired | `W_TXBUF_COUNT` chegou a 0 | não |
| 9 | Rxbuf Count Expired | `W_RXBUF_COUNT` chegou a 0 | não |
| 10 | (não existe) | nunca; nem por `W_IF_SET` | — |
| 11 | RF Wakeup | pedido de ligar o transceptor (3.a) | não |
| 12 | Multiplay CMD done | fim do ciclo MP do pai, com sucesso ou falha (3.f) | não (ainda) |
| 13 | Post-Beacon | `W_POST_BEACON` chegou a 0 | sim |
| 14 | Beacon | `W_BEACON_COUNT` chegou a 0, ou `W_US_COMPARE` bateu, ou forçada (3.b) | sim |
| 15 | Pre-Beacon | `W_PRE_BEACON` µs antes da IRQ14 do beacon (3.b) | sim |

**Regra da linha do ARM7** [G] (L: Wifi.cpp:376–390, 2204–2221): o bit 24 do `IF` do ARM7 só é ligado quando `(W_IF AND W_IE)` **passa de zero para
diferente de zero**. Vale para todo evento que liga um bit de `W_IF`, para a escrita em `W_IE` e para `W_IF_SET`. Limpar bits de `W_IF` nunca liga a
linha. O programa pode limpar o `IF.24` com `(W_IF AND W_IE)` ainda diferente de zero, e então nenhuma interrupção nova chega enquanto ele não zerar
(o GBATEK chama isso de "Caution"). Implementação: calcular `antes = W_IF & W_IE`, aplicar a mudança, `depois = W_IF & W_IE`; se `antes == 0` e
`depois != 0`, `nds_raise_irq(n, 1, IRQ_WIFI)`.

### 3.a Energia e reinício

Três camadas, de fora para dentro:

1. **`POWCNT2.1`** (ARM7, `0x04000304`): com 0 a janela não responde (lê 0, escrita ignorada) [R]. O que acontece com o estado do chip ao desligar
   não está no GBATEK; o melonDS preserva os registradores e só para o relógio do chip (L: Wifi.cpp:331–373) [H para o aparelho].
2. **Relógio do chip, `W_POWER_US.0`**: com 1 (valor ao ligar) o oscilador de 22 MHz fica parado: sem contador de µs, sem portas da BB [G]. Com 0 e
   `POWCNT2.1` = 1, o chip "anda": é **só nesse estado que o chip agenda eventos** no motor. O melonDS chama `MP_Begin` e `MP_End` nessas bordas
   (L: Wifi.cpp:351–366); no nosso desenho, o "ar" é avisado de que o chip ligou ou desligou (útil para a F7.1).
3. **Transceptor (rádio RX/TX)**: visível em `W_POWERSTATE.9` (1 = desligado), `W_RF_STATUS`, `W_RF_PINS` e na porta 034.

**Máquina de estados do transceptor** (os nomes Ex são desta ficha):

| Estado | `W_POWERSTATE` | `W_RF_STATUS` [G] | `W_RF_PINS` | Pode transmitir / receber |
| --- | --- | --- | --- | --- |
| E0 inicial (chip recém-ligado, `W_MODE_RST.0` nunca subiu) | `0200` | 0 | `0004` [G] | não / não |
| E1 desligado (ocioso) | `0200` (+ bits 0–1 escritos) | 9 | `0046` [G]; `0004` no melonDS (L: Wifi.cpp:456) | não / não |
| E2 ligando | `0300` (bit 8 = pendente) | 9 | como E1 | não / não |
| E3 recepção ociosa | `0000` | 1 | `0084` (RX.ON e o bit 2) [G][L] | sim / sim |
| E4 recebendo | `0000` | 6 | `0087` [L] (RX.ON, ocupado, fase de dados) | não / (este quadro) |
| E5 transmitindo | `0000` | 3 (8 para resposta MP e ACK do MP) | `0044` no preâmbulo e `0046` nos dados [G]; o melonDS usa `0046` o tempo todo | não / não |
| E6 pai do MP esperando respostas | `0000` | 5 | `0084` [G][L] | (só o ACK automático) / respostas |
| E7 desligando com transferência em curso | `0000` → `0200` | volta a 9 no fim da transferência | — | termina o quadro corrente |

Os estados 2 (RX→TX), 4 (TX→RX) e 7 (resposta→ACK) do GBATEK duram "alguns ciclos" e não são modelados pelo melonDS (L: Wifi.cpp:455); prioridade C.

**Transições** (cada uma com a fonte):

- T1 `W_POWERFORCE = 8001h` com o transceptor ligado: desliga **na hora** → E1; efeitos [G]: porta 034 = `0002`, `W_POWERSTATE` = `02xx`,
  `W_TXREQ_READ` = 0, `W_RF_PINS` = `0046`, `W_RF_STATUS` = 9. O HeartGold faz isso a cada ciclo (60 vezes) [R].
- T2 `W_POWERFORCE = 8000h`: [G] diz que com o transceptor desligado o efeito é "atrasado" e deixa o aparelho confuso ("don't do this"); o melonDS
  trata como "forçar ligado" (L: Wifi.cpp:477–480). `W_POWERFORCE = 0000h` solta a força e o controle volta às regras abaixo.
- T3 `W_MODE_RST.0`: a borda 0→1 põe porta 034 = `0002`, `W_RF_PINS` = `0046`, `W_RF_STATUS` = 9, porta 27C = `0005` [G]; a borda 1→0 põe a porta
  27C = `000A` [G]. No melonDS, `W_MODE_RST.0` = 0 **força o transceptor desligado**, e cada borda reavalia o estado (L: Wifi.cpp:481–484, 2126–2143).
  O GBATEK também diz que o bit 0 é o "TX Master Enable" de LOC1–3 e do beacon (3.d).
- T4 escrever `W_POWERSTATE` com o bit 1 = 1 ("pedir para ligar"): E1 → E2 → E3, com **IRQ11** [G]. O GBATEK diz que só funciona com
  `W_POWER_US` = 0 e `W_MODE_RST` = 1. No melonDS: a escrita só vale com `W_MODE_WEP` bits 0–2 = 3 (L: Wifi.cpp:2248–2263); a IRQ11 sai **no pedido**,
  o bit 8 liga, e o transceptor fica pronto **2.048 µs depois** (E3, `W_POWERSTATE` = 0, `W_RF_STATUS` = 1) (L: Wifi.cpp:542–553, 1781–1794).
  O tempo de 2.048 µs e o instante da IRQ11 são do melonDS, **a medir** (P2).
- T5 IRQ13 (pós-beacon) com `W_POWER_TX.1` = 0: dorme (E1, com os efeitos de T1, mas `W_TXREQ_READ.4` fica) [G]. O melonDS só dorme se, além
  disso, `W_MODE_WEP` bits 0–2 = 0 (L: Wifi.cpp:392–409). Divergência V7.
- T6 IRQ15 (pré-beacon) com `W_POWER_TX.0` = 1: acorda (E3) "um bom tempo depois" da IRQ15 [G]; o melonDS acorda em seguida (L: Wifi.cpp:441–450).
- T7 começar uma transmissão de CMD acorda o transceptor (L: Wifi.cpp:734–735) [L].
- T8 pedido de desligar com recepção ou transmissão em curso: termina o quadro e então desliga (porta 034 = 2 enquanto isso) (L: Wifi.cpp:530–539,
  1250–1256, 1871–1876) [L].
- Uma transmissão pedida com o transceptor desligado **fica pendente** (o bit de `W_TXBUSY` continua ligado) e começa quando ele ligar (L: Wifi.cpp:1833–1840)
  [L][H para o aparelho].

**Modos de `W_MODE_WEP` bits 0–2 segundo o melonDS** [L] (o GBATEK diz só "modo de software, correlação com o hardware não achada"): 0 = economia
automática (IRQ13 dorme, IRQ15 acorda); 1 e 2 = ligam bits da porta 048 quando `W_POWER_TX.1` = 1 (o 2 impede o desligamento); 3 = controle manual
por `W_POWERSTATE` (L: Wifi.cpp:2186–2202, 2235–2246, 2271–2286). O HeartGold escreve `0000` e `0002` fora do teste [R]; **se a WM escreve 3 antes de
`W_POWERSTATE = 0002`** é a primeira coisa a conferir no log (P2 e 5.3), porque no melonDS sem o modo 3 o pedido de ligar é ignorado.

**Reinícios por `W_MODE_RST`** [G] (o melonDS faz o mesmo, L: Wifi.cpp:2145–2182):

- bit 13 = 1: `W_RXBUF_WR_ADDR` = 0, `W_CMD_TOTALTIME` = 0, `W_CMD_REPLYTIME` = 0, `W_X_1A4h` = 0, porta 278 = `000F` (outras portas ficam "instáveis":
  não modelar).
- bit 14 = 1: `W_MODE_WEP`, `W_TXSTATCNT`, `W_X_00Ah`, `W_MACADDR_0..2`, `W_BSSID_0..2`, `W_AID_LOW`, `W_AID_FULL`, porta 02E, `W_TXBUF_TIM`,
  `W_TX_HDR_CNT` e porta 198 = 0; `W_TX_RETRYLIMIT` = `0707`; `W_RXBUF_BEGIN` = `4000`; `W_RXBUF_END` = `4800`; `W_PREAMBLE` = `0001`;
  `W_RXFILTER` = `0401`; `W_CONFIG_0D4h` = `0001`; `W_RXFILTER2` = `0008`; `W_CONFIG_0ECh` = `3F03`; `W_X_1A2h` = `0001`; porta 224 = `0003`;
  porta 230 = `0047`.

### 3.b Contador de microssegundos, comparador e eventos periódicos

**O que o aparelho faz** [G]:

- `W_US_COUNT` (64 bits em quatro registradores) soma 1 por µs enquanto `W_US_COUNTCNT.0` = 1 e o relógio do chip anda (`W_POWER_US.0` = 0). Escrever
  qualquer parte troca essa parte na hora.
- A cada virada dos 10 bits baixos (3FFh→000h, o "ms" do chip): `W_BEACON_COUNT` e `W_POST_BEACON` decrementam (os dois dependem de
  `W_US_COUNTCNT`, não de `W_US_COMPARECNT`).
- `W_BEACON_COUNT` chegando a 0 é **recarregado na hora** com `W_BEACONINT` (sequência `..., 3, 2, 1, BEACONINT, ...`) e gera a IRQ14; a recarga acontece
  sempre, a interrupção e as ações só com `W_US_COMPARECNT.0` = 1. Com `W_BEACON_COUNT` = `W_BEACONINT` = 0 essa fonte fica desligada.
- Comparador: os bits 10–63 de `W_US_COMPARE` (em "ms") contra os bits 10–63 do contador; igualdade gera a IRQ14 (com `W_US_COMPARECNT.0`). O bit 0 de
  `W_US_COMPARE0` escrito com 1 **bloqueia** a IRQ14 vinda de `W_BEACON_COUNT` até o comparador bater (L: Wifi.cpp:417, 1737–1741, 2301).
  `W_US_COMPARECNT` bit 1 escrito com 1 força a IRQ14 agora (sem recarregar `W_BEACON_COUNT`).
- **Ações da IRQ14** (com `W_US_COMPARECNT.0` = 1, inclusive a forçada): `W_IF.14` = 1; `W_POST_BEACON` = `FFFF`; `W_TXREQ_READ` &= `FFF2` (limpa
  LOC1, LOC2, LOC3); se `W_TXBUF_BEACON.15`, o beacon começa (3.g) e `W_TXBUSY.4` = 1; `W_LISTENCOUNT`: se 0, recarrega com `W_LISTENINT`; depois
  decrementa.
- IRQ15: `W_PRE_BEACON` µs **antes** do instante da IRQ14 de `W_BEACON_COUNT` (com `W_PRE_BEACON` = 0, as duas juntas); só com `W_US_COMPARECNT.0`.
- `W_POST_BEACON` chegando a 0 gera a IRQ13 (independe de `W_US_COMPARECNT`) e fica em 0.
- `W_CMD_COUNT` decrementa a cada 10 µs com `W_CMD_COUNTCNT.0` = 1 (valor ao ligar) e para em 0. O melonDS guarda em µs: escrever `v` põe `10·v` µs; ler
  devolve o restante arredondado para cima em passos de 10 (L: Wifi.cpp:2042, 2307).
- `W_CONTENTFREE` decrementa 1 por µs **sempre** e para em 0 [G]; o melonDS só enquanto o relógio do chip anda (L: Wifi.cpp:1823–1829). Prioridade C.

**Como agendar no nosso motor** (recomendação desta ficha; não é o que o melonDS faz):

1. Um id novo `EV_WIFI` na agenda (`nds.h`, `sys.c`), marcado para o **mínimo** dos instantes pendentes do chip. Com o relógio do chip parado
   (`POWCNT2.1` = 0 ou `W_POWER_US.0` = 1), `EV_WIFI` fica em "nenhum": custo zero para quem não usa o Wi-Fi.
2. `W_US_COUNT` é **calculado quando lido**, como o `timer_read`: guarde `(µs_base, ciclo_base)` e devolva `µs_base + piso((agora − ciclo_base) ×
   1.000.000 / 67.027.964)`, com `agora` = o tempo do ARM7 no acesso (`c7.time`). Toda escrita no contador, toda mudança de `W_US_COUNTCNT` ou do relógio
   do chip, e a sincronização pelo beacon (3.g) refazem a base.
3. Instantes que entram no mínimo: (a) a próxima virada de "ms", **só** enquanto algo depende dela (`W_BEACON_COUNT` ≠ 0, `W_POST_BEACON` ≠ 0 ou
   `W_US_COMPARECNT.0`); são ~977 eventos por segundo, desprezível; (b) o instante da IRQ15, calculado como o instante da próxima IRQ14 de
   `W_BEACON_COUNT` menos `W_PRE_BEACON`; (c) os fins de fase de transmissão e recepção e as janelas do MP (3.d a 3.f); (d) o fim do "ligando" (T4);
   (e) o esgotamento de `W_CMD_COUNT` quando um CMD espera tempo.
4. `W_CMD_COUNT`, `W_CONTENTFREE`, `W_BEACON_COUNT` entre viradas e `W_RXTX_ADDR` durante um quadro também podem ser calculados na leitura.
5. Toda escrita que muda algum desses instantes recalcula o `EV_WIFI`.

**Granularidade do oráculo** [L]: o melonDS avança o chip num evento a cada 8 µs, contados a partir do instante em que o chip ligou (L: Wifi.cpp:319–329,
1759–1941), e testa quase tudo nesses passos (`kTimeCheckMask`, L: Wifi.h:185–186). Os instantes do oráculo têm portanto **até 8 µs de erro** em
relação a um modelo de 1 µs. Não copiar essa granularidade (o aparelho conta em 1 µs); a tolerância de instante da seção 5.3 do plano (±2 µs) **não
fecha** com isso e tem de ser revista pelo Opus para pelo menos 8 µs (pergunta Q3).

**Possível divergência na IRQ15** [H]: pela leitura (L: Wifi.cpp:1801–1806), o melonDS liga a IRQ15 quando `W_BEACON_COUNT·1024 + 1023 − (µs mod
1024)` iguala `W_PRE_BEACON`, o que dá a IRQ15 cerca de **1.023 µs mais perto** da IRQ14 do que a definição do GBATEK. A medida P5 decide (V8).

### 3.c Gerador aleatório (`W_RANDOM`)

[G]: 11 bits, atualizado **a cada ciclo de 33,51 MHz** com `X = (X AND 1) XOR (X ROL 1)` (rotação dentro de 11 bits); a sequência tem `5FDh` (1.533)
valores. A leitura devolve o valor **travado na leitura anterior** e trava o atual para a próxima. De vez em quando (uma em milhares) a trava acontece 4
ciclos antes. Espelhos ativos. O valor inicial não está documentado [H].

[L]: o melonDS avança **um passo por leitura**, sem relação com o tempo (L: Wifi.cpp:2024–2027, "not accurate"); o nosso `wifi.c` faz o mesmo [R].
Divergência V3. Recomendação ao Opus: seguir o GBATEK (é determinístico, porque o tempo é o do motor: o valor é o passo de número `(ciclos do ARM7 desde
o ligar) mod 1533` a partir da semente; uma tabela de 1.533 entradas resolve), aceitando que o P1 difira do oráculo nesse registrador. A WM lê
`W_RANDOM` 186 vezes no inventário [R] (provavelmente para sortear o intervalo de beacon e esperas), então nenhum laço depende do valor exato.

### 3.d Transmissão

**Cabeçalho de hardware de transmissão (TXHDR, 12 bytes)**, imediatamente antes do quadro IEEE, no endereço que o registrador de posição aponta [G]:

| Byte | Entrada | Saída (o chip escreve) |
| --- | --- | --- |
| 00h–01h | não importa | estado: `0001` ok; `0003` falhou (LOC); `0005` falhou (CMD, com as falhas em 02h); `xx01` ok na REPLY, com `xx` subindo |
| 02h–03h | não importa (bits 1–15 = filhos, mas o chip usa os do **corpo** do CMD) | no CMD: bits dos filhos que **não** responderam |
| 04h | 00h usa `W_TX_SEQNO` (se a posição permitir); 01h ou 02h = não usa; 03h–FFh = erro (`W_TXSTAT.1`, mas 00h continua `0001`) | na REPLY: incrementado a cada envio (até FFh) |
| 05h | não importa | posto em 00h |
| 06h–07h | não importa | — |
| 08h | taxa: `14h` = 2 Mbit/s; qualquer outro valor = 1 Mbit/s | — |
| 09h | não importa | — (o melonDS põe aqui o canal no quadro que entrega ao transporte, L: Wifi.cpp:652; isso é do transporte dele, não do aparelho) |
| 0Ah–0Bh | comprimento do quadro IEEE (cabeçalho + corpo + FCS de 4 bytes), 14 bits | — |

**As posições** e o que dispara cada uma:

| Posição | Registrador | Dispara quando | Bit 15 depois |
| --- | --- | --- | --- |
| LOC1, LOC2, LOC3 | `W_TXBUF_LOC1..3` | bit 15 = 1 **e** o bit de `W_TXREQ_READ` (0, 2, 3) = 1 | cai durante ou depois do envio, com ou sem sucesso [G] |
| CMD | `W_TXBUF_CMD` | bit 15 = 1 (só aceito com `W_CMD_COUNT` ≠ 0) e `W_TXREQ_READ.1` | cai no fim do ciclo MP |
| BEACON | `W_TXBUF_BEACON` | a cada IRQ14, se bit 15 = 1 (não usa `W_TXREQ`) | fica (o beacon se repete) |
| REPLY | `W_TXBUF_REPLY1` → `REPLY2` | automático, ao receber um CMD no modo filho (3.f) | `REPLY2.15` não cai depois do envio; é sobrescrito no CMD seguinte |

- `W_TXREQ_SET` liga e `W_TXREQ_RESET` desliga bits 0–3 de `W_TXREQ_READ`; os bits **não caem** depois do envio; os bits 0, 2 e 3 caem na IRQ14 [G].
- O GBATEK diz que `W_MODE_RST.0` habilita a transmissão de LOC1–3 e do beacon; o melonDS não confere esse bit [H para o efeito exato]; a WM liga
  `W_MODE_RST` = 1 antes de transmitir, então o efeito só aparece num teste sintético (P3).
- Pela leitura do melonDS, uma transmissão nova também exige `W_RXCNT.15` = 1 (L: Wifi.cpp:759) e transceptor ligado, e só começa com a recepção
  parada (L: Wifi.cpp:1831–1851) [L].
- **Ordem** quando há várias pendentes: LOC3, depois LOC2, LOC1 por último [G] (`W_TXBUSY` passa por `0D`, `05`, `01`, `00`). A posição do CMD nessa
  ordem não está no GBATEK; no melonDS é LOC3 > LOC2 > CMD > LOC1, e, ao fim de cada quadro, REPLY > BEACON > LOC3 > LOC2 > CMD > LOC1
  (L: Wifi.cpp:776–799, 1882–1887) [L].
- `W_TXBUF_RESET` limpa o bit 15 das posições; se ele interrompe um quadro já no ar não se sabe [H].

**Fases de um quadro** (para LOC e BEACON; o CMD e a REPLY estão em 3.f). `P` = preâmbulo, `tb` = µs por byte, `L` = `TXHDR[0Ah]` (3.h):

| Fase | Instante | O que acontece |
| --- | --- | --- |
| F0 pedido | escrita que satisfaz o disparo | bit de `W_TXBUSY` liga ("ocupado ou ainda não começou") |
| F1 início (preâmbulo) | `t0` = F0 + atraso de troca RX→TX | `W_RF_STATUS` 2 → 3, `W_RF_PINS` TX.ON; **é o instante do quadro no ar** (seção 4). O atraso: "50 a 500 µs" no fluxograma do CMD [G]; até 8 µs no melonDS (próximo passo) [L]; **a medir** (P3) |
| F2 dados | `t0 + P` | **IRQ07**; `W_RF_PINS.1` = 1; `W_RXTX_ADDR` aponta o quadro; número de sequência inserido e `W_TX_SEQNO` + 1 (regras abaixo); no beacon, o carimbo de tempo |
| F3 fim | `t0 + P + L·tb` | `TXHDR[00h]` = `0001`, `TXHDR[05h]` = 0; bit 15 da posição cai (LOC); bit de `W_TXBUSY` cai; `W_TXSTAT` e **IRQ01** (abaixo); `W_RF_STATUS` 4 → 1, `W_RF_PINS` = `0084`; próxima pendente |

Durante F2–F3, `W_RXTX_ADDR` anda uma meia-palavra a cada 2 bytes transmitidos (8 µs a 2 Mbit/s, 16 µs a 1 Mbit/s) [G][L].

**`W_TXSTAT` e IRQ01 no fim** [G] (L: Wifi.cpp:1088–1107):

| Posição | `W_TXSTAT` | IRQ01 |
| --- | --- | --- |
| LOC1 / LOC2 / LOC3 | `0001` / `1001` / `2001` (bits 12–13 = posição); bits 8–11 = 7 se a posição tinha o bit 12 [G] (o melonDS ignora o bit 12); bit 1 = falha | sempre |
| BEACON | `0301` | só com `W_TXSTATCNT.15` |
| CMD (fim dos dados) | `0800` | só com `W_TXSTATCNT.14` |
| ACK do CMD | `0B01` | só com `W_TXSTATCNT.13` |
| REPLY | `0401` | só com `W_TXSTATCNT.12` |

**Número de sequência** [G]: `W_TX_SEQNO` (12 bits) vai para o campo de controle de sequência do quadro (bytes 22–23 do cabeçalho IEEE, isto é,
`TXHDR + 12 + 22`) como `SEQNO << 4`, **escrito também na RAM**, e depois soma 1, na IRQ07. Não se usa (e não se soma) quando: `W_TX_HDR_CNT.2` = 1;
`TXHDR[04h]` = 01h ou 02h; `W_TXBUF_LOCn.13` = 1 (o beacon usa sempre). O melonDS: ignora o bit 13 das LOC, usa o bit 14 de `W_TXBUF_CMD` para o CMD,
e com `TXHDR[04h]` ≠ 0 liga o bit 11 (Retry) do FC no quadro enviado; com `W_TX_HDR_CNT.2` = 1 ele soma sem escrever (L: Wifi.cpp:607–625, 648–649).
Divergência V4.

**Outros ajustes no quadro que vai ao ar** [G]: o FC sai com o bit 12 ligado (salvo `W_TX_HDR_CNT.0`) e os bits 0–1 zerados, sem mudar a RAM; o FCS
(CRC-32 sobre cabeçalho e corpo) é calculado pelo chip (salvo `W_TX_HDR_CNT.1`); no beacon, os 8 bytes do carimbo (início do corpo) saem com o
`W_US_COUNT` do emissor e o TIM é ajustado conforme `W_TXBUF_TIM`. O melonDS não faz nenhum desses (manda os bytes da RAM, com o carimbo do beacon como
única troca, L: Wifi.cpp:646, 673–675). Recomendação: aplicar o carimbo do beacon (o filho sincroniza por ele, 3.g) e o número de sequência; o bit 12
do FC, o TIM e o CRC-32 são prioridade C (o receptor nosso não confere o FCS).

**ACK do 802.11 e retransmissão** [G]: um quadro para endereço individual exige um ACK do destinatário, que o chip dele manda sozinho; sem ACK, o
emissor tenta de novo até `W_TX_RETRYLIMIT` (bits 0–7 decrementam a cada erro, sem recarga automática), conta em `W_TX_ERR_COUNT` (IRQ03, IRQ05) e
termina com `TXHDR[00h]` = `0003` e `W_TXSTAT.1`. Endereço de grupo nunca espera ACK. **O melonDS não modela nada disso**: todo quadro termina com
sucesso e nenhum ACK vai ao ar (L: Wifi.cpp:1044–1112). **Aproximação recomendada para a F1** (decisão do Opus, V5): a do melonDS, porque os dois lados
são o nosso motor e a WM só vê "sucesso"; anotar como limitação. O custo é que um quadro individual para um aparelho que não está lá também "dá certo".

**Quadros WEP**: fora do escopo. Nota para quem achar um jogo travado: o melonDS escreve um ICV falso (`22334466h`) quando o quadro tem o bit WEP e
`W_WEP_CNT.15`, porque "alguns jogos exigem" (L: Wifi.cpp:627–640).

### 3.e Recepção

**O anel** [G]: entre `W_RXBUF_BEGIN` e `W_RXBUF_END` (bytes, na RAM do chip). O chip escreve a partir de `W_RXBUF_WRCSR` sem passar de
`W_RXBUF_READCSR`; ao terminar um quadro aceito, move o WRCSR para depois dele, **alinhado a 4 bytes**. O programa lê de READCSR até WRCSR (direto na RAM
ou por `W_RXBUF_RD_ADDR`/`W_RXBUF_RD_DATA`) e avança o READCSR. Todo incremento é "+2; se igual a END, volta a BEGIN" (L: Wifi.cpp:1206–1215).
`W_RXCNT.0` copia `W_RXBUF_WR_ADDR` para o WRCSR ("esvaziar o anel"). Leitura por `RD_DATA` com o salto do GAP [G]: depois do +2 e da volta de END, se o
endereço igualar `W_RXBUF_GAP`, ele passa a `GAP + 2·GAPDISP` (com nova volta se passar de END); no DS Lite, `W_RXBUF_GAPDISP` vira 0 depois de usado
(L: Wifi.cpp:2057–2086). Com `W_RXBUF_BEGIN` = `W_RXBUF_END` não há recepção (L: Wifi.cpp:1572).

**Cabeçalho de hardware de recepção (RXHDR, 12 bytes)**, escrito no WRCSR antes dos dados [G], com os valores que o melonDS põe [L] (L: Wifi.cpp:1463–1485):

| Byte | Conteúdo |
| --- | --- |
| 00h–01h | bits 0–3 tipo: 0 gestão (menos beacon), 1 beacon, 5 PS-Poll, 8 dados, `C` CMD do MP, `D` ACK do CMD, `E` REPLY com dados, `F` REPLY vazia (e, pelo GBATEK, todo quadro vazio; o melonDS discorda); bit 4 sempre 1; bit 8 = FC.10 (mais fragmentos); bit 9 = número de fragmento ≠ 0; bit 15 = o BSSID do quadro é igual a `W_BSSID` |
| 02h–03h | `0040` normal (`0440` com WEP?) [G]; o melonDS põe sempre `0040` |
| 04h–05h | **não mudado** (o que já estava na RAM) |
| 06h–07h | taxa em 100 kbit/s: `000A` ou `0014` |
| 08h–09h | comprimento do quadro IEEE **sem** o FCS: comprimento transmitido − 2·(`W_RX_LEN_CROP` bits 0–7) bytes (sem WEP; `0602` tira 4 bytes) ou − 2·(bits 8–15) (com WEP) |
| 0Ah | RSSI máximo (o GBATEK diz que o bit 0 é sempre 1); o melonDS põe `80h` |
| 0Bh | RSSI mínimo (sem uso conhecido); o melonDS põe `40h` |

Depois vêm os bytes do quadro IEEE (cabeçalho e corpo). O próximo WRCSR = WRCSR + 12 + comprimento, arredondado para cima a múltiplo de 4, com a volta
do anel [G] ("total frame length is (12 + received frame length) padded to a multiple of 4").

**Fases de uma recepção** (o instante `t0` é o começo do preâmbulo no emissor; seção 4):

| Fase | Instante | Condição e efeito |
| --- | --- | --- |
| R1 início | `tr = t0 + P` | o receptor **decide aqui** se ouve: relógio do chip andando, transceptor ligado e em E3 (nem transmitindo, nem recebendo outro quadro), `W_RXCNT.15` = 1, `BEGIN` ≠ `END`, mesmo canal e canal conhecido (3.h). Se ouve: **IRQ06**, `W_RF_STATUS` = 6, `W_RF_PINS` = `0087`, `W_RXTX_ADDR` = WRCSR + 6 meias-palavras (com a volta) |
| R2 dados | de `tr` a `tf` | uma meia-palavra entra na RAM a cada 8 µs (2 Mbit/s) ou 16 µs (1 Mbit/s); `W_RXTX_ADDR` anda. Se a escrita alcançar o READCSR antes do fim, o quadro é **perdido** ("RXBUF full", estatística 1B4) e o chip volta a E3 [G][L] |
| R3 fim | `tf = t0 + duração` (seção 4) | aplica os filtros (abaixo). Aceito: escreve o RXHDR no WRCSR, move o WRCSR, **IRQ00**; atualiza a área 5F6E–5F77 (C) e as estatísticas (C). Recusado: nada guardado, sem IRQ00 (a IRQ06 já saiu). `W_RF_STATUS` = 1 (ou 9 se o transceptor foi mandado desligar). Depois: CMD para este filho agenda a resposta (3.f); beacon do próprio BSSID sincroniza o contador (3.g) |

Simplificação aceitável: copiar todos os bytes para a RAM em R3, desde que `W_RXTX_ADDR` lido durante R2 mostre o progresso (cálculo na leitura). O
melonDS termina a recepção com o comprimento **sem** o FCS, isto é, 16 µs (2 Mbit/s) ou 32 µs (1 Mbit/s) antes do fim da transmissão (L: Wifi.cpp:1219–1232)
[L]; o aparelho precisa receber o FCS para conferi-lo, então esta ficha usa `tf` = fim da transmissão [H]; divergência V9, medida no P4.

**Filtros** (aplicados em R3):

1. Endereço [G][L]: o endereço 1 do quadro, se individual (bit 0 do primeiro byte = 0), tem de ser igual a `W_MACADDR`; endereço de grupo passa. O
   GBATEK resume: DA = `W_MACADDR` sempre; DA de grupo com BSSID = `W_BSSID` sempre; DA de grupo com outro BSSID só com `W_RXFILTER.0`.
2. Quadro com o bit WEP (FC.14) e `W_WEP_CNT.15` = 0: recusado [G][L].
3. Por tipo, segundo o que o melonDS mediu no aparelho (L: Wifi.cpp:1286–1461) [L]; o GBATEK só diz que bit 0 aceita qualquer BSSID, bit 8 aceita
   quadros vazios, bit 10 "recebe beacons", bit 12 bagunça o anel, e que `W_RXFILTER2.0` ignora quadros de dados:

| Tipo do quadro | Onde está o BSSID | Recusado quando | Código no RXHDR |
| --- | --- | --- | --- |
| gestão, beacon (subtipo 8) | endereço 3 | BSSID diferente e `W_RXFILTER.0` = 0 | 1 |
| gestão, subtipos 0–5 e A–C (associação, sondagem, autenticação, desassociação, desautenticação) | endereço 3 | BSSID diferente e `W_RXFILTER` bits 9 e 10 = 0 | 0 |
| gestão, outros subtipos | endereço 3 | nunca | 0 |
| controle PS-Poll (subtipo A) | endereço 1 | BSSID diferente e `W_RXFILTER.11` = 0 | 5 |
| controle, outros (inclusive ACK, RTS, CTS) | — | sempre (não vão para o anel) | — |
| dados | sem DS: end. 3; ToDS: end. 1; FromDS: end. 2; os dois: nenhum | bit de `W_RXFILTER2` de índice (ToDS + 2·FromDS) ligado; BSSID diferente e `W_RXFILTER.11` = 0; FC.11 (retry) e `W_RXFILTER.0` = 0 | ver abaixo |

   Quadros de dados: endereço 3 = `03:09:BF:00:00:10` → REPLY (`F` se subtipo 5, senão `E`), com prioridade; senão endereço 1 = `03:09:BF:00:00:00` →
   CMD (`C`); endereço 1 = `03:09:BF:00:00:03` → ACK (`D`); senão `8`. Filtro por subtipo: 0 e 4 passam; 1 (dados + CF-Ack): ACK precisa do bit 7,
   REPLY passa, o resto precisa do bit 1; 2 (dados + CF-Poll): CMD passa, o resto precisa do bit 2; 3 precisa do bit 3; 5: REPLY vazia precisa do bit 8,
   o resto do bit 4; 6 precisa do bit 5; 7 precisa do bit 6; 8–F recusados. Os valores do HeartGold: `W_RXFILTER` = `0181` (bits 0, 7, 8) procurando e
   `0581` (mais o bit 10) conectado; `W_RXFILTER2` = `000B` (descarta dados sem DS, ToDS e os dois; aceita FromDS, que é o CMD e o ACK) [R]. Um pai
   precisaria aceitar ToDS para guardar as respostas: o GBATEK cita o firmware escrevendo também `0Dh` [G], provavelmente o valor do pai [H].
4. CMD repetido: um CMD com o mesmo controle de sequência do CMD anterior **não é guardado** (sem IRQ00), mas **é respondido** (L: Wifi.cpp:1393–1399,
   1463, 1487–1505) [L][H].

**Estatísticas** (`W_RXSTAT`, `W_RX_COUNT`, `W_RXSTAT_INC_IF`, IRQ02/IRQ04): o melonDS não as implementa ("TODO", L: Wifi.cpp:1261) [L]. A WM liga as
máscaras (`W_RXSTAT_INC_IE` = `0468`, `W_RXSTAT_OVF_IE` = `1FFF`) [R]. Prioridade C: contadores em 0, sem IRQ02/IRQ04, até um vetor ou o jogo mostrar
que faz falta (Q9).

### 3.f O ciclo multijogador (MP)

**Quem manda o quê** [G]: o pai monta um **CMD** e o dispara por `W_TXBUF_CMD`; cada filho associado responde **sozinho**, no seu intervalo, com a
**REPLY** que deixou preparada em `W_TXBUF_REPLY1`; o pai fecha com um **ACK do CMD** gerado pelo chip. Endereços fixos dos quadros MP [G]:
`03:09:BF:00:00:00` (CMD, pai → filhos), `03:09:BF:00:00:10` (REPLY, filho → pai, no endereço 3), `03:09:BF:00:00:03` (ACK, pai → filhos).

**O que o programa do pai prepara** [G] (fórmulas do GBATEK para 2 Mbit/s, "bytes" contando cabeçalho IEEE + corpo + FCS):

| Item | Valor |
| --- | --- |
| quadro CMD | FC = `0228h` (dados + CF-Poll, FromDS); endereço 1 = `03:09:BF:00:00:00`; corpo[0] (halfword) = tempo por filho `T` em µs (= `W_CMD_REPLYTIME`); corpo[2] = **bits dos filhos** (bit n = AID n); depois os dados |
| `W_CMD_REPLYTIME` | `T` = bytes da resposta × 4 + `D0h`..`D2h` |
| `W_CMD_TOTALTIME` e duração do cabeçalho IEEE | `EAh..F0h + (T + 0Ah) × filhos` (o chip não parece usar `W_CMD_TOTALTIME`; o melonDS não usa) |
| `W_CMD_COUNT` | `(388h + filhos × T + tempo do CMD + 32h) / 10`, com tempo do CMD = bytes × 4 + 60h |
| disparo | `W_TXBUF_CMD` = `8000h` + endereço, e `W_TXREQ_SET` bit 1 (o HeartGold escreve `000D` e `0002` em `W_TXREQ_SET`) |

**Máscara de filhos que o chip usa**: a halfword no corpo[2] do CMD (byte 26 do quadro IEEE), com o bit 0 ignorado; a do `TXHDR[02h]` **não** [G]
(L: Wifi.cpp:716, 790). `N` = número de bits ligados (1–15).

**Linha do tempo do pai** (`t0` = início do preâmbulo do CMD; `P` = preâmbulo; `tb` = µs por byte; `Lc` = bytes do CMD; `T` = `W_CMD_REPLYTIME`):

| Instante | Evento | Fonte |
| --- | --- | --- |
| antes de `t0` | `W_TXBUSY.1` = 1 ao escrever `W_TXBUF_CMD` (às vezes um pouco depois); conferência de tempo (abaixo) | [G], (L: Wifi.cpp:719–732) |
| `t0` | começa o preâmbulo; `W_RF_STATUS` = 3; o CMD vai ao ar (seção 4) | [G] |
| `t0 + P` | **IRQ07**; número de sequência inserido e + 1 | [G] |
| `tC = t0 + P + Lc·tb` | fim do CMD: com `W_TXSTATCNT.14`, `W_TXSTAT` = `0800` e **IRQ01**; `W_RF_STATUS` = 5, `W_RF_PINS` = `0084` | [G][L] |
| `tC + 16 + (10 + T)·k` | começa o preâmbulo da resposta do k-ésimo filho da máscara (k = 0, 1, ..., em ordem crescente de AID); o pai a recebe como um quadro comum (IRQ06 em `+P`, IRQ00 no fim; guardada no anel se os filtros deixarem) | [G] (janela), [L] (posição, Wifi.cpp:1060, 957–970) |
| `tA = tC + 16 + (10 + T)·N` | fim da janela de respostas; começa o preâmbulo do **ACK**; `W_RF_STATUS` 7 → 8; `W_RXTX_ADDR` = `0FC0` | [G][L] |
| `tA + P` | **IRQ07** (a segunda do ciclo) | [G] |
| `tE = tA + P + 32·tb` | fim do ACK: com `W_TXSTATCNT.13`, `W_TXSTAT` = `0B01` e **IRQ01**; no TXHDR do CMD: `00h` = `0001` se todos responderam, senão `0005`; `02h` = bits dos que faltaram; `04h` + 1 se todos responderam [L]; `W_TX_SEQNO` + 1; `W_CMD_STAT` + 1 para cada filho que faltou; `W_TXBUSY.1` = 0; `W_TXBUF_CMD.15` = 0; `W_RF_STATUS` = 1; **IRQ12** logo depois da IRQ01 | [G][L] (L: Wifi.cpp:1145–1183) |

A janela `16 + (10 + T)·N` é do GBATEK; o melonDS espera `112 + (10 + T)·N` até a IRQ07 do ACK, que é a mesma coisa com os 96 µs do preâmbulo curto
do ACK (L: Wifi.cpp:1067–1070); com preâmbulo longo o melonDS erra o ACK em 96 µs ("TODO", L: Wifi.cpp:1067) [L].

**Conferência de tempo e falha por tempo** [G]: o CMD só sai se couber em `W_CMD_COUNT`; senão o ciclo aborta e a IRQ12 sai "quando `W_CMD_COUNT` chega
a zero". O melonDS confere `restante > P + Lc·tb + 112 + (10 + T)·N + 32·tb + 100` µs; se não couber, espera o restante cair a **100 µs** e então falha:
`TXHDR[00h]` = `0005`, `W_TX_SEQNO` + 1, `W_TXBUF_CMD.15` = 0, IRQ12, sem nada no ar (L: Wifi.cpp:719–732, 1185–1199). Divergência V10 (zero ou 100 µs).

**Repetição**: o GBATEK diz que, faltando respostas e sobrando tempo, o CMD é **retransmitido** ("seem to repeat the entire process"); o melonDS
**desligou** a repetição porque "causa instabilidade" (L: Wifi.cpp:1165–1171). Divergência V11, das mais importantes: com repetição, um filho atrasado ganha
outra chance e o pai gasta mais ar; sem ela, o ciclo fecha com `0005` e a WM trata. **Para a F1, seguir o melonDS (sem repetição)** e escalar se a troca
desconectar por isso.

**O ACK do CMD** (gerado pelo chip do pai, 32 bytes IEEE) [G][L] (L: Wifi.cpp:896–943):

| Campo | Valor |
| --- | --- |
| taxa | a do CMD |
| FC | `0218h` (dados + CF-Ack, FromDS) |
| duração | 0 [L] |
| endereço 1 | `03:09:BF:00:00:03` (fixo no hardware [G]) |
| endereço 2 / 3 | `W_BSSID` / `W_MACADDR` [L] |
| sequência | `W_TX_SEQNO << 4`, uma acima da do CMD [G][L] |
| corpo[0] | o GBATEK diz "desconhecido/aleatório (por exemplo `0046h` ou `001Bh`)"; o melonDS põe o restante de `W_CMD_COUNT` em passos de 10 µs, arredondado para cima (V12) |
| corpo[2] | bits dos filhos que não responderam [G][L] |
| FCS | 4 bytes |

O melonDS usa os 12 bytes do TXHDR do ACK para mandar ao transporte um dado próprio de sincronismo ("runahead") (L: Wifi.cpp:925–939). Isso **não existe
no aparelho** e o nosso "ar" não leva nada parecido.

**O filho** (`W_AID_LOW` = n, 1–15, liga o modo filho [G]). Ao terminar de receber (R3, instante `tC` igual ao do pai) um quadro classificado como CMD
**com o bit 15 do RXHDR** (BSSID igual a `W_BSSID`) (L: Wifi.cpp:1487):

1. guarda o CMD no anel e liga a IRQ00 (salvo CMD repetido, 3.e); `W_RF_STATUS` = 5;
2. se o `REPLY2` antigo tinha o bit 15: marca o TXHDR dessa resposta antiga como feita (`00h` = `01h`; o GBATEK diz também `01h` = o `00h` antigo, "ou às
   vezes aleatório") [G][L];
3. `REPLY2` ← `REPLY1`; `REPLY1` ← 0 [G][L];
4. se o novo `REPLY2` tem o bit 15: `TXHDR[04h]` + 1 (até FFh), `TXHDR[05h]` = 0, número de sequência inserido e `W_TX_SEQNO` + 1 [G][L]. O melonDS
   descarta a resposta preparada e manda a vazia se a duração dela passar de `T` (L: Wifi.cpp:863–866) [L][H];
5. se o bit n está na máscara do CMD: o preâmbulo da resposta começa em `tC + 16 + (10 + T_cmd)·k`, onde `T_cmd` = corpo[0] **do CMD recebido** e k =
   quantos bits da máscara estão ligados entre os AID 1 e n−1 (L: Wifi.cpp:884–891) [G para "espera a sua vez", L para a conta]; em `+P`, **IRQ07**,
   `W_RF_STATUS` = 8; no fim, `W_RF_STATUS` = 1, e com `W_TXSTATCNT.12`, `W_TXSTAT` = `0401` e IRQ01 (o GBATEK: só se `REPLY2.15` = 1); se a resposta foi a
   vazia, `W_TX_SEQNO` + 1 aqui [G][L];
6. se o bit n **não** está na máscara: nada vai ao ar [H] e os passos 2 a 4 também não acontecem, isto é, a resposta preparada continua em `REPLY1` para o
   próximo ciclo que o chamar (L: Wifi.cpp:1492, `SendMPReply` só é chamada com o bit n ligado; corrigido em 30/12/2026: até então a ficha e o nosso chip
   gastavam a resposta, e numa repetição do ciclo só para outro filho ela sumia, o jogo ficava esperando o fim do envio e o líder o expulsava do grupo) (o melonDS manda ao transporte um aviso vazio só para o pai não esperar, L: Wifi.cpp:1496–1504;
   artefato do transporte dele);
7. depois recebe o ACK como quadro comum (código `D`, precisa de `W_RXFILTER.7`; o HeartGold liga esse bit) [L][R]. O GBATEK diz que o software da
   Nintendo precisa de pelo menos `100h` µs depois do ACK antes do próximo CMD.

**A resposta vazia automática** [G "reportedly"][L] (L: Wifi.cpp:802–833): sem `REPLY1` preparado a tempo, o chip manda 28 bytes IEEE: FC = `0158h`
(CF-Ack sem dados, ToDS), duração `00F0` (o melonDS marca "TODO"), endereço 1 = `W_BSSID`, endereço 2 = `W_MACADDR`, endereço 3 = `03:09:BF:00:00:10`,
sequência `W_TX_SEQNO << 4`, sem corpo, FCS. A resposta com dados é montada pelo programa (FC = `0118h`, dados + CF-Ack, ToDS, endereço 3 =
`03:09:BF:00:00:10`). A taxa da resposta: o melonDS usa sempre 2 Mbit/s (L: Wifi.cpp:844–847) [L]; o GBATEK não diz [H].

**AID e vários filhos** (exigência do plano, 4.10): o chip guarda o estado das respostas **por AID** (1–15; um vetor de 15 entradas é o natural, a
máscara já tem 15 bits), mesmo que só um filho exista agora. **Como o pai sabe quem respondeu**: o aparelho não documenta; o melonDS usa uma marca do
transporte (L: Wifi.cpp:1064; net/LocalMP.cpp:347–349). Recomendação desta ficha [H]: a resposta cujo início de recepção cai no intervalo k da janela
conta para o k-ésimo AID da máscara. É determinístico, não exige nada além do quadro no ar, e os intervalos não se sobrepõem enquanto a resposta couber
em `T`. Com um filho só, k = 0.

**Exemplo numérico** (2 Mbit/s, preâmbulo curto, CMD de 68 bytes, `T` = `0106h` = 262 µs (o valor do Download Play [G]), 1 filho, resposta de 40
bytes); ciclos do ARM9 a partir de `t0`:

| Evento | µs | ciclos do ARM9 |
| --- | --- | --- |
| início do preâmbulo do CMD | 0 | 0 |
| IRQ07 do pai; IRQ06 do filho | 96 | 6.435 |
| fim do CMD (`tC`): IRQ01 opcional do pai; IRQ00 do filho | 368 | 24.666 |
| início do preâmbulo da resposta | 384 | 25.739 |
| IRQ07 do filho; IRQ06 do pai | 480 | 32.173 |
| fim da resposta: IRQ00 do pai; IRQ01 opcional do filho | 640 | 42.898 |
| fim da janela (`tA`): início do preâmbulo do ACK | 656 | 43.970 |
| IRQ07 do ACK no pai; IRQ06 no filho | 752 | 50.405 |
| fim do ACK (`tE`): IRQ01 opcional e IRQ12 no pai; IRQ00 no filho | 880 | 58.985 |

### 3.g Beacon e varredura

**O pai** [G]: põe o quadro de beacon na RAM (TXHDR com taxa `14h`; gestão FC = `0080h`; endereço 1 = `FF:FF:FF:FF:FF:FF`; endereços 2 e 3 = o próprio MAC,
que é o BSSID; corpo: carimbo (8), intervalo (2), capacidade `0021h`, taxas (tag 01h: `82h`, `84h`), canal (tag 03h), TIM (tag 05h) e a extensão da
Nintendo (tag DDh)), escreve `W_TXBUF_BEACON` = `8000h` + endereço, `W_BEACONINT` (sorteado em `0CEh`..`0DEh` ms, pelo GBATEK), `W_US_COUNTCNT` = 1,
`W_US_COMPARECNT` = 1 e `W_PRE_BEACON`. A cada IRQ14 o beacon começa "logo depois" (`W_RF_STATUS` 2 → 3); a ordem é IRQ15 → IRQ14 → IRQ07 → IRQ01 (só
com `W_TXSTATCNT.15`) → IRQ13 [G]. No fim: `TXHDR[00h]` = `0001`, `W_TXBUSY.4` = 0. Beacon é para grupo e nunca dá erro. No ar, o carimbo sai com o
`W_US_COUNT` do pai no instante da transmissão [G][L] (L: Wifi.cpp:673–675; o melonDS toma o valor no fim do preâmbulo). No tratamento da IRQ14, o
programa soma ao `W_POST_BEACON` o "stepping" da tag DDh (normalmente `000Ah`); a IRQ13 marca o fim do período em que os filhos podem pedir associação.
No melonDS, ligar `W_TXBUF_BEACON.15` também liga o "modo pai" do transporte dele (L: Wifi.cpp:2421–2423); artefato.

**Extensão da Nintendo (tag DDh)** [G], para o implementador reconhecer nos logs: `00h` OUI `00 09 BF 00`; `04h` stepping do `W_POST_BEACON`;
`06h` sincronismo do vídeo `(VCOUNT·7Fh − W_US_COUNT·2) / 80h` (3.j); `08h` ID fixo `00400001h`; `0Ch` ID do jogo; `10h` código de sessão aleatório;
`12h` bytes a partir de 18h; `13h` tipo (1 = vários cartuchos); `14h` tamanho dos dados do CMD; `16h` tamanho dos dados da REPLY; `18h` dados do jogo.

**O filho** [G]: a varredura é **software**: escolhe o canal (escritas no rádio, 3.h), liga `W_RXFILTER.0` (aceita beacon de qualquer BSSID), espera,
lê os beacons guardados (código 1 no RXHDR) e passa ao canal seguinte. Para entrar: autenticação (pedido e resposta), associação (o pedido leva um SSID
derivado da tag DDh; a resposta traz o AID), tudo por quadros de gestão em LOC, durante o período depois do beacon; depois o filho escreve `W_BSSID`,
`W_AID_FULL`, `W_AID_LOW` e muda o filtro (`0581`). O chip só filtra; não há máquina de associação no hardware.

**Sincronização pelo beacon** [L] (L: Wifi.cpp:1506–1520): ao aceitar um beacon cujo BSSID é igual a `W_BSSID` (RXHDR bit 15 e código 1), o chip
copia o carimbo do beacon para `W_US_COUNT`, somado ao tempo de ar decorrido (o melonDS soma o tempo dos dados menos 76 µs e marca "CHECKME"). É o
sincronismo de relógio padrão do 802.11; o GBATEK não fala dele [H]. Recomendação: `W_US_COUNT` := carimbo + (fim da recepção − instante em que o
emissor tomou o carimbo, isto é, o seu IRQ07), em µs. Importa para o filho acordar junto com os beacons do pai (IRQ15/IRQ14 alinhadas) e para o
sincronismo de vídeo (3.j).

### 3.h Canal, taxa e tempo de ar

**Como o canal é programado** [G] ("Wifi Change Channels Procedure"), no tipo 3 (DS Lite, que é o do nosso firmware): o programa lê do firmware
`num_iniciais = [042h]`; em `0CEh + num_iniciais` está a quantidade de índices da BB por canal e, a partir de `[043h]`, a de índices do rádio; cada
grupo tem 1 byte de índice e 14 bytes de dado (um por canal); para o canal `c`, escreve `BB[índice] = dado[c]` e `RF[índice] = dado[c]`. No tipo 2,
são dois valores de 24 bits do rádio por canal (`RF[5]`, `RF[6]`) e o ganho em `BB[1Eh]`. O chip não tem um "registrador de canal": o canal é
**o que está programado no rádio**.

**O problema do nosso firmware** [R]: `fw_init` (cart.c) põe `[040h]` = 3, `[042h]` = `28h` (o GBATEK diz "normalmente `29h`"), `[043h]` = 2 e
**zera todas as tabelas**. Seguindo a receita do GBATEK com esses bytes, a WM lê a quantidade de índices da BB em `0F6h` (= 0) e grava, para qualquer
canal, `RF[0]` = 0 duas vezes. Isto é, **todo canal programa o rádio do mesmo jeito**: um chip que deduz o canal pelo rádio não consegue distinguir.

**O que o implementador faz**:

1. **F1.4, firmware**: refazer o bloco do tipo 3 conforme o leiaute do GBATEK: `[042h]` = `29h` (41 valores iniciais do rádio em `0CEh`..`0F6h`),
   `[0F7h]` = 2 índices da BB, cada um com 14 dados, `[043h]` = 2 índices do rádio com 14 dados cada, o resto do bloco `FFh`, `[162h]` entre `19h` e
   `1Ch`, e o CRC-16 refeito. Os valores são **nossos**, sintéticos, distintos por canal (por exemplo, índice do rádio A com dado `base + c`, índice B com
   outro padrão); nada copiado de emulador (a WM só copia os bytes para o rádio). Risco R5 do plano (pode mudar o que o jogo faz sem par): conferir as
   capturas e a cena de iniciar o Wi-Fi.
2. **Dedução**: o chip lê do firmware os dois índices do rádio por canal e as 14 duplas; toda gravação (comando 5) num desses dois índices refaz a busca:
   a dupla atual igual à do canal c → canal c; nenhuma igual → **canal 0, desconhecido**. É a inversa natural da receita do GBATEK e é o que o melonDS faz
   (L: Wifi.cpp:153–182, 1944–1964, 2000–2001).
3. **Canal desconhecido**: a máquina de transmissão local anda normalmente (fases, IRQ07, IRQ01, `W_TXSTAT`, tempos), mas **nada vai ao ar**; e nada é
   recebido (L: Wifi.cpp:651, 814, 906, 1613–1617). No aparelho o rádio transmitiria numa frequência qualquer [H]; seguir o oráculo.
4. **Sem a F1.4** (só como recurso de teste): com as tabelas zeradas a busca acha sempre o canal 1 (a primeira dupla `0,0` bate); os dois lados ficam
   "no canal 1" o tempo todo e a varredura acha o pai em todos os canais. Não usar no produto.
5. Canais habilitados: `[03Ch]` = `3FFEh` (1 a 13) [R]; a Nintendo usa 1, 7 e 13 nos beacons [G].

**Taxa, preâmbulo e tempo de ar** [G] ("W_PREAMBLE"): a parte portadora + SFD + PLCP dura **192 µs** (longo) ou **96 µs** (curto); o curto só vale a
2 Mbit/s e com `W_PREAMBLE.2` = 1; a 1 Mbit/s é sempre longo. Os dados levam **8 µs por byte** a 1 Mbit/s e **4 µs** a 2 Mbit/s. O preâmbulo sai entre a
IRQ14 (ou o início) e a IRQ07.

```
duração no ar (µs) = P + L · tb
  P  = 96 se (taxa = 2 Mbit/s e W_PREAMBLE.2 = 1), senão 192
  tb = 4 a 2 Mbit/s (TXHDR[08h] = 14h), 8 nos outros casos
  L  = TXHDR[0Ah] AND 3FFFh  (cabeçalho IEEE + corpo + FCS)
```

`W_PREAMBLE` vale como estava no **início** do quadro (L: Wifi.cpp:570–575, 697). Exemplos:

| Quadro | L (bytes) | 2 Mbit/s curto | 2 Mbit/s longo | 1 Mbit/s |
| --- | --- | --- | --- | --- |
| resposta MP vazia | 28 | 208 µs | 304 µs | 416 µs |
| ACK do CMD | 32 | 224 µs | 320 µs | 448 µs |
| CMD de 68 bytes (ilustrativo, plano 3.4) | 68 | 368 µs | 464 µs | 736 µs |
| beacon do Download Play (tag DDh de 18h + 70h bytes) | 192 | 864 µs | 960 µs | 1.728 µs |

O HeartGold liga o preâmbulo curto (`W_PREAMBLE` = `0007`) [R], então o evento mais curto do ar é mesmo 96 µs (plano 3.4). O `W_CONFIG_140h` muda com
a taxa e o preâmbulo pela fórmula do GBATEK (`firmware[058h] + 0202h`, `− 6161h` a 2 Mbit/s, `− 6060h` mais com o curto); com o nosso firmware zerado
o HeartGold escreve `A0A1` [R]. O chip só guarda.

### 3.i Banda base e rádio na inicialização

O chip precisa: aceitar as transferências da BB (`W_BB_CNT` com direção 5 grava `W_BB_WRITE` no índice, salvo os fixos; direção 6 copia o índice para
`W_BB_READ`); devolver os fixos da tabela 2.4; aceitar as do rádio tipo 3 (comando 5 grava, 6 lê); `W_BB_BUSY` e `W_RF_BUSY` em 0 (o GBATEK diz que o
ocupado da BB "não liga logo"; o melonDS devolve sempre 0, L: Wifi.cpp:2052–2055). O GBATEK diz que as portas da BB exigem `W_BB_POWER` = 0 e
`W_POWER_US.0` = 0; nem o melonDS nem o nosso código conferem [L][R]: manter assim até um vetor mostrar diferença.

**O que a WM faz** (log do HeartGold [R], na ordem; tempos em ciclos do ARM9):

1. `W_TXREQ_SET` = `0008` (antes de tudo);
2. **teste de registradores** com `W_MODE_WEP` = `3F`, `1A`, `25`, `34` (seção 5.2);
3. `W_POWER_US` = 0; **8,03 ms** depois (538.052 ciclos), `W_BB_POWER` = 0 (o GBATEK diz "delay 8 ms");
4. os 16 registradores de configuração a partir de `firmware[044h..063h]` (com o nosso firmware, todos 0), `W_RF_CNT` = `0018` e a carga do rádio:
   `28h` gravações tipo 3 (`W_RF_DATA1` = índice·256 + dado, `W_RF_DATA2` = 5), cada uma seguida de uma leitura de `W_RF_BUSY`;
5. o bloco "Init the MAC system" do GBATEK, quase igual (`W_MODE_RST` = 0, `W_TXSTATCNT` = 0, 00A = 0, `W_IE` = 0, `W_IF` = `FFFF`, 254 = 0,
   `W_TXBUF_RESET` = `FFFF`, `W_TXBUF_BEACON` = 0, `W_LISTENINT` = 1, `W_LISTENCOUNT` = 0, `W_AID_FULL` = 0, `W_AID_LOW` = 0, `W_US_COUNTCNT` = 0,
   `W_US_COMPARECNT` = 0, `W_CMD_COUNTCNT` = 1, 0EC = `3F03`, 1A2 = 1, 1A0 = 0, `W_PRE_BEACON` = `0800`, `W_PREAMBLE` = 1, 0D4 = 3, 0D8 = 4,
   `W_RX_LEN_CROP` = `0602`, `W_TXBUF_GAPDISP` = 0) e `W_CONFIG_130h` = `0146`;
6. de novo os 16 registradores do firmware e a carga do rádio;
7. **9,2 ms** depois (614.126 ciclos), a **BB**: para cada índice `00h`..`68h`, `W_BB_WRITE` e `W_BB_CNT` = `5000h` + índice, com padrões `FF`, `00`,
   `55`, `AA`, `FE`, `FD`, ... e leituras de volta (`W_BB_CNT` = `6000h` + índice, `W_BB_READ`); `W_BB_BUSY` lido depois de cada transferência
   (2.253 vezes). É um teste de leitura e escrita da BB, seguido da carga dos valores do firmware;
8. depois (fora das 3.000 primeiras escritas do log), 60 ciclos de ligar e desligar o transceptor com o anel, os filtros, as interrupções, a espera em
   `W_RF_PINS` e a leitura de `W_RF_STATUS` (5.3).

### 3.j `VCOUNT`

[G] ("DISPSTAT/VCOUNT"): `VCOUNT` (`0x04000006`, nos dois processadores) **aceita escrita** para sincronizar consoles ligados; para dar certo, escrever
valores novos só entre 202 e 212, e só enquanto o valor antigo estiver entre 202 e 212. O valor novo passa a valer no começo da linha seguinte (o melonDS
aplica assim; plano 3.3) [L]. A WM usa o campo "LCD Video Sync" do beacon (`(VCOUNT·7Fh − W_US_COUNT·2) / 80h`, em unidades de 15,625 Hz) para o filho
alinhar a sua linha à do pai [G]; logo, depende de `W_US_COUNT` sincronizado pelo beacon (3.g). No inventário sem par, **nenhuma escrita** em `VCOUNT`
[R]; o nosso `mem.c` hoje ignora a escrita [R] (mem.c:202). Efeito no motor: o quadro de vídeo fica mais curto ou mais longo e a agenda (`EV_LINE`,
`EV_HBLANK`) tem de seguir o novo número da linha. A medida P9 fixa a ordem dos efeitos no começo da linha.

## 4. A fronteira com o "ar"

O chip (`wifi.c`, `wifi_mac.c`) não conhece o link. Ele conversa com o "ar" (`wifi_ar.c`) por **um evento de saída** e **um evento de entrada**. Tudo
o que o chip faz com o tempo é decidido por ele mesmo, a partir desses dois eventos; o ar só transporta e entrega.

### 4.1 Evento de saída: "quadro transmitido"

O chip o emite no instante `t0` em que o preâmbulo começa (fase F1 de 3.d), para todo quadro que vai ao ar: LOC1–3, BEACON, CMD, REPLY (com dados ou a
vazia) e o ACK do CMD.

| Campo | Conteúdo |
| --- | --- |
| `t0` | instante do início do preâmbulo, em ciclos do ARM9 (tempo do motor). Para uma transmissão disparada por escrita do ARM7, o tempo do ARM7 nesse acesso mais o atraso RX→TX (3.d); para uma automática (beacon, REPLY, ACK), o instante do evento do chip |
| canal | 1–14. Canal 0 (desconhecido) **não gera o evento** (3.h) |
| taxa | 1 ou 2 Mbit/s (`TXHDR[08h]`) |
| preâmbulo | 96 ou 192 µs (3.h) |
| duração no ar | `P + L·tb`, em µs e convertida em ciclos a partir de `t0` (seção 1) |
| tipo | comum, beacon, CMD, REPLY, ACK. **Só informativo** (logs e testes): o receptor classifica pelo próprio quadro, como o aparelho |
| bytes | o quadro IEEE inteiro como sai no ar: cabeçalho + corpo + FCS (`L` bytes), já com o número de sequência e, no beacon, o carimbo; **sem** o TXHDR de 12 bytes |

É o `WIFI_TX{t0, a = canal, taxa e preâmbulo, b = duração no ar, c = L}` + bytes da seção 4.3 do plano. Os bytes são tirados da RAM em `t0`, com as
substituições que o chip faz em `t0 + P`; o caso de o programa reescrever a RAM do quadro durante o preâmbulo não é tratado [H] (aproximação).

### 4.2 Evento de entrada: "recepção"

O ar entrega ao chip receptor o mesmo registro (`t0`, canal, taxa, preâmbulo, duração, bytes). O chip agenda:

1. **Início da recepção** em `tr = t0 + P`. Como `P` ≥ 96 µs ≥ 2W, `tr` está sempre no futuro do receptor quando a mensagem chega (lockstep, plano 4.4).
   **Em `tr`** o chip decide se ouve, olhando o **próprio estado naquele instante** (condições de R1 em 3.e: relógio, transceptor ligado e ocioso,
   `W_RXCNT.15`, anel válido, mesmo canal). Não ouviu: o quadro some para ele, sem rastro. Ouviu: IRQ06 e o resto de R1.
2. **Fim da recepção** em `tf = t0 + duração` (R3 em 3.e): filtros, RXHDR, WRCSR, IRQ00 e as consequências (resposta MP, sincronismo pelo beacon).

**Meio-duplex e colisão** (aproximação, plano 4.2): (a) quem está transmitindo em `tr` não ouve; (b) quem já está recebendo um quadro em `tr` não ouve o
segundo (o primeiro ganha); (c) uma transmissão pedida durante uma recepção espera o fim dela (3.d); (d) não há perda, ruído nem interferência entre
canais. (e) **Acesso ao meio dos quadros de LOC** (acrescentado em 7/12/2026, `wifi_mac.c`, `meio_ocupado_ate`; o rádio de verdade sente a portadora
poucos µs depois de um quadro começar e respeita o NAV): para um quadro de LOC (autenticação, associação e os outros quadros que o software manda pelas
posições LOC1 a LOC3), o meio está ocupado por um quadro de outro aparelho no mesmo canal de `t0 + 4 µs` até o fim dele, por um quadro que o chip não ouviu
até o fim dele, e pelo NAV do **CMD** (a duração do cabeçalho, que cobre as respostas e o ACK). A duração dos outros quadros não conta: o chip de verdade a
reescreve ao transmitir (o ajuste automático que `W_TX_HDR_CNT.0` desliga) e o nosso manda o que está na RAM (as respostas do Black 2 e do White 2 saem com
`5A5Ah`). Ocupado, o quadro espera o fim, um DIFS (50 µs) e um recuo de 0 a 15 intervalos de 20 µs (gerador semeado pelo MAC). O **beacon e o CMD saem na
hora**, como antes (adiar o beacon atrasava a sincronia da arena do "Battles for four" da geração 5); a resposta MP e o ACK do CMD têm hora marcada.
**Determinismo:** com link, a decisão de um quadro de LOC pedido em `t` é tomada no evento de `t` (depois da fatia) e só quando todos os quadros com
`t0 <= t - 4 µs` já chegaram (o tempo publicado de cada outra janela passou disso; com o grupo ainda se formando, não espera); senão o laço espera as
outras janelas e despacha o evento na volta, antes de rodar as CPUs (`sys.c`, `dispatch_due`). Achado com o Xtransceiver de 4 (N2): o pedido de
autenticação de quem atendia saía no preâmbulo do CMD do pai e se perdia. Continua sem ACK e sem repetição (V5): dois aparelhos que começam a menos de
4 µs um do outro colidem, e o perdedor não tenta de novo. Com mais de um quadro com o mesmo `tr`, a ordem é a da chegada no ar, e o ar tem de entregá-los numa ordem fixa (por exemplo, por `t0` e depois
pelo número do par) para as duas máquinas decidirem igual.

**O pai do MP** recebe as respostas pelo mesmo caminho: o quadro do filho chega com `t0` = início do preâmbulo da resposta; o pai o ouve se `tr` cair
dentro da janela de respostas (3.f) e conta o AID pelo intervalo em que `tr` caiu. A recepção de uma REPLY fora de qualquer janela segue os filtros
comuns (o melonDS acha que o aparelho não recebe REPLY fora da janela, "TODO", L: Wifi.cpp:1379–1382) [H].

### 4.3 Os três modos do ar

| Modo | Saída | Entrada |
| --- | --- | --- |
| sem par (produto, sozinho) | o evento é registrado (se `POKE_WIFI_LOG`) e descartado: "como um aparelho sozinho na sala" | nenhuma |
| teste (F1, `wifi_ar.c` no modo de roteiro) | o evento é gravado num arquivo (instante em µs do contador e em ciclos, canal, taxa, preâmbulo, duração, tipo, bytes) | quadros lidos de um roteiro (instante `t0`, canal, taxa, preâmbulo, bytes) e entregues como no item 4.2; "loopback" é só um roteiro que reinjeta o que saiu, nunca automático: um aparelho não ouve o próprio quadro |
| com par (F2) | o evento vira `WIFI_TX` no `dslink` | `WIFI_TX` recebido vira o evento de entrada |

O chip funciona igual nos três: a diferença está só no ar. Queda do par: recepções agendadas e ainda não começadas são descartadas; a que está em
curso termina como recusada (sem IRQ00) [H]; o chip segue sozinho.

### 4.4 Diferenças em relação ao oráculo (para montar os vetores)

O executor do melonDS conversa pelas funções `Platform::MP_*` (`MP_SendPacket`, `MP_SendCmd`, `MP_SendReply`, `MP_SendAck`, `MP_RecvPacket`,
`MP_RecvHostPacket`, `MP_RecvReplies`, `MP_Begin`, `MP_End`) [L] (L: Platform.h:297–307). O construtor do oráculo precisa saber, sem abrir o
`Wifi.cpp`, que:

- o pacote é **TXHDR de 12 bytes + quadro IEEE**, com o **canal no byte 9** do TXHDR e o carimbo em µs do relógio interno do melonDS (que anda desde
  que o chip ligou, sem relação com `W_US_COUNT`) (L: Wifi.cpp:646–676);
- o quadro sai para o transporte no **fim** do preâmbulo, não no início (L: Wifi.cpp:1005–1008); o `t0` do nosso evento é o carimbo menos `P`;
- a REPLY sai para o transporte já no **fim da recepção do CMD**, com o carimbo desse instante, e não no instante do seu intervalo (L: Wifi.cpp:1487–1495,
  835–894); o executor tem de reconstruir o `t0` da resposta pela fórmula de 3.f;
- sem o modo MP, o melonDS só procura quadro novo **a cada 512 µs** de ociosidade (L: Wifi.cpp:1854–1863), e inicia a recepção na hora em que o acha,
  ignorando o carimbo; um quadro injetado pelo roteiro começa a ser recebido **até 512 µs depois** do instante pedido. Os vetores de recepção do P4 têm
  de ser comparados pela ordem e pelo conteúdo, e os instantes, com essa folga (ou o roteiro injeta logo depois de um fim de transmissão, quando o
  contador dele volta a 0);
- quadros MP (CMD, REPLY) que chegam fora do "modo MP" do melonDS são ignorados por ele (L: Wifi.cpp:1620–1629); o modo MP liga ao escrever
  `W_TXBUF_BEACON.15` (pai) ou ao receber uma resposta de associação com AID (filho) (L: Wifi.cpp:1668–1686, 2421–2423). Os programas P6 e P7 têm de
  passar por isso no oráculo.

## 5. O que a biblioteca sem fio do jogo (WM) confere de verdade

Base: o log do HeartGold sem par (F0.5) [R], o GBATEK [G] e o que o melonDS faz para o jogo funcionar [L]. Os outros oito jogos não foram registrados;
a WM é a mesma biblioteca do NitroSDK, mas versões diferentes podem testar coisas diferentes [H].

### 5.1 Ao iniciar (o que o HeartGold já faz sem par)

1. lê `W_ID` uma vez [R]; o firmware tem de ter o bloco do Wi-Fi com CRC-16 certo, senão a WM se declara em erro (já tratado em `cart.c`) [R];
2. **teste de registradores** (5.2): falhar aqui é o "erro de comunicação" ao iniciar o Wi-Fi [H forte; é o que o `wifi.c` atual resolveu];
3. liga o relógio do chip, espera ~8 ms, liga a BB; carrega os 16 registradores de configuração e o rádio, conferindo `W_RF_BUSY` depois de cada
   gravação; bloco de inicialização do MAC; repete; **testa a BB** (3.i, passo 7), conferindo `W_BB_BUSY` a cada transferência e `W_BB_READ` contra o
   que escreveu;
4. em cada um dos **60 ciclos** de ligar e desligar o transceptor (busca sem par): lê `W_IE`, `W_POWER_TX`, `W_POWERSTATE`, `W_POWERFORCE`,
   `W_RXFILTER`, `W_RXSTAT_INC_IE` e `W_RF_STATUS` uma vez cada; escreve `W_POWERSTATE` = `0002`; usa `W_POWERFORCE` = `8001`/`0000`; monta o anel
   (`4BFC`–`5F60`, cursores em `05FE`, GAP `5F5E`); `W_RXFILTER` `0181`/`0581`; `W_RXFILTER2` = `000B`; `W_IE` = `E0BF`/`E0FF`; `W_US_COUNTCNT` e
   `W_US_COMPARECNT`; `W_TXREQ_RESET` e `W_TXBUF_RESET` = `FFFF`; escreve `FFFF` nas portas 24C e 24E; e **espera em `W_RF_PINS`** (5.3) [R].
5. não chama SWI de Wi-Fi; usa `WaitByLoop` (SWI 03h) e `Halt` (06h) no ARM7 [R]. Nenhuma escrita em `VCOUNT` [R].

### 5.2 O teste de registradores ("os padrões 5A5A e A5A5")

O plano chamou de "calibração" as escritas `5A5A`/`A5A5` em `0x120`–`0x150`. **O log mostra que é um teste de leitura e escrita** de 27 registradores
[R]: a WM escreve em todos, em ordem, `FFFF`, depois `5A5A`, depois `A5A5`, depois uma sequência que começa em `1234h` e soma `1234h` a cada registrador
(`1234`, `2468`, `369C`, ...), **sempre já mascarada** pelos bits que ela acredita graváveis; lê cada um de volta (5 leituras por registrador no total) e
no fim escreve 0 em todos. Entre as rodadas, `W_MODE_WEP` recebe o mesmo padrão (é o primeiro da lista). O relógio do chip está parado durante o teste
(`W_POWER_US` ainda 1).

| Registrador | Máscara da WM | Máscara do GBATEK |
| --- | --- | --- |
| `W_MODE_WEP` (006) | `003F` | `007F` |
| `W_MACADDR_0..2` (018–01C), `W_BSSID_0..2` (020–024) | `FFFF` | `FFFF` |
| `W_AID_FULL` (02A) | `07FF` | `07FF` |
| `W_RXBUF_BEGIN`, `W_RXBUF_END` (050, 052) | `FFFF` | `FFFF` |
| `W_RXBUF_WR_ADDR` (056) | `0FFE` | `0FFF` |
| `W_RXBUF_RD_ADDR` (058) | `1FFE` | `1FFE` |
| `W_RXBUF_READCSR` (05A) | `0FFE` | `0FFF` |
| `W_RXBUF_COUNT` (05C) | `0FFF` | `0FFF` |
| `W_RXBUF_GAP` (062) | `1FFE` | `1FFE` |
| `W_RXBUF_GAPDISP` (064) | `0FFF` | `0FFF` |
| `W_TXBUF_WR_ADDR` (068) | `1FFE` | `1FFE` |
| `W_TXBUF_COUNT` (06C) | `0FFF` | `0FFF` |
| `W_TXBUF_GAP` (074) | `1FFE` | `1FFE` |
| `W_CONFIG_122h`, `124h`, `128h` | `FFFF` | `FFFF` |
| `W_CONFIG_130h` | `0FFF` | `0FFF` |
| `W_CONFIG_132h` | `8FFF` | `8FFF` |
| `W_POST_BEACON` (134) | `FFFF` | `FFFF` |
| `W_CONFIG_140h`, `142h` | `FFFF` | `FFFF` |

**O que o chip tem de fazer para passar**: devolver exatamente o valor escrito (os bits fora da máscara da WM vêm 0 na escrita), e não mudar nenhum
desses registradores sozinho entre a escrita e a leitura. Qualquer máscara do chip que **contenha** a da WM passa; uma mais estreita falha. O `MASKED[]`
do `wifi.c` atual tem exatamente estes 27, com as máscaras da WM [R].

### 5.3 A espera em `0x19C` (`W_RF_PINS`)

`0x19C` é `W_RF_PINS`, o "estado dos sinais de controle do rádio" [G]: bit 0 recepção ocupada, bit 1 fase de dados, bit 2 "parece sempre 1", bit 6
TX.ON, bit 7 RX.ON; valor ao ligar `0004`. O nosso `wifi.c` nunca escreve esse registrador, então a leitura devolve **0** [R], valor que o aparelho
nunca mostra (o bit 2 seria 1).

**O que os números dizem**: 240.000 leituras em 60 ciclos de ligar o transceptor = **4.000 por ciclo, exatas** [R]. Isso tem a cara de um laço com
limite fixo de voltas que nunca acha o que procura e sai pelo limite. Se a WM esperasse um bit **ir a 0**, o nosso 0 a satisfaria na primeira leitura;
então ela espera um bit **ir a 1** (ou um valor exato) [H]. Candidatos, pela tabela de 3.a: RX.ON (bit 7: `0084`, o estado de recepção ociosa que vem
depois de ligar o transceptor), ou o bit 2 (sempre 1 no aparelho).

**O que o chip deve devolver para a espera terminar** [H, a confirmar por P12]: `W_RF_PINS` tirado da máquina de estados de 3.a, com o bit 2 sempre 1;
depois de `W_POWERSTATE` = `0002` e do tempo de ligar, `0084`. Se Q2 mostrar que a WM não usa o modo 3, o pedido de ligar tem de valer pela regra do
GBATEK (V16), senão o transceptor nunca liga e a espera continua estourando.

**Como confirmar** (nesta ordem): (1) P12b, que lê o laço no código do próprio jogo e acaba com a dúvida sem tocar no melonDS; (2) P12a e P2b no
oráculo, para os valores e instantes; (3) com o chip novo, o número de leituras de `0x19C` por ciclo tem de cair de 4.000 para poucas, **sem mudar** as
capturas nem a cena de iniciar o Wi-Fi (se o tempo de inicialização mudar e alguma captura mudar, a imagem nova vai ao Opus, como a regressão do plano
manda).

### 5.4 Na associação e no MP (não registrado ainda; do GBATEK)

- O software da Nintendo **confere** o `TXHDR[04h]` da resposta MP (incrementado pelo chip a cada envio) e o `TXHDR[02h]` do CMD depois do ACK (bits
  dos filhos que faltaram) [G].
- A rotina da IRQ14 do pai confere `W_CMD_COUNT` ≤ `0Ah` e soma o stepping ao `W_POST_BEACON` [G].
- O filho precisa de ≥ `100h` µs entre o ACK e o próximo CMD; prepara a próxima resposta em `REPLY1` logo depois de receber o CMD ("em algumas centenas
  de ciclos") [G].
- A IRQ12 marca o fim do ciclo MP no pai; as duas IRQ07 por ciclo (CMD e ACK) são esperadas [G].
- Autenticação e associação só no período depois do beacon (até a IRQ13 do pai) [G]. O melonDS **estica** esse período em 10 ms quando recebe
  autenticação ou associação, para compensar o atraso do transporte dele (L: Wifi.cpp:1657–1666): artefato, **não copiar**; no nosso lockstep o quadro
  chega no instante certo.
- Os valores de `W_RXFILTER` (`0181` procurando, `0581` conectado) e `W_RXFILTER2` (`000B` no filho) já aparecem no log [R].

## 6. Catálogo de programas sintéticos de teste

Programas de ARM7 (montados com `cpu/ds/dsasm.py`; o ARM9 fica ocioso), rodados no executor de uma instância do melonDS (`wifi1_mel.cpp`, F0.2) e no
nosso (`wifi1_ours.c`), e, a partir da F1.2, também como testes de unidade no `engine_test.c` com os vetores medidos. A numeração segue a do plano
(F1.1: P1 a P9; F2.5: P10 e P11) com subprogramas; P12 é novo. Cada programa grava os resultados numa região fixa da memória principal (lida pela
`--dump`, F0.11, ou pelo executor) e registra as interrupções do Wi-Fi com o `W_US_COUNT` e o tempo do ARM7 no momento da entrada.

**Regras comuns para o oráculo.** Firmware do **mesmo tipo** que o nosso (tipo 3, DS Lite, ID `C340`) e, a partir da F1.4, com a mesma tabela de canais
sintética; MAC fixo por instância. Antes de cada programa, uma linha de base de duas rodadas iguais (critério do executor, plano 5.2). Os instantes do
oráculo têm granularidade de 8 µs e, na recepção fora do MP, até 512 µs de atraso (4.4). "Medir" abaixo é a lista das grandezas; **nenhum valor foi
medido**.

### P1. Identificação, valores ao ligar, máscaras e efeitos das escritas (prioridade A)

- **P1a valores ao ligar.** Liga `POWCNT2.1` e lê todos os deslocamentos `000`–`2FE` (e alguns de `300`–`FFE`) sem escrever nada. *Medir*: o valor
  de cada um; repetir com `W_POWER_US` = 0 e depois de `W_MODE_RST` = 1.
- **P1b máscaras.** Para cada registrador da tabela 2.2 que não é só leitura nem tem efeito colateral: escreve `FFFF`, lê; `0000`, lê; `5A5A`, lê;
  `A5A5`, lê; restaura. Inclui os 27 do teste da WM (5.2) com os mesmos padrões e a mesma ordem da WM. *Medir*: cada valor lido (máscara real de leitura e
  escrita).
- **P1c efeitos das escritas.** `W_IF` (escrever 1 limpa; `W_IF_SET` liga, menos o bit 10), `W_TXREQ_SET`/`RESET` contra `W_TXREQ_READ`,
  `W_TXBUF_RESET` contra o bit 15 de LOC1–3, CMD, REPLY1, REPLY2, `W_RXCNT` bits 0 e 7, `W_PREAMBLE` com `0007` (lê `0003`?), `W_TXBUF_CMD.15` com
  `W_CMD_COUNT` = 0 e ≠ 0, `W_AID_LOW`/`W_AID_FULL` com `FFFF`. *Medir*: os valores lidos depois de cada escrita.
- **P1d portas de dados.** Escreve 8 meias-palavras por `W_TXBUF_WR_DATA` com `W_TXBUF_GAP` e `GAPDISP` ligados e `W_TXBUF_COUNT` = 5; lê por
  `W_RXBUF_RD_DATA` com volta de END para BEGIN, o salto do GAP e `W_RXBUF_COUNT` = 3; lê o espelho `1060`. *Medir*: a RAM resultante,
  `W_TXBUF_WR_ADDR`, `W_RXBUF_RD_ADDR`, os dois `GAPDISP` depois de usados (o Lite zera?), os contadores, os instantes das IRQ08 e IRQ09.
- **P1e reinícios.** Escreve valores conhecidos nas duas listas de 3.a, depois `W_MODE_RST` com o bit 13 e depois com o bit 14. *Medir*: o que mudou.
- **P1f janela e larguras.** Leitura de registradores por `0x04800000`, `0x04801000`, `0x04806000`, `0x04807000`, `0x0480C000`; leitura de `2000`–`3FFF`
  depois de ler a RAM; leitura de portas não usadas; escrita de **8 bits** (`STRB`) num registrador e na RAM; escrita de 32 bits. *Medir*: os valores
  (decide V1 e V20).
- **P1g `W_RANDOM`.** 32 leituras com intervalos conhecidos de ciclos (laço de NOPs de tamanhos diferentes). *Medir*: a sequência (decide V3).
- **P1h banda base e rádio.** Com `W_POWER_US` = 0 e `W_BB_POWER` = 0: para cada índice da BB `00h`–`FFh`, grava `FF`, lê; `00`, lê; `55`, lê; `AA`,
  lê (como a WM, 3.i); lê `W_BB_BUSY` logo depois de cada `W_BB_CNT` e de novo 2 µs depois. Repete uma passada com `W_BB_POWER` = `800D` e outra com
  `W_POWER_US` = 1 (as portas da BB ficam mortas?). Rádio tipo 3: grava e lê os índices `00h`–`3Fh` e alguns de `40h`–`FFh` (espelhos), lê
  `W_RF_BUSY` logo depois de cada `W_RF_DATA2`, lê `W_RF_DATA1` e `W_RF_DATA2` depois de uma leitura. *Medir*: os valores lidos (decide V2 e Q8),
  quanto tempo o ocupado fica ligado, o efeito das duas travas.

### P2. Energia, transceptor e contador de µs (prioridade A)

- **P2a ligar o relógio.** `W_POWER_US` 1 → 0 → 1 com `W_US_COUNTCNT` = 1; lê `W_US_COUNT` antes, durante e depois. *Medir*: se conta parado; o
  primeiro valor.
- **P2b ligar o transceptor.** A cadeia da WM (5.1, passos 3–8) com `W_MODE_WEP` = 0, 2 e 3 em rodadas separadas: `W_MODE_RST` = 1, `W_POWERFORCE` =
  0, `W_POWERSTATE` = `0002`; amostra `W_POWERSTATE`, `W_RF_STATUS`, `W_RF_PINS` e a porta 034 a cada 64 µs por 5 ms; depois `W_POWERFORCE` = `8001`
  e a mesma amostragem. *Medir*: a sequência dos três registradores, o instante da IRQ11 e o instante em que `W_POWERSTATE.9` cai (decide T4, V6,
  V13, V16 e a espera da seção 5.3).
- **P2c comparador.** `W_US_COUNTCNT` = `W_US_COMPARECNT` = 1, `W_BEACON_COUNT` = `W_BEACONINT` = 0, `W_US_COMPARE` = contador + 3 ms; registra a IRQ14
  e, nela, `W_POST_BEACON`, `W_TXREQ_READ`, `W_LISTENCOUNT`. Variante com o bit 0 de `W_US_COMPARE0` (bloqueio). Variante com `W_US_COMPARECNT` bit 1
  (forçada). *Medir*: instante da IRQ14 em µs do contador; os valores lidos na rotina.
- **P2d contagem do beacon.** `W_BEACONINT` = 5, `W_BEACON_COUNT` = 5, `W_PRE_BEACON` = `0300`, `W_POST_BEACON` = 2, `W_LISTENINT` = 3: registra 10
  ciclos de IRQ15, IRQ14 e IRQ13 e lê `W_BEACON_COUNT` em vários pontos. *Medir*: os instantes (distância IRQ15→IRQ14: decide V8), a sequência de
  `W_BEACON_COUNT` e de `W_LISTENCOUNT`, se a IRQ13 se repete. Variante: `W_POWER_TX` = 0 e 1 com `W_MODE_WEP` = 0 e 2 (dorme na IRQ13? decide V7).
- **P2e `W_CMD_COUNT` e `W_CONTENTFREE`.** Escreve 100 e 1.000; lê a cada 37 µs. *Medir*: a sequência; se para em 0; com o relógio do chip parado.

### P3. Transmissão (prioridade B)

Antes de todos: a cadeia de ligar (P2b com o modo que funcionar), canal 7 programado pela receita do GBATEK, `W_RXCNT` = `8000`, `W_MODE_RST` = 1.

- **P3a um quadro por LOC1.** Quadro de dados para `FF:FF:FF:FF:FF:FF`, 60 bytes IEEE, 2 Mbit/s, `W_PREAMBLE` = `0007`, `W_TX_SEQNO` conhecido;
  `W_TXBUF_LOC1` = `8000` + endereço; `W_TXREQ_SET` = 1. *Medir*: bytes e tamanho do quadro no ar; instante do envio no executor; IRQ07 e IRQ01 (µs);
  `W_TXSTAT`, `W_TXBUSY`, `W_TXREQ_READ`, `W_TXBUF_LOC1`, `TXHDR[00h..05h]`, o campo de sequência na RAM e `W_TX_SEQNO` depois; `W_RF_STATUS`,
  `W_RF_PINS`, `W_RXTX_ADDR` amostrados durante o quadro.
- **P3b variações de taxa e preâmbulo.** O mesmo a 1 Mbit/s; a 2 Mbit/s com `W_PREAMBLE` = `0001`. *Medir*: a duração IRQ07→IRQ01 e o atraso
  `W_TXREQ_SET`→IRQ07 (decide o atraso RX→TX de 3.d e a fórmula de 3.h).
- **P3c três posições.** LOC1, LOC2 e LOC3 pedidas juntas (`W_TXREQ_SET` = `000D`); depois com um CMD pendente junto. *Medir*: a ordem dos quadros no ar,
  a sequência de `W_TXBUSY` e os `W_TXSTAT` de cada IRQ01.
- **P3d regras do número de sequência.** Quatro envios: normal; `TXHDR[04h]` = 1; `W_TXBUF_LOC1.13` = 1; `W_TX_HDR_CNT` = 4. *Medir*: o campo de
  sequência no ar e na RAM, o FC no ar (bit 11 e bit 12) e `W_TX_SEQNO` depois de cada (decide V4 e V19).
- **P3e sem canal, sem habilitação.** Um envio com o rádio programado com valores que não são de canal nenhum; um com `W_MODE_RST` = 0; um com
  `W_RXCNT` = 0. *Medir*: se algo vai ao ar; IRQ07, IRQ01 e `W_TXSTAT` em cada caso (decide V21 e o canal desconhecido).
- **P3f CMD sem filhos.** `W_CMD_COUNT` = 200, CMD com máscara 0. *Medir*: IRQ07, IRQ01 (com `W_TXSTATCNT` = `F000`), IRQ12, os quadros no ar (há ACK?),
  `TXHDR` do CMD.

### P4. Recepção de quadro injetado (prioridade B; plano F1.6 "Opus revisa")

Anel em `4C00`–`5F60`, `W_RXBUF_WR_ADDR` = `W_RXBUF_READCSR` = `0600`, `W_RXCNT` = `8001`, `W_RXFILTER` = `0581`, `W_RXFILTER2` = `0008`, `W_BSSID` =
MAC do injetado, `W_IE` = `FFFF`. O roteiro injeta quadros no canal programado.

- **P4a um quadro de dados** de 100 bytes IEEE para o MAC do aparelho. *Medir*: IRQ06 e IRQ00 (µs) e a diferença entre elas; `W_RXTX_ADDR` lido na
  rotina da IRQ06; os 12 bytes do RXHDR; os bytes guardados; `W_RXBUF_WRCSR` depois; a área `5F60`–`5F7F`; `W_RF_STATUS` durante.
- **P4b matriz de filtros.** Uma sequência de quadros: beacon de outro BSSID com `W_RXFILTER.0` = 0 e 1; gestão de autenticação de outro BSSID com os
  bits 9 e 10; dados para outro MAC; dados FromDS, ToDS, sem DS com `W_RXFILTER2` = `000B` e `000D`; CMD, ACK e REPLY (com e sem dados) com
  `W_RXFILTER` bits 7, 8; um quadro com o bit WEP e `W_WEP_CNT` = 0; um CMD repetido (mesma sequência). *Medir*: quais foram guardados, com que código
  no RXHDR, e quais geraram só IRQ06 (decide a tabela de 3.e e V18).
- **P4c anel cheio e volta.** READCSR logo à frente do WRCSR; um quadro maior que o espaço; depois quadros que passam do END. *Medir*: o que é guardado, o
  WRCSR, as estatísticas 1B0–1BE e `W_RX_COUNT`.
- **P4d dois quadros sobrepostos** (o segundo começa durante o primeiro) e um quadro que chega durante uma transmissão própria. *Medir*: o que é
  guardado (confirma o meio-duplex de 4.2).
- **P4e `W_RX_LEN_CROP`** com `0000`, `0602`, `0A04`. *Medir*: o comprimento no RXHDR e o avanço do WRCSR.

### P5. Beacon (prioridade B)

- **P5a pai.** Beacon da Nintendo (multicart, tag DDh de 18h + 10h bytes) em `W_TXBUF_BEACON`, `W_BEACONINT` = `00C8`, `W_PRE_BEACON` = `0800`,
  `W_TXSTATCNT` = `8000`; registra 5 beacons. *Medir*: o intervalo entre beacons no ar (exato), os instantes IRQ15, IRQ14, IRQ07, IRQ01, IRQ13 de cada
  um, o carimbo no ar contra o `W_US_COUNT` lido na IRQ07, o TIM no ar, `W_TXSTAT`.
- **P5b filho.** Injeção de beacons com `BSSID` = `W_BSSID` e carimbos conhecidos. *Medir*: `W_US_COUNT` antes e logo depois de cada recepção (fórmula
  da sincronização de 3.g); com BSSID diferente, nada muda.

### P6. MP do pai com respostas injetadas (prioridade B)

Pai com `W_BSSID` = `W_MACADDR`, `W_RXFILTER2` = `000D`, `W_TXSTATCNT` = `F000`, `W_CMD_REPLYTIME` = `0106`, `W_CMD_COUNT` pela fórmula de 3.f.

- **P6a um filho que responde.** CMD com máscara `0002`; o roteiro injeta a REPLY do AID 1 no instante do intervalo 0. *Medir*: CMD e ACK no ar (bytes,
  inclusive corpo[0] e corpo[2] do ACK, a sequência), os instantes IRQ07 (duas), IRQ01 (três), IRQ06/IRQ00 da resposta, IRQ12; `TXHDR[00h..05h]` do CMD
  depois; `W_CMD_STAT`; o RXHDR da resposta guardada (decide V12 e a linha do tempo de 3.f).
- **P6b um filho que não responde.** O mesmo sem a injeção. *Medir*: o mesmo; se há repetição do CMD (decide V11); `W_CMD_STAT` do AID 1.
- **P6c falta de tempo.** `W_CMD_COUNT` pequeno demais. *Medir*: se o CMD sai; o instante da IRQ12 contra o `W_CMD_COUNT` lido (decide V10).
- **P6d dois filhos com um ausente.** Máscara `0006`, só o AID 2 responde, no intervalo 1. *Medir*: `TXHDR[02h]`, corpo[2] do ACK, `W_CMD_STAT` (critério
  do AID por intervalo de 3.f).
- **P6e resposta vazia.** O roteiro injeta a resposta vazia de 28 bytes. *Medir*: o código F no RXHDR e se conta como resposta.

### P7. MP do filho com CMD injetado (prioridade B)

Filho associado: `W_BSSID` = MAC do pai do roteiro, `W_AID_LOW` = 1, `W_AID_FULL` = 1, `W_RXFILTER` = `0581`, `W_RXFILTER2` = `000B`, `W_TXSTATCNT` =
`1000`; resposta de 40 bytes em `W_TXBUF_REPLY1`.

- **P7a resposta preparada.** O roteiro injeta CMD (máscara `0002`, corpo[0] = `0106`) e depois o ACK. *Medir*: a REPLY no ar (bytes, sequência,
  instante de início relativo ao fim do CMD: decide a fórmula `16 + (10 + T)·k`), IRQ06/IRQ00 do CMD, IRQ07 e IRQ01 da resposta, `W_TXBUF_REPLY1` e
  `REPLY2` depois, `TXHDR[00h..05h]` da resposta, `W_TX_SEQNO`, IRQ06/IRQ00 do ACK.
- **P7b sem resposta preparada.** `W_TXBUF_REPLY1` = 0. *Medir*: a resposta vazia no ar (os 28 bytes: decide o FC e a duração), `W_TX_SEQNO`.
- **P7c fora da máscara.** CMD com máscara `0004`. *Medir*: se algo vai ao ar.
- **P7d AID 2 com máscara `0006`.** *Medir*: o instante da resposta (k = 1).
- **P7e CMD repetido e resposta longa demais.** O mesmo CMD duas vezes; uma resposta maior que `T`. *Medir*: o que é guardado, o que vai ao ar.
- **P7f dois CMD seguidos** (com e sem os 256 µs de folga do GBATEK). *Medir*: o encadeamento `REPLY1` → `REPLY2` e a marca `TXHDR[00h]` = 1 na resposta
  antiga.

### P8. Troca de canal (prioridade B; depende da F1.4)

Programa a receita do GBATEK para os canais 1, 7, 13 e 14, transmitindo um beacon em cada; depois grava um valor que não é de canal nenhum; depois o
roteiro injeta um quadro no canal 7 com o aparelho no 13. *Medir*: o canal de cada quadro no ar (no executor, o byte 9 do pacote), a ausência de
quadro com o canal desconhecido e os eventos locais (IRQ07/IRQ01) nesse caso, a recepção recusada de outro canal.

### P9. `VCOUNT` (prioridade A para o vídeo, F1.9)

Escreve `VCOUNT` a partir do ARM7 e do ARM9 em linhas escolhidas (dentro e fora de 202–212, valores dentro e fora), com IRQ de VCOUNT, VBlank e HBlank
ligadas. *Medir*: a linha lida logo depois, quando o novo valor vale, quais interrupções saem na transição, a duração do quadro de vídeo afetado.

### P10 e P11. Duas instâncias (F2)

- **P10.** Pai (beacon, CMD a cada 16 ms com dados que mudam) e filho (varredura em 1, 7, 13, autenticação, associação simplificada com AID 1, 100
  trocas MP). *Medir*: a sequência de quadros e os resultados finais nos dois programas (plano 5.3, segunda linha: conteúdo, não tempo).
- **P11.** O mesmo, com o pai parando de mandar beacons e CMD no meio. *Medir*: o que o filho vê (falta de CMD; erros da WM ficam para o jogo).

### P12. A espera em `W_RF_PINS` (prioridade A; nova)

- **P12a no oráculo.** Repete a cadeia de ligar da WM (5.1) e amostra `W_RF_PINS`, `W_RF_STATUS` e `W_POWERSTATE` a cada 16 µs desde `W_POWERSTATE` =
  `0002` até 5 ms depois, e depois de `W_POWERFORCE` = `8001`. *Medir*: a sequência de valores e os instantes das mudanças.
- **P12b no nosso motor (não precisa do melonDS).** Ampliar o `POKE_WIFI_LOG` para registrar, a cada leitura de `0x19C` e `0x214`, o PC do ARM7 e o
  valor devolvido, e despejar as instruções do jogo em volta desse PC (memória do ARM7). O código é do jogo, não do melonDS: lê-lo é permitido.
  *Medir*: a máscara e a comparação do laço, o limite de voltas, o que o jogo faz quando o limite estoura (seção 5.3).

## 7. O que ficou NÃO verificado

Nada nesta ficha foi medido. O que é [G] é documentação de terceiros, com os "unknown", "seems" e "reportedly" do próprio GBATEK; o que é [L] é o que
o melonDS faz, que pode estar errado (o próprio código marca vários "TODO" e "CHECKME"); o que é [H] é palpite deste especificador.

### 7.1 Perguntas que só o oráculo, o aparelho ou o jogo respondem

| # | Pergunta | Quem responde | Por que importa |
| --- | --- | --- | --- |
| Q1 | **O que a WM espera em `W_RF_PINS` (`0x19C`)?** 240.000 leituras = exatamente 60 ciclos × 4.000: parece um laço com limite de 4.000 voltas que, com o nosso valor fixo 0, **sempre estoura** | P12b (código do jogo), P12a, P2b | se o jogo segue por um caminho de erro silencioso, a troca pode falhar mais adiante; e o tempo de inicialização muda quando o laço passar a terminar |
| Q2 | A WM escreve `W_MODE_WEP` = 3 antes de `W_POWERSTATE` = `0002`? (o log guarda só 6 valores distintos por registrador) | ampliar o log da F0.5; P2b | no melonDS, sem o modo 3 o pedido de ligar é ignorado (V16) |
| Q3 | Que tolerância de instante usar? O oráculo tem passos de 8 µs e, fora do MP, até 512 µs de atraso na recepção (3.b, 4.4); o plano pede ±2 µs | Opus, com a dispersão medida no P2c e no P4a | sem isso os vetores de tempo não fecham |
| Q4 | O CMD é retransmitido quando falta resposta? | P6b; o aparelho | V11 |
| Q5 | Como o pai sabe **qual** filho respondeu (intervalo de tempo ou endereço 2)? | P6d; o aparelho | AID com mais de um filho |
| Q6 | O filho fora da máscara manda algo? A resposta maior que `T` vira a vazia? | P7c, P7e | — |
| Q7 | A distância IRQ15→IRQ14 é `W_PRE_BEACON` ou `W_PRE_BEACON` − 1.023 µs? | P2d | V8 |
| Q8 | Os índices `09h`–`0Ch` e `14h`–`15h` da BB guardam o que se escreve? O teste de BB da WM confere esses índices? | P1h; log das leituras de `W_BB_READ` com o valor que a WM esperava | V2: o nosso `wifi.c` difere do GBATEK e do melonDS e mesmo assim o jogo inicia hoje |
| Q9 | A WM precisa das estatísticas de recepção ou da IRQ02 (`W_RXSTAT_INC_IE` = `0468` liga os contadores de "recebido bem", "FCS errado" e "anel cheio")? | log da F3; P4c | pode ser a contabilidade de qualidade do link |
| Q10 | Que RSSI devolver? A WM calcula o "nível do link" (as barrinhas de sinal) a partir do RSSI [H] | P4a no oráculo; o jogo na F3 | um valor ruim pode mostrar sinal fraco ou derrubar a conexão |
| Q11 | A fórmula da sincronização pelo beacon (o melonDS soma "dados − 76 µs", com "CHECKME") | P5b; o aparelho | alinhamento do filho e do vídeo |
| Q12 | A ordem dos efeitos da escrita em `VCOUNT` | P9 | F1.9 |
| Q13 | `W_RANDOM`: semente e o modo (por ciclo ou por leitura) | P1g | V3 |
| Q14 | Escrita de 8 bits na janela | P1f | V1 |
| Q15 | `W_MODE_RST.0` desabilita mesmo LOC1–3 e o beacon? | P3e | V21 |
| Q16 | O que acontece com os registradores ao desligar `POWCNT2.1` | P1a variante | reentrada no menu sem fio |
| Q17 | O atraso entre o pedido e o início do preâmbulo (o GBATEK diz 50–500 µs no CMD) | P3b | V25; tempo do MP |
| Q18 | A taxa da REPLY e da resposta vazia | P7a, P7b | tempo de ar da resposta |
| Q19 | A WM depende do ACK do 802.11 em quadros individuais (autenticação, associação)? | F3 com o log; nada no oráculo (ele também não modela) | V5 |
| Q20 | O pai recebe REPLY fora da janela? | P4b | 4.2 |
| Q21 | O chip deixa a REPLY de `REPLY2` "valer" sem que o programa reescreva `REPLY1` a tempo? (o GBATEK diz "dentro de algumas centenas de ciclos") | P7f | a WM do filho reage à IRQ00 do CMD |
| Q22 | O que a WM anuncia como máximo de filhos e como isso aparece no ar (plano 3.1.1) | log de quadros da F3 | teto de janelas |

### 7.2 Divergências (o implementador **para e escala** se um vetor cair num destes pontos)

"Nosso" = o código atual do repositório [R]. A recomendação é desta ficha; quem decide é o Opus.

| # | Assunto | GBATEK | melonDS | Recomendação |
| --- | --- | --- | --- | --- |
| V1 | escrita de 8 bits | ignorada | (não lido) | seguir o GBATEK; nosso `mem.c` junta com a metade vizinha; medir no P1f |
| V2 | BB `09h`–`0Ch`, `14h`–`15h` | R/W | R/W (L: Wifi.cpp:119–145) | nosso `wifi.c` os fixa em 0; medir antes de mudar (Q8), porque o jogo inicia hoje |
| V3 | `W_RANDOM` | um passo por ciclo de 33,51 MHz, valor travado na leitura anterior | um passo por leitura | GBATEK (determinístico pelo tempo do motor) |
| V4 | número de sequência | `LOCn.13` = usar o da RAM; `TXHDR[04h]` 1/2 = não usar | ignora `LOCn.13`; usa `W_TXBUF_CMD.14` no CMD; `TXHDR[04h]` ≠ 0 liga o bit Retry do FC (L: Wifi.cpp:607–625, 648–649) | GBATEK, salvo vetor contrário |
| V5 | ACK e retransmissão do 802.11 | sim, automáticos | não existem; todo quadro "dá certo" (L: Wifi.cpp:1044–1112) | melonDS (aproximação), escrita como limitação |
| V6 | porta 034 | `0002` ao desligar e ao subir `W_MODE_RST.0` | 1 ligado, 2 desligando, 0 desligado (L: Wifi.cpp:473, 526–539) | C; medir no P2b |
| V7 | dormir na IRQ13 | só `W_POWER_TX.1` = 0 | também exige `W_MODE_WEP` bits 0–2 = 0 (L: Wifi.cpp:402–408) | medir no P2d |
| V8 | instante da IRQ15 | `W_PRE_BEACON` µs antes da IRQ14 | pela leitura, ~1.023 µs mais tarde (L: Wifi.cpp:1801–1806) [H] | GBATEK; medir no P2d |
| V9 | fim da recepção | (fim do quadro) | sem o FCS: 16/32 µs antes (L: Wifi.cpp:1219–1232) | fim do quadro; medir no P4a |
| V10 | CMD sem tempo | IRQ12 quando `W_CMD_COUNT` chega a 0 | IRQ12 quando restam 100 µs (L: Wifi.cpp:723–732) | medir no P6c |
| V11 | repetição do CMD | repete se faltou resposta e há tempo | desligada (L: Wifi.cpp:1165–1171) | melonDS na F1; escalar se a troca cair |
| V12 | corpo[0] do ACK | "desconhecido/aleatório" | restante de `W_CMD_COUNT` (L: Wifi.cpp:921, 1138) | melonDS; medir no P6a |
| V13 | `W_RF_PINS` desligado | `0046` | `0004` (L: Wifi.cpp:456) | medir no P2b (liga com Q1) |
| V14 | `W_MACADDR` e `W_BSSID` ao ligar | `0000` | `FFFF` (L: Wifi.cpp:199–200) | C; medir no P1a |
| V15 | bits de `W_MODE_RST` | 1–12 e 15 R/W | só o bit 0 (L: Wifi.cpp:2129) | GBATEK |
| V16 | quando `W_POWERSTATE` = `0002` vale | com `W_POWER_US` = 0 e `W_MODE_RST` = 1 | só com `W_MODE_WEP` bits 0–2 = 3 (L: Wifi.cpp:2248–2250) | medir no P2b (liga com Q2) |
| V17 | RSSI máximo | bit 0 sempre 1 | `80h` (L: Wifi.cpp:1476) | medir no P4a (Q10) |
| V18 | código `F` no RXHDR | REPLY vazia e todo quadro vazio | só a REPLY vazia ("my hardware tests say otherwise", L: Wifi.cpp:1383–1384) | melonDS (diz ter medido); P4b |
| V19 | ajustes no ar (FC.12, bits 0–1 do FC, FCS, TIM) | feitos pelo chip | não feitos | C; P3d |
| V20 | espelhos, portas e memória não usadas no Lite | espelhos passivos de `RD_DATA` e da RAM | 0 e `FFFF` (L: Wifi.cpp:2017, 2106) | C |
| V21 | `W_MODE_RST.0` como "TX master enable" | sim | não confere | medir no P3e |
| V22 | `W_TXSTAT` bits 8–11 com `LOCn.12` | 7 | ignorado | GBATEK (C) |
| V23 | `W_CONTENTFREE` | conta sempre | só com o relógio do chip | C |
| V24 | atraso pedido → preâmbulo | "50 a 500 µs" (CMD) | até 8 µs | medir no P3b |
| V25 | `W_POWERFORCE` = `8000` | "atrasado, não faça" | força ligado (L: Wifi.cpp:477–480) | nenhum jogo conhecido faz; C |

Divergências entre o **teste da WM** e o GBATEK (não são do melonDS): a WM testa `W_RXBUF_WR_ADDR` e `W_RXBUF_READCSR` com a máscara `0FFE` e
`W_MODE_WEP` com `003F`, onde o GBATEK diz `0FFF` e `007F`. Como a WM escreve o valor já mascarado e confere a mesma coisa, um chip com a máscara do
GBATEK passa no teste igual (5.2).

## 8. Instruções ao implementador

**Regras.** Nomes do GBATEK nos `enum` e comentários (`W_TXREQ_SET`, `W_RF_PINS`...); constantes do aparelho citadas ("GBATEK, DS Wifi ..."); nada do
melonDS aberto, copiado ou imitado na estrutura; os ponteiros "(L: ...)" desta ficha são para o revisor. Onde esta ficha diz **[H]** ou cai numa
divergência da seção 7.2 e o vetor discorda: **parar e escalar** (plano 2.2). Toda passagem de tempo do chip é por `EV_WIFI` e cálculo na leitura
(3.b); com o relógio do chip parado, custo zero. Determinismo: nada de relógio do PC.

**Ordem sugerida**, em passos pequenos, cada um verificável sozinho (prioridade entre parênteses; "prova" = o que fecha o passo):

| Passo | O quê | Pri. | Prova |
| --- | --- | --- | --- |
| 1 | Mapa de registradores da tabela 2.2: valores ao ligar (inclusive `W_POWER_US` = `0001`, `W_RF_PINS` = `0004`, `W_RF_STATUS` = `0009`, `W_TX_RETRYLIMIT` = `0707`, os de configuração), máscaras, só leitura, só escrita com seus espelhos de leitura, reinícios dos bits 13 e 14 de `W_MODE_RST`; o `MASKED[]` atual vira a coluna "Bits R/W" | A | P1a, P1b, P1c, P1e; o teste da WM (5.2) continua passando; capturas 60/60 |
| 2 | `W_IF`, `W_IE`, `W_IF_SET` e a regra da borda da linha `IRQ_WIFI` (3.0) | A | testes de unidade; P1c |
| 3 | Energia (3.a): relógio do chip, máquina E0–E7 com `W_POWERSTATE`, `W_POWERFORCE`, `W_MODE_RST.0`, `W_RF_STATUS`, `W_RF_PINS`, IRQ11, tempo de ligar; **depois de responder Q1 e Q2** | A | P2b, P12; o número de leituras de `0x19C` por ciclo cai; capturas 60/60 e a cena de iniciar o Wi-Fi iguais (ou a mudança explicada ao Opus) |
| 4 | `EV_WIFI` na agenda; `W_US_COUNT` calculado; viradas de "ms"; `W_BEACON_COUNT`, `W_POST_BEACON`, `W_LISTENCOUNT`, comparador, IRQ14/15/13; `W_CMD_COUNT`; `W_CONTENTFREE` | A/B | P2a, P2c, P2d, P2e (plano F1.3, "Opus revisa") |
| 5 | Portas de dados: `W_TXBUF_WR_DATA`, `W_RXBUF_RD_DATA`, GAP, contadores, IRQ08/09; `W_RANDOM` conforme a decisão de V3 | A | P1d, P1g |
| 6 | BB e rádio: manter o que existe, corrigir os fixos conforme Q8/V2; firmware novo do tipo 3 (F1.4) e a dedução do canal (3.h) | A/B | P1h; P8; capturas 60/60; os nove jogos iniciam o Wi-Fi |
| 7 | `wifi_ar.c` no modo de teste (4.3): gravar o evento de saída e injetar o de entrada por roteiro | B | um quadro gravado com o tamanho programado (como a F0.2 do oráculo) |
| 8 | Transmissão (3.d): TXHDR, LOC1–3, `W_TXREQ`, ordem, fases e instantes, `W_TXSTAT`, IRQ07/01, número de sequência, `W_RXTX_ADDR`, canal desconhecido | B | P3a–P3e (plano F1.5) |
| 9 | Recepção (3.e): decisão em `tr`, IRQ06, progresso, filtros, RXHDR, WRCSR, IRQ00, anel cheio, meio-duplex | B | P4a–P4e (plano F1.6, "Opus revisa") |
| 10 | Beacon (3.g): disparo na IRQ14, carimbo no ar, `W_TXSTATCNT.15`; sincronização pelo beacon no receptor | B | P5a, P5b |
| 11 | MP do pai (3.f): conferência de tempo, CMD, janela por AID (vetor de 15), ACK gerado, `TXHDR` do CMD, `W_CMD_STAT`, IRQ12, falha por tempo; sem repetição (V11) | B | P3f, P6a–P6e (plano F1.7) |
| 12 | MP do filho (3.f): reconhecer o CMD, `REPLY1` → `REPLY2`, `TXHDR[04h]`, intervalo `16 + (10 + T)·k`, resposta vazia, ACK | B | P7a–P7f (plano F1.8) |
| 13 | `VCOUNT` (3.j) em `mem.c` e `sys.c` | A (vídeo) | P9; capturas 60/60; cenas a 0,00% (plano F1.9) |
| 14 | O resto (prioridade C): estatísticas, espelhos `1000`/`6000`, memória e portas não usadas, área `5F60`–`5F7F` | C | P1f; nada muda nos jogos |

**Cuidados.**

- O passo 1 e o passo 3 mudam valores que o jogo lê hoje (`W_POWER_US`, `W_RF_PINS`, `W_RF_STATUS`): o tempo de inicialização do Wi-Fi muda (a espera de
  `0x19C` deixa de estourar) e pode mudar alguma captura. Rodar a regressão do plano (6.0) já no passo 1 e no passo 3, e levar ao Opus qualquer imagem
  nova antes de seguir.
- Um módulo por arquivo, como o plano 4.2: registradores, energia, interrupções, contador e canal em `wifi.c`; TX, RX e MP em `wifi_mac.c`; o ar em
  `wifi_ar.c`.
- Instrumentação: estender o `POKE_WIFI_LOG` com o PC das leituras de `0x19C` e `0x214` (P12b), os valores escritos sem o limite de 6 (Q2), e cada evento
  de saída e entrada do ar. Desligado, custo zero.
- Mutantes `wifi-*` (plano F1.11): um por comportamento novo, cada um pego por um teste com os vetores desta ficha.
- O que faltar nesta ficha vira pergunta ao Opus com o formato do plano (seção 7, "Como relatar"); não procurar a resposta no código do melonDS.
