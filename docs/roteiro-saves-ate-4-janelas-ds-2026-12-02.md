# Roteiro dos saves que faltam para fechar as até 4 janelas do DS (2/12/2026)

Este roteiro é a seção 9 do [plano](plano-ate-4-janelas-ds-2026-12-01.md) em forma de passo a passo: o que o **usuário** prepara para o resto ser validado.
O que já está feito e medido está em [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds).

## Regras (valem para todos os saves abaixo)

1. **Não mexer nos perfis que já existem.** Hoje existem o perfil 1 de todos os jogos, Black perfil 2 e 3, White perfil 2 e Black 2 perfil 2. Todos os saves novos são **perfis novos**.
2. **Um save novo é uma cópia do perfil 1 com outro nome, jogada depois até o ponto pedido.** Com os jogos fechados, na pasta `saves` do jogo
   (`E:\Documentos\PokemonCapsule\Pokémon <Jogo>\saves\`), copiar `pokemon-<jogo>.sav` para `pokemon-<jogo>-perfilN.sav` (o N da tabela).
   Um perfil sem arquivo começa um jogo novo, por isso a cópia vem primeiro.
3. **Abrir o jogo no perfil N** (no launcher, escolher o perfil N e clicar em Jogar, ou apertar a tecla N), ir ao lugar pedido e **salvar pelo próprio jogo** (menu, Save).
   Só o Save do jogo grava a posição; savestate não serve. Fechar a janela normalmente.
4. **Depois de salvar, não abrir esse perfil de novo para jogar.** Cada vez que se joga, a posição muda e a cena deixa de servir. Abrir e fechar sem salvar não muda a posição.
5. Salvar **de frente** para a pessoa ou a máquina indicada, sem menu aberto e sem texto na tela.
6. Ao terminar um bloco, avisar com a lista dos arquivos prontos ("bloco 2 pronto"). Cada um é copiado para uma pasta de reserva antes do uso, e os pilotos só trabalham em cópias.

Se um jogo ainda não chegou ao ponto pedido na história, **pular aquele save** e avisar: a cena fica registrada como "não validada" e as outras seguem.

## Situação (2/12/2026, depois de o usuário entregar os blocos 1, 2, 3 e o Pokéathlon)

O que falta de tudo, com quem faz, está em [pendencias-ate-4-janelas-ds-2026-12-02.md](pendencias-ate-4-janelas-ds-2026-12-02.md).

| Bloco | Situação |
| --- | --- |
| 1 Spin Trade | **recebido e provado com 3 janelas** (`spin_n.py`: os 3 Ovos giraram, cada um para outra janela). Com 4 janelas continua sem save (não há perfil livre para um 4º Ovo) |
| 2 Coliseu | **recebido e provado** (`multi_n.py`: Multi Battle de 4 janelas, um turno nas 4, desistência e volta à arena). A batalha em dupla de 2 não precisou de save novo (o Multi cobre o grupo) |
| 3 Geração 5 | **conferido**: os 3 saves têm o Xtransceiver (Itens-chave da mochila) e o Entralink. Em **C-Gear > WIRELESS** estão os botões ENTRALINK e XTRANSCEIVER. O modo de rede local do Xtransceiver não achava o par (**resolvido em 7/12/2026**: só quem chama abre o Xtransceiver, e o amigo só vai para o save no salvamento completo pelo menu; ver N2 nas pendências); o Entralink abre |
| 4 Pokéathlon | o primeiro save estava no balcão da **admissão** ("Will you try the Pokéathlon?"), não no do Link; o save corrigido (balcão do Link Pokéathlon) foi **provado com 2 janelas**: o grupo se forma e as 2 chegam à escolha de Pokémon do percurso |
| 4 Poffin e concursos | **recebido em 4/12/2026 e provado com 2, 3 e 4 janelas** (`hearthome_n.py`; o concurso até o fim): os dois recursos têm multijogador local |

## Distribuição dos perfis, jogo por jogo

Nenhum jogo passa de 4 perfis.

| Jogo | Perfil 1 | Perfil 2 | Perfil 3 | Perfil 4 |
| --- | --- | --- | --- | --- |
| Diamond | já existe (Union Room) | Coliseu | Poffin | Concurso |
| Pearl | já existe (Union Room) | Coliseu | Poffin | Concurso |
| Platinum | já existe (Pal Park, **não mexer**) | Union Room com Ovo | Poffin | Concurso |
| HeartGold | já existe (Union Room) | Union Room com Ovo | Link Pokéathlon | Coliseu |
| SoulSilver | já existe (Union Room) | Union Room com Ovo | Link Pokéathlon | Coliseu |
| White 2 | já existe (Laboratório do Poké Transfer, **não mexer**) | cópia sem jogar | | |

## Bloco 1: Spin Trade, com um Ovo por jogador (3 janelas)

O Spin Trade é do Platinum, HeartGold e SoulSilver.

| Arquivo | Onde salvar | Equipe |
| --- | --- | --- |
| `pokemon-platinum-perfil2.sav` | de frente para a atendente da Union Room, no Centro Pokémon | 1 ou 2 Pokémon e **1 Ovo no último lugar da equipe** |
| `pokemon-heartgold-perfil2.sav` | idem (é o lugar em que o perfil 1 está hoje) | idem |
| `pokemon-soulsilver-perfil2.sav` | idem | idem |

- Cada Ovo deve ser **do próprio jogo** (não copiar um Ovo de um save para outro). A espécie de um Ovo não aparece na tela, e não precisa: a leitura é pelos bytes (PID e treinador de origem),
  que dizem que cada Ovo mudou de dono.
- O Ovo precisa estar na equipe (não na caixa) e no **último lugar**, para os pilotos de troca de sempre não o escolherem sem querer.
- **Spin Trade com 4 janelas** pediria um 4º Ovo, diferente dos três, num 4º save de Platinum, HeartGold ou SoulSilver, e nenhum deles tem perfil livre. Fica registrado como não feito,
  a não ser que o usuário abra mão do Link Pokéathlon do HeartGold e use o perfil 3 dele para esse Ovo (avisar se preferir assim).

## Bloco 2: Coliseu, batalha em dupla com 2 janelas e Multi Battle com 4

O Multi Battle é de 4 pessoas, 2 contra 2, e pede **pelo menos 3 Pokémon**. É o recurso de mais de duas janelas mais importante da geração 4.

| Arquivo | Onde salvar | Equipe |
| --- | --- | --- |
| `pokemon-diamond-perfil2.sav` | de frente para a recepcionista do Coliseu, no Centro Pokémon | 3 Pokémon ou mais, sem Ovo |
| `pokemon-pearl-perfil2.sav` | idem | idem |
| `pokemon-heartgold-perfil4.sav` | idem | idem |
| `pokemon-soulsilver-perfil4.sav` | idem | idem |

Com os quatro, o Multi Battle de 4; com dois deles, a batalha em dupla, que nunca foi testada.

## Bloco 3: Geração 5 (Xtransceiver, Entralink e Funfest)

O primeiro passo é **só conferir**, sem criar save:

1. Abrir, um de cada vez, **Black 2 (perfil 1)**, **Black 2 (perfil 2)** e **White 2 (perfil 1)** e ver se aparecem o **Xtransceiver** e a aba **Entralink** da C-Gear.
2. Avisar o resultado de cada um (tem ou não tem). O Xtransceiver já vem na mochila desde Aspertia City, e a C-Gear vem depois do primeiro ginásio (fonte: Bulbapedia), então qualquer save
   depois disso deve ter os dois. O que a busca não confirmou é o que libera o Funfest: se a aba do Entralink não mostrar missões, avisar o que aparece e em que ponto da história o save está.
3. Se **tem**, falta uma única cópia, sem jogar: `pokemon-white2.sav` para `pokemon-white2-perfil2.sav`. Assim há 4 janelas de Black 2 e White 2
   (dois de cada, com MACs diferentes). O White 2 do perfil 1 está no Laboratório do Poké Transfer e **deve continuar lá**, por isso a cópia.

O Xtransceiver não achava o par; **resolvido em 7/12/2026** com 2, 3 e 4 janelas (ver N2 em [pendencias-ate-4-janelas-ds-2026-12-02.md](pendencias-ate-4-janelas-ds-2026-12-02.md)).

## Bloco 4: Pokéathlon, Poffin e concursos (descobrir se existe multijogador local)

O resultado pode ser "esse recurso não tem multijogador local", e isso é um resultado válido. Fazer depois dos blocos 1 a 3.

| Arquivos | Onde salvar | Equipe e itens |
| --- | --- | --- |
| `pokemon-heartgold-perfil3.sav` e `pokemon-soulsilver-perfil3.sav` | no balcão do **Link Pokéathlon**, dentro da Pokéathlon Dome | 3 Pokémon ou mais; o jogo manda a primeira vez ao balcão "Single", então fazer antes um Pokéathlon individual |
| `pokemon-diamond-perfil3.sav`, `pokemon-pearl-perfil3.sav` e `pokemon-platinum-perfil3.sav` | **Poffin House** (Hearthome City), de frente para o fogão | Poffin Case e **4 bagas ou mais**, de tipos diferentes |
| `pokemon-diamond-perfil4.sav`, `pokemon-pearl-perfil4.sav` e `pokemon-platinum-perfil4.sav` | **Contest Hall** (Hearthome City), de frente para a recepção dos concursos | 2 Pokémon ou mais e um Poffin Case com Poffins |

Poffin e concursos ficam com 3 janelas (só há 3 jogos de Sinnoh); a 4ª só é pedida se o recurso aceitar 4 e valer a pena provar.
O Subterrâneo (a bandeira de 2) fica como regressão e **não pede save novo**.

## O que é feito com cada bloco

| Bloco | Cena |
| --- | --- |
| 1 | giro do Spin Trade com 3 janelas; os bytes dos Ovos dizem quem ficou com qual |
| 2 | batalha em dupla com 2 janelas e Multi Battle com 4, até o fim (vitória, derrota ou desistência) |
| 3 | Xtransceiver, Entralink e Funfest com 2, 3 e 4 janelas, e a causa de o Xtransceiver não achar o par |
| 4 | cada recurso com 2 janelas e, se aceitar, com 3; ou o registro "sem multijogador local", com a tela como prova |

## O que **não** depende de save novo

Não entram no roteiro porque os saves de hoje bastam:

- a batalha da Union Room com outras janelas dentro da sala (falta um roteiro que escolha o avatar certo);
- o bate-papo, a mistura de recordes e o desenho da Union Room com 3 e 4 janelas;
- os formatos de batalha da Union Room da geração 5 com 2 e 4 janelas;
- a queda e a entrada de uma janela no meio de uma sessão com jogos de verdade;
- o `e2e-link` no Linux e os ciclos sintéticos de TM-MP3 e TM-OVL do chip.

## Ordem sugerida, do que mais vale para o que menos vale

1. Bloco 3, o passo de conferir (5 minutos, e destrava o Xtransceiver).
2. Bloco 2 (Coliseu, 4 saves).
3. Bloco 1 (Spin Trade, 3 saves).
4. Bloco 4 (descobrir o que existe).

O que ficar sem save continua listado em [limitacoes-e-futuro.md](limitacoes-e-futuro.md) como não validado.
