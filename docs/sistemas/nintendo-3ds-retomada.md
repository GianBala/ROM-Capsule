# Retomada do porte para 3DS

Escrita em 22/12/2026. As transcrições das conversas do desenvolvimento (27/10 a 06/11/2026, no repositório antigo `Pokemon-Native`) não existem mais. Esta nota foi
reconstruída do histórico de pedidos, dos commits, do diff pendente e da documentação.

> **Atualização de 23/12/2026: esta nota é histórica.** O porte foi retomado e o estado atual está em [nintendo-3ds.md](nintendo-3ds.md) e [nintendo-3ds-pendencias.md](nintendo-3ds-pendencias.md): os 8 jogos
> passam pela introdução, pelo mundo, por uma batalha, pelo menu e pelo save, em tempo real, e estão no launcher. O travamento do X ao sair de casa, citado no fim, foi resolvido.

Fontes principais: [nintendo-3ds.md](nintendo-3ds.md) (estado e investigações) e [nintendo-3ds-pendencias.md](nintendo-3ds-pendencias.md) (o que falta, P0 a P3).

## Objetivo e regras combinadas

- Motor novo para os 8 jogos (X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun, Ultra Moon), com o mesmo padrão e experiência dos outros motores.
- Paridade medida contra o Azahar (pedido de 31/10: usar o mais novo, `E:\Emuladores\Azahar 2126.2 - 3DS`). Citra e Azahar são só referência; nada de código copiado.
- "100%": para cada jogo, introdução, mundo, batalha, menu e salvar/continuar; quadros e som conferidos com o Azahar; testes, mutações, sanitizadores e fuzz passando;
  AppImage e `.exe`; documentação por jogo.

## Linha do tempo

| Data | Pedido / marco |
| --- | --- |
| 28/10 | Plano do motor; rodada 1 (ROM, ARM11, kernel, IPC), depois GPU, som e frontend |
| 29/10 a 31/10 | Pendências do motor; Azahar novo como referência; lista completa de pendências |
| 31/10 a 03/11 | Quatro ajustes comuns a vários motores (toque, tela cheia, vsync/turbo, menus), feitos |
| 03/11 a 05/11 | Plano do 3DS: culling, iluminação, shader de geometria, testes, fuzz, sanitizadores, desempenho; travamento do X/Y resolvido |
| 06/11 | Últimos commits: filtros do DSP e ordem do `CreateMemoryBlock` |
| 17/11 | Migração para o ROM-Capsule, levando as alterações não commitadas |

Desde 06/11 o motor só recebeu mudanças gerais (pasta `games/`, idioma do menu, turbo 2x, remoção do vsync, atualização de mutantes).

## Onde paramos

Duas alterações não commitadas:

1. **`systems/3ds/mutations.py`:** as 14 mutações `dsp-filtro-*`. O código dos filtros já está commitado (`8bcbe61`). As mutações **nunca foram rodadas** (a rodada parou por falta de
   memória). Conferido em 22/12: as 14 têm texto único em `dsp.c`.
2. **`systems/3ds/src/pica.c`:** `PN_DRAWFRAME` passa a aceitar um intervalo (`A-B`) e o nome do arquivo ganha o número do quadro. O comentário cita achar o desenho que "risca a
   imagem". **Inferência:** era para investigar as listras verdes verticais no quarto do jogador no Sun (quadro 19.990), registradas como suspeita não investigada.
   Conferido em 22/12: a sintaxe de `pica.c` passa no GCC (um aviso de parâmetro sem uso em `draw_triangle`).

Não foram rodados em 22/12: testes, mutações, capturas.

## Estado por jogo (6/11, só por capturas, sem comparar com o Azahar)

| Jogos | Chegam até | Próximo passo |
| --- | --- | --- |
| X, Y | quarto, escada, Mãe na sala; ~24 quadros/s no mundo | espelho, sair de casa |
| Omega Ruby, Alpha Sapphire | dentro da casa em Littleroot, andando | sair, escolher o inicial |
| Sun | quarto do jogador (com as listras verdes) | investigar as listras, sair de casa |
| Moon, Ultra Sun, Ultra Moon | teclado do nome | entrar o nome pelo toque e seguir |

Nenhum chegou ao mundo aberto, a uma batalha ou a salvar pelo menu do jogo.

## Próximos passos sugeridos

1. Preparar o ambiente (abaixo) e rodar `make test SYS=3ds` e `make capturas-3ds`, para saber se a base de 6/11 continua valendo.
2. Fechar as duas pendências: rodar as mutações `dsp-filtro-*` e decidir sobre as listras do Sun; commitar.
3. Seguir a ordem das pendências: ferramenta de comparação com o Azahar (item 0), cenas até salvar/continuar, auditoria de serviços, PICA, AAC.

Maiores lacunas: comparação com o Azahar, desempenho (rasterização em software, abaixo do tempo real nas cenas 3D), AAC (música muda), recursos do PICA e o launcher.

## Ambiente

- **ROMs:** não estão no ROM-Capsule. Estão em `E:\Documentos\Code\Pokemon-Native\3ds\`, junto com os roteiros (`roteiros\X`) e o `citra_libretro.dll`. Os scripts
  procuram em `games/Pokemon-<Jogo>/rom/` ou em `3ds/` (ignorada pelo git).
- **Ferramentas:** MSYS2 em `C:\msys64` (`mingw64\bin` para o GCC, `usr\bin` para o `make`).

## Trechos desatualizados na documentação

- "Os jogos param na seleção de idioma" ou "Sun parada numa cena cinza" (`nintendo-3ds.md`: "O que não existe" e "Roteiro"): superado.
- `--vsync`/`--no-vsync`: a opção foi removida em 7/12 (`f066c89`).
- O Azahar 2124.3 citado em "O oráculo": hoje a pasta é a do 2126.2.

## Ponto de parada de 22/12/2026 (pausa pedida pelo usuário)

Esta seção vale mais do que as anteriores, escritas antes do trabalho deste dia. Nada foi commitado.

Feito: rasterizador novo (8 pixels por vez, SSE2 e AVX2), interpretador de shaders próprio, endereços físicos corretos (GetProcessInfo e memória linear), CRO que solta as importações, DSP reescrito,
decodificador AAC próprio, Makefile com a opção que o AVX2 pede no MinGW. `engine_test`: 14.454 verificações, 0 falhas (o modo `PN_SIMD=0` passou em 14.401, antes dos testes novos do AAC).

Estado dos jogos: os 8 chegam ao primeiro ponto jogável. Ao ar livre: Omega Ruby (Littleroot) e Ultra Sun (varanda). O Sun está na conversa com a mãe. Nenhum chegou a batalha nem gravou o save dentro do jogo.

Aberto, nesta ordem:

1. **O X trava em tela preta ao sair de casa** (quadro ~17.000, depois de trocar de roupa no espelho). O som continua; a thread 1 espera no árbitro 005ACCA4 (lr 0015F750), a 5 em 006480FC (lr 0015F7E4)
   e a 4 (prio 26) aparece pronta em 0017300C. A causa não foi encontrada. O Y não foi testado ali.
2. A leitura dos pontos de restauração (ferramenta de depuração, fora do repositório) não terminou nas duas tentativas com o estado travado do X; pode ser preciso refazer o caminho desde o início.
3. Mutações: 737 rodadas, 38 escaparam. Sete (`fe-esticar-*`) são do `frontend_test`, que o executor rápido não roda. As outras 31 pedem teste novo ou são equivalentes: combinador-soma-com-sinal,
   combinador-dot3-centro, alvo-565-verde, alvo-5551-azul, alvo-rgba4-alfa, borda-cor-no-limite, dsp-filtro-{simples,biquad,liga}-bit-sujo, pica-recorte-z, pica-recorte-perto, pica-bloco-8x8, dsp-pcm8,
   dsp-pcm16-canal, dsp-volume-mestre, dsp-ganho-guardado, dsp-adpcm-historico, dsp-reset-parcial, dsp-taxa-minima, dsp-interpola-nenhuma, dsp-interpola-tabela, dsp-corte-suave, dsp-auxiliar-soma, sh-flr,
   sh-relativo-fora, mistura-divisao, mistura-parcial-{transparente,opaco}, tev-primeiro-sem-anterior, textura-cache-cega, gpu-alvo-novo-sem-esvaziar. O nome `fonte-tamanho` está repetido em `mutations.py`.
4. As 24 capturas não foram refeitas depois da correção dos endereços e do DSP: `SHA256SUMS-3ds` está desatualizado.
5. Não rodados desde estas mudanças: input_test, frontend_test, sanitizadores, Linux, comparação com o Azahar.
6. Depois: mundo, batalha, menu e save nos 8 jogos; launcher (`em-breve`), .exe/AppImage e documentação.

Escopo assumido, ainda sem confirmação do usuário: só os 8 jogos Pokémon (a pasta de ROMs tem também Zelda e Mario).
