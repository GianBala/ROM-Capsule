# Plano de correções — ROM Capsule (38e5bb3 a 1e68228)

- **Status:** Aprovado em 2026-12-26 (o usuário autorizou direto as correções: "pode fazer as correções")
- **Base:** relatorio.md aprovado em 2026-12-26
- **Branch:** `main`, como nos demais trabalhos do projeto; sem push

## 1. Estratégia

Uma onda só. Primeiro o teste que falha com o código de hoje, depois a correção, e por fim a caixa de origem aberta no jogo. Cada passo é um commit novo.

Medidas feitas antes de escrever, no Moon e no Ultra Sun: o jogo salva por cima do ovo falso e mantém os zeros, então o reparo reconhece essas vagas sem confusão; cada lugar das equipes guarda a vaga no primeiro byte e a caixa no segundo.

## 2. Proteção contra regressões

- **Linha de base:** a da revisão, em `1e68228` (relatorio.md, seção 4).
- **Fluxos críticos:**

| Fluxo | Como será verificado |
| --- | --- |
| Tirar um Pokémon de um jogo de 3DS | teste novo e as caixas do Moon e do Alpha Sapphire abertas no jogo |
| Transferências das outras gerações | `make launcher-test` e saves iguais aos gravados pelo código anterior |
| Motor do 3DS | `engine_test` no Windows e nos detectores do Linux |

- **Mudanças em dados persistidos:** nos saves de 3DS, a vaga de origem passa a ser gravada cifrada; as vagas em zeros deixadas pela versão anterior são trocadas na próxima transferência; a equipe de batalha da geração 7 esquece a vaga de quem saiu. Os saves continuam abrindo no jogo e na versão anterior do launcher, e a cópia `.bak` continua sendo feita.

## 3. Decisões pendentes

Nenhuma. As equipes de batalha são corrigidas, como recomendado no relatório.

## 4. Onda única

| Passo | Apontamentos | Arquivos | Mudança | Tipo de mudança | Proteção | Risco | Reversão |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | COR-001, TST-002, DOC-001 | `pkmconv.c`, `transfer.c`, `pkm_test.c`, levantamento | Vaga vazia cifrada e reparo das antigas | Dados persistidos | Teste contra os bytes medidos nos saves | Médio | Reverter o commit |
| 2 | DAD-001 | `pkmsave.c`, `transfer.c`, `pkm_test.c`, levantamento | Tirar da equipe quem foi transferido | Dados persistidos | Teste com duas equipes | Médio | Reverter o commit |
| 3 | CNF-001 | `transfer.c/.h`, `ui/transfer.cpp`, `pkm_test.c` | Dizer a verdade quando o desfazer falha | Comportamento interno | Teste que impede o desfazer | Baixo | Reverter o commit |
| 4 | TST-001 | `n3ds.h`, `kernel.c`, `uds.c`, `engine_test.c` | Um tamanho só para o comando | Interna | Detector de memória até o fim | Baixo | Reverter o commit |

## 5. Fora deste plano

| ID | Decisão | Justificativa |
| --- | --- | --- |
| CMT-001 | Aceito | O histórico revisado não é reescrito |

## 6. Critérios de conclusão

- Suítes sem falha nem aviso novo em relação à linha de base.
- O ovo falso não aparece mais no Moon nem no Alpha Sapphire.
- Launcher regenerado.
