# Limitações e trabalho futuro

O que o projeto **não** faz, o que **não** foi verificado e o que seria o próximo passo. Nada aqui é escondido nas outras páginas; esta reúne tudo.

> Além das limitações abaixo, as revisões independentes de 18/10/2026 reproduziram **defeitos de código** (ROM truncada aceita, trava do save que pode
> falhar em silêncio, erros de gravação que não chegam à interface, comportamento indefinido na CPU do GBA, entre outros). Estão catalogados, com
> prioridade e estado, em [defeitos-conhecidos.md](defeitos-conhecidos.md). **Eles têm precedência sobre o resto deste documento na ordem de trabalho.**

## O que nunca foi verificado

| Item | Situação |
| --- | --- |
| Som ouvido por uma pessoa | só há verificações numéricas (razão de RMS e espectro contra o mGBA e o melonDS, pico, ausência de corte, calibração de tons no DS) |
| Controle físico | só o controle virtual do SDL; um controle real foi reconhecido pelo SDL em um teste, mas nenhum botão real foi apertado |
| Aparência do ícone na barra de tarefas, na pasta e na área de trabalho | os arquivos e atributos foram conferidos, a aparência não foi vista |
| Outras distribuições Linux e glibc mais antiga | só o Zorin OS 18 (Ubuntu 24.04, glibc 2.39) |
| Comparação com aparelhos reais | nenhum motor foi comparado com um console |
| Jogos terminados do começo ao fim | nenhum |

## Por jogo

- **Salvar e continuar** foi verificado em todos os jogos (HeartGold, SoulSilver, White, White 2 e Platinum em 21/10/2026, nas três combinações com o melonDS: nosso grava e nosso lê, nosso grava e o melonDS lê, o melonDS grava e nosso lê; ver a matriz em
  [testes-e-verificacao.md](testes-e-verificacao.md#matriz-do-que-foi-verificado) e [conformidade-2026-10-21.md](conformidade-2026-10-21.md#salvar-no-jogo-e-continuar-nos-jogos-de-ds)).
- **Batalha do DS comparada com o melonDS:** a do White (primeiro combate, por roteiro) é inconclusiva: os primeiros quadros diferem 0 a 4% e depois divergem pelo RNG do combate; falta um jeito de igualar o RNG nos dois lados.
- **Crystal, caixa "Boy/Girl" (quadros 640/641):** a ordem em que os três terços do mapa de fundo são copiados difere do mGBA (fase de um ciclo de 3 quadros). As contagens de VBlank, STAT e timer e o HDMA por linha são iguais; a primeira divergência é uma interrupção de timer ~100 *dots* diferente. **Não resolvido**; só se vê nessa caixa.
- **Color, APU, canal 2:** `ch2_init_reset_length_counter_timing_nr52_2` (Gambatte) passou a falhar depois de o `DIV` inicial do Color ser corrigido (o `DIV` errado escondia a lacuna). Sem efeito conhecido em jogo.
- **DS, infravermelho:** o nosso motor ignora o prefixo `0x00` e funciona, mas falta o ID do IR (`0x08` → `0xAA`); só o Pokéwalker usa.
- **Batalha jogada** só foi vista no Gold e no FireRed.
- **HeartGold:** o menu Start não abre no quarto, **e o melonDS faz o mesmo** ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): é comportamento do jogo.
- **Relógio igual ao PC:** não conferido no Silver (mesmo código do Gold e do Crystal); em Sapphire e Emerald só a varredura da ROM e testes sintéticos;
  nos jogos de DS só o Diamond (Cartão de Treinador).
- **Saves de DS criados antes de 18/10/2026** mostram a data de início "Jan. 01, 2000" no Cartão de Treinador (defeito do RTC já corrigido; a data
  é gravada no save na criação do jogo, então só um jogo novo mostra a data certa).
- **Troca entre janelas** só foi feita de verdade em Red↔Red, Gold↔Gold e Ruby↔Ruby; combinações entre jogos diferentes e batalhas por cabo não
  foram testadas.

## Limitações dos motores

| Sistema | Limitação |
| --- | --- |
| Game Boy | só MBC3 e MBC5; sem Color nem Super Game Boy (os tons do DMG são 0/85/170/255, os do mGBA 0/82/173/255); sem relógio do cartucho; STOP como NOP. A CPU, o timer, o DMA de OAM, o STAT e o bloqueio da VRAM e da OAM são por ciclo de máquina (Mooneye 60 de 75; o mGBA passa 57) |
| Game Boy Color | sem as paletas automáticas que o Color aplica a ROMs só de Game Boy original; sem Time Capsule nem Mystery Gift; MBC1, 3 e 5 apenas. Mooneye 60 de 75 (o mGBA 55) |
| Game Boy Advance | sem EEPROM nem sensor solar; temporização por ciclo como a do mGBA (esperas por região, pré-busca, DMA, temporizadores, estol da VRAM: totais iguais nos programas aleatórios, cenas a 0,00%; o DMA roda inteiro de uma vez em vez de espalhado pelo tempo, **não medido** em 21/10/2026; o instante em que cada linha é desenhada, a janela vertical e o fundo ligado no meio do quadro são iguais aos do mGBA, medidos por programas de efeito raster); sem `SoundDriverGetJumpList` (precisa das rotinas do BIOS); batalha, HBlank, clima e sprites afins só vistos em jogo no FireRed; escritas no RTC ignoradas (exceto o status) |
| Nintendo DS | sem cache nem temporização do barramento e do DMA (o jogo chega à abertura cerca de 25 quadros antes do melonDS e um DMA de HBlank muito longo perde menos disparos: não é perda para o jogador); a linha, o HBlank, os objetos pré-desenhados, o latch do `DISPCNT`, as pilhas de matriz, o `BOX_TEST`, a captura de tela e de som e o mixer seguem o melonDS; sem a FIFO de comandos do 3D com tempo, sem o modo 3 da FIFO de exibição e sem a fonte B da captura de tela pela memória principal; tabelas de seno, altura e volume da BIOS do ARM7 por fórmula (iguais às do BIOS livre do melonDS; não conferidas contra um dump do BIOS real); Wi-Fi sem rede, microfone fictício, recursos do DSi ignorados; reinício por SWI 0 zera a RAM (o aparelho preserva parte); save de Flash de 512 KB para os nove jogos (como a tabela do melonDS) |

## Fora do escopo

Windows e macOS; save states; trapaças; gravação de vídeo; distribuição de ROMs, BIOS ou AppImages; Super Game Boy; Wi-Fi e infravermelho do DS;
EEPROM e sensor solar do GBA; os arquivos `.3ds` (outro console).

## Trabalho futuro

Em ordem aproximada de valor para o jogador:

0. **Corrigir os defeitos P1 de [defeitos-conhecidos.md](defeitos-conhecidos.md)** (carregamento de ROM e de save, trava, erros de gravação, travamentos e
   aritmética indefinida do GBA, cabeçalho do ARM7) e rodar as suítes sob sanitizadores **com** vazamentos habilitados.
1. **Completar a verificação em jogo** dos jogos marcados com "—" na matriz: uma batalha em cada sistema e o relógio no
   Silver, Sapphire, Emerald e em mais um jogo de DS. (Salvar e continuar já está completo.)
2. **Ouvir o som** e, se preciso, ajustar volume e tabelas (DS); testar com um controle físico.
3. **ROMs de teste que faltam:** uma suíte de temporização do GBA (as de som e de temporização do Game Boy já são usadas: `dmg_sound`, `cgb_sound`, Mooneye, `mem_timing`).
4. **Fundir os núcleos do Game Boy e do Color** num motor só, com o modo Color ligado pelo cabeçalho. Ganho: cerca de 1.200 linhas a menos e um motor só para
   as ROMs de teste. Risco: mexe em Red, Blue e Yellow (já verificados) e muda os tipos de cartucho aceitos pelo motor do Game Boy (MBC1 e sem MBC
   passariam a ser aceitos). Critério para fazer: capturas idênticas para os três jogos e os testes de cartucho atualizados de propósito.
5. **Unificar os testes de controles de GBA e DS** com os do Game Boy numa suíte guiada pela tabela `BUTTONS` (hoje só Game Boy e Color compartilham).
6. **Conexão entre jogos diferentes** (Gold↔Crystal, Ruby↔Sapphire, Ruby↔FireRed) e batalhas por cabo; Time Capsule.
7. **Precisão do DS:** temporização do barramento e dos caches (decisão do usuário: deixaria o carregamento mais lento) e a FIFO de comandos do 3D com tempo. O 3D já é igual ao do melonDS nos testes.
8. **EEPROM do GBA** (se algum jogo futuro a usar) e Super Game Boy.
9. **Repositório git:** o histórico existe desde 21/10/2026 (branch `main`, criado com 82 commits: 15 da base e 67 das duas primeiras revisões de conformidade, em Conventional Commits e
   um por unidade de trabalho; ver [conformidade-2026-10-20.md](conformidade-2026-10-20.md#commits); a terceira revisão, de 21/10/2026, acrescentou 9 commits e os documentos: [conformidade-2026-10-21.md](conformidade-2026-10-21.md#commits)). Os próximos commits seguem a mesma regra. O `.gitignore` da raiz foi conferido num espelho. Se houver integração contínua, ela pode rodar `make test`, `make test-roms`, `make fuzz-clock` e `make capturas BASE=docs/referencia`.
10. **Decididos em 21/10/2026, ainda não feitos:** (a) o bit "ocupado" de `DIVCNT`/`SQRTCNT` e a FIFO de exibição do DS (modo 3 e fonte B da captura pela memória principal) iguais ao melonDS; (b) Red, Blue e Yellow **coloridos**. **Decididos que não:** barramento e cache do DS, outros MBCs.
    **Pendente:** a licença. Detalhes em [guia-revisao-de-conformidade.md](guia-revisao-de-conformidade.md#9-decisões-do-usuário-registradas).
11. **Outras distribuições Linux:** testar em mais de uma e, se precisar, embutir mais bibliotecas.
