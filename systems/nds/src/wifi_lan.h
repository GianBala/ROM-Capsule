#pragma once
#include "wifi_mac.h"

/* O sem fio local do DS por uma rede de verdade (LAN), onde uma ida e volta leva milissegundos e não os 16 µs que o rádio dá.
 *
 * Entre janelas do mesmo PC as máquinas andam travadas a cada 2.048 ciclos e cada quadro do ar vale no instante exato. Pela rede isso pararia o jogo umas mil vezes por quadro. O que torna a LAN
 * possível é o ciclo multijogador do DS: o pai manda o CMD, cada filho responde na sua vez e o pai fecha com o ACK, e a resposta do filho NÃO depende do CMD que acabou de chegar: o programa a deixa
 * pronta antes, em W_TXBUF_REPLY1. Medido nos jogos (30/12/2026): ela é escrita na linha 240, 1,3 ms antes do CMD (linha 0), e nunca é trocada nem cancelada depois. Então:
 *
 *   - o filho manda a resposta pela rede assim que o programa a escreve (lan_reply1), e não quando o CMD chega; o que o chip dele "transmite" ao ouvir o CMD não vai a lugar nenhum;
 *   - o pai guarda as respostas em ordem (uma fila por AID) e o chip dele as ouve na janela do próximo ciclo. Se a de um filho ainda não chegou, ele ouve a resposta vazia que o chip do filho manda
 *     sozinho quando o programa se atrasa: o jogo já sabe lidar com isso, e a que faltou vale no ciclo seguinte. É a vazia da biblioteca do filho, que diz ao programa do pai que o ciclo foi lido;
 *   - o CMD e o ACK do ciclo vão ao filho numa mensagem só, quando o ciclo do pai acaba, e o chip dele os ouve com a distância original entre os dois;
 *   - um quadro que chega com o chip ocupado, ou com o anel cheio, espera a vez, em vez de se perder: quem mandou não tinha como saber;
 *   - o que chega em rajada, depois de um engasgo da rede ou de um dos computadores, é ouvido no compasso em que saiu, e o atraso se desfaz aos poucos. O jogo combina um passo com o outro e conta quadros até o
 *     seguinte: ouvida de uma vez, a mensagem seguinte chega antes de ele estar pronto;
 *   - fora isso, tudo vale assim que chega. A hora em que saiu, passada para o relógio daqui, só atrapalha: quando os dois relógios se afastam, uma resposta que já está aqui ficaria esperando;
 *   - se a rede para, o ciclo continua como se o filho não tivesse o que dizer, até a espera (ds_net.h) segurar o jogo, uns 200 ms depois. A mensagem nunca se perde, só atrasa. Dar o filho por mudo
 *     e repetir o ciclo só para ele, como o rádio faria, desencontrava os outros: com três aparelhos a conversa do jogo parava de vez.
 *
 * Os outros quadros (beacon, autenticação, associação, dados comuns) só chegam mais tarde. O beacon leva o relógio do pai, e o filho acerta por ele a linha do vídeo: o atraso da rede é somado à
 * conta, para os dois relógios continuarem iguais.
 *
 * O ritmo do filho: cada computador faz o quadro inteiro de uma vez, em poucos ms, e dorme até o seguinte. Se os dois acordam numa ordem ruim, a resposta chega logo depois de o pai precisar dela e
 * espera quase um quadro na fila: o jogo passa a trocar dados em metade dos quadros (na lousa da geração 4 o traço saía picotado, até sem atraso nenhum). Então o pai diz, em cada ciclo, quanto a
 * resposta de cada filho esperou; o filho sabe quanto o ciclo esperou por ele; e desloca o próprio ritmo (wifi_lan_fase, em fração de quadro) até as duas folgas ficarem iguais. Assim a resposta volta
 * no ciclo seguinte, como no rádio, com até uns 7 ms de rede em cada sentido.
 *
 * E o filho não dorme no fim do quadro (linha 192), e sim em LAN_SONO, pouco antes: o jogo lê o que chegou logo no VBlank, e um ciclo que chegasse durante o sono só seria lido um quadro depois. */

enum { LAN_SONO = 150 };   /* o ciclo inteiro ocupa o rádio por umas 25 linhas (230 bytes de dados na geração 4, as respostas e o ACK), e o ARM7 ainda tem de entregá-lo ao programa antes do VBlank */
enum { LAN_SEM_FOLGA = 0xFFFF, LAN_FOLGAS = 4 };   /* os AIDs 1 a 4: não há mais de quatro aparelhos */
enum { LAN_FILA = 32, LAN_AIDS = 16, LAN_REP_MAX = 1024, LAN_NULA = 30 };   /* a resposta de um filho leva no máximo 512 bytes de dados; a sem dados: cabeçalho (24), 2 bytes da biblioteca e FCS (4) */

typedef struct {
  uint16_t len;
  uint16_t ciclo;             /* o último ciclo do pai que o filho tinha ouvido ao escrevê-la */
  int64_t chegou;             /* quando chegou, em µs do relógio deste computador */
  uint8_t rate;
  bool estado;                /* o cliente do Download Play dizendo em que ponto está */
  bool solta;                 /* sem dados do programa, ou só diz em que ponto o filho está: pode ser pulada quando já há outra depois */
  uint8_t d[LAN_REP_MAX];
} LanRep;

typedef struct {
  LanRep q[LAN_FILA];
  int h, n;
  uint8_t mac[6];             /* o endereço do filho, para a resposta vazia */
  int64_t ult;                /* a última notícia do chip dele: uma resposta, ou o aviso de que ouviu um CMD sem ter o que responder (0 = nenhuma desde a associação) */
  int64_t disse;              /* a última resposta que o programa dele escreveu, com dados ou sem (0 = nenhuma) */
  uint8_t nula[LAN_NULA];     /* a dela sem os dados: o que a biblioteca dele escreve quando leu o ciclo e não tem o que dizer */
  uint16_t seq;
  uint16_t pulou;             /* o ciclo em que uma resposta sem dados foi pulada pela última vez */
  uint16_t folga;             /* quantos µs a resposta que ele ouviu neste ciclo esperou na fila (LAN_SEM_FOLGA = não havia) */
} LanFilho;

typedef struct { double c, s; unsigned n; } LanGiro;   /* a média de um tempo que dá a volta a cada quadro */

typedef struct WifiLan {
  bool on;
  WifiAirFrame cmd;           /* o CMD do ciclo em curso, à espera do ACK */
  bool cmd_ok;
  LanFilho filho[LAN_AIDS];
  int64_t fim[4];             /* por lugar no grupo: o fim do último quadro posto na fila do chip (a ordem do emissor se mantém) */
  int64_t veio[4], ouvido[4]; /* ...do último ciclo: quando saiu, no relógio de quem mandou, e quando foi ouvido, no daqui */
  int64_t credito[4];         /* ...e quanto ele ainda pode se adiantar ao compasso de quem mandou (wifi_lan_quando) */
  bool respondi;              /* filho: respondi ao CMD que ouvi por último; o ACK não pode dizer que a resposta se perdeu */
  unsigned ciclos;            /* pai: quantos já fez; o número (16 bits) vai com cada um */
  uint16_t ouvi;              /* filho: o número do último ciclo que chegou */
  int64_t falou;              /* µs: o último ciclo, como pai ou como filho (0 = nenhum): enquanto houver, a casca lê a rede também enquanto espera a hora do quadro */
  int64_t ouviu;              /* filho, µs: quando chegou o último ciclo do meu pai */
  LanGiro no_pai, aqui;       /* filho: quanto a minha resposta espera lá, e quanto o ciclo dele espera até eu escrever a seguinte */
  unsigned descanso;          /* filho: respostas a ignorar enquanto o ritmo muda */
  int64_t hora;               /* µs: quando a casca quer o quadro seguinte (0 = não sabe) */
  bool dormindo;              /* filho: o quadro parou em LAN_SONO, até a hora (wifi_lan_dorme) */
  double fase;                /* filho: o quanto o ritmo daqui anda deslocado, em quadros (de -0,5 a 0,5; positivo = mais tarde) */
  unsigned volta_n, volta_soma, volta_max; /* pai: em quantos ciclos a resposta do programa voltou (1 = no seguinte, como no rádio) */
  unsigned estouros;          /* respostas com dados que não couberam na fila: tem de ser sempre 0 */
  unsigned vazias, puladas, adiados; /* para os testes e o diagnóstico */
} WifiLan;
