#pragma once
// A lógica do launcher, sem nada de janela: o estado de cada jogo, as tarefas em segundo plano (conferir a ROM, criar a build), a persistência no launcher.ini, os atalhos,
// o Jogar, o Remover. A interface (view.cpp) só desenha isto e chama os métodos; o --selftest chama os mesmos métodos sem janela nenhuma.
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core.hpp"

enum class Build { None, Building, Ready, Outdated, Error };

// conferir a ROM (SHA-1 de até 1 GiB) numa thread, com progresso e cancelamento
struct ValJob {
  std::thread th;
  std::atomic<bool> done{false}, cancel{false};
  std::atomic<float> prog{0};
  std::string path;
  int sel = -1;
  PknRomId id{};
  int rc = PKN_OK;
  ~ValJob() { cancel = true; if (th.joinable()) th.join(); }
};

// abrir um ou mais executáveis, em ordem, fora da thread da interface: na primeira abertura o antivírus do Windows verifica o arquivo inteiro antes de deixá-lo rodar (10 a 15 s num
// jogo de 3DS, medido em 23/12/2026), e o CreateProcess só volta depois disso. A thread é solta e guarda a sua cópia do trabalho: quem não quiser esperar chama discard e segue.
struct OpenJob {
  struct Item { int gi = -1, profile = 0; std::string exe; std::vector<std::string> args; };
  std::vector<Item> items;
  std::string note;             // o aviso para mostrar depois de abrir
  double t0 = 0;                // quando o usuário pediu
  std::atomic<bool> done{false};
  // saídas (valem depois de done)
  std::vector<PknProc *> procs;  // os que abriram, na ordem de items; quem os recebe cuida deles
  std::string err;               // o erro do primeiro que não abriu (os seguintes não são tentados)
  static void start(const std::shared_ptr<OpenJob> &j);
  void discard();                // ninguém quer mais o resultado: o que abriu, ou ainda vier a abrir, é encerrado
 private:
  std::mutex m;
  bool dropped = false;
};
using OpenFn = PknProc *(*)(const char *exe, const char *const *args, const char *workdir, char *err, size_t errn);
using FrontFn = int (*)(PknProc *const *p, int n);
extern FrontFn front_fn;  // pkn_procs_front; idem
extern OpenFn open_fn;  // pkn_spawn; os testes põem um de mentira, demorado, no lugar

// criar a build numa thread: motor, ROM, conferência, a verificação do Windows, atalhos
struct BuildJob {
  std::thread th;
  std::atomic<bool> done{false}, cancel{false};
  std::atomic<float> prog{0};  // 0 a 100
  std::atomic<int> step{0};    // 0 motor, 1 ROM, 2 conferindo, 3 o Windows verificando, 4 atalhos
  std::atomic<bool> skip{false};  // o usuário não quis esperar a verificação do Windows (a build já está pronta)
  bool verify = false;            // abre o executável no fim, para o antivírus o verificar agora e não no primeiro Jogar
  bool with_shortcuts = false;
  // entradas (cópias: a thread não toca no Game)
  int gi = 0;
  const PknStubs *stubs = nullptr;
  const PknAssets *assets = nullptr;
  const PknGame *pg = nullptr;
  std::string rom, rom_sha1, exe, data_dir, saves_dir, rom_dir;
  bool portable = false, desk = false, menu = false;
  uint64_t need = 0;
  // saídas
  int rc = PKN_ERR;
  std::string err, lnk_desk, lnk_menu, lnk_game, shortcut_warn, verify_warn;
  PknBuildResult res{};
  ~BuildJob() { cancel = true; if (th.joinable()) th.join(); }
};

// uma janela extra do grupo: o jogo (a chave do catálogo, "HeartGold"; vazio = Nenhum) e o perfil em que abre (1 a 4; 0 = o perfil escolhido nesse jogo, como antes de poder escolher)
struct GroupSlot {
  std::string key;
  int profile = 0;
};

struct Game {
  const PknGame *g = nullptr;
  int idx = 0;
  std::string short_name;  // "FireRed" (sem o "Pokémon ")
  int gen = 0;

  // passo 1: a ROM
  bool has_rom = false;
  std::string rom_path;
  PknRomId rom{};
  std::unique_ptr<ValJob> val;

  // passo 2: onde guardar
  bool custom = false;
  std::string folder;
  PknPathCheck pc{};
  std::string pc_folder;
  double pc_time = -100;

  // passo 3: atalhos
  bool desk = true, menu = false;

  // a build
  Build build = Build::None;
  std::string err;
  std::unique_ptr<BuildJob> job;
  bool built = false;  // existe um executável montado por este launcher
  std::string built_exe, built_rom_sha1, built_rom_id, built_data_dir, built_saves_dir, built_rom_dir, built_motor, lnk_desk, lnk_menu, lnk_game;
  int64_t built_at = 0;

  // o que a configuração de agora dá
  std::string exe_path, game_dir, data_dir, saves_dir, rom_dir;  // game_dir: a pasta do jogo (o executável e o atalho); data_dir: onde fica o settings.cfg; saves_dir: os saves por perfil

  std::string window;                        // o tamanho em que a janela abre: um dos nomes de --janela (window_modes); vazio = nunca escolhido, o jogo decide
  std::string window_known;                  // o executável já conferido por knows_window, com a data da build
  bool window_ok = false;                    // e a resposta
  bool grid_ok = false;                      // a mesma pergunta para o --grupo (as janelas lado a lado)
  bool lan_ok = false;                       // e para o --lan (a conexão com jogos de outros aparelhos)

  // DS de geração 4: o jogo de GBA do slot 2 (a chave do catálogo, "Emerald"; vazio = sem cartucho). Vale para o Pal Park
  std::string slot2;
  int slot2_profile = 0;  // o perfil do jogo de GBA que vai de cartucho (1 a 4); 0 = o perfil escolhido no próprio jogo de GBA (o padrão)

  // as janelas extras do grupo (até 3; pelo cabo, só a primeira conta: group_slots). Cada uma é um jogo da mesma geração (pode ser este mesmo, em outro perfil) e o perfil em que abre
  GroupSlot grupo[3];

  // Red a Crystal: o jogo da outra geração que abre com este na Time Capsule, e o perfil dele
  GroupSlot capsula;

  // jogar
  int profile = 1;
  PknProfileInfo prof[4]{};
  double prof_time = -100;
  PknProc *proc = nullptr;                   // a janela aberta por último
  std::vector<PknProc *> extras;             // as anteriores deste jogo (o mesmo jogo abre de novo, em outro perfil, no grupo): ficam até fechar
  double proc_start = 0;
  int proc_profile = 0;
  std::string play_msg;
  bool opening = false;  // o Jogar foi pedido e o Windows ainda não deixou o programa começar
};

class App {
 public:
  App();
  ~App();
  bool init(char *err, size_t n);  // abre o pacote de ícones e os motores embutidos, lê o launcher.ini
  void poll(double now);           // a cada quadro: termina tarefas, confere processos, atualiza perfis
  void save_state();

  // passo 1
  void pick_rom(int gi, const std::string &path);
  // passo 2
  void set_custom(int gi, bool custom);
  void set_folder(int gi, const std::string &folder);
  void commit_folder(int gi);  // a pasta foi escolhida (Procurar, ou o campo confirmado): a pasta do próprio jogo vale pela de cima, e a build que já estiver lá é adotada
  bool adopt_existing(Game &g);  // o executável do caminho de agora é uma build deste jogo? Registra-a (pronta ou desatualizada, com o motivo)
  static bool is_game_folder(const std::string &folder, const char *game_name);
  bool path_blocks(const Game &g) const { return g.custom && g.pc.blocks; }
  void refresh_pathcheck(Game &g, double now, bool force = false);
  // passo 3
  void set_shortcut(int gi, bool menu, bool on);
  // a build
  bool can_build(const Game &g) const;
  enum class Req { Started, NeedsDecision, Blocked };
  Req request_build(int gi);                       // Blocked: nada a fazer (a mensagem está em g.err)
  void start_build(int gi, PknMigratePolicy pol);  // depois de request_build (NeedsDecision: com a escolha do usuário)
  bool migration_conflicts(const Game &g) const;
  void cancel_build(int gi);
  void play(int gi, int profile);
  // DS de geração 4 (Pal Park e Poké Transfer, D5 b do plano da conexão do DS)
  bool supports_gba_slot(const Game &g) const;                   // jogo de DS de geração 4: aceita o cartucho de GBA e recebe o Poké Transfer
  std::vector<int> gba_choices() const;                          // os jogos de GBA com build pronta: o que o seletor oferece
  void set_slot2(int gi, const std::string &key);                // "" = sem cartucho
  void set_slot2_profile(int gi, int profile);                   // fixa o perfil do cartucho (1 a 4); 0 volta a seguir o perfil escolhido no jogo de GBA
  int slot2_profile_of(const Game &g) const;                     // o perfil do cartucho de agora (1 a 4), resolvido; 0 sem cartucho
  void cycle_slot2(int gi, int dir);                             // "Nenhum" e cada jogo de GBA com build pronta, em ordem; dir = +1 ou -1
  std::string slot2_note(const Game &g, int *kind) const;        // o que dizer sobre o cartucho escolhido (kind como em status_chip: 0 neutro, 1 ok, 2 aviso)
  // jogar em grupo: 2 a 4 janelas da mesma geração no DS e no 3DS, 2 no GB, GBC e GBA (o cabo link liga dois jogos)
  bool by_cable(const Game &g) const;                            // jogo de GB, GBC ou GBA: liga-se pelo cabo link
  int group_slots(const Game &g) const;                          // quantas janelas extras cabem no grupo: 1 pelo cabo, 3 pelo sem fio
  bool supports_group(const Game &g) const;                      // tem a seção "Jogar em grupo"
  std::vector<int> group_choices(const Game &g) const;           // os jogos da mesma geração com build pronta, INCLUSIVE este: o mesmo jogo pode entrar de novo, em outro perfil
  int group_profile(const Game &g, int slot) const;              // o perfil em que a janela extra `slot` (0 a 2) abre (1 a 4); 0 se está em Nenhum
  bool group_profile_taken(const Game &g, int slot, const std::string &key, int profile) const;  // (jogo, perfil) já é o da janela principal ou o de outra janela extra
  void set_group_game(int gi, int slot, const std::string &key); // "" = Nenhum; escolhe o perfil livre mais perto do escolhido nesse jogo (e que não esteja aberto agora)
  void set_group_profile(int gi, int slot, int profile);         // troca o perfil da janela extra; recusa um (jogo, perfil) que já está no grupo
  static std::vector<std::pair<std::string, std::string>> window_modes();  // o nome de --janela e o texto da lista, na língua da interface
  void set_window(int gi, const std::string &mode);
  bool knows_window(Game &g);                                    // a build deste jogo tem a opção (as de antes a recusariam)
  int group_count(const Game &g) const;                          // quantas janelas abre: esta mais as extras com build pronta
  bool group_conflict(const Game &g) const;                      // duas janelas abririam o mesmo perfil do mesmo jogo
  bool knows_grid(Game &g);                                      // a build deste jogo sabe tomar o seu lugar ao lado da outra janela (--grupo)
  std::string cable_grid_note(int gi, const std::string &outro);  // os dois jogos de um par pelo cabo: vazio, ou qual build atualizar para as janelas abrirem lado a lado
  std::string group_note(const Game &g, int *kind) const;        // o que dizer do grupo escolhido (quantas janelas, o aviso de CPU, o conflito); kind como em status_chip
  void play_group(int gi, int profile);                          // abre este jogo no perfil dado e as janelas extras, cada uma no seu perfil, com a conexão ligada
  // Time Capsule: um jogo da geração 1 e um da 2, pelo cabo link, num ponto de encontro próprio (cada geração tem o seu, então o "Cabo link" do menu não os junta)
  bool supports_capsule(const Game &g) const;
  std::vector<int> capsule_choices(const Game &g) const;         // os jogos da outra geração com build pronta
  int capsule_profile(const Game &g) const;                      // o perfil em que o outro jogo abre (1 a 4); 0 se está em Nenhum
  void set_capsule_game(int gi, const std::string &key);         // "" = Nenhum; o perfil escolhido nesse jogo, ou o primeiro com save que não esteja aberto agora
  void set_capsule_profile(int gi, int profile);
  bool capsule_ready(const Game &g) const;                       // há um jogo escolhido, com build pronta
  std::string capsule_note(const Game &g, int *kind) const;      // kind como em status_chip
  void play_capsule(int gi, int profile);                        // abre os dois, com o cabo ligado
  // Jogar em rede: abre SÓ este jogo, que procura sozinho os de outros aparelhos da mesma rede local; cada pessoa faz o mesmo no seu
  // Capsule: Time Capsule pela rede (a geração 1 com a 2), nos dois aparelhos; Send: este jogo de geração 4 ENVIA Pokémon pelo Poké Transfer a um de geração 5 de outro aparelho
  enum class Lan { Off, Play, Capsule, Send };
  bool knows_lan(Game &g);                                       // a build deste jogo sabe conectar pela rede (--lan)
  int lan_devices(const Game &g) const { return by_cable(g) ? 2 : 4; }  // quantos aparelhos se ligam, contando este
  std::string lan_partners(const Game &g) const;                 // os jogos com que este se conecta, separados por vírgula
  void play_lan(int gi, int profile, Lan mode);
  bool opening() const { return open_job != nullptr; }           // há um Jogar em curso (de qualquer jogo)
  double opening_for() const { return open_job ? now - open_job->t0 : 0; }
  bool waiting_window() const { return !awaited.empty(); }       // o jogo começou e a janela dele ainda não apareceu
  bool running() const;                                          // há alguma janela de jogo aberta por este launcher
  std::vector<std::vector<std::string>> group_log;               // os argumentos de cada abertura (o autoteste, com no_spawn, confere por aqui)
  void play_receive(int gi, int profile);                        // abre o jogo para ENVIAR Pokémon pelo Poké Transfer (no Download Play ele é o receptor: --link --receber-download)
  // os argumentos do jogo (depois do nome do programa) ou, se não dá para abrir, o motivo em err; público para o autoteste
  // `note` (se dado) recebe o aviso de um jogo que abre MESMO ASSIM, mas sem o cartucho de GBA escolhido (o save dele já está aberto em outra janela)
  bool play_args(int gi, int profile, bool receive, std::vector<std::string> &args, std::string &err, bool link = false, std::string *note = nullptr);
  std::string last_note;                                         // o aviso da última abertura sem o cartucho (vazio se abriu com ele ou sem nunca ter escolhido um)
  std::vector<std::pair<int, int>> cart_taken;                   // (jogo de GBA, perfil) já entregues a uma janela do grupo que está sendo aberto: o segundo jogo que escolheu o mesmo cartucho abre sem ele
  bool grouping = false;                                         // true só enquanto play_group abre as janelas (é quando launch anota em cart_taken o cartucho entregue)
  int group_pos = -1, group_n = 0;  // a janela do grupo que está abrindo (0 a n-1) e o total: o motor põe cada uma no seu lugar da grade (--grupo I/N)
  Lan lan_mode = Lan::Off;          // o que está abrindo é pela rede local (só enquanto play_lan prepara a abertura)
  std::string link_sock;            // o ponto de encontro do par que está abrindo (Time Capsule); vazio: o da geração
  static bool exe_knows(const std::string &path, const char *needle);  // o executável contém esse texto? (builds antigas não conhecem opções novas do motor: --grupo)
  std::vector<std::string> last_args;                            // os argumentos da última abertura (o autoteste, com no_spawn, confere por aqui)
  void explore(int gi);            // abre a pasta dos saves e das configurações
  void open_game_folder(int gi);   // abre a pasta do jogo (o executável e o atalho dos perfis)
  bool game_folder_separate(int gi) const;  // a pasta do executável é outra que a dos dados (só no caminho padrão; na pasta escolhida é a mesma e "Explorar arquivos" já a abre)
  void remove_build(int gi, bool also_saves);
  void set_profile(int gi, int p);

  const char *status_chip(const Game &g, int *kind) const;  // texto e tipo (0 neutro, 1 ok, 2 aviso, 3 ruim, 4 info)
  uint64_t need_bytes(const Game &g) const;
  std::string exe_label(const Game &g) const;  // onde ficará o executável, para mostrar
  void toast(const std::string &msg, double secs = 3.4);

  int find(const char *key) const;
  const uint8_t *icon_png(const char *key, size_t *n) const;
  static std::string exe_name(const PknGame &g);

  std::vector<Game> games;
  PknAssets assets{};
  PknStubs stubs{};
  bool assets_ok = false, stubs_ok = false;
  PknState *state = nullptr;
  std::string state_path;
  // opções gerais ([launcher] do launcher.ini)
  bool no_spawn = false;   // os testes: Jogar só conta a chamada (play_calls), nunca abre o jogo de verdade
  int play_calls = 0;
  bool minimize_on_play = true;
  int theme_pref = 0;  // 0 automático (segue o sistema), 1 claro, 2 escuro
  std::string last_game, last_rom_dir;
  std::string tr_game[2];             // a aba Transferir: os jogos (DS e 3DS) e os perfis da última vez
  int tr_profile[2] = {0, 0};
  int selected = -1;  // o jogo aberto no painel (a interface define)
  std::string toast_text;
  double toast_until = 0, now = 0;
  std::function<void(bool)> window_hook;  // true = minimizar, false = restaurar
  std::function<void()> changed;          // algo mudou: a janela precisa redesenhar

 private:
  void load_state();
  void save_game(const Game &g);
  void refresh_profiles(Game &g);
  void apply_val(Game &g);
  void apply_build(Game &g);
  void tick_proc(Game &g);
  void tick_window();
  void end_proc(PknProc *p);
  void restore_window();
  std::vector<PknProc *> awaited;  // os jogos cuja janela ainda não apareceu (os objetos são dos Game)
  bool minimized = false;          // foi este App que minimizou o launcher
  void start_open();
  void apply_open();
  std::shared_ptr<OpenJob> open_job, open_next;  // o que está abrindo; o que launch está montando
  void launch(int gi, int profile, bool receive, bool link = false);
  void load_trailer(Game &g);
  bool make_shortcut(const Game &g, bool menu, std::string &out, std::string &err) const;

 public:
  std::string stub_hex(int idx) const;
  void refresh_texts();     // refaz os textos guardados (o veredito da ROM) no idioma de agora
  void recompute(Game &g);  // onde fica a build e se a que existe ainda vale (público para o autoteste)
};

// utilidades
std::string path_join(const std::string &a, const std::string &b);
std::string path_dir(const std::string &p);
std::string trim(const std::string &s);
std::string fmt_time(int64_t t);
