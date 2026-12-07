#include <array>
#include <string>
#include <vector>
#include <memory>
#include <sstream>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <atomic>
#include <functional>
#include <optional>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <variant>
#include <deque>
#include <list>
#include <set>
#include <unordered_map>
#include <iostream>
#include <cmath>
#include <chrono>
#include <random>
#include <bitset>
#include <tuple>
#include <utility>
#include <filesystem>
#include <semaphore>
// Referência para o DS (melonDS, só o núcleo, sem janela): mesmo uso do mref, mas com as duas telas empilhadas (256x384) como a nossa captura.
// mref_ds ROM.nds --frames N [--save ARQ] [--press F:BOTAO[:DUR]]... [--touch F:X:Y[:DUR]]... [--cmp F:NOSSA.ppm]... [--win W] [--dump DIR] [--shot F:ARQ.ppm]...
#include <cstdio>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <memory>
#include <fstream>
#include <iterator>
#include "NDS.h"
#include "Args.h"
#include "NDSCart.h"
#include "GPU.h"
#include "GPU_Soft.h"
#include "Platform.h"
#include "SPI_Firmware.h"
#include "FreeBIOS.h"

using namespace melonDS;
#include <cstdarg>
#include <deque>
#include <condition_variable>
using namespace melonDS;
static void write_ppm(const char *p, const unsigned char *rgb, int w, int h) { FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(rgb, 1, (size_t)w * h * 3, f); fclose(f); }
namespace melonDS::Platform {
void MP_Begin(void *ud); void MP_End(void *ud);
int MP_SendPacket(u8 *d, int len, u64 ts, void *ud); int MP_RecvPacket(u8 *d, u64 *ts, void *ud);
int MP_SendCmd(u8 *d, int len, u64 ts, void *ud); int MP_SendReply(u8 *d, int len, u64 ts, u16 aid, void *ud); int MP_SendAck(u8 *d, int len, u64 ts, void *ud);
int MP_RecvHostPacket(u8 *d, u64 *ts, void *ud); u16 MP_RecvReplies(u8 *d, u64 ts, u16 aidmask, void *ud);

void SignalStop(StopReason, void *) {}
std::string GetLocalFilePath(const std::string &f) { return f; }
FileHandle *OpenFile(const std::string &p, FileMode m) { const char *md = (m & FileMode::Write) ? ((m & FileMode::Read) ? "r+b" : "wb") : "rb"; return (FileHandle *)fopen(p.c_str(), md); }
FileHandle *OpenLocalFile(const std::string &p, FileMode m) { return OpenFile(p, m); }
bool FileExists(const std::string &n) { FILE *f = fopen(n.c_str(), "rb"); if (f) fclose(f); return f != nullptr; }
bool LocalFileExists(const std::string &n) { return FileExists(n); }
bool CheckFileWritable(const std::string &) { return true; }
bool CheckLocalFileWritable(const std::string &) { return true; }
bool CloseFile(FileHandle *f) { return fclose((FILE *)f) == 0; }
bool IsEndOfFile(FileHandle *f) { return feof((FILE *)f); }
bool FileReadLine(char *s, int c, FileHandle *f) { return fgets(s, c, (FILE *)f) != nullptr; }
u64 FilePosition(FileHandle *f) { return ftell((FILE *)f); }
bool FileSeek(FileHandle *f, s64 o, FileSeekOrigin w) { return fseek((FILE *)f, o, w == FileSeekOrigin::Start ? SEEK_SET : w == FileSeekOrigin::Current ? SEEK_CUR : SEEK_END) == 0; }
void FileRewind(FileHandle *f) { rewind((FILE *)f); }
u64 FileRead(void *d, u64 s, u64 c, FileHandle *f) { return fread(d, s, c, (FILE *)f); }
bool FileFlush(FileHandle *f) { return fflush((FILE *)f) == 0; }
u64 FileWrite(const void *d, u64 s, u64 c, FileHandle *f) { return fwrite(d, s, c, (FILE *)f); }
u64 FileWriteFormatted(FileHandle *f, const char *fmt, ...) { va_list a; va_start(a, fmt); int n = vfprintf((FILE *)f, fmt, a); va_end(a); return n < 0 ? 0 : n; }
u64 FileLength(FileHandle *f) { long p = ftell((FILE *)f); fseek((FILE *)f, 0, SEEK_END); long n = ftell((FILE *)f); fseek((FILE *)f, p, SEEK_SET); return n; }
void Log(LogLevel, const char *, ...) {}
struct Thread { std::thread t; };
Thread *Thread_Create(std::function<void()> fn) { auto *t = new Thread; t->t = std::thread(fn); return t; }
void Thread_Free(Thread *t) { if (t->t.joinable()) t->t.join(); delete t; }
void Thread_Wait(Thread *t) { if (t->t.joinable()) t->t.join(); }
struct Semaphore { std::mutex m; std::condition_variable c; int n = 0; };
Semaphore *Semaphore_Create() { return new Semaphore; }
void Semaphore_Free(Semaphore *s) { delete s; }
void Semaphore_Reset(Semaphore *s) { std::lock_guard<std::mutex> l(s->m); s->n = 0; }
void Semaphore_Wait(Semaphore *s) { std::unique_lock<std::mutex> l(s->m); s->c.wait(l, [s] { return s->n > 0; }); s->n--; }
bool Semaphore_TryWait(Semaphore *s, int ms) { std::unique_lock<std::mutex> l(s->m); if (!s->c.wait_for(l, std::chrono::milliseconds(ms), [s] { return s->n > 0; })) return false; s->n--; return true; }
void Semaphore_Post(Semaphore *s, int c) { { std::lock_guard<std::mutex> l(s->m); s->n += c; } s->c.notify_all(); }
struct Mutex { std::mutex m; };
Mutex *Mutex_Create() { return new Mutex; }
void Mutex_Free(Mutex *m) { delete m; }
void Mutex_Lock(Mutex *m) { m->m.lock(); }
void Mutex_Unlock(Mutex *m) { m->m.unlock(); }
bool Mutex_TryLock(Mutex *m) { return m->m.try_lock(); }
void Sleep(u64 us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); }
u64 GetMSCount() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
u64 GetUSCount() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void WriteNDSSave(const u8 *d, u32 len, u32, u32, void *ud);
void WriteGBASave(const u8 *, u32, u32, u32, void *) {}
void WriteFirmware(const Firmware &, u32, u32, void *) {}
void WriteDateTime(int, int, int, int, int, int, void *) {}









int Net_SendPacket(u8 *, int, void *) { return 0; }
int Net_RecvPacket(u8 *, void *) { return 0; }
void Camera_Start(int, void *) {}
void Camera_Stop(int, void *) {}
void Camera_CaptureFrame(int, u32 *, int, int, bool, void *) {}
void Mic_Start(void *) {}
void Mic_Stop(void *) {}
int Mic_ReadInput(s16 *d, int n, void *) {   // PAIR_MIC=1: entrega ruído como sinal de microfone (hipótese do Xtransceiver, N2); sem ela, nenhuma amostra, como antes
  static unsigned x = 1; static int on = -1; if (on < 0) on = getenv("PAIR_MIC") ? 1 : 0; if (!on) return 0;
  for (int i = 0; i < n; i++) { x = x * 1664525u + 1013904223u; d[i] = (s16)(((int)(x >> 20) - 2048) * 8); }
  return n;
}
AACDecoder *AAC_Init() { return nullptr; }
void AAC_DeInit(AACDecoder *) {}
bool AAC_Configure(AACDecoder *, int, int) { return false; }
bool AAC_DecodeFrame(AACDecoder *, const void *, int, void *, int) { return false; }
bool Addon_KeyDown(KeyType, void *) { return false; }
void Addon_RumbleStart(u32, void *) {}
void Addon_RumbleStop(void *) {}
float Addon_MotionQuery(MotionQueryType, void *) { return 0; }
DynamicLibrary *DynamicLibrary_Load(const char *) { return nullptr; }
void DynamicLibrary_Unload(DynamicLibrary *) {}
void *DynamicLibrary_LoadFunction(DynamicLibrary *, const char *) { return nullptr; }
} // namespace melonDS::Platform

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// Duas instâncias do melonDS no mesmo processo (oráculo F2.6): cada uma numa thread, com a interface de comandos do nosso modo remoto (cmd.txt/out.txt em uma pasta por
// instância: run N, key BOTAO HOLD, tap X Y HOLD, shot ARQ.ppm, save, info, quit), de modo que os mesmos pilotos Python dirijam os dois emuladores. O multijogador local
// (Platform::MP_*) é nosso: filas por instância com espera bloqueante pelas respostas do cliente. Código nosso; só a interface vem do Platform.h do melonDS.
// uso: mref_ds_pair ROM_A SAVE_A PASTA_A ROM_B SAVE_B PASTA_B [--sync-ms N]
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
struct Inst;
static int g_reply_ms = 30;
struct Msg { std::vector<u8> d; u64 ts; };
struct Inst {
  int id = 0; std::string rom, save, dir; Inst *peer = nullptr;
  std::unique_ptr<NDS> nds;
  std::mutex m; std::condition_variable cv;
  std::deque<Msg> pkt, cmd;           // quadros que chegam (gerais; do hospedeiro)
  Msg rep[16]; bool have[16] = {};    // respostas dos clientes (só o hospedeiro usa)
  bool mp = false;
  std::atomic<unsigned long> frame{0}; std::atomic<bool> running{false}; int keys_until[12] = {}; int touch_until = 0, tx = 0, ty = 0;
  std::vector<unsigned char> shot; long ncmd = 0, nrep = 0, nack = 0, npkt = 0;
  FILE *log = nullptr;
};
static Inst *I(void *ud) { return (Inst *)ud; }
static void dlog(Inst *s, const char *what, const u8 *d, int len, u64 ts) {
  if (!s->log) return;
  fprintf(s->log, "%s f=%lu ts=%llu len=%d |", what, (unsigned long)s->frame.load(), (unsigned long long)ts, len);
  for (int i = 0; i < len && i < 600; i++) fprintf(s->log, " %02X", d[i]);
  fputc('\n', s->log); fflush(s->log);
}
namespace melonDS::Platform {
void WriteNDSSave(const u8 *d, u32 len, u32, u32, void *ud) { Inst *s = I(ud); if (!s || s->save.empty()) return; FILE *f = fopen(s->save.c_str(), "wb"); if (f) { fwrite(d, 1, len, f); fclose(f); } }
void MP_Begin(void *ud) { Inst *s = I(ud); std::lock_guard<std::mutex> l(s->m); s->mp = true; }
void MP_End(void *ud) { Inst *s = I(ud); std::lock_guard<std::mutex> l(s->m); s->mp = false; }
static void push(std::deque<Msg> &q, std::mutex &m, std::condition_variable &cv, const u8 *d, int len, u64 ts) { std::lock_guard<std::mutex> l(m); if (q.size() > 256) q.pop_front(); q.push_back({std::vector<u8>(d, d + len), ts}); cv.notify_all(); }
static int pop(std::deque<Msg> &q, std::mutex &m, u8 *out, u64 *ts) { std::lock_guard<std::mutex> l(m); if (q.empty()) return 0; Msg g = std::move(q.front()); q.pop_front(); memcpy(out, g.d.data(), g.d.size()); if (ts) *ts = g.ts; return (int)g.d.size(); }
int MP_SendPacket(u8 *d, int len, u64 ts, void *ud) { Inst *s = I(ud); s->npkt++; dlog(s, "PKT", d, len, ts); if (s->peer) push(s->peer->pkt, s->peer->m, s->peer->cv, d, len, ts); return len; }
int MP_RecvPacket(u8 *d, u64 *ts, void *ud) { Inst *s = I(ud); return pop(s->pkt, s->m, d, ts); }
int MP_SendCmd(u8 *d, int len, u64 ts, void *ud) { Inst *s = I(ud); s->ncmd++; dlog(s, "CMD", d, len, ts); if (s->peer) push(s->peer->cmd, s->peer->m, s->peer->cv, d, len, ts); return len; }
int MP_SendAck(u8 *d, int len, u64 ts, void *ud) { Inst *s = I(ud); s->nack++; dlog(s, "ACK", d, len, ts); if (s->peer) push(s->peer->cmd, s->peer->m, s->peer->cv, d, len, ts); return len; }
int MP_RecvHostPacket(u8 *d, u64 *ts, void *ud) { Inst *s = I(ud); return pop(s->cmd, s->m, d, ts); }
int MP_SendReply(u8 *d, int len, u64 ts, u16 aid, void *ud) {
  Inst *s = I(ud); s->nrep++; dlog(s, "REP", d, len, ts);
  Inst *h = s->peer; if (!h) return 0; if (aid == 0 || aid > 15) aid = 1;
  std::lock_guard<std::mutex> l(h->m);
  h->rep[aid].d.assign(d ? d : (u8 *)"", d ? d + len : (u8 *)"") ; h->rep[aid].ts = ts; h->have[aid] = true; h->cv.notify_all();
  return len;
}
u16 MP_RecvReplies(u8 *d, u64, u16 aidmask, void *ud) {
  Inst *s = I(ud); u16 got = 0;
  std::unique_lock<std::mutex> l(s->m);
  auto pronto = [&] { for (int a = 1; a < 16; a++) if ((aidmask & (1 << a)) && !s->have[a]) return false; return true; };
  s->cv.wait_for(l, std::chrono::milliseconds(g_reply_ms), pronto);
  for (int a = 1; a < 16; a++) {
    if (!(aidmask & (1 << a)) || !s->have[a]) continue;
    if (!s->rep[a].d.empty()) { memcpy(d + (a - 1) * 1024, s->rep[a].d.data(), s->rep[a].d.size()); got |= (u16)(1 << a); }
    s->have[a] = false;
  }
  return got;
}
}
static int keymask2(const char *n) {
  static const struct { const char *n; int bit; } K[] = {{"a", 0}, {"b", 1}, {"select", 2}, {"start", 3}, {"right", 4}, {"left", 5}, {"up", 6}, {"down", 7}, {"r", 8}, {"l", 9}, {"x", 10}, {"y", 11}};
  for (auto &k : K) if (!strcmp(k.n, n)) return k.bit; return -1;
}
static void loop(Inst *s) {
  std::string cmdp = s->dir + "/cmd.txt", outp = s->dir + "/out.txt";
  size_t off = 0; bool quit = false;
  auto reply = [&](const char *fmt, ...) { va_list a; va_start(a, fmt); char b[600]; vsnprintf(b, sizeof b, fmt, a); va_end(a); FILE *f = fopen(outp.c_str(), "ab"); if (f) { fprintf(f, "%s\n", b); fclose(f); } };
  while (!quit) {
    std::string txt; { std::ifstream f(cmdp, std::ios::binary); if (f) { f.seekg(off); txt.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); } }
    size_t nl = txt.find('\n');
    if (nl == std::string::npos) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); continue; }
    std::string line = txt.substr(0, nl); off += nl + 1;
    unsigned id = 0; char cmd[32] = "", a1[300] = ""; int x = 0, y = 0, h = 0; sscanf(line.c_str(), "%u %31s %299s", &id, cmd, a1);
    if (!strcmp(cmd, "run")) {
      int n = atoi(a1);
      s->running = true;
      for (int k = 0; k < n; k++) {
        int keys = 0; for (int b = 0; b < 12; b++) if (s->keys_until[b] > 0) { keys |= 1 << b; s->keys_until[b]--; }
        s->nds->SetKeyMask(~keys & 0xFFF);
        if (s->touch_until > 0) { s->nds->TouchScreen(s->tx, s->ty); s->touch_until--; } else s->nds->ReleaseScreen();
        s->nds->RunFrame(); s->frame++;
        // passo por quadro: espera o par terminar o mesmo quadro (ou parar de rodar), para as duas instâncias não se afastarem mais que um quadro
        for (int w = 0; w < 20000 && s->peer->running && s->peer->frame < s->frame; w++) std::this_thread::sleep_for(std::chrono::microseconds(100));
      }
      s->running = false;
      void *top = nullptr, *bot = nullptr; s->nds->GPU.GetFramebuffers(&top, &bot);
      if (top && bot) { s->shot.resize(256 * 384 * 3); for (int sc = 0; sc < 2; sc++) { u32 *fb = (u32 *)(sc == 0 ? top : bot); for (int i = 0; i < 256 * 192; i++) { u32 c = fb[i]; unsigned char *d = &s->shot[(sc * 256 * 192 + i) * 3]; d[0] = (c >> 16) & 0xFF; d[1] = (c >> 8) & 0xFF; d[2] = c & 0xFF; } } }
      reply("%u ok f=%lu", id, (unsigned long)s->frame.load());
    } else if (!strcmp(cmd, "key")) { int hold = 4; sscanf(line.c_str(), "%*u %*s %*s %d", &hold); int b = keymask2(a1); if (b >= 0) s->keys_until[b] = hold; reply("%u ok f=%lu", id, (unsigned long)s->frame.load());
    } else if (!strcmp(cmd, "tap")) { int hold = 8; sscanf(line.c_str(), "%*u %*s %d %d %d", &x, &y, &hold); s->tx = x; s->ty = y; s->touch_until = hold; reply("%u ok f=%lu", id, (unsigned long)s->frame.load());
    } else if (!strcmp(cmd, "shot")) { if (!s->shot.empty()) write_ppm(a1, s->shot.data(), 256, 384); reply("%u ok f=%lu", id, (unsigned long)s->frame.load());
    } else if (!strcmp(cmd, "save")) { reply("%u ok f=%lu", id, (unsigned long)s->frame.load());
    } else if (!strcmp(cmd, "info")) { reply("%u ok f=%lu cmd=%ld rep=%ld ack=%ld pkt=%ld mp=%d", id, (unsigned long)s->frame.load(), s->ncmd, s->nrep, s->nack, s->npkt, (int)s->mp);
    } else if (!strcmp(cmd, "dump")) { // dump CPU ENDERECO TAMANHO ARQUIVO (CPU 9 ou 7; pelo barramento do núcleo)
      int cpu = 9; char as[40] = "", ss[40] = "", path[300] = ""; sscanf(line.c_str(), "%*u %*s %d %39s %39s %299s", &cpu, as, ss, path);
      u32 addr = (u32)strtoull(as, nullptr, 0), size = (u32)strtoull(ss, nullptr, 0);
      FILE *f = size && size <= (64u << 20) ? fopen(path, "wb") : nullptr;
      if (!f) reply("%u erro dump", id);
      else { for (u32 k = 0; k < size; k++) fputc(cpu == 7 ? s->nds->ARM7Read8(addr + k) : s->nds->ARM9Read8(addr + k), f); fclose(f); reply("%u ok dump %u bytes", id, size); }
    } else if (!strcmp(cmd, "regs")) { auto &a9 = s->nds->ARM9; auto &a7 = s->nds->ARM7; reply("%u ok pc9=%08X pc7=%08X", id, a9.R[15], a7.R[15]);
    } else if (!strcmp(cmd, "quit")) { reply("%u ok quit", id); quit = true;
    } else reply("%u erro comando=%s", id, cmd);
  }
}
int main(int argc, char **argv) {
  if (argc < 7) { fprintf(stderr, "uso: mref_ds_pair ROM_A SAVE_A PASTA_A ROM_B SAVE_B PASTA_B [--sync-ms N]\n"); return 2; }
  for (int i = 7; i < argc; i++) if (!strcmp(argv[i], "--sync-ms") && i + 1 < argc) g_reply_ms = atoi(argv[++i]);
  Inst P[2];
  for (int k = 0; k < 2; k++) {
    Inst &s = P[k]; s.id = k; s.rom = argv[1 + 3 * k]; s.save = argv[2 + 3 * k]; s.dir = argv[3 + 3 * k]; s.peer = &P[1 - k];
    if (getenv("PAIR_LOG")) { std::string p = s.dir + "/mp.log"; s.log = fopen(p.c_str(), "w"); }
    std::ifstream rf(s.rom, std::ios::binary); std::vector<u8> rdata((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
    NDSCart::NDSCartArgs ca;
    { std::ifstream sf(s.save, std::ios::binary); if (sf) { std::vector<u8> sd((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>()); if (!sd.empty()) { ca.SRAM = std::make_unique<u8[]>(sd.size()); memcpy(ca.SRAM.get(), sd.data(), sd.size()); ca.SRAMLength = (u32)sd.size(); } } }
    NDSArgs args; args.JIT = std::nullopt;
    args.Firmware.GetHeader().MacAddr = {0x00, 0x09, 0xBF, 0x11, 0x22, (u8)(0x33 + k)};
    args.Firmware.UpdateChecksums();
    s.nds = std::make_unique<NDS>(std::move(args), &s);
    s.nds->GPU.SetRenderer(std::make_unique<SoftRenderer>(*s.nds));
    auto cart = NDSCart::ParseROM(rdata.data(), (u32)rdata.size(), nullptr, std::move(ca));
    if (!cart) { fprintf(stderr, "ROM não aceita: %s\n", s.rom.c_str()); return 2; }
    s.nds->SetNDSCart(std::move(cart));
    s.nds->Reset(); s.nds->SetupDirectBoot(s.rom);
    s.nds->RTC.SetDateTime(2026, 11, 18, 12, 0, 0);
    s.nds->Start();
  }
  printf("pronto\n"); fflush(stdout);
  std::thread t0(loop, &P[0]), t1(loop, &P[1]);
  t0.join(); t1.join();
  return 0;
}
