# Robustez e integridade dos saves (27/10/2026)

Pedido do usuário, depois do relatório "o que falta pros 100%": "faça todas essas implementações que você considera que valha a pena". O que entrou aqui é o que eu tinha classificado como **vale a pena** por proteger o save, evitar travamento e comportamento indefinido, ou por deixar um reset do GBA como o do mGBA. Cada número marca o que foi **medido** (os dois lados rodados, ou o teste rodado), **derivado do código** ou **não verificado**.

## Resumo

- **Saves, nos quatro motores:**
  - um erro ao gravar (disco cheio, pasta sem permissão) agora abre uma **caixa de aviso** com o caminho e o motivo, uma vez por falha seguida; o jogo continua e o programa tenta de novo (R3);
  - um arquivo de save de tamanho que o jogo não usa é **copiado para `<save>.orig`** (`.orig1`, `.orig2`..., nunca sobrescreve uma cópia) antes de ser regravado, e o usuário é avisado; se nem a cópia é possível, o jogo roda **sem gravar** e o arquivo original não é tocado (C05);
  - no DS, quando os 100 nomes `.invalido`..`.invalido99` já existem, o save inválido fica onde está em vez de sobrescrever o último backup (C06).
- **Carga de ROM (Game Boy, Color e GBA):** uma ROM sem os dois bancos mínimos (a de `0x150` bytes, que deixava `rom_banks = 0`) é recusada (R1); as alocações são conferidas (C17); quando a carga falha, a memória volta (C16); o motivo vai para o aviso em português. O DS também recusa um ARM7 que passa do fim do arquivo (antes a carga podia **não terminar**, C04) e confere as alocações do 3D.
- **DS:** uma escrita de 8 bits nos timers só troca o byte escolhido (C12); o `SMLALxy` dá a volta em 64 bits sem comportamento indefinido (C14); o tamanho mínimo da janela acompanha a disposição das telas e nenhuma borda é cortada (G5).
- **GBA:** o ponteiro do `SaveBlock2` do relógio do Emerald é conferido em 64 bits (C01); `BitUnPack` com largura inválida e `Huffman` sem folha não prendem mais a execução (C03); o `Div` de `INT32_MIN` por 1 não usa negação com sinal (C14); o **`RegisterRamReset`** e o **`SoftReset`** foram conferidos contra o mGBA e corrigidos (C08, C07).
- Verificações: as suítes dos quatro sistemas passam sob ASan e UBSan **com os vazamentos ligados** (0 relatórios) e os 20 jogos também.

## O que mudou no código

| Mudança | Defeito | Como foi achada | Efeito medido |
| --- | --- | --- | --- |
| aviso de erro de gravação (`warn`, `save_failed`; `warn_message` no frontend) | R3 | o relatório de 18/10: só ia para o `stderr` | os testes de gravação nos quatro motores: um aviso com o caminho e o motivo, uma vez por falha seguida; uma gravação que dá certo apaga a marca |
| `.orig` para save de tamanho inesperado (`common/src/savefile.h`) | C05 | o relatório: o save era lido pela metade e regravado | cópia idêntica ao original, `.orig1` na segunda vez; o Color aceita sem aviso o rodapé de relógio de 44 e de 48 bytes e o arquivo só da RAM |
| nenhum backup `.invalido` é sobrescrito | C06 | idem | com 100 nomes ocupados o arquivo fica intacto e o jogo roda sem gravar |
| carga de ROM mais rígida | R1, C16, C17 | idem; o `input_test` do Game Boy vazava 7 MB | ROM de `0x150` bytes, de um banco, de três bancos e tipo de cartucho sem suporte: recusadas e **sem vazamento** (verificado com `detect_leaks=1`) |
| ARM7 e alocações do 3D | C04, C17 | idem | um ARM7 de 4 GB (que não terminava) é recusado na hora |
| timers por byte | C12 | idem | `0x1234` e o byte alto `0x56` viram `0x5634`; zero no byte alto do controle não desliga o timer (ARM9 e ARM7) |
| `SMLALxy` | C14 | idem | acumulador `0x7FFFFFFF:FFFFFFFF` mais 1 dá `0x80000000:00000000` |
| janela mínima do DS | G5 | idem | na menor janela as duas telas cabem inteiras nas duas disposições (vertical 320 x 384, lado a lado 512 x 360) |
| ponteiro do relógio do Emerald | C01 | idem | `0xFFFFFF66` mais `0x98` dava `0xFFFFFFFE` e lia fora da EWRAM; agora só o horário do console |
| `BitUnPack` e `Huffman` | C03 | idem | largura 0 ou 3 volta sem escrever; árvore sem folha desiste em poucas palavras |
| `Div` | C14 | idem | `INT32_MIN / 1` dá `0x80000000` no valor absoluto |
| `RegisterRamReset` e `SoftReset` | C08, C07 | conferidos contra o **mGBA** com o mesmo estado sujo | ver abaixo |

### `RegisterRamReset` e `SoftReset` contra o mGBA

Os executores (`docs/analise-referencias-2026-10-18/cpu/gba/rst_gba_mgba.c`, `rst_gba_ours.c`, `rstgen.h`, `rstcmp.sh`) sujam todos os registradores de E/S (sem ligar DMA, temporizador, interrupção nem som), as memórias e o seletor de `0x03007FFA`, chamam o `SWI` e comparam registradores de E/S, hash das memórias e PC. Diferenças **medidas** antes do conserto, para cada bit de `r0`:

- o mGBA **sempre** deixa `DISPCNT = 0x0080` (vídeo em branco forçado), com ou sem o bit de registradores; o nosso só o fazia com o bit `0x80`;
- bit `0x20` (porta serial): `RCNT = 0x8000`, `SIOMULTI0/1` e `SIOMLT_SEND` zerados, `SIOCNT = 0x0004`;
- bit `0x40` (som): a **RAM de onda** também é apagada (a nossa ficava);
- bit `0x80` (demais): o controle dos 4 DMAs e dos 4 temporizadores (que os desliga), `IE`, `IME` e `WAITCNT` vão a zero (os nossos ficavam sujos);
- as memórias (bits `0x01` a `0x10`) **já eram iguais**;
- `SoftReset`: o mGBA lê o seletor de `0x03007FFA` **antes** de apagar os `0x200` bytes do fim da IWRAM (seletor 1 vai à EWRAM, 0 à ROM); o nosso lia depois, então voltava sempre à ROM.

Depois do conserto, as 11 combinações de bits (inclusive `0xFF`, `0xFE` e `0x7F`) e três sementes diferem só nas leituras que **já diferiam sem reset nenhum** (máscaras de leitura de `0x002`, `0x004`, da porta serial e de `0x154` a `0x158`; por exemplo o mGBA lê `0x0004` em `SIOCNT` depois do reset e o nosso `0`, o bit SI que só mexe com cabo). Duas ressalvas **não verificadas contra o aparelho**: o mGBA termina o `SoftReset` em modo usuário (`0x10`) por causa do BIOS substituto dele, e o nosso em modo sistema (`0x1F`, o que a GBATEK descreve); mantive o nosso.

## O que foi verificado

| | Antes | Agora |
| --- | --- | --- |
| `make test` | GB 393, GBC 501, GBA 588, DS 806 | GB **415**, GBC **525**, GBA **620**, DS **829** (nenhuma falha) |
| `make test-roms` | GB 72/72, GBC 95/95, DS 23/23, GBA todas | **igual** |
| `make all-games` e `make capturas BASE=docs/referencia` | IGUAIS (60 imagens) | **IGUAIS** (as 60; a mudança no `RegisterRamReset` não mexeu em nenhum dos 5 jogos de GBA) |
| mutação | GB 50, GBC 65, GBA 73, DS 148 | GB **58**, GBC **74**, GBA **89**, DS **156**, **todos pegos por teste** (o `bios-bitunpack-zero` do DS por tempo esgotado, como antes); 3 mutantes antigos (`alinha-ponteiro`, `tempo-reenchimento`, `tempo-dma-substitui`) foram **recusados** pelo harness depois que o código mudou e foram atualizados |
| ASan e UBSan | as suítes e os 20 jogos, vazamentos desligados | as suítes e os 20 jogos com os **vazamentos ligados** (3.000 quadros no Game Boy e no Color, 1.400 no GBA e no DS, o DS também com `POKE_DS_TIMING=1`): **0 relatórios** |

Os vazamentos ligados acharam dois `cart_init` dos testes do DS que não liberavam o save (só nos testes); foram corrigidos. O `input_test` do Game Boy deixou de vazar.

## O que **não** foi feito

| Item | Por quê |
| --- | --- |
| Comparar uma **batalha** do GBA e do DS com o mGBA e o melonDS | não existe save de GBA seu (as pastas de saves de FireRed, LeafGreen, Ruby e Sapphire estão vazias e eu não crio saves nelas), e o sorteio da batalha depende de um alinhamento de quadro que a comparação não garante (±1 quadro); continua **inconclusivo** |
| Relógio no **Silver** | a cópia do save real não mostra a opção CONTINUE na tela de título (o menu sai só com NEW GAME e OPTION), então não dá para chegar à tela com a hora; o código é o mesmo do Gold e do Crystal, que estão verificados |
| Relógio no **Sapphire e no Emerald** | sem saves; o código do Ruby (verificado) é o mesmo, e o do Emerald (ponteiro) está coberto por teste em memória sintética, agora também com ponteiros fora da faixa |
| **R2** (trava do save que não pôde ser criada) e **R6** (som a 0,1x) | não entraram na lista do que vale a pena; seguem abertos |
| **C15** (rodapé de relógio inválido do Color) | não estava na lista; segue aberto |
| **DS-11** | só por medição, sem decisão nova |

### Time Capsule e troca entre versões

Nada precisou ser implementado para **conectar**: a conexão decide só pela geração, então Ruby, Sapphire, Emerald, FireRed e LeafGreen já se conectam entre si, e Red/Blue/Yellow com Gold/Silver/Crystal (a Time Capsule) conectam usando o mesmo `--link-sock CAMINHO` nas duas janelas. **Medido:** Red e Crystal com o mesmo ponto de encontro terminam 200 quadros em 0,17 s (conectados em passo travado); com os pontos de encontro de cada geração esperam 10,9 s (o limite de espera do modo sem janela). **Não verificado:** uma troca de verdade pela Time Capsule, e uma troca entre versões diferentes do GBA (só jogos iguais foram trocados).

## Ambiente

A pasta de trabalho (`SCR`) sumiu entre as sessões, como o [guia](guia-revisao-de-conformidade.md#42-pasta-de-trabalho) avisa. O mGBA (commit `9660a668…`) foi refeito a partir do repositório com o `cmake` e o `ninja` do SDK do flatpak (`flatpak run --filesystem=/tmp --filesystem=home --command=bash org.freedesktop.Sdk//25.08 ...`) e **`-DBUILD_LTO=OFF`**: com o LTO ligado a biblioteca compilada pelo GCC 15 do SDK não linkava com o GCC 13 do sistema. O melonDS não foi refeito (nada desta rodada o exige).

## Commits

Dezesseis commits de código, testes e ferramentas, um por unidade de trabalho, mais o dos documentos:

1. `1bc3364` `fix(gb,gbc,gba,nds)`: erro ao gravar o save avisa o usuário numa caixa de mensagem (R3).
2. `2cf3ea5` `fix(gb,gbc,gba,nds)`: save de tamanho inesperado copiado para `.orig` e o DS nunca sobrescreve um backup `.invalido` (C05, C06).
3. `be0edbf` `fix(gb,gbc,gba)`: a carga recusa ROM curta, confere as alocações e devolve a memória (R1, C16, C17).
4. `249906a` `fix(nds)`: escrita de 8 bits nos timers (C12).
5. `4965fb8` `fix(nds)`: `SMLALxy` (C14).
6. `41b3ab3` `fix(nds)`: ARM7 fora do arquivo e alocações do 3D (C04, C17).
7. `431221e` `fix(gba)`: ponteiro do relógio do Emerald em 64 bits (C01).
8. `8af8454` `fix(gba)`: `BitUnPack` e `Huffman` sem travar (C03).
9. `78b69fb` `fix(gba)`: `Div` de `INT32_MIN` por 1 (C14).
10. `580e770` `fix(gba)`: `RegisterRamReset` como o mGBA (C08).
11. `2101941` `fix(gba)`: `SoftReset` lê o seletor antes de apagar (C07).
12. `edc903e` `fix(nds)`: janela mínima por disposição (G5).
13. `4333561` `test(nds)`: os testes de save liberam o que alocam.
14. `9ab5fba` `test(gba)`: executores e comparador do reset contra o mGBA.
15. `c4b34e6` e `bc2ed3e` `test(gba)` e `test(nds)`: os mutantes recusados acompanham o texto novo.

(Doze são correções e quatro são testes e ferramentas.)
