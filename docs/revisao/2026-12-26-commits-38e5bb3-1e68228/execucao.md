# Registro de execução — ROM Capsule (38e5bb3 a 1e68228)

- **Status:** Concluído
- **Branch:** `main`
- **Commit de base:** `1e68228`
- **Política combinada:** um commit por passo, sem push

## Linha de base (antes da primeira mudança)

| Verificação | Resultado em `1e68228` |
| --- | --- |
| Suítes no Windows | gb 900, gbc 1038, gba 1114, nds 2103, 3ds 553; 0 falhas |
| `make launcher-test` | 7.835 + 21.562 + 414 verificações, 0 falhas |
| `make launcher-ui-test` | 381 verificações, 0 falhas |
| `sanitizadores-linux.sh asan` | **rc 1, para em `frd.c:202`** (TST-001) |
| `sanitizadores-linux.sh tsan` | rc 0, 14.897 verificações, 0 falhas |

- **Testes que já falhavam:** só o modo `asan` do 3DS.
- **Testes instáveis:** nenhum identificado.

## Passos

| Passo | Apontamentos | Commit | Alcance | Prova |
| --- | --- | --- | --- | --- |
| 1 | COR-001, TST-002, DOC-001 | `882ebef` | só saves de 3DS; a vaga de origem e as vagas em zeros antigas | o teste novo dá 116 falhas com o código anterior e 0 com a correção; caixas abertas no Moon e no Alpha Sapphire |
| 2 | DAD-001 | `7586d0e` | só saves da geração 7 | o teste novo falha antes e passa depois; equipe vista no Moon |
| 3 | CNF-001 | `cffda2d` | mensagem de falha da aba Transferir | teste que estraga o destino e impede o desfazer |
| 4 | TST-001 | `73655c4` | testes do motor; no motor, só o nome da constante | `asan` termina: rc 0, 14.898 verificações, 0 falhas |

## Verificação ao fim da onda

| Verificação | Resultado | Comparação |
| --- | --- | --- |
| Suítes no Windows | gb 900, gbc 1038, gba 1114, nds 2103, 3ds 553; 0 falhas | igual |
| `make launcher-test` | 7.835 + 21.863 + 414 verificações, 0 falhas | 301 a mais |
| `make launcher-ui-test` | 381 verificações, 0 falhas | igual |
| `sanitizadores-linux.sh tsan` | rc 0, 14.897 verificações, 0 falhas | igual |
| `sanitizadores-linux.sh asan` | rc 0, 14.898 verificações, 0 falhas | corrigido |
| Detectores de memória no Linux: launcher, transferência e rede do 3DS | 7.842, 21.766, 265 e 1.215 verificações, 0 falhas | sem erro |
| Transferências 1→2, 2→3, 3→4, 4→5, 5→6 e 1→7 | saves de origem e de destino idênticos aos do código anterior | igual |
| Defeitos plantados na correção | 9 de 9 pegos | — |

## Testes existentes alterados

| Teste | Motivo |
| --- | --- |
| `engine_test.c`, comandos de 64 palavras | passam a ter o tamanho que o motor usa; nenhuma verificação mudou |

## Ocorrências durante a execução

- O teste novo não tinha uma vaga em zeros no save de origem: um defeito plantado escapou. O caso foi acrescentado em `cffda2d`, e o defeito passou a ser pego.
- O jogo mantém os zeros ao salvar por cima do ovo falso. Por isso o reparo reconhece essas vagas com segurança.

## Encerramento

O resumo final está em relatorio-mudancas.md.
