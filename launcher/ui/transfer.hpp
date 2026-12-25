#pragma once
// A aba "Transferir" sem nada de desenho: os dois lados (jogo, perfil, caixas), o que está escolhido, o que está separado para ir e a gravação numa thread.
// Nada vai para o disco até start(): arrastar só monta a lista. As regras e a gravação segura são do núcleo (core/transfer.h).
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "app.hpp"

struct TrRom {  // o que se lê da ROM de um jogo, numa thread; fica guardado enquanto o launcher está aberto
  std::string exe;
  PknTables tab{};
  PknView view{};
  PknFront front{};
  bool ok = false, has_front = false;  // sem os desenhos de frente a aba fica com os ícones
  std::string err;
  std::atomic<bool> done{false};
  ~TrRom() { pkn_front_free(&front); pkn_view_free(&view); pkn_tables_free(&tab); }
};
struct TrCell {
  int st = 0;  // 0 vaga livre, 1 Pokémon, -1 dados estragados
  PknMonInfo m{};
  PknWhy why = PKN_WHY_OK;  // na origem: por que não pode ir (o que falta no destino vale para todos e não entra aqui)
};
struct TrSide {
  int gi = -1, profile = 1, box = 0, nboxes = 0, slots = PKN_BOX_SLOTS;  // slots: as vagas de cada caixa (20 no Game Boy)
  std::shared_ptr<TrRom> rom;
  PknSide s{};
  bool loaded = false;  // `s` foi lido (com qualquer resultado)
  PknProfileInfo seen{};
  std::vector<TrCell> cells;  // caixa * 30 + vaga, em todos os jogos; st -2 = o jogo não tem esta vaga
  std::vector<std::string> names;
  int count(int b) const;
};

class Transfer {
 public:
  explicit Transfer(App &a) : app(a) {}
  ~Transfer();
  Transfer(const Transfer &) = delete;

  enum { FROM = 0, TO = 1 };  // a origem (à esquerda) e o destino; a geração da origem diz quais destinos existem (pkn_route)
  TrSide side[2];
  std::vector<PknMove> staged;  // o que vai, na ordem em que foi separado
  std::vector<int> sel;         // na origem: as posições escolhidas
  int focus_side = -1, focus_pos = -1;  // o Pokémon do cartão do meio

  void poll();  // a cada quadro com a aba aberta: escolhe os jogos na primeira vez, termina leituras e relê um save que mudou
  std::vector<int> choices(int k) const;  // os jogos deste lado com build: todos na origem, e no destino os que recebem do escolhido nela
  void set_game(int k, int gi);
  void set_profile(int k, int p);
  bool taken(int k, int p) const;  // o perfil p do jogo do lado k já é o do outro lado
  void set_box(int k, int b);  // dá a volta
  bool ready(int k) const { return side[k].loaded && side[k].s.status == PKN_SV_OK; }
  bool loading() const;
  std::string note(int k, int *kind) const;  // o que dizer deste lado ("" se está tudo certo); kind como em status_chip

  const TrCell *cell(int k, int pos) const;  // o que a vaga guarda no save (nullptr fora do alcance)
  int staged_from(int pos) const;  // o índice em `staged` de quem sai desta vaga da origem, ou -1
  int staged_to(int pos) const;    // de quem chega nesta vaga do destino, ou -1
  bool can_go(int pos) const;      // na origem: há alguém, ele pode ir e ainda não está separado
  bool chosen(int pos) const;
  void click(int k, int pos, bool add = false);  // escolhe só este ou, com `add` (Ctrl), o soma aos escolhidos ou o tira deles (origem), devolve o foco ao cartão ou põe os escolhidos na vaga livre (destino)
  void choose_box();               // todos os da caixa da origem que podem ir (ou nenhum, se já estavam todos)
  int stage(const std::vector<int> &from, int to_pos);  // separa: cada um na primeira vaga livre a partir de to_pos; devolve quantos entraram
  void move_staged(int i, int to_pos);
  void unstage(int i);
  void unstage_all();
  const PknMonInfo *info(int k, int pos, int *from_side) const;  // quem aparece na vaga: o do save ou o separado (que ainda é o da origem)
  std::string keeps(int pos) const;                // e o que continua igual
  std::vector<std::string> changes(int pos) const;  // o que a conversão muda neste Pokémon da origem
  std::vector<std::string> items_back() const;      // os itens que voltam para a mochila (vazio se o caminho leva os itens)
  std::vector<std::string> items_kept() const;      // os que vão junto
  const char *text(int k, int kind, int i) const;   // nome na ROM deste lado
  const char *species(int k, const PknMonInfo &m) const;  // "Ovo" para o ovo
  std::string met_place(int k, const PknMonInfo &m) const;  // onde ele foi encontrado: o nome na ROM do lado k, a região ou "Sem registro"
  static std::string met_detail(const PknMonInfo &m);       // o nível e a data do encontro, e por onde ele chegou; "" se não há
  static std::string hatch_steps(const PknMonInfo &m);      // quanto falta para o ovo chocar
  static const char *region(int r);                         // PKN_KANTO e as outras
  static const char *stat(int i, bool gen1 = false);  // o nome de PknMonInfo::stats[i]

  enum class Phase { Idle, Running, Done, Failed };
  Phase phase = Phase::Idle;
  std::vector<PknMonInfo> went;     // depois de Done: quem chegou, já como o destino o guarda
  std::string error;                // depois de Failed
  bool blocked() const;             // há um jogo aberto num dos perfis, ou falta algo: não dá para gravar agora
  void start();                     // grava a lista (thread); poll() recolhe o resultado
  bool busy() const { return phase == Phase::Running; }
  bool written() const { return th_done; }  // a thread já acabou de gravar, mesmo que poll() ainda não tenha recolhido o resultado

 private:
  App &app;
  bool first = true;
  std::vector<std::shared_ptr<TrRom>> roms;
  std::thread th;
  PknSide work[2]{};  // as cópias em que a thread grava: os saves de `side` continuam sendo só da tela
  std::atomic<bool> th_done{false};
  PknTransferStatus result = PKN_TR_OK;
  PknTransferResult detail{};

  void open(int k);
  void close(int k);
  void fill();  // refaz as células dos dois lados a partir dos saves em memória
  void remember();
  std::vector<std::string> items(bool back) const;
};
