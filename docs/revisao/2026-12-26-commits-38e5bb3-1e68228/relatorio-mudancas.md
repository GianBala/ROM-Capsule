# Relatório de mudanças — ROM Capsule (38e5bb3 a 1e68228)

- **Status:** Concluído
- **Data:** 2026-12-26
- **Branch:** `main` · **Base:** `1e68228` · **Último commit de correção:** `73655c4`
- **Origem:** relatorio.md aprovado e correções autorizadas em 2026-12-26
- **Skill:** revisao-commit

## 1. Resumo

Tirar um Pokémon de um jogo de 3DS não deixa mais um ovo falso na caixa de origem, e quem sai deixa também a equipe de batalha da geração 7. A tela não diz mais "Nada foi alterado" quando o desfazer falha. O detector de memória do 3DS voltou a rodar até o fim.

| Severidade | No plano | Corrigidos | Parciais | Aceitos |
| --- | --- | --- | --- | --- |
| Crítica | 0 | 0 | 0 | 0 |
| Alta | 1 | 1 | 0 | 0 |
| Média | 2 | 2 | 0 | 0 |
| Baixa | 4 | 3 | 0 | 1 (CMT-001) |

- **Commits:** 4 · **Arquivos alterados:** 14 · **Linhas:** +211 / −145 (a maior parte é a troca de um tamanho em `engine_test.c`)
- **Testes:** todas as suítes com 0 falhas; 301 verificações novas na transferência
- **Fluxos críticos:** caixa de origem aberta no Moon e no Alpha Sapphire; equipe de batalha vista no Moon

**Atenção ao instalar:** use o launcher novo (`build/launcher/RomCapsuleLauncher.exe`). Os jogos já criados não precisam ser refeitos.

## 2. Mudanças por commit

| Commit | Mensagem | Apontamentos | Arquivos | Impacto |
| --- | --- | --- | --- | --- |
| `882ebef` | fix(launcher): não deixar um ovo falso ao tirar Pokémon de jogo de 3DS | COR-001, TST-002, DOC-001 | 5 (+31/−5) | A vaga de origem fica vazia no jogo |
| `7586d0e` | fix(launcher): tirar da equipe de batalha quem foi transferido | DAD-001 | 5 (+23/−1) | Ninguém entra na equipe sem ser posto nela |
| `cffda2d` | fix(launcher): avisar quando a transferência falha e não se desfaz | CNF-001 | 5 (+21/−4) | A mensagem diz o que aconteceu e qual é a cópia de segurança |
| `73655c4` | test(3ds): passar aos serviços o comando do tamanho que o motor usa | TST-001 | 4 (+137/−136) | O detector de memória roda até o fim |

## 3. Detalhamento por mudança

### Passo 1 — A vaga de origem

- **O que mudou:** `pkn_mon_empty` grava a vaga do 3DS cifrada. Antes de cada transferência, `conserta_vagas` troca as vagas em zeros que a versão anterior deixou, nos dois saves.
- **Dados:** só os saves de 3DS mudam. Nas outras gerações, os saves gravados são idênticos aos do código anterior.
- **Verificação:** o teste compara com os bytes medidos nos saves dos jogos. No jogo, um save limpo e um que já tinha o ovo falso mostram a vaga vazia.
- **Como reverter:** depende de reverter antes `7586d0e`, que usa a mesma função.

### Passo 2 — As equipes de batalha

- **O que mudou:** `pkn_save_team_forget` apaga das seis equipes a vaga de quem saiu.
- **Dados:** só saves da geração 7. A geração 6 não tem essa lista e não é tocada.
- **Verificação:** um Bulbasaur vindo do X ocupou a vaga de um membro transferido e não entrou na equipe; o outro membro continuou nela.
- **Como reverter:** reverter o commit basta.

### Passo 3 — A mensagem de falha

- **O que mudou:** novo resultado `PKN_TR_DAMAGED`, usado quando o save anterior do destino não pôde ser regravado. A tela mostra o nome da cópia de segurança e relê os dois saves.
- **Verificação:** o teste estraga o destino e impede a regravação; a origem e a cópia ficam intactas. A tela não foi vista com uma falha real de disco.
- **Como reverter:** reverter o commit basta.

### Passo 4 — Os testes do motor do 3DS

- **O que mudou:** a constante `IPC_WORDS` (80) é usada pelo motor e pelos testes. O motor se comporta como antes.
- **Verificação:** `sanitizadores-linux.sh asan` com rc 0, 14.898 verificações e 0 falhas.
- **Como reverter:** reverter o commit basta.

## 4. Mudanças fora dos apontamentos

O roteiro manual ganhou um passo: abrir a caixa de onde o Pokémon saiu.

## 5. Pendências

| ID | Severidade | Desfecho | Motivo |
| --- | --- | --- | --- |
| CMT-001 | Baixa | Aceito | O histórico revisado não é reescrito |
| Pergunta 2 do relatório | — | Em aberto | Uma janela segurando a área compartilhada durante a gravação do GTS é hipótese de leitura; falta um teste que force a demora |

**Passos manuais a cargo do usuário:** o roteiro U10, em `docs/pendencias-ate-4-janelas-ds-2026-12-02.md`.

## 6. Riscos residuais

- Equipes de batalha trancadas por uma competição não foram testadas.
- Chocar ou soltar o ovo falso não foi testado; o reparo o remove na transferência seguinte.

## 7. Rastreabilidade

- Relatório de apontamentos: `relatorio.md`
- Plano: `plano.md`
- Registro passo a passo: `execucao.md`
