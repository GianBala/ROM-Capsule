# Nintendo 3DS: o que falta

Atualizado em 23/12/2026. O que existe está em [nintendo-3ds.md](nintendo-3ds.md), o estado de cada jogo em [jogos.md](../jogos.md#painel-de-status-do-3ds-23122026), e a lista antiga, item a item, em
[nintendo-3ds-historico.md](nintendo-3ds-historico.md).

**A meta:** os 8 jogos Pokémon fazem no nosso motor o que fazem no Azahar 2126.2 (só referência; nenhum código dele entra aqui), do título até salvar e continuar, com imagem e som medidos.

## O critério, e onde ele está

| Critério | Estado |
| --- | --- |
| Introdução, mundo, uma batalha, menu, salvar e continuar nos 8 jogos | feito |
| Imagem igual à do Azahar, dentro da tolerância escrita | feito para a primeira tela, o mundo e o menu, e para uma batalha do Ultra Sun e uma do Omega Ruby; faltam as do X e do Y e as introduções |
| Som igual ao do Azahar | feito num ponto do mundo de cada jogo (correlação de 0,993 a 1,000); duas diferenças conhecidas, abaixo |
| Testes, mutações, sanitizadores e fuzz | feito |
| Tempo real | feito no computador de referência, com 4 threads de desenho ou mais; não medido em outros |
| Launcher, `.exe` e AppImage | feito (o launcher nos dois sistemas, os oito `.exe`, a AppImage do X) |
| Fichas por jogo com o que foi e o que não foi verificado | feito |

## Verificar

1. **A história depois da primeira batalha e do primeiro save**, em todos os jogos. O motor avisa no terminal quando um jogo pede um comando que ele não tem (`--headless` lista no fim).
2. **Cenas próprias de cada geração:** Mega Evolução, Reversão Primitiva e voo da Latias e do Latios, Pokémon-Amie, Super Training, Z-Moves, Poké Finder, Refresh, Festival Plaza, Ultra Wormhole, créditos.
3. **Batalhas contra o Azahar:** foram comparadas a do Ultra Sun (diferença média de 0,2 a 0,4 em 255) e a do Omega Ruby, com golpes, partículas e sombras (0,12). A do X e a do Y não: o save usado está longe da
   primeira batalha. O motor gráfico deles é da mesma geração do Omega Ruby, mas isso é indício, não prova. As introduções também: a comparação para na escolha do idioma.
4. **Computadores mais fracos:** todos os tempos são de um Ryzen 7 5800X3D. O Ultra Sun e o Ultra Moon têm a menor folga (1,6 vez no mundo), e com 2 threads de desenho nem o X chega ao tempo real.
5. **Alta resolução em outras placas:** só foi medida numa RTX 4060. Faltam Intel, AMD e o Linux com placa de verdade, e uma placa integrada, em que a resolução automática tem de achar sozinha o que cabe.
6. **Linux com janela e som de verdade** (sem janela, imagem e velocidade já foram conferidas), e as AppImages dos outros sete jogos.
7. **`.exe` de um jogo só com duplo clique**, SmartScreen e antivírus com um arquivo de 1,7 a 3,5 GiB.

## Diferenças conhecidas

1. **Agudos do X e do Y:** 3,5 dB abaixo do Azahar acima de 10 kHz. Usamos a interpolação polifásica com as tabelas do firmware; essa versão do Azahar usa a linear. Só uma gravação de um console decide.
2. **Canal direito do Ultra Sun** entre 1,6 e 3,2 kHz: 2,35 dB abaixo. Não investigado.
3. **Arredondamento da GPU:** seguimos os renderizadores de hardware do Azahar (o valor mais próximo). Nada foi medido num console. A posição dos vértices é a exceção: usamos 1/1024 de pixel, porque o 1/16 suposto pelo Azahar abre frestas nas emendas do cenário.
4. **Endereço de textura nulo** (bochechas do personagem no X e no Y): a textura sai transparente; no console a unidade repete a última cor lida.
5. **Tempo de leitura do cartucho:** cada leitura custa 0,6 ms mais 95 ns por byte, a [média medida por terceiros](https://gist.github.com/B3n30/ac40eac20603f519ff106107f4ac9182) em consoles O3DS e O2DS. O tempo de cada cartucho varia, e nós não medimos nenhum. Sem custo nenhum, o Ultra Sun travava em tela preta em dois lugares.

## Não existe no motor

| Recurso | Consequência |
| --- | --- |
| Global Link, Game Sync, Rating Battles e competições oficiais | o jogo recebe a resposta de "não há"; o resto da conexão existe desde 25/12/2026 ([conexao-entre-janelas.md](../conexao-entre-janelas.md#nintendo-3ds-x-a-ultra-moon)) |
| Microfone, giroscópio e acelerômetro | o Game Chat conecta, sem voz; nada mais depende deles até onde se jogou |
| Applets do sistema (teclado de software, menu HOME) | os 8 jogos usam o próprio teclado até onde se jogou; só o aviso de erro tem tela |
| Reverb, atraso, compressor e surround do DSP | nenhum jogo os pediu até onde se mediu; o motor conta se alguém pedir (`PN_DSPSTAT=1`) |
| Gás (o efeito de fumaça volumétrica da GPU) | idem |
| 3D estereoscópico | fora do objetivo |
| Importar o save do Azahar ou de um console | o save é o nosso (`PFS3`); a conversão é possível, porque o arquivo `main` do jogo está dentro dele |

## Ferramentas

- **O comparador com o Azahar** (roda o mesmo filme de comandos nos dois, com o mesmo save e o mesmo relógio, e compara imagem e som) existe só como scripts de trabalho, fora do repositório.
- **Compilar com Clang e MSVC** nunca foi tentado neste motor.
