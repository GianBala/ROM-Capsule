# Data e hora

Os jogos de Game Boy Color, Game Boy Advance, Nintendo DS e Nintendo 3DS leem um relógio. O primeiro Game Boy (Red, Blue, Yellow) não tem relógio, e o item
"Data e hora" nem aparece no menu desses três. Nos outros, o jogador escolhe entre **seguir o PC** e **fixar um horário** que continua
andando. Este documento explica o desenho, como cada sistema entrega a hora ao jogo e os defeitos que já apareceram.

## O relógio virtual (`common/src/clock.c`)

O que o jogo lê é um relógio virtual, calculado a partir do relógio real do computador:

- **Modo PC** (`set = false`): a data e a hora locais do computador.
- **Horário específico** (`set = true`): o tempo real mais um deslocamento fixo (`offset`). O relógio continua andando a partir do horário
  escolhido (não congela). O deslocamento não acompanha o horário de verão, como um aparelho de verdade.

Os valores são *segundos de calendário*: um número de segundos desde 1970-01-01 00:00, lido como data e hora sem fuso (`gmtime`). A faixa
é a do chip de relógio: de 2000-01-01 00:00:00 a 2099-12-31 23:59:59 (`clock_in_range`). A configuração só guarda a diferença para o relógio
do PC (`clock` e `clock_offset` no arquivo), então um horário escolhido segue andando mesmo depois de reabrir o jogo.

`--clock AAAA-MM-DDTHH:MM` faz o mesmo pela linha de comando, só para aquela sessão (não vai para o arquivo de configurações).

### A tela do menu

"Data e hora" tem oito linhas: **Relógio** (Sincronizar com o PC / Horário específico), **Dia**, **Mês**, **Ano**, **Hora**, **Minuto**,
**Aplicar** e **Voltar**. Mexer em qualquer campo já pede um horário específico; cada campo dá a volta (23 vira 0, dezembro vira janeiro, 2099
vira 2000) e o dia se ajusta ao mês (31 de janeiro + 1 mês = fevereiro, com o dia 29 em 2024). A dica abaixo da tela diz o que o sistema faz
com o horário ("Acerta o dia da semana e a hora do jogo", "O jogo passa a mostrar esse horário"...). Aplicar avisa o motor
(`clock_engine_apply`) e mostra "Relógio aplicado".

## O que muda de um sistema para outro

| Sistema | O que o jogo faz com o relógio | O que o motor faz |
| --- | --- | --- |
| Game Boy | nada | o item não aparece |
| Game Boy Color | soma ao contador do cartucho um "início" guardado no save e mostra o resultado | corrige o contador para o resultado bater com o horário do console |
| GBA (Ruby, Sapphire, Emerald) | mostra "chip menos deslocamento", com o deslocamento guardado no save | faz o chip dizer "horário do console mais o deslocamento" |
| GBA (FireRed, LeafGreen) | nada | o item aparece como "(sem relógio)" |
| DS | lê o relógio virtual pelo RTC do NitroSDK | entrega a data e a hora do console pelo RTC |
| 3DS | soma ao horário da página compartilhada o tempo passado em ticks do processador | escreve a hora local nessa página e a corrige quatro vezes por segundo de jogo |

O ponto comum: **o relógio que o jogo mostra não é o do chip, e sim uma conta que o próprio jogo faz.** Entregar a hora do PC ao chip não
basta; o motor precisa fazer o resultado da conta do jogo bater com o horário escolhido. A primeira versão do menu não fazia isso e foi o
que o usuário percebeu ("há bugs na captação do horário/data do PC").

## Game Boy Color: alinhar o contador (`systems/gbc/src/rtc.c`)

**O chip.** O MBC3 com relógio guarda cinco contadores crus (segundos, minutos, horas, dia baixo, dia alto com o bit 8, o bit de parado e o
de estouro), com a regra real: só o 59 de segundos e minutos e o 23 de horas fazem "vai um", e valores fora da faixa (hora 28, minuto 63)
contam como o chip conta. Escrever os segundos zera a fração do segundo. O `.sav` guarda a RAM de 32 KiB mais 48 bytes no fim (5
registradores, 5 travados e o `time()` de 64 bits, o formato do BGB, VBA-M e SameBoy); ao reabrir, soma o tempo que passou desde o save.

**O jogo.** Gold, Silver e Crystal não leem a hora do cartucho: somam ao contador (`hRTC*`) um "início" (`wStart*`, na WRAM e no save)
que calcularam quando o jogador acertou o relógio pela primeira vez, e mostram essa soma (rotina `FixTime`, no banco 0).

**O alinhamento.** O motor procura no banco 0 da ROM o padrão de bytes da rotina `FixTime`, tira dele os endereços do início (Gold e Silver:
`wStart*` = D1DC–D1DF; Crystal: D4B6–D4B9) e, a cada leitura da hora pelo jogo (a trava do MBC3), calcula a hora que o jogo mostraria
(contador + início, com "vai um") e corrige o contador com `rtc_shift` quando difere do horário do console. Regras: no máximo uma vez por
segundo; tolerância de menos de 2 s; caminho mais curto na semana (a correção não passa de meia semana); ignora início todo zero (o jogo
ainda não acertou o relógio) e relógio parado; o contador nunca fica negativo. Como o padrão vem da própria ROM, vale para os três jogos
sem tabela de endereços. A data (dia, mês, ano) não existe na segunda geração: só o dia da semana e a hora valem.

Efeito colateral aceito: abrir um jogo de Game Boy Color com "Igual ao PC" corrige o contador do `.sav` do usuário (regravado no próximo
save).

**Verificação.** Reproduzido o defeito no Gold (Pokégear "SUNDAY 4:54 PM" com o PC em domingo 02:08); depois da correção, a hora e o dia da
semana do jogo (HRAM `hHours`/`hMinutes`/`hSeconds`) bateram com `date` no Gold e no Crystal. O Silver segue o mesmo código, mas a hora não
foi conferida nele; o teste `engine_test` do GBC cobre o alinhamento com ROM sintética (padrões de `FixTime`, caminho mais curto, vai-um de dia).

## GBA (Ruby, Sapphire, Emerald): alinhar o deslocamento (`systems/gba/src/rtc.c`)

**O chip (S-3511A).** O jogo o controla por três pinos no endereço 0x080000C4 (bit 0 = SCK, bit 1 = SIO, bit 2 = CS). Uma transferência
começa quando CS sobe e termina quando CS desce; o comando tem 8 bits, do mais para o menos significativo, `0110 nnn r` (n: 0 reset,
1 status, 2 data e hora, 3 hora, 4 alarme; r = 1 para ler); os dados vão e vêm um bit por borda de subida de SCK, do menos para o mais
significativo.

**O jogo.** Mostra `chip − deslocamento` (função `RtcCalcLocalTime`) e guarda o deslocamento (dias, horas, minutos e segundos) no save,
calculado quando o jogador acertou o relógio. Só lê o chip em troca de mapa.

**O alinhamento.** O motor acha `RtcCalcLocalTime` na ROM (o padrão `push {r4,lr}; ldr r4,=sRtc; ...`, com literais `sRtc`, `gLocalTime` e o
endereço do deslocamento) e passa a dizer "horário do console + deslocamento" pelo chip, de modo que o jogo (chip − deslocamento) mostre o horário
do console. Ruby e Sapphire (revisão 2): deslocamento em `0x02024F3C`; Emerald: ponteiro `gSaveBlock2Ptr` (`0x03005D90`) + `0x98`. Se o
padrão não for achado, o chip entrega só o horário do console. (A validação do ponteiro do Emerald soma 32 bits e dá a volta com um endereço alto; é o defeito C01 de
[defeitos-conhecidos.md](defeitos-conhecidos.md), reproduzido com dados sintéticos.)

**Verificação.** Ruby em jogo: a hora local do jogo ficou igual à do PC ao carregar um save com deslocamento de 9787 dias e 13:26:28
(o relógio só é relido em troca de mapa; para testar, mude o relógio e troque de mapa). **Sapphire e Emerald** foram conferidos apenas pela
varredura da ROM e por testes com memória sintética (o endereço do deslocamento foi achado), não rodados até o relógio. FireRed e LeafGreen
não têm relógio.

## Nintendo DS: o RTC pelo NitroSDK (`systems/nds/src/cart.c`)

O DS lê o RTC (S-35199A01) direto, sem deslocamento no save. O protocolo, descoberto logando o que os jogos realmente enviam:

- O comando tem 8 bits enviados do menos significativo para o mais: `0110` nos bits 0–3, o registrador (3 bits, de trás para a frente) nos
  bits 4–6 e o bit de leitura no 7. `0xA6` lê data e hora (registrador 2), `0xE6` lê a hora (3), `0x86` lê o status 1 (0), `0xC6` o status 2 (1).
- Data e hora: 7 bytes em BCD (ano, mês, dia, dia da semana, hora, minuto, segundo); o bit 6 da hora é o PM (ligado para horas 12 a 23,
  mesmo no modo de 24 horas); status 1 padrão `0x02` (modo de 24 horas).
- O chip entrega cada bit na **descida** do relógio (SCK) e o jogo o lê antes da subida seguinte; nas escritas, amostra o bit na subida.

O motor ignora escritas na data e hora (o relógio é o do console); só trata as de status.

### Dois defeitos do RTC do DS

1. **Comando no formato da GBA.** O motor decodificava os comandos do RTC como na GBA, mas os jogos mandam o formato do S-35199A01; nenhum jogo
   lia a hora de verdade. Foi achado logando o que o jogo envia; os testes passaram a usar os bytes reais do NitroSDK.
2. **Bit de leitura um bit atrasado (corrigido em 18/10/2026).** O motor trocava o bit de saída na subida do relógio, mas o NitroSDK lê entre a
   descida e a subida: o jogo recebia tudo deslocado em 1 bit (ano `0x26` chegava como `0x4C`, status `0x02` como `0x04`), achava a data
   inválida, regravava o status com `0x06` e caía em 01/01/2000, que ficava gravada no save na criação do jogo (o Cartão de Treinador
   mostrava "ADVENTURE STARTED Jan. 01, 2000"). Depois da correção, um jogo novo no Diamond mostra "Oct. 18, 2026", a data do PC. O auxiliar
   de leitura do teste tinha a mesma suposição errada do motor, então passava; agora lê entre a descida e a subida e há um teste de regressão
   e uma mutação (`rtc-ds-leitura-na-subida`). **Saves criados antes da correção continuam com a data de início 2000-01-01.**

Verificado em jogo apenas no Diamond (os outros oito usam o mesmo código e passam nos mesmos testes). A hora do dia no DS foi inferida da
mesma leitura de 7 bytes (a data apareceu correta); não foi conferida visualmente em outro ponto do jogo.

## Nintendo 3DS: a página compartilhada (`systems/3ds/src/sys.c`)

O console guarda em `0x1FF81000` duas cópias do relógio (em `+0x20` e `+0x40`; o bit 0 do contador em `+0` diz qual vale): os milissegundos desde 1900, o tick do processador em que foram escritos e quantos
ticks valem um segundo. O jogo soma ao horário os ticks passados. **O console não tem fuso: o valor é a hora local.**

- **O defeito (23/12/2026):** com "Igual ao PC" o motor escrevia a hora UTC, então no Brasil o jogo mostrava 3 horas a mais. Agora escreve a hora local do computador, com o fuso e o horário de verão.
- **O turbo e o menu:** como o jogo conta ticks, a 4x o relógio adiantava 3 segundos por segundo, e com o menu aberto parava. `n3ds_clock_sync` compara as duas horas a cada quarto de segundo de jogo. Atrasado,
  o relógio pula para a hora certa; adiantado, **nunca volta** (o jogo pode comparar duas leituras): os ticks passam a valer menos até a hora do computador alcançá-lo. Só uma diferença de mais de 10 s
  (alguém mudou o relógio do PC) vale na hora. A cópia nova é escrita na que o jogo não está lendo.
- Sem janela (`--headless`) não há correção: o relógio anda só com o jogo, para a execução se repetir igual.

## Defeitos e lições (resumo)

| Defeito | Lição |
| --- | --- |
| o menu entregava a hora só ao chip; os jogos mostram uma conta própria | validar o que o jogador **vê**, comparando com `date`, não o que o motor entrega |
| uma verificação antiga disse que o relógio do Ruby "mostrou a hora do PC (10:00 AM)", mas 10:00 AM é o padrão da tela de acertar o relógio | verificação sem comparar com a hora real do PC não vale |
| RTC do DS no formato errado | validar periféricos com o que o jogo manda (logar), não só com testes escritos pelo mesmo autor |
| RTC do DS lido um bit atrasado | periférico serial se valida com a **sequência de bordas** do jogo, não só com os bytes |
| estouro com deslocamentos enormes (achado pelo fuzz) | aritmética sem sinal onde o valor vem de arquivo; um teste de regressão |
