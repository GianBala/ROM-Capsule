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
#define private public
#define protected public
#include "SPU.h"
#undef private
#undef protected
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
static std::string g_save_path;

namespace melonDS::Platform {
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
void WriteNDSSave(const u8 *d, u32 len, u32, u32, void *) { if (g_save_path.empty()) return; FILE *f = fopen(g_save_path.c_str(), "wb"); if (f) { fwrite(d, 1, len, f); fclose(f); } }
void WriteGBASave(const u8 *, u32, u32, u32, void *) {}
void WriteFirmware(const Firmware &, u32, u32, void *) {}
void WriteDateTime(int, int, int, int, int, int, void *) {}
void MP_Begin(void *) {}
void MP_End(void *) {}
int MP_SendPacket(u8 *, int, u64, void *) { return 0; }
int MP_RecvPacket(u8 *, u64 *, void *) { return 0; }
int MP_SendCmd(u8 *, int, u64, void *) { return 0; }
int MP_SendReply(u8 *, int, u64, u16, void *) { return 0; }
int MP_SendAck(u8 *, int, u64, void *) { return 0; }
int MP_RecvHostPacket(u8 *, u64 *, void *) { return 0; }
u16 MP_RecvReplies(u8 *, u64, u16, void *) { return 0; }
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

struct Press { int f, hold, mask; };
struct Touch { int f, hold, x, y; };
struct Cmp { int f; const char *path; unsigned char *ours = nullptr; int w = 0, h = 0; double best = 1e9; int off = 0; double mean = 0; bool done = false; };
struct Shot { int f; const char *path; };
static unsigned char *read_ppm(const char *p, int *w, int *h) {
  FILE *f = fopen(p, "rb"); if (!f) return nullptr; int mx; if (fscanf(f, "P6 %d %d %d", w, h, &mx) != 3) { fclose(f); return nullptr; } fgetc(f);
  size_t n = (size_t)*w * *h * 3; unsigned char *b = (unsigned char *)malloc(n); if (fread(b, 1, n, f) != n) { free(b); b = nullptr; } fclose(f); return b;
}
static void write_ppm(const char *p, const unsigned char *rgb, int w, int h) { FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(rgb, 1, (size_t)w * h * 3, f); fclose(f); }
static int keymask(const char *n) {
  static const struct { const char *n; int m; } K[] = {{"a", 1}, {"b", 2}, {"select", 4}, {"start", 8}, {"right", 16}, {"left", 32}, {"up", 64}, {"down", 128}, {"r", 256}, {"l", 512}, {"x", 1024}, {"y", 2048}};
  for (auto &k : K) if (!strcmp(k.n, n)) return k.m; return 0;
}

int main(int argc, char **argv) {
  if (argc < 2) return 2;
  const char *rom = argv[1], *save = nullptr, *dump = nullptr, *audio = nullptr; FILE *af = nullptr; int frames = 0, win = 6;
  std::vector<Press> press; std::vector<Touch> touch; std::vector<Cmp> cmp; std::vector<Shot> shots;
  for (int i = 2; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--save") save = argv[++i];
    else if (a == "--frames") frames = atoi(argv[++i]);
    else if (a == "--win") win = atoi(argv[++i]);
    else if (a == "--dump") dump = argv[++i];
    else if (a == "--audio") audio = argv[++i];
    else if (a == "--press") { char n[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, n, &h); press.push_back({f, h, keymask(n)}); }
    else if (a == "--touch") { int f, x, y, h = 5; sscanf(argv[++i], "%d:%d:%d:%d", &f, &x, &y, &h); touch.push_back({f, h, x, y}); }
    else if (a == "--shot") { char *s = argv[++i], *c = strchr(s, ':'); *c = 0; shots.push_back({atoi(s), c + 1}); }
    else if (a == "--cmp") { char *s = argv[++i], *c = strchr(s, ':'); *c = 0; Cmp m; m.f = atoi(s); m.path = c + 1; cmp.push_back(m); }
  }
  if (save) g_save_path = save;
  std::ifstream rf(rom, std::ios::binary); std::vector<u8> rdata((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
  NDSCart::NDSCartArgs ca;
  if (save) { std::ifstream sf(save, std::ios::binary); if (sf) { std::vector<u8> sd((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>()); if (!sd.empty()) { ca.SRAM = std::make_unique<u8[]>(sd.size()); memcpy(ca.SRAM.get(), sd.data(), sd.size()); ca.SRAMLength = (u32)sd.size(); } } }
  NDSArgs args; args.JIT = std::nullopt;
  auto nds = std::make_unique<NDS>(std::move(args), nullptr);
  nds->GPU.SetRenderer(std::make_unique<SoftRenderer>(*nds));
  auto cart = NDSCart::ParseROM(rdata.data(), (u32)rdata.size(), nullptr, std::move(ca));
  if (!cart) { fprintf(stderr, "ROM não aceita\n"); return 2; }
  nds->SetNDSCart(std::move(cart));
  nds->Reset(); nds->SetupDirectBoot(rom); { time_t t = time(nullptr); struct tm *lt = localtime(&t); nds->RTC.SetDateTime(lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday, lt->tm_hour, lt->tm_min, lt->tm_sec); } nds->Start();
  for (auto &c : cmp) { c.ours = read_ppm(c.path, &c.w, &c.h); if (!c.ours) fprintf(stderr, "sem a captura %s\n", c.path); }
  int cap = 2 * win + 1; const int W = 256, H = 384; std::vector<std::vector<unsigned char>> ring(cap, std::vector<unsigned char>(W * H * 3));
  for (int fr = 0; fr < frames; fr++) {
    int keys = 0; for (auto &p : press) if (fr >= p.f && fr < p.f + p.hold) keys |= p.mask;
    nds->SetKeyMask(~keys & 0xFFF);
    bool t = false; int tx = 0, ty = 0; for (auto &q : touch) if (fr >= q.f && fr < q.f + q.hold) { t = true; tx = q.x; ty = q.y; }
    if (t) nds->TouchScreen(tx, ty); else nds->ReleaseScreen();
    if (getenv("SWIPROBE") && fr >= 4) { int step = (fr - 4) / 3, ph = (fr - 4) % 3; if (ph == 0 && step > 0) fprintf(stderr, "SWI1C(%d) = %d\n", (step - 1) * 40, (int)nds->ARM7.R[0]);
      if (ph == 0 && step * 40 <= 723) { nds->ARM7Write32(0x02380000, 0xEF1C0000); nds->ARM7Write32(0x02380004, 0xEAFFFFFE); nds->ARM7.R[0] = step * 40; nds->ARM7.JumpTo(0x02380000); } }
    nds->RunFrame();
    if (getenv("SPUDBG") && fr == atoi(getenv("SPUDBG"))) { auto &sp = nds->SPU; fprintf(stderr, "SPU cnt=%04X master=%d bias=%03X\n", sp.Cnt, sp.MasterVolume, sp.Bias); for (int i = 0; i < 16; i++) { auto &c = sp.Channels[i]; fprintf(stderr, " ch%d cnt=%08X vol=%d shift=%d pan=%d fmt=%d timer=%04X src=%08X\n", i, c.Cnt, c.Volume, c.VolumeShift, c.Pan, (c.Cnt >> 29) & 3, c.TimerReload, c.SrcAddr); } }
    if (audio) { if (!af) af = fopen(audio, "wb"); static s16 abuf[2 * 4096]; int n = nds->SPU.GetOutputSize(); if (n > 4096) n = 4096; n = nds->SPU.ReadOutput(abuf, n); fwrite(abuf, 4, n, af); }
    if (getenv("G3DBG") && fr % 60 == 59) { auto &g3 = nds->GPU.GPU3D; fprintf(stderr, "G3 disp3dcnt=%04X clearattr1=%08X edge=", g3.RenderDispCnt, g3.RenderClearAttr1); for (int i = 0; i < 8; i++) fprintf(stderr, "%04X ", g3.RenderEdgeTable[i]); fprintf(stderr, "np=%u ids:", g3.RenderNumPolygons); { int h[64] = {0}; for (u32 i = 0; i < g3.RenderNumPolygons; i++) h[(g3.RenderPolygonRAM[i]->Attr >> 24) & 63]++; for (int i = 0; i < 64; i++) if (h[i]) fprintf(stderr, " id%d:%d", i, h[i]); } fprintf(stderr, "\n"); }
    void *top = nullptr, *bot = nullptr; nds->GPU.GetFramebuffers(&top, &bot);
    auto &o = ring[fr % cap];
    if (top && bot) for (int s = 0; s < 2; s++) { u32 *fb = (u32 *)(s == 0 ? top : bot); for (int i = 0; i < W * 192; i++) { u32 c = fb[i]; unsigned char *d = &o[(s * W * 192 + i) * 3]; d[0] = (c >> 16) & 0xFF; d[1] = (c >> 8) & 0xFF; d[2] = c & 0xFF; } }
    for (auto &s : shots) if (s.f == fr) write_ppm(s.path, o.data(), W, H);
    for (auto &c : cmp) {
      if (!c.ours || c.done || fr != c.f + win) continue;
      for (int d = -win; d <= win; d++) {
        int f2 = c.f + d; if (f2 < 0 || f2 > fr) continue; auto &r = ring[f2 % cap];
        if (c.w != W || c.h != H) { fprintf(stderr, "tamanho diferente %dx%d vs %dx%d\n", c.w, c.h, W, H); c.done = true; break; }
        long diff = 0; double sum = 0;
        for (int p = 0; p < W * H; p++) { int md = 0; for (int k = 0; k < 3; k++) { int dd = abs(r[3 * p + k] - c.ours[3 * p + k]); if (dd > md) md = dd; sum += dd; } if (md > 24) diff++; }
        double frac = 100.0 * diff / (W * H);
        if (frac < c.best) { c.best = frac; c.off = d; c.mean = sum / (W * H * 3.0); if (dump) { char p[1100]; snprintf(p, sizeof p, "%s/%d.ppm", dump, c.f); write_ppm(p, r.data(), W, H); } }
      }
      if (!c.done) { printf("quadro %5d: pixels diferentes %6.2f%% (melhor deslocamento %+d, diferença média %.2f)\n", c.f, c.best, c.off, c.mean); fflush(stdout); c.done = true; }
    }
  }
  if (af) fclose(af);
  return 0;
}
