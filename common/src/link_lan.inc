/* PROTÓTIPO: o ponto de encontro pela rede local (incluído por link.c).
 *
 * Cada janela escuta em TCP numa porta livre e anuncia, por difusão UDP a cada meio segundo, a geração, um número sorteado e essa porta. Quem ouve um anúncio da mesma geração e tem o número menor
 * conecta; se em 2 s nada chegou (o firewall do outro lado barrou a conexão dele, por exemplo), o de número maior também tenta. Quem aceitou é o anfitrião (o "pai" do cabo).
 * Depois de conectadas, as duas falam as mesmas LinkMsg de sempre. Se a rede falha, a sessão espera e recomeça de onde parou (ver lan_suspend). Só endereços de rede local são aceitos; o tamanho, a marca e a versão de cada mensagem são conferidos em link.c. */
#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
typedef int LanSock;
#else
#include <ws2tcpip.h>
typedef SOCKET LanSock;
#endif

enum { LAN_PORT = 47813, LAN_LATE = 4096 };
static const char LAN_MAGIC[9] = "RCAPLAN3";
typedef struct { char magic[8]; uint32_t id; uint16_t port, pad; char gen[16], name[32]; } LanHello;
_Static_assert(sizeof(LanHello) == 64, "o anúncio tem 64 bytes");

static void lan_flags(int s) {
#ifdef _WIN32
  u_long on = 1;
  ioctlsocket((SOCKET)s, FIONBIO, &on);
#else
  fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK);
  fcntl(s, F_SETFD, FD_CLOEXEC);
#endif
}

static bool lan_private(uint32_t ip) { /* ordem do computador */
  return ip >> 24 == 10 || ip >> 24 == 127 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8 || ip >> 16 == 0xA9FE;
}

/* Uma mensagem inteira, como o pn_recv do Windows: no TCP ela pode chegar partida entre dois pacotes. */
static ssize_t lan_recv(int fd, LinkMsg *m, LinkMsg *part, int *have) {
#ifdef _WIN32
  (void)part; (void)have; /* o pn_recv já junta os pedaços */
  return recv(fd, m, sizeof *m, MSG_DONTWAIT);
#else
  ssize_t r = recv(fd, (char *)part + *have, sizeof *part - (size_t)*have, MSG_DONTWAIT);
  if (r <= 0) return r;
  *have += (int)r;
  if (*have < (int)sizeof *part) { errno = EINTR; return -1; } /* tenta de novo já: ou vem o resto, ou EAGAIN */
  *have = 0;
  *m = *part;
  return (ssize_t)sizeof *m;
#endif
}

static bool lan_peer_ok(int fd) {
  struct sockaddr_in a;
  socklen_t n = sizeof a;
  int on = 1;
  if (getpeername((LanSock)fd, (struct sockaddr *)&a, &n) != 0 || a.sin_family != AF_INET || !lan_private(ntohl(a.sin_addr.s_addr))) return false;
  setsockopt((LanSock)fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof on); /* cada mensagem sai na hora */
  int tos = 0xB8; /* tráfego de voz: o Wi-Fi o põe na fila rápida (o Windows pode ignorar) */
  setsockopt((LanSock)fd, IPPROTO_IP, IP_TOS, (const char *)&tos, sizeof tos);
  lan_flags(fd);
  return true;
}

void link_set_lan(Link *l, const char *ip) {
  l->lan = true;
  snprintf(l->lan_ip, sizeof l->lan_ip, "%s", ip ? ip : "");
  const char *e = getenv("POKE_LAN_LAT_US"), *j = getenv("POKE_LAN_JIT_US");
  l->lan_lat_us = e ? strtoull(e, NULL, 10) : 0;
  l->lan_jit_us = j ? strtoull(j, NULL, 10) : 0;
}

static void lan_stop(Link *l) {
  free(l->hist);
  l->hist = NULL;
  if (l->ufd >= 0) { close(l->ufd); l->ufd = -1; }
  if (l->cfd >= 0) { close(l->cfd); l->cfd = -1; }
  if (l->lfd >= 0) { close(l->lfd); l->lfd = -1; }
}

static void lan_connect(Link *l, uint32_t ip, uint16_t port, int64_t now);

static bool lan_is_own(const Link *l, uint32_t ip) {
  if (getenv("POKE_LAN_LOCAL")) return false;
  for (int i = 0; i < l->lan_own_n; i++) if (l->lan_own[i] == ip) return true;
  return ntohl(ip) >> 24 == 127;
}
static void lan_note_own(Link *l, uint32_t ip) {
  for (int i = 0; i < l->lan_own_n; i++) if (l->lan_own[i] == ip) return;
  if (l->lan_own_n < (int)(sizeof l->lan_own / sizeof l->lan_own[0])) l->lan_own[l->lan_own_n++] = ip;
}

/* ensaio (POKE_LAN_DIRECT=H:porta ou C:porta): sem anúncios; H escuta e C conecta, no próprio computador ou, com --lan-ip, na rede */
static int lan_direct(int *port) {
  const char *e = getenv("POKE_LAN_DIRECT");
  if (!e || !*e || e[1] != ':') return 0;
  *port = atoi(e + 2);
  return e[0];
}

static bool lan_open(Link *l) {
  int dport = 0, role = lan_direct(&dport);
  struct sockaddr_in a;
  int on = 1;
  if (l->no_net) return false;
  LanSock t = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP), u = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
  if (t == INVALID_SOCKET || u == INVALID_SOCKET) return false;
#else
  if (t < 0 || u < 0) return false;
#endif
  l->lfd = (int)t; l->ufd = (int)u;
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  socklen_t n = sizeof a;
  if (role) { if (!l->lan_ip[0]) a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); if (role == 'H') a.sin_port = htons((uint16_t)dport); }
  if (bind(t, (struct sockaddr *)&a, sizeof a) != 0 || listen(t, 2) != 0 || getsockname(t, (struct sockaddr *)&a, &n) != 0) { lan_stop(l); return false; }
  l->lan_port = ntohs(a.sin_port);
  if (role) { close((int)u); l->ufd = -1; lan_flags(l->lfd); l->lan_id = 1; l->state = LINK_LISTENING; return true; }
  setsockopt(u, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on); /* duas janelas no mesmo computador ouvem a mesma difusão */
#if !defined(_WIN32) && defined(SO_REUSEPORT)
  setsockopt(u, SOL_SOCKET, SO_REUSEPORT, (const char *)&on, sizeof on);
#endif
  setsockopt(u, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_port = htons(LAN_PORT);
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  if (bind(u, (struct sockaddr *)&a, sizeof a) != 0) { lan_stop(l); return false; }
  lan_flags(l->lfd);
  lan_flags(l->ufd);
  uint64_t x = link_us() ^ ((uint64_t)(uintptr_t)l << 16) ^ ((uint64_t)l->lan_port << 40);
#ifdef _WIN32
  x ^= (uint64_t)GetCurrentProcessId() << 24;
#else
  x ^= (uint64_t)getpid() << 24;
#endif
  x *= 0x9E3779B97F4A7C15ull; x ^= x >> 29; x *= 0xBF58476D1CE4E5B9ull;
  l->lan_id = (uint32_t)(x >> 32) | 1;
  l->state = LINK_LISTENING;
  return true;
}

static void lan_say(Link *l, uint32_t ip, const LanHello *h) {
  struct sockaddr_in a;
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_port = htons(LAN_PORT);
  a.sin_addr.s_addr = ip;
  sendto((LanSock)l->ufd, (const char *)h, sizeof *h, 0, (struct sockaddr *)&a, sizeof a);
}

/* A difusão geral (255.255.255.255) sai por uma placa só, que pode ser uma virtual; por isso o anúncio vai à difusão de cada placa. */
static void lan_announce(Link *l) {
  LanHello h;
  memset(&h, 0, sizeof h);
  memcpy(h.magic, LAN_MAGIC, 8);
  h.id = l->lan_id;
  h.port = l->lan_port;
  memcpy(h.gen, l->gen, sizeof h.gen);
  memcpy(h.name, l->name, sizeof h.name);
#ifdef _WIN32
  INTERFACE_INFO ii[32];
  DWORD got = 0;
  if (WSAIoctl((SOCKET)l->ufd, SIO_GET_INTERFACE_LIST, NULL, 0, ii, sizeof ii, &got, NULL, NULL) == 0)
    for (DWORD i = 0; i < got / sizeof ii[0]; i++) {
      if (!(ii[i].iiFlags & IFF_UP) || (ii[i].iiFlags & IFF_LOOPBACK)) continue;
      uint32_t ip = ii[i].iiAddress.AddressIn.sin_addr.s_addr, mk = ii[i].iiNetmask.AddressIn.sin_addr.s_addr;
      lan_note_own(l, ip);
      if (lan_private(ntohl(ip))) lan_say(l, ip | ~mk, &h);
    }
#else
  struct ifaddrs *ia, *p;
  if (getifaddrs(&ia) == 0) {
    for (p = ia; p; p = p->ifa_next) {
      if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET || !p->ifa_netmask || (p->ifa_flags & IFF_LOOPBACK) || !(p->ifa_flags & IFF_UP)) continue;
      uint32_t ip = ((struct sockaddr_in *)p->ifa_addr)->sin_addr.s_addr, mk = ((struct sockaddr_in *)p->ifa_netmask)->sin_addr.s_addr;
      lan_note_own(l, ip);
      if (lan_private(ntohl(ip))) lan_say(l, ip | ~mk, &h);
    }
    freeifaddrs(ia);
  }
#endif
  if (l->lan_ip[0]) {
    struct in_addr x;
    if (inet_pton(AF_INET, l->lan_ip, &x) == 1 && lan_private(ntohl(x.s_addr))) lan_say(l, x.s_addr, &h);
  }
}

#ifdef _WIN32
enum { LAN_REFUSED = WSAECONNREFUSED };
#else
enum { LAN_REFUSED = ECONNREFUSED };
#endif

static void lan_connect(Link *l, uint32_t ip, uint16_t port, int64_t now) {
  LanSock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#ifdef _WIN32
  if (s == INVALID_SOCKET) return;
#else
  if (s < 0) return;
#endif
  lan_flags((int)s);
  struct sockaddr_in a;
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = ip;
  connect(s, (struct sockaddr *)&a, sizeof a); /* não bloqueia: lan_poll vê quando completa */
  l->cfd = (int)s;
  l->peer_ip = ip;
  l->peer_port = port;
  l->lan_conn_ms = now;
}

/* ---- a sessão ----
 * Quem conectou é quem reconecta. Os dois lados fecham a conexão muda; a nova começa com LINK_BACK {sessão, quantas mensagens recebi} de lá e de cá, e cada um manda de novo as que o outro não recebeu.
 * Para o aparelho nada aconteceu: ele só ficou parado à espera de uma mensagem que demorou. */
static void lan_session(Link *l) {
  if (!l->hist) l->hist = calloc(LAN_HIST, sizeof *l->hist);
  l->tx_seq = l->tx_next = l->rx_seq = 0;
  l->tx_off = 0;
  uint64_t x = (link_us() ^ (uint64_t)l->lan_id << 32 ^ (uint64_t)(uintptr_t)l->hist) * 0x9E3779B97F4A7C15ull;
  l->ses_mine = (uint32_t)(x >> 32);
}

static void lan_suspend(Link *l, bool gone) {
  int64_t now = now_ms();
  if (l->fd >= 0) { close(l->fd); l->fd = -1; }
  l->rx_n = 0;
  l->resuming = false;
  if (!l->susp_ms) { l->susp_ms = now; l->susp_lim = now + LAN_LOST_MS; }
  if (gone && l->host && l->susp_lim > now + LAN_GONE_MS) l->susp_lim = now + LAN_GONE_MS; /* a rede está de pé e foi ele quem fechou: ou volta logo, ou saiu. Quem refaz a conexão não conta com isto: o anfitrião também fecha quando não o ouve, e se saiu de fato a porta recusa */
}

/* manda o que falta; o que não couber no socket fica para a próxima vez */
static void lan_pump(Link *l) {
  while (l->fd >= 0 && !l->resuming && l->tx_next != l->tx_seq) {
    uint32_t i = l->tx_next % LAN_HIST, n = l->tx_seq - l->tx_next;
    if (n > LAN_HIST - i) n = LAN_HIST - i;
    if (n > 64) n = 64;
    ssize_t r = send(l->fd, (const char *)&l->hist[i] + l->tx_off, n * sizeof *l->hist - l->tx_off, MSG_NOSIGNAL | MSG_DONTWAIT);
    if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK) lan_suspend(l, false); return; }
    l->tx_off += (size_t)r;
    l->tx_next += (uint32_t)(l->tx_off / sizeof *l->hist);
    l->tx_off %= sizeof *l->hist;
  }
}

static LinkMsg *lan_at(Link *l, uint32_t n) { return &l->hist[n % LAN_HIST]; }

static bool lan_queue(Link *l, const LinkMsg *m) {
  if (!l->hist) return false;
  uint32_t left = l->tx_seq - l->tx_next;
  if (m->type == LINK_TIME && left && (left > 1 || !l->tx_off) && lan_at(l, l->tx_seq - 1)->type == LINK_TIME) l->tx_seq--; /* só o último horário importa: o que ainda não saiu dá lugar a este. São uns 1500 por segundo com o cabo aberto e parado, e numa queda eles encheriam a sessão em 5 s */
  *lan_at(l, l->tx_seq++) = *m;
  if (!l->cork || (m->type < LINK_DATA && m->type != LINK_TIME) || l->tx_seq - l->tx_next >= 64) lan_pump(l);
  return true;
}

static bool lan_say_back(Link *l) {
  LinkMsg m;
  memset(&m, 0, sizeof m);
  m.magic = LINK_MAGIC; m.type = LINK_BACK; m.version = LAN_VERSION; m.a = l->ses; m.b = l->rx_seq;
  return send(l->fd, &m, sizeof m, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)sizeof m;
}

/* a conexão nova está de pé e sei o que ele recebeu */
static bool lan_restart(Link *l, uint32_t got, int64_t now) {
  if (l->tx_seq - got > LAN_HIST) { link_close(l, TR(l->lang, "Connection lost", "Conexão perdida")); return false; }
  uint32_t w = got; /* o que ele não recebeu, sem os horários já superados: quedas seguidas também não enchem a sessão */
  for (uint32_t i = got; i != l->tx_seq; i++) {
    if (w != got && lan_at(l, i)->type == LINK_TIME && lan_at(l, w - 1)->type == LINK_TIME) w--;
    *lan_at(l, w++) = *lan_at(l, i);
  }
  l->tx_seq = w;
  l->tx_next = got;
  l->tx_off = 0;
  l->resuming = false;
  l->susp_ms = 0;
  l->last_rx_ms = now;
  note(l, TR(l->lang, "Connection restored", "Conexão restabelecida"));
  lan_pump(l);
  return l->fd >= 0;
}

/* quem reconectou lê a resposta */
static bool lan_back(Link *l, const LinkMsg *m, int64_t now) {
  if (m->type == LINK_BACK && m->a == l->ses) return lan_restart(l, m->b, now);
  link_close(l, TR(l->lang, "Connection closed by the other game", "Conexão encerrada pelo outro jogo")); /* ele já não tem esta sessão */
  return false;
}

static void lan_check(Link *l, int64_t now) {
  if (l->pfd >= 0) {
    LinkMsg m;
    ssize_t r = lan_recv(l->pfd, &m, &l->prx, &l->prx_n);
    bool ok = r == (ssize_t)sizeof m && m.magic == LINK_MAGIC && m.version == LAN_VERSION;
    if (ok && m.type == LINK_BACK && m.a == l->ses && l->host && l->state == LINK_CONNECTED) {
      if (l->fd >= 0) close(l->fd);
      l->fd = l->pfd;
      l->pfd = -1;
      l->rx_n = 0;
      if (lan_say_back(l)) lan_restart(l, m.b, now);
      else lan_suspend(l, false);
    } else if (r >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) || now - l->pfd_ms > 3000) {
      struct sockaddr_in a;
      socklen_t n = sizeof a;
      m.text[sizeof m.text - 1] = 0;
      if (ok && m.type == LINK_HELLO && l->susp_ms && l->host && !strcmp(m.text, l->peer_name) && getpeername((LanSock)l->pfd, (struct sockaddr *)&a, &n) == 0 && a.sin_addr.s_addr == l->peer_ip) {
        link_close(l, TR(l->lang, "Connection closed by the other game", "Conexão encerrada pelo outro jogo")); /* é ele mesmo, começando de novo: a próxima tentativa dele já entra */
        return;
      }
      if (ok && m.type == LINK_HELLO) { /* um terceiro jogo */
        int keep = l->fd;
        LinkState st = l->state;
        l->fd = l->pfd;
        l->state = LINK_LISTENING; /* o BUSY não é da sessão */
        link_send(l, LINK_BUSY, 0, 0, 0, 0);
        l->fd = keep;
        l->state = st;
      }
      close(l->pfd);
      l->pfd = -1;
    }
  }
  if (l->state != LINK_CONNECTED) return;
  if (!l->susp_ms) { if (!l->cork) lan_pump(l); return; }
  if (now > l->susp_lim) { link_close(l, TR(l->lang, "No response from the other game", "Sem resposta do outro jogo")); return; }
  if (!l->host && l->fd < 0 && l->cfd < 0 && now - l->back_ms >= 500) { l->back_ms = now; lan_connect(l, l->peer_ip, l->peer_port, now); }
}

static void lan_poll(Link *l, int64_t now) {
  if (l->susp_ms && now - l->poll_ms > 1000) l->susp_lim += now - l->poll_ms; /* fui eu que parei (o computador engasgou): esse tempo não conta contra ele */
  l->poll_ms = now;
  if (l->lfd < 0) {
    if (now < l->retry_ms) return;
    l->retry_ms = now + 5000;
    if (!lan_open(l)) { note(l, TR(l->lang, "Local network unavailable", "Rede local indisponível")); return; }
    l->retry_ms = 0;
    note(l, TR(l->lang, "Looking for another game on the local network...", "Procurando outro jogo na rede local..."));
  }
  if (l->state == LINK_CONNECTED && now - l->lan_beat_ms >= 1000) { l->lan_beat_ms = now; link_send(l, LINK_BEAT, 0, 0, 0, 0); } /* sem transferências o fio fica calado: isto diz que a janela vive */
  if (l->fd >= 0 && l->state != LINK_CONNECTED && now - l->last_rx_ms > 3000) link_close(l, NULL); /* conectou e nunca disse quem é */
  if (l->cfd >= 0) { /* conexão em andamento */
    fd_set w, e;
    struct timeval tv = {0, 0};
    FD_ZERO(&w); FD_ZERO(&e);
    FD_SET((LanSock)l->cfd, &w); FD_SET((LanSock)l->cfd, &e);
    int r = select(l->cfd + 1, NULL, &w, &e, &tv), err = 0;
    socklen_t n = sizeof err;
    if (r > 0) getsockopt((LanSock)l->cfd, SOL_SOCKET, SO_ERROR, (char *)&err, &n);
    if (r > 0 && !err && FD_ISSET((LanSock)l->cfd, &w) && l->fd < 0 && lan_peer_ok(l->cfd)) {
      l->fd = l->cfd; l->cfd = -1;
      l->last_rx_ms = now;
      l->rx_n = 0;
      if (l->state == LINK_CONNECTED) { l->resuming = true; if (!lan_say_back(l)) lan_suspend(l, false); return; }
      l->host = false;
      l->peer_hello = l->hello_sent = false;
      lan_session(l);
      send_hello(l);
    } else if (r > 0 || l->fd >= 0 || now - l->lan_conn_ms > (l->susp_ms ? 4000 : 1500)) { /* o Windows só avisa a recusa depois de 2 s */
      if (r > 0 && err == LAN_REFUSED && l->susp_ms && l->susp_lim > now + 2000) l->susp_lim = now + 2000; /* o computador dele respondeu que ali não há mais ninguém; rede inacessível é outra coisa */
      close(l->cfd); l->cfd = -1;
    }
  }
  if (l->state == LINK_CONNECTED && l->ufd < 0) return;
  if (l->ufd < 0) { int dp = 0; if (lan_direct(&dp) == 'C' && l->fd < 0 && l->cfd < 0 && now >= l->retry_ms) { struct in_addr x; x.s_addr = htonl(INADDR_LOOPBACK); if (l->lan_ip[0]) inet_pton(AF_INET, l->lan_ip, &x); lan_connect(l, x.s_addr, (uint16_t)dp, now); } return; }
  if (l->fd < 0 && l->state != LINK_CONNECTED && now - l->lan_ann_ms >= 500) { l->lan_ann_ms = now; lan_announce(l); } /* antes de ouvir: é aqui que se conhecem os endereços deste computador */
  LanHello h;
  struct sockaddr_in a;
  for (int k = 0; k < 32; k++) { /* os anúncios dos outros (lidos também com par, para a fila não encher) */
    socklen_t n = sizeof a;
    int r = (int)recvfrom((LanSock)l->ufd, (char *)&h, sizeof h, 0, (struct sockaddr *)&a, &n);
    if (r < 0) break;
    if (l->fd >= 0 || l->cfd >= 0 || l->state == LINK_CONNECTED || now < l->retry_ms) continue;
    if (r != (int)sizeof h || memcmp(h.magic, LAN_MAGIC, 8) || h.id == l->lan_id || !h.port || memcmp(h.gen, l->gen, sizeof h.gen) || !lan_private(ntohl(a.sin_addr.s_addr)) || lan_is_own(l, a.sin_addr.s_addr)) continue;
    if (!l->lan_skip_ms) l->lan_skip_ms = now; /* desde quando ouço alguém sem ter conexão */
    if (l->lan_id < h.id || now - l->lan_skip_ms > 2000) lan_connect(l, a.sin_addr.s_addr, h.port, now);
  }
  if (l->fd >= 0) l->lan_skip_ms = 0;
}

/* ---- ensaio: atraso de rede acrescentado na chegada, sem trocar a ordem ---- */
struct LanLate { struct { uint64_t due; LinkMsg m; } q[LAN_LATE]; unsigned h, n; uint64_t last; uint32_t rnd; };

static void late_push(Link *l, const LinkMsg *m) {
  if (!l->late) { l->late = calloc(1, sizeof *l->late); if (!l->late) return; l->late->rnd = l->lan_id; }
  struct LanLate *q = l->late;
  if (q->n == LAN_LATE) { link_close(l, "late"); return; }
  uint64_t due = link_us() + l->lan_lat_us;
  q->rnd = q->rnd * 1664525u + 1013904223u;
  if (l->lan_jit_us && (q->rnd >> 16) % 20 == 0) due += (q->rnd >> 8) % l->lan_jit_us; /* uma em 20 oscila */
  if (due < q->last) due = q->last;
  q->last = due;
  unsigned k = (q->h + q->n++) % LAN_LATE;
  q->q[k].due = due; q->q[k].m = *m;
}

static bool late_pop(Link *l, LinkMsg *m) {
  struct LanLate *q = l->late;
  if (!q || !q->n || q->q[q->h].due > link_us()) return false;
  *m = q->q[q->h].m;
  q->h = (q->h + 1) % LAN_LATE;
  q->n--;
  return true;
}

static bool late_wait(Link *l, int ms) {
  struct LanLate *q = l->late;
  if (!q->n) return false;
  uint64_t end = link_us() + (uint64_t)ms * 1000, due = q->q[q->h].due;
  if (due < end) end = due;
  while (link_us() < end) {
#ifdef _WIN32
    SwitchToThread();
#endif
  }
  return true;
}
