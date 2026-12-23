# Manutenção

Guia para quem vai mexer no projeto: onde cada tipo de mudança vai, o roteiro de cada tarefa comum, o que conferir antes de dar a mudança por
pronta e as convenções do código.

## Onde mexer

| Eu quero... | Mexo em | Vale para |
| --- | --- | --- |
| corrigir ou melhorar a emulação (CPU, vídeo, som, save, periférico) | `systems/<sistema>/src` | todos os jogos do sistema |
| mudar o menu, as configurações, o relógio do menu, a conexão, os controles, o turbo, o perfil | `common/src` | todos os sistemas |
| mudar onde a imagem fica na janela (escala, tela cheia, disposição das duas telas, toque) | `common/src/layout.c` (e `SCR_*` no `machine.h` dos de duas telas) | todos os sistemas |
| mudar o filtro de ampliação ou o renderizador | `common/src/view.c` | todos os sistemas |
| mudar o ritmo do jogo, a apresentação no turbo ou o som no turbo | `common/src/pace.c` e `resample.c` | todos os sistemas |
| mudar como os eventos da janela são lidos (o arrasto no Windows) | `common/src/winpump.c` | todos os sistemas |
| mudar a janela de Game Boy, Color e GBA | `common/src/main_single.c` | os três sistemas |
| mudar a janela do DS (duas telas, toque, reinício) | `systems/nds/src/main.c` | os nove jogos de DS |
| dar um botão novo a um aparelho, ou mudar teclas padrão | `systems/<sistema>/src/machine.h` (tabela `BUTTONS`) | o sistema |
| mudar como o frontend roda um quadro, salva ou lê o relógio | `systems/<sistema>/src/machine_hooks.h` | o sistema |
| mudar nome, ID, pasta de dados, ROM de um jogo | `games/Pokemon-<Jogo>/game.conf` (cuidado: ver abaixo) | o jogo |
| mudar o ícone de um jogo | `games/Pokemon-<Jogo>/assets/<binário>-src.png`, depois `make GAME=<Jogo> icon` | o jogo |
| mudar o empacotamento (AppRun, .desktop, integração) | `common/scripts/appimage.sh` | os 20 jogos |
| mudar o que o Makefile gera | `Makefile`, `systems/<sistema>/system.mk` | todos |
| acrescentar uma biblioteca, fonte ou imagem de terceiros | o arquivo, o `VERSION` da pasta e o [THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md) (ver abaixo) | o que é distribuído |

**Nunca** editar `build/gen/<Jogo>/game.h`, `icon.h`, `assets/<binário>.png`, `common/src/font.h` nem `engine_progs.h` à mão: são gerados
(`make`, `make GAME=<Jogo> icon`, `python3 common/scripts/gen-font.py`, `systems/nds/scripts/gen-test-progs.py`, `systems/3ds/scripts/gen-test-progs.py`).

## Roteiros

### Corrigir um defeito do motor

1. Reproduza: em modo sem janela (`--headless --frames N --press ... --shot ...`) ou num teste. Anote o sintoma e o quadro.
2. Ache a **causa no produtor** (o módulo que gera o dado errado), não no consumidor. Um defeito que parece do frontend pode ser de um periférico
   do motor (foi assim com o relógio do DS e do GBC).
3. Escreva o teste que falha **antes** do conserto (`systems/<sistema>/tests/engine_test.c`) e confira que ele falha; depois corrija.
4. Plante a mutação que desfaz o conserto (`systems/<sistema>/mutations.py`) e confira com `common/scripts/mutation-check.py <sistema> <nome>`
   que é "pega".
5. `make test SYS=<sistema>`, `make test-roms SYS=<sistema>` (se existir) e as capturas (abaixo).
6. Se o defeito afetava o que o jogador vê, confira em jogo e **compare com a realidade** (`date`, a imagem).
7. Refaça os AppImages dos jogos do sistema (`make appimages` ou um por um) e confira a ROM embutida.

### Corrigir algo no código comum

Mesmo roteiro, com `common/tests/` e `common/mutations.py`. Como o código comum vale para os quatro sistemas, rode `make test` completo e
`make fuzz-clock`. Se a mudança depende do aparelho, a diferença vai para `machine.h` ou `machine_hooks.h`, nunca para um `#if` solto.

### Refatorar sem mudar o comportamento

1. Antes: `make all-games` e `make capturas DEST=/tmp/antes` (ou use `BASE=docs/referencia`).
2. Faça a mudança.
3. Depois: `make test` (as contagens de checagens não devem mudar), `make test-roms`, `make fuzz-clock`,
   `make capturas DEST=/tmp/depois BASE=/tmp/antes` (tem de dizer "IGUAIS") e, se mexeu no laço da janela, os testes de janela real (`e2e-perfil`,
   `e2e-link`, `e2e`).
4. Rode a mutação do sistema: todas "pegas", nenhuma `RECUSADA`.

### Acrescentar um recurso ao menu

1. Se o recurso depende do aparelho, acrescente uma flag em `machine.h` (como `HAS_SCREENS`) e use-a em `settings.h/.c` e `menu.h/.c` com `#if`
   mínimos e um item por enumeração.
2. Acrescente o campo em `Settings`, o padrão em `settings_defaults`, a leitura e a gravação em `settings_load`/`settings_save`, e o tratamento
   no `menu_event` e no `menu_draw`.
3. Teste em `input_test` (eventos simulados) e acrescente à lista de chaves de [frontend-e-configuracoes.md](frontend-e-configuracoes.md).

### Mudar a identidade de um jogo

`ID`, `DIR` e `APPIMAGE` **não** mudam depois de publicados: o `ID` é o nome do `.desktop` e do ícone (mudar cria uma entrada nova no menu); o `DIR`
é onde estão os saves (mudar "perde" o progresso); o `APPIMAGE` é o caminho que as entradas `.desktop` do usuário usam. `NAME` pode mudar (só
o título). Se for mesmo preciso mudar, migre a pasta de dados e refaça a entrada do desktop.

### Atualizar a referência das capturas

Só quando uma mudança altera **de propósito** o que algum jogo desenha: confira as imagens, rode `make capturas DEST=/tmp/cap` e copie o
`/tmp/cap/SHA256SUMS` para `docs/referencia/`. Cite o motivo no commit.

### Refazer os AppImages

`make appimages` (ou `make GAME=<Jogo> appimage`). Se aparecer `Text file busy`, feche o jogo ou encerre o `--appimage-mount` esquecido (por PID).
Depois confira cada um (ROM embutida por SHA-256, execução sem janela). O script já integra o jogo com o desktop do usuário (`--integrate`).

## Antes de dar uma mudança por pronta

- [ ] compila sem avisos (`make all-games`);
- [ ] `make test` passa e as contagens de checagens só mudaram se você acrescentou testes;
- [ ] `make test-roms` e `make fuzz-clock` passam se mexeu em motor ou relógio;
- [ ] as capturas dão "IGUAIS" (ou a mudança no desenho é intencional e a referência foi atualizada);
- [ ] a mutação do sistema não tem "ESCAPOU" nem `RECUSADA`;
- [ ] se mexeu na janela, no perfil, no link ou no toque: o teste de janela real correspondente passa;
- [ ] os saves reais do usuário seguem intactos (`cd ~/.local/share && sha256sum -c <arquivo de hashes>`), se o trabalho pôde tocá-los;
- [ ] se mexeu em carregamento de ROM ou de save, na CPU ou no BIOS: as suítes rodam também sob `-fsanitize=address,undefined` **com** vazamentos habilitados;
- [ ] a documentação afetada foi atualizada (esta pasta e o `README.md`), `make docs-check` passa e o relatório diz o que foi teste automático, jogo real e o que não foi verificado;
- [ ] se corrigiu um item de [defeitos-conhecidos.md](defeitos-conhecidos.md), o estado dele foi atualizado e há um teste que falhava antes do conserto.

## Convenções do código

- **Linguagem:** C (`gnu11`), sem avisos com `-Wall -Wextra`; comentários e mensagens ao usuário em português; nomes de código em inglês ou português
  conforme o arquivo em volta (siga o vizinho).
- **Estado do aparelho numa struct só** (`GB`, `GBA`, `NDS`); nada de estado mutável em `static` no motor.
- **Registradores:** todo acesso de 8 ou 16 bits respeita a máscara de bytes do acesso.
- **Erros esperados** (ROM ruim, save inválido) viram mensagem clara e retorno de erro, nunca `abort` nem leitura além do buffer.
- **Testes:** uma função por seção, `puts("== título")`, e `CHECK(condição, "descrição")` imprimindo `ok: ...` ou `FALHOU: ...`; o programa sai
  com código diferente de zero se algo falhou. Cada seção usa uma máquina nova. Arquivos temporários com nome único por processo.
- **Mutações:** o texto "antes" aparece **uma única vez** no arquivo; se o código mudar, atualize a mutação.
- **Comentários de hardware:** só afirme "medido no aparelho" se foi medido num aparelho; senão, "documentado" ou "o jogo faz assim".
- **Commits** (o repositório tem histórico desde 21/10/2026): Conventional Commits (`feat`, `fix`, `refactor`, `perf`, `test`, `docs`, `build`, `ci`, `chore`), um
  commit por unidade de trabalho, resumo em minúsculas, no presente da terceira pessoa, sem ponto final.
- **Nunca versionar** ROMs, AppImages, binários, saves nem `build/`.

## Licenças de terceiros

O projeto é GPL-3.0 ou posterior ([LICENSE](../LICENSE)). O que vem de fora e vai parar num executável ou AppImage tem de constar em
[THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md), com o texto da licença, porque as licenças (MIT, BSD, Vera) pedem que o aviso acompanhe o programa.

1. **Antes de trazer algo**, confira a licença: as permissivas (MIT, BSD, zlib) e as compatíveis com a GPL-3.0 entram; as incompatíveis (por exemplo GPL-2.0 apenas, como o Gambatte, ou
   proprietárias) não. Os emuladores de referência servem para comparar o comportamento. **Código derivado de um deles** (como o `gpu3d.c`) só entra com o aviso de copyright
   e a licença de origem no cabeçalho do arquivo, a indicação de que foi modificado e a entrada em `THIRD-PARTY-NOTICES.md`.
2. Copie o arquivo sem alterar, registre origem, versão e SHA-256 num `VERSION` ao lado (como em `launcher/third_party/*/VERSION`) e acrescente o
   componente, com o texto da licença, ao `THIRD-PARTY-NOTICES.md`.
3. O launcher embute esse arquivo junto com o `LICENSE` na compilação (`build/launcher/ui-*/licenses.txt`, mostrado em Sobre → Ver os textos das licenças) e os
   AppImages o levam em `usr/share/doc/rom-capsule/`. O teste da interface confere que os nomes dos componentes principais estão no texto embutido.
4. **Nunca versionar** ROM, BIOS, chaves, imagens de cartucho, binários gerados (`*.exe`, `*.AppImage`) nem arte de terceiros sem permissão. A arte oficial dos ícones
   dos jogos não é coberta pela GPL e está registrada nos avisos (seção 9) como pendente de troca por arte própria.

## Segurança dos dados do usuário

- Testes, capturas e verificações usam saves e configurações em pastas temporárias (`--save`, `--config`, `HOME` e `XDG_*` desviados).
- Os saves reais ficam em `~/.local/share/<DIR>/`; antes de um trabalho que possa tocá-los, guarde os hashes e confira depois.
- Não use `make clean` por reflexo (apaga `build/`, que tem o `appimagetool` e as ROMs de teste baixadas).
- Ao encerrar processos de teste, mate por PID; `pkill -f` pode casar com a linha de comando do próprio shell.

## Backup

A unificação do código foi feita com um arquivo do código antigo (`pre-unificacao.tar.gz`, sem ROMs, AppImages nem `build/`) guardado fora do
projeto. O repositório git local (branch `main`, com histórico desde 21/10/2026) substitui esse tipo de cópia.
