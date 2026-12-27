# Relatório de mudanças — ROM Capsule (371eb58 a 3ead61b)

- **Status:** concluído, com CNF-001 à espera de decisão
- **Data:** 2026-12-27
- **Branch:** `main` · **Base:** `3ead61b` · **Último commit de correção:** `3ae3596`
- **Origem:** [relatorio.md](relatorio.md). Correções feitas com a autorização permanente do usuário, sem plano separado
- **Skill:** revisao-commit

## 1. Resumo

O quadro extra deixou de mostrar imagens erradas no GB e no GBC, de frear na geração 1 e de oscilar em cenas pesadas no DS e no 3DS. Ele começa sempre desligado. No launcher, o contorno do controle não some mais dos diálogos, e a janela maximizada continua maximizada quando o jogo fecha.

| Severidade | Encontrados | Corrigidos | Abertos |
| --- | --- | --- | --- |
| Alta | 0 | 0 | 0 |
| Média | 8 | 7 | 1 (CNF-001) |
| Baixa | 4 | 4 | 0 |

- **Commits:** 16 · **Arquivos alterados:** 37 · **Linhas:** +895 / −66, a maior parte em testes
- **Dados salvos:** nenhum formato de save mudou. No arquivo de configurações, `window_last` passa a aceitar `0x0` quando só o estado da janela é conhecido

**Atenção ao instalar:** as correções do quadro extra ficam dentro de cada jogo. É preciso usar o launcher novo e atualizar as builds.

## 2. Mudanças por commit

| Commit | Mensagem | Apontamentos | Impacto |
| --- | --- | --- | --- |
| `c1dca5b` | fix(gb,gbc): não deformar ícones e telas apagadas no quadro extra | COR-002 | Ícones, poses e estrelas saem inteiros |
| `988303c` | fix(3ds): evitar queda no quadro extra em desenhos sem índices | COR-004 | Um desenho sem lista de índices não fecha o jogo |
| `6f105db` | fix(frontend): lembrar a tela cheia de quem nunca usou janela | COR-005 | "Último tamanho usado" reabre em tela cheia |
| `af8e0d9` | fix(frontend): recusar --extra onde ele não teria efeito | COR-006 | Só para testes pela linha de comando |
| `3091472` | fix(launcher): manter o contorno do controle no diálogo que muda | FRT-001 | Sempre se vê o que está selecionado |
| `6ee5712` | fix(launcher): traduzir quatro textos que só saíam em português | anterior ao intervalo | Launcher em inglês sem esses textos em português |
| `9874fa9` | fix(launcher): não desfazer a janela maximizada quando o jogo fecha | anterior ao intervalo | A janela volta como estava |
| `ad6742c` | docs(launcher): atualizar os números da verificação e um comentário | DOC-001 | Documentação |
| `74d3e11` | docs: registrar nos requisitos a taxa do monitor, G-Sync e quadro extra | DOC-001 | Documentação |
| `5f32142` | fix(frontend): igualar os quadros pesados e leves no quadro extra | PRF-001 | Imagens em intervalos iguais em cenas pesadas |
| `b539aa4` | fix(3ds): apresentar na hora a imagem que espera no quadro extra | PRF-001 | O mesmo, no 3DS |
| `11687db` | fix(gb,gbc): tirar a freada da câmera da geração 1 no quadro extra | COR-001 | Red, Blue e Yellow andam sem frear |
| `59f2787` | docs(gb,gbc): dizer o que a imagem não apresentada deixa para depois | COR-001 | Documentação |
| `9aa8a5e` | fix(frontend): começar sempre com o quadro extra desligado | COR-003 | A opção não liga sozinha |
| `d1a43d0` | test: plantar defeitos no quadro extra e fechar o que escapava | TST-001 | Só testes |
| `3ae3596` | test(frontend): não ler além do silêncio no teste do turbo | TST-002 | Só testes |

## 3. Efeitos que se notam

- **Red, Blue e Yellow com o quadro extra:** no fim de cada passo, a imagem pode atrasar até mais um quadro. Resta uma parada ao começar a andar, às vezes duas.
- **Quadro extra desligado:** nada muda na imagem nem no ritmo dos jogos.

## 4. Como reverter

Cada correção é um commit próprio. `11687db` usa o ritmo de `5f32142` e o código de `c1dca5b`, então precisa sair antes deles; `59f2787` sai junto com `11687db`. `d1a43d0` testa todas as do quadro extra e sai primeiro.

## 5. O que ficou aberto

- **CNF-001:** o jogo fecha se o driver de vídeo reiniciar. Pede compilar a nossa própria SDL e recriar as texturas nos três laços.
- Os itens "não corrigidos" e "não verificados" das seções 6 e 8 do relatório.
