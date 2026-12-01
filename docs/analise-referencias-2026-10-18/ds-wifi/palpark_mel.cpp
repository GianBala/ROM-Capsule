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
// Base das funções de plataforma (Platform.h) do executor do oráculo do Pal Park.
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
std::string g_save_nds, g_save_gba;
static void grava(const std::string &p, const u8 *d, u32 len) { if (p.empty() || !d) return; FILE *f = fopen(p.c_str(), "wb"); if (f) { fwrite(d, 1, len, f); fclose(f); } }
void WriteNDSSave(const u8 *d, u32 len, u32, u32, void *) { grava(g_save_nds, d, len); }
void WriteGBASave(const u8 *d, u32 len, u32, u32, void *) { grava(g_save_gba, d, len); }
void MP_Begin(void *) {}
void MP_End(void *) {}
int MP_SendPacket(u8 *, int len, u64, void *) { return len; }
int MP_RecvPacket(u8 *, u64 *, void *) { return 0; }
int MP_SendCmd(u8 *, int len, u64, void *) { return len; }
int MP_SendReply(u8 *, int len, u64, u16, void *) { return len; }
int MP_SendAck(u8 *, int len, u64, void *) { return len; }
int MP_RecvHostPacket(u8 *, u64 *, void *) { return 0; }
u16 MP_RecvReplies(u8 *, u64, u16, void *) { return 0; }
void WriteFirmware(const Firmware &, u32, u32, void *) {}
void WriteDateTime(int, int, int, int, int, int, void *) {}









int Net_SendPacket(u8 *, int, void *) { return 0; }
int Net_RecvPacket(u8 *, void *) { return 0; }
void Camera_Start(int, void *) {}
void Camera_Stop(int, void *) {}
void Camera_CaptureFrame(int, u32 *, int, int, bool, void *) {}
void Mic_Start(void *) {}
void Mic_Stop(void *) {}
int Mic_ReadInput(s16 *, int, void *) { return 0; }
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
// Oráculo do Pal Park (F5.8 do plano da conexão do DS): UMA instância do melonDS (só o núcleo, sem janela, BIOS livre e firmware gerado, partida direta) com o cartucho de GBA e o
// save dele no slot 2, dirigida pela mesma interface de comandos do nosso modo remoto (cmd.txt/out.txt numa pasta: run N, key BOTAO HOLD, tap X Y HOLD, shot ARQ.ppm, save, info,
// dump, quit), para os mesmos pilotos Python dirigirem os dois emuladores. Só usa a interface pública (NDS.h, Args.h, NDSCart.h, GBACart.h, Platform.h). Código nosso, não distribuído.
// uso: palpark_mel ROM_DS SAVE_DS PASTA ROM_GBA SAVE_GBA [--clock AAAA-MM-DDTHH:MM]
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
static int keymask2(const char *n) {
  static const struct { const char *n; int bit; } K[] = {{"a", 0}, {"b", 1}, {"select", 2}, {"start", 3}, {"right", 4}, {"left", 5}, {"up", 6}, {"down", 7}, {"r", 8}, {"l", 9}, {"x", 10}, {"y", 11}};
  for (auto &k : K) if (!strcmp(k.n, n)) return k.bit; return -1;
}
static std::vector<u8> le(const std::string &p) { std::ifstream f(p, std::ios::binary); return std::vector<u8>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); }
static void salva_tudo(NDS &n) {
  const u8 *g = n.GetGBASave(); u32 gl = n.GetGBASaveLength();
  if (g && gl) { FILE *f = fopen(melonDS::Platform::g_save_gba.c_str(), "wb"); if (f) { fwrite(g, 1, gl, f); fclose(f); } }
  auto *c = n.GetNDSCart(); const u8 *s = c ? c->GetSaveMemory() : nullptr; u32 sl = c ? c->GetSaveMemoryLength() : 0;
  if (s && sl) { FILE *f = fopen(melonDS::Platform::g_save_nds.c_str(), "wb"); if (f) { fwrite(s, 1, sl, f); fclose(f); } }
}
int main(int argc, char **argv) {
  if (argc < 6) { fprintf(stderr, "uso: palpark_mel ROM_DS SAVE_DS PASTA ROM_GBA SAVE_GBA [--clock AAAA-MM-DDTHH:MM]\n"); return 2; }
  std::string rom = argv[1], dir = argv[3], grom = argv[4];
  melonDS::Platform::g_save_nds = argv[2]; melonDS::Platform::g_save_gba = argv[5];
  int Y = 2026, M = 11, D = 18, H = 12, Mi = 0;
  for (int i = 6; i + 1 < argc; i++) if (!strcmp(argv[i], "--clock")) sscanf(argv[i + 1], "%d-%d-%dT%d:%d", &Y, &M, &D, &H, &Mi);
  std::vector<u8> rdata = le(rom), gdata = le(grom), gsav = le(argv[5]), dsav = le(argv[2]);
  NDSCart::NDSCartArgs ca;
  if (!dsav.empty()) { ca.SRAM = std::make_unique<u8[]>(dsav.size()); memcpy(ca.SRAM.get(), dsav.data(), dsav.size()); ca.SRAMLength = (u32)dsav.size(); }
  NDSArgs args; args.JIT = std::nullopt;
  args.Firmware.GetHeader().MacAddr = {0x00, 0x09, 0xBF, 0x00, 0x00, 0x01};   // o mesmo endereço do chip do nosso motor (o jogo grava o MAC no save)
  args.Firmware.UpdateChecksums();
  auto nds = std::make_unique<NDS>(std::move(args), nullptr);
  nds->GPU.SetRenderer(std::make_unique<SoftRenderer>(*nds));
  auto cart = NDSCart::ParseROM(rdata.data(), (u32)rdata.size(), nullptr, std::move(ca));
  if (!cart) { fprintf(stderr, "ROM do DS não aceita: %s\n", rom.c_str()); return 2; }
  auto gcart = GBACart::ParseROM(gdata.data(), (u32)gdata.size(), gsav.empty() ? nullptr : gsav.data(), (u32)gsav.size(), nullptr);
  if (!gcart) { fprintf(stderr, "ROM do GBA não aceita: %s\n", grom.c_str()); return 2; }
  nds->SetNDSCart(std::move(cart));
  nds->SetGBACart(std::move(gcart));
  nds->Reset(); nds->SetupDirectBoot(rom);
  nds->RTC.SetDateTime(Y, M, D, H, Mi, 0);
  nds->Start();
  std::string cmdp = dir + "/cmd.txt", outp = dir + "/out.txt";
  size_t off = 0; bool quit = false; unsigned long frame = 0; int keys_until[12] = {}, touch_until = 0, tx = 0, ty = 0;
  std::vector<unsigned char> shot;
  auto reply = [&](const char *fmt, ...) { va_list a; va_start(a, fmt); char b[600]; vsnprintf(b, sizeof b, fmt, a); va_end(a); FILE *f = fopen(outp.c_str(), "ab"); if (f) { fprintf(f, "%s\n", b); fclose(f); } };
  printf("pronto\n"); fflush(stdout);
  while (!quit) {
    std::string txt; { std::ifstream f(cmdp, std::ios::binary); if (f) { f.seekg(off); txt.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()); } }
    size_t nl = txt.find('\n');
    if (nl == std::string::npos) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); continue; }
    std::string line = txt.substr(0, nl); off += nl + 1;
    unsigned id = 0; char cmd[32] = "", a1[300] = ""; int x = 0, y = 0; sscanf(line.c_str(), "%u %31s %299s", &id, cmd, a1);
    if (!strcmp(cmd, "run")) {
      int n = atoi(a1);
      for (int k = 0; k < n; k++) {
        int keys = 0; for (int b = 0; b < 12; b++) if (keys_until[b] > 0) { keys |= 1 << b; keys_until[b]--; }
        nds->SetKeyMask(~keys & 0xFFF);
        if (touch_until > 0) { nds->TouchScreen(tx, ty); touch_until--; } else nds->ReleaseScreen();
        nds->RunFrame(); frame++;
      }
      void *top = nullptr, *bot = nullptr; nds->GPU.GetFramebuffers(&top, &bot);
      if (top && bot) { shot.resize(256 * 384 * 3); for (int sc = 0; sc < 2; sc++) { u32 *fb = (u32 *)(sc == 0 ? top : bot); for (int i = 0; i < 256 * 192; i++) { u32 c = fb[i]; unsigned char *d = &shot[(sc * 256 * 192 + i) * 3]; d[0] = (c >> 16) & 0xFF; d[1] = (c >> 8) & 0xFF; d[2] = c & 0xFF; } } }
      reply("%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "key")) { int hold = 4; sscanf(line.c_str(), "%*u %*s %*s %d", &hold); int b = keymask2(a1); if (b >= 0) keys_until[b] = hold; reply("%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "tap")) { int hold = 8; sscanf(line.c_str(), "%*u %*s %d %d %d", &x, &y, &hold); tx = x; ty = y; touch_until = hold; reply("%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "shot")) { if (!shot.empty()) write_ppm(a1, shot.data(), 256, 384); reply("%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "save")) { salva_tudo(*nds); reply("%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "info")) { reply("%u ok f=%lu", id, frame);
    } else if (!strcmp(cmd, "dump")) { // dump CPU ENDERECO TAMANHO ARQUIVO (CPU 9 ou 7; pelo barramento do núcleo)
      int cpu = 9; char as[40] = "", ss[40] = "", path[300] = ""; sscanf(line.c_str(), "%*u %*s %d %39s %39s %299s", &cpu, as, ss, path);
      u32 addr = (u32)strtoull(as, nullptr, 0), size = (u32)strtoull(ss, nullptr, 0);
      FILE *f = size && size <= (64u << 20) ? fopen(path, "wb") : nullptr;
      if (!f) reply("%u erro dump", id);
      else { for (u32 k = 0; k < size; k++) fputc(cpu == 7 ? nds->ARM7Read8(addr + k) : nds->ARM9Read8(addr + k), f); fclose(f); reply("%u ok dump %u bytes", id, size); }
    } else if (!strcmp(cmd, "quit")) { salva_tudo(*nds); reply("%u ok quit", id); quit = true;
    } else reply("%u erro comando=%s", id, cmd);
  }
  return 0;
}
