# Visão geral

## O que é

O Pokemon-Native transforma 20 jogos de Pokémon (Game Boy, Game Boy Color, Game Boy Advance e Nintendo DS) em 20 AppImages para Linux: um
arquivo por jogo, que abre numa janela nativa com duplo clique, sem instalar nada. Cada AppImage carrega a ROM do jogo dentro dele, a
biblioteca SDL2 e um emulador escrito para este projeto. Os emuladores são quatro (um por sistema) e foram escritos do zero em C; a única
dependência de código é o SDL2.

| Sistema | Jogos | Motor |
| --- | --- | --- |
| Game Boy | Red, Blue | CPU SM83, vídeo por linha, 4 canais de som, cartuchos MBC3 e MBC5 |
| Game Boy Color | Gold, Silver, Crystal, Yellow | o mesmo SM83 com o modo Color, relógio do MBC3 e velocidade dupla (o Yellow roda aqui e conecta como Game Boy, para trocar com Red e Blue) |
| Game Boy Advance | FireRed, LeafGreen, Ruby, Sapphire, Emerald | ARM7TDMI (ARM e Thumb), BIOS simulada, Flash 128 KiB, relógio S-3511A |
| Nintendo DS | Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2, White 2 | ARM9 e ARM7, duas telas e toque, 2D, 3D por software, som de 16 canais |

"Nativo" aqui significa um executável Linux próprio, sem Wine nem emulador externo: o programa **emula o console** e carrega a ROM; não é uma recompilação do código
dos jogos (por isso o desempenho e a compatibilidade dependem do motor).

Em comum, todos têm: teclado e controle (até 4, com remapeamento), menu de configurações (Esc), turbo e câmera lenta, volume, perfis para
abrir duas cópias do mesmo jogo, trava contra abrir o mesmo save duas vezes, relógio configurável (da segunda geração em diante), modo
sem janela para testes, integração com o desktop e save gravado de forma atômica. O Game Boy, o Game Boy Color e o Game Boy Advance
ainda têm o "cabo link" entre duas janelas, que permite trocar Pokémon; o DS não tem.

## Escopo

**Dentro do escopo**
- Rodar os 20 jogos em Linux x86_64, em tempo real, com som, teclado, controle e (no DS) o mouse como caneta.
- Empacotar cada jogo num AppImage independente, com a ROM embutida, ícone e integração com o desktop.
- Salvar o progresso como o cartucho faria (bateria, Flash) e deixar o jogador acertar o relógio do console.
- Testar tudo o que dá para testar sem ROM de jogo, e conferir os jogos reais com capturas e execuções.

**Fora do escopo (decisão, não esquecimento)**
- Distribuir ROMs, BIOS ou AppImages (a ROM é do usuário e vai dentro do arquivo gerado: uso pessoal).
- macOS. O Linux x86_64 é a plataforma de referência; o Windows 10/11 x64 tem um empacotamento próprio (`.exe`), com os testes automáticos só no Linux.
- Save states, trapaças, gravação de vídeo, filtros de imagem além dos do menu do DS.
- Super Game Boy (a ROM roda como Game Boy normal, sem a moldura), Wi-Fi e infravermelho do DS, EEPROM e sensor solar do GBA.
- Precisão de ciclo: o Game Boy e o Game Boy Color contam o tempo por instrução, o GBA e o DS por fatias de ciclos. Os jogos de Pokémon
  funcionam assim; ROMs de temporização fina podem não.

## Premissas e aviso legal

- Nenhum arquivo deste projeto contém ou baixa jogos. A ROM de cada jogo vem do usuário e fica em `Pokemon-<Jogo>/rom/`, que o
  `.gitignore` bloqueia (junto com `dist/`, `build/`, `*.AppImage` e `*.sav`).
- Um AppImage gerado contém a ROM (e o ícone usa arte de terceiros): serve para uso pessoal e não deve ser distribuído.
- O código dos emuladores, do menu, da conexão e dos scripts é próprio. Dependências: SDL2 (embutida no AppImage) e a fonte DejaVu Sans
  Mono, rasterizada em bitmap pelo `common/scripts/gen-font.py` (licença Bitstream Vera, que permite embutir).
- As ROMs de teste de terceiros (Blargg, Mooneye e outras do pacote c-sp, jsmolka/gba-tests, rockwrestler do DS) são baixadas para `build/` com o
  SHA-256 conferido e nunca entram no repositório; cada uma segue a licença do seu autor.
- Não há BIOS oficial em lugar nenhum: o Game Boy e o Game Boy Color começam do estado pós-boot, o GBA e o DS usam BIOS simulada em C (HLE).

## Alvo e ambiente

| Item | Valor |
| --- | --- |
| Sistema | Linux x86_64; desenvolvido e testado no Zorin OS 18 (base Ubuntu 24.04, glibc 2.39), sessão Wayland com o SDL usando X11 |
| Para compilar | `gcc` 13, `make`, `pkg-config`, `libsdl2-dev` 2.30, `python3` com Pillow (ícones e fonte) |
| Para empacotar | `curl`, `sha256sum`, `ldd`, `awk` e o `appimagetool` 1.9.1 (baixado e conferido pelo script) |
| Para executar um AppImage | `libfuse2` (no Ubuntu 24.04, `libfuse2t64`) |
| Para os testes de janela real | `Xephyr` e `python-xlib` (num venv) |
| Opcionais | `gio` (ícone do arquivo), `xprop`/`xwininfo` (conferir a janela), `numpy` (análises de áudio antigas) |

## Linha do tempo

O projeto foi feito entre 15 e 18 de outubro de 2026, em etapas que cada uma reaproveitou o método da anterior:

1. **Game Boy (Red).** Primeiro emulador, primeiro AppImage e a "receita" de empacotamento.
   Depois Blue e Yellow, copiando a pasta e trocando a identidade; o Yellow trouxe o MBC5 (e em 12/11/2026 passou ao motor do Color, para ter as cores por tile).
2. **Game Boy Advance.** Motor novo (ARM7TDMI) para FireRed, LeafGreen, Ruby, Sapphire e Emerald, com 9 ROMs de teste de terceiros.
3. **Game Boy Color.** O motor do Game Boy ganhou o modo Color, o relógio do MBC3 e a prova com 23 ROMs de teste (Gold, Silver, Crystal).
4. **Nintendo DS.** Outro motor novo (ARM9/ARM7, 2D, 3D, som, toque) para os nove jogos, seguido de uma revisão completa do código com
   ASan/UBSan e fuzzers.
5. **Rodada de melhorias (17 e 18/10).** Nome por jogo, ícone com cantos arredondados e contorno, `.gitignore`, perfis e trava do save,
   menu "Data e hora", troca de Pokémon entre duas janelas; depois, as correções do relógio (GBC, GBA e dois defeitos do RTC do DS).
6. **Unificação do código (18/10).** As 20 cópias do código viraram um motor por sistema, código comum e uma pasta enxuta por jogo
   (ver [arquitetura.md](arquitetura.md) e [decisoes.md](decisoes.md)).
7. **Documentação (esta pasta).**
8. **Revisões independentes (18/10).** Duas análises reproduziram defeitos de código e de processo; os dois que eram das entregas recentes (capturas e alvo
   padrão do Makefile) foram corrigidos e os demais estão em [defeitos-conhecidos.md](defeitos-conhecidos.md).

## Tamanho

Medido em 18/10/2026 (`wc -l` nos arquivos de `src/` e `tests/`, sem os gerados `icon.h` e `font.h`):

| Parte | Arquivos | Linhas | Só o código-fonte (`src/`) |
| --- | --- | --- | --- |
| `systems/gb` | 9 | 1.292 | 1.117 |
| `systems/gbc` | 11 | 2.216 | 1.511 |
| `systems/gba` | 14 | 3.782 | 2.541 |
| `systems/nds` | 20 | 8.291 | 5.181 |
| `common/` (código, testes e scripts) | 24 | 3.130 | 1.736 |

Somando só os arquivos C e H (código, testes e a fonte do menu, sem os ícones gerados): 69 arquivos e 18.179 linhas. Antes da unificação eram 531
arquivos e 138.673 linhas, porque cada um dos 20 jogos tinha a sua cópia do motor e dos testes.

## Estado

- Os 20 AppImages foram gerados e executados sem janela com a ROM embutida conferida por SHA-256.
- O repositório git local tem histórico desde 21/10/2026 (branch `main`, criado com 82 commits; nada de ROM, AppImage, `build/` ou save entrou). O
  `.gitignore` da raiz também foi conferido num espelho temporário.
- Duas revisões independentes de 18/10/2026 reproduziram defeitos de código que seguem abertos ([defeitos-conhecidos.md](defeitos-conhecidos.md)); a validação delas
  está em [validacao-das-analises-2026-10-18.md](validacao-das-analises-2026-10-18.md) (25 de 29 achados confirmados, 1 contestado). A evidência atual sustenta
  compatibilidade **parcial**: os 20 jogos abrem, mostram a introdução e (onde foi verificado) salvam e continuam, mas não foi demonstrado que cada um possa ser
  jogado do começo ao fim com segurança para os saves.
- O que foi e o que não foi verificado em cada jogo está em [jogos.md](jogos.md) e em
  [testes-e-verificacao.md](testes-e-verificacao.md#matriz-do-que-foi-verificado); as lacunas, em
  [limitacoes-e-futuro.md](limitacoes-e-futuro.md).
