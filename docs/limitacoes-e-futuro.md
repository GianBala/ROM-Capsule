# Limitações e trabalho futuro

O que o projeto **não** faz, o que **não** foi verificado e o que seria o próximo passo. Nada aqui é escondido nas outras páginas; esta reúne tudo.

> Além das limitações abaixo, as revisões independentes de 18/10/2026 reproduziram **defeitos de código** (ROM truncada aceita, trava do save que pode
> falhar em silêncio, erros de gravação que não chegam à interface, comportamento indefinido na CPU do GBA, entre outros). Estão catalogados, com
> prioridade e estado, em [defeitos-conhecidos.md](defeitos-conhecidos.md). **Eles têm precedência sobre o resto deste documento na ordem de trabalho.**

## O que nunca foi verificado

| Item | Situação |
| --- | --- |
| Som ouvido por uma pessoa | só há verificações numéricas (nível RMS, pico, ausência de corte, correlação com a referência decimada, calibração de tons no DS) |
| Controle físico | só o controle virtual do SDL; um controle real foi reconhecido pelo SDL em um teste, mas nenhum botão real foi apertado |
| Aparência do ícone na barra de tarefas, na pasta e na área de trabalho | os arquivos e atributos foram conferidos, a aparência não foi vista |
| Outras distribuições Linux e glibc mais antiga | só o Zorin OS 18 (Ubuntu 24.04, glibc 2.39) |
| Comparação com aparelhos reais | nenhum motor foi comparado com um console |
| Jogos terminados do começo ao fim | nenhum |

## Por jogo

- **Salvar e continuar** não foi verificado em Platinum, HeartGold, SoulSilver, White e White 2 (a revisão de fidelidade de 18/10 verificou os demais; ver a matriz em
  [testes-e-verificacao.md](testes-e-verificacao.md#matriz-do-que-foi-verificado)).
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
| Game Boy | sem Color nem Super Game Boy; sem relógio do cartucho nem halt bug; STOP como NOP; sem bloqueio de acesso à VRAM e à OAM; tempo por instrução |
| Game Boy Color | mesmas de tempo e vídeo; sem as paletas automáticas que o Color aplica a ROMs só de Game Boy original; sem ROMs de teste de som (`dmg_sound`, `cgb_sound`) nem de temporização (Mooneye, `mem_timing`); sem Time Capsule nem Mystery Gift |
| Game Boy Advance | sem EEPROM nem sensor solar; temporização por instrução, sem suíte de temporização; batalha, HBlank, clima e sprites afins só vistos em jogo no FireRed; escritas no RTC ignoradas (exceto o status) |
| Nintendo DS | sem cache nem temporização precisa do barramento (carregamentos mais lentos que no aparelho e uma faixa de ruído passageira na tela de baixo nos fades do título de Black e White 2); 3D aproximado (iluminação, anti-serrilhado, polígonos de sombra, modos 2 e 3 de geração de textura, ordem pelo W-buffer; sem o modo 3 da FIFO de exibição); tabelas de seno, altura e volume da BIOS do ARM7 aproximadas; Wi-Fi sem rede, microfone fictício, recursos do DSi ignorados; reinício por SWI 0 zera a RAM (o aparelho preserva parte); tamanho do save de Black 2 e White 2 presumido |

## Fora do escopo

Windows e macOS; save states; trapaças; gravação de vídeo; distribuição de ROMs, BIOS ou AppImages; Super Game Boy; Wi-Fi e infravermelho do DS;
EEPROM e sensor solar do GBA; os arquivos `.3ds` (outro console).

## Trabalho futuro

Em ordem aproximada de valor para o jogador:

0. **Corrigir os defeitos P1 de [defeitos-conhecidos.md](defeitos-conhecidos.md)** (carregamento de ROM e de save, trava, erros de gravação, travamentos e
   aritmética indefinida do GBA, cabeçalho do ARM7) e rodar as suítes sob sanitizadores **com** vazamentos habilitados.
1. **Completar a verificação em jogo** dos jogos marcados com "—" na matriz: salvar e continuar em todos, uma batalha em cada sistema e o relógio no
   Silver, Sapphire, Emerald e em mais um jogo de DS.
2. **Ouvir o som** e, se preciso, ajustar volume e tabelas (DS); testar com um controle físico.
3. **ROMs de teste que faltam:** `dmg_sound` e `cgb_sound` (som), Mooneye e `mem_timing` (temporização do Game Boy), uma suíte de temporização do GBA.
4. **Fundir os núcleos do Game Boy e do Color** num motor só, com o modo Color ligado pelo cabeçalho. Ganho: cerca de 1.200 linhas a menos e um motor só para
   as ROMs de teste. Risco: mexe em Red, Blue e Yellow (já verificados) e muda os tipos de cartucho aceitos pelo motor do Game Boy (MBC1 e sem MBC
   passariam a ser aceitos). Critério para fazer: capturas idênticas para os três jogos e os testes de cartucho atualizados de propósito.
5. **Unificar os testes de controles de GBA e DS** com os do Game Boy numa suíte guiada pela tabela `BUTTONS` (hoje só Game Boy e Color compartilham).
6. **Conexão entre jogos diferentes** (Gold↔Crystal, Ruby↔Sapphire, Ruby↔FireRed) e batalhas por cabo; Time Capsule.
7. **Precisão do DS:** temporização do barramento (acabaria com a faixa de ruído nos fades) e 3D mais fiel.
8. **EEPROM do GBA** (se algum jogo futuro a usar) e Super Game Boy.
9. **Repositório git:** o `git init` já foi feito (branch `main`, arquivos no índice, nenhum commit ainda); falta o primeiro commit, em Conventional Commits e
   um por unidade de trabalho. O `.gitignore` da raiz foi conferido num espelho. Se houver integração contínua, ela pode rodar `make test`, `make test-roms`, `make fuzz-clock` e `make capturas BASE=docs/referencia`.
10. **Outras distribuições Linux:** testar em mais de uma e, se precisar, embutir mais bibliotecas.
