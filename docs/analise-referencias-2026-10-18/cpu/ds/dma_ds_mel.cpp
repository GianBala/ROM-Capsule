#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <string>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <memory>
#include <fstream>
#include <iterator>
#include <vector>
#include "NDS.h"
#include "Args.h"
#include "NDSCart.h"
#include "GPU.h"
#include "GPU_Soft.h"
#include "Platform.h"
#include "SPI_Firmware.h"
#include "FreeBIOS.h"
using namespace melonDS;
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
void WriteNDSSave(const u8 *, u32, u32, u32, void *) {}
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
}


#include "dsdmagen.h"
static NDS *g_nds;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int cpu9 = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  std::ifstream rf(rom, std::ios::binary); std::vector<u8> rdata((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb");
  static DdCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    dd_make(&c, s, cpu9);
    if (getenv("FORCE")) sscanf(getenv("FORCE"), "%d,%x,%x,%u,%x", &c.ch, &c.sad, &c.dad, &c.cnt, &c.ctl);
    NDSArgs args; args.JIT = std::nullopt;
    auto nds = std::make_unique<NDS>(std::move(args), nullptr); g_nds = nds.get();
    nds->GPU.SetRenderer(std::make_unique<SoftRenderer>(*nds));
    NDSCart::NDSCartArgs ca;
    auto cart = NDSCart::ParseROM(rdata.data(), (u32)rdata.size(), nullptr, std::move(ca)); if (!cart) return 2;
    nds->SetNDSCart(std::move(cart)); nds->Reset(); nds->SetupDirectBoot(rom); nds->Start();
    nds->SetKeyMask(0xFFF);
    for (int i = 0; i < 3; i++) nds->RunFrame();
    auto W8 = [&](u32 a, u32 v) { if (cpu9) nds->ARM9Write8(a, v); else nds->ARM7Write8(a, v); };
    auto W16 = [&](u32 a, u32 v) { if (cpu9) nds->ARM9Write16(a, v); else nds->ARM7Write16(a, v); };
    auto W32 = [&](u32 a, u32 v) { if (cpu9) nds->ARM9Write32(a, v); else nds->ARM7Write32(a, v); };
    auto R32 = [&](u32 a) { return cpu9 ? nds->ARM9Read32(a) : nds->ARM7Read32(a); };
    nds->ARM9Write8(0x04000247, 0x00); nds->ARM9Write8(0x04000240, 0x80); /* banco A em LCDC (0x06800000); WRAM toda para o ARM9 */
    if (!cpu9) nds->ARM9Write8(0x04000247, 0x03); /* WRAM toda para o ARM7 */ else nds->ARM9Write8(0x04000247, 0x00);
    for (int i = 0; i < 0x4000; i++) { W8(0x02200000 + i, c.fill[i]); W8(0x02210000 + i, c.fill[(i + 3) & 0x3FFF]); }
    if (cpu9) for (int i = 0; i < 0x1000; i += 2) W16(0x06800000 + i, c.fill[i] | c.fill[i + 1] << 8);
    if (cpu9) for (int i = 0; i < 0x200; i += 4) W32(0x05000000 + i, c.fill[i] | c.fill[i + 1] << 8 | c.fill[i + 2] << 16 | c.fill[i + 3] << 24);
    for (int i = 0; i < 0x800; i += 4) W32(0x03000000 + i, c.fill[i + 1] * 0x01010101u);
    uint32_t b = 0x040000B0 + 12 * c.ch;
    W32(b, c.sad); W32(b + 4, c.dad); W16(b + 8, c.cnt & 0xFFFF); W16(b + 10, c.ctl);
    for (int i = 0; i < 3; i++) nds->RunFrame();
    uint32_t h[6] = {0}; static const uint32_t rg[5][2] = {{0x02200000, 0x4000}, {0x02210000, 0x4000}, {0x02220000, 0x1000}, {0x03000000, 0x1000}, {0x06800000, 0x1000}};
    for (int k = 0; k < 5; k++) { uint32_t x = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a += 4) x = (x ^ (cpu9 || k < 4 ? R32(rg[k][0] + a) : 0)) * 16777619u; h[k] = x; }
    if (getenv("DMPREG")) { int k = atoi(getenv("DMPREG")); char p2[1100]; snprintf(p2, sizeof p2, "%s/m_%u.bin", out, s); FILE *g2 = fopen(p2, "wb"); for (uint32_t a = 0; a < rg[k][1]; a += 4) { uint32_t v = R32(rg[k][0] + a); fwrite(&v, 4, 1, g2); } fclose(g2); }
    h[5] = cpu9 ? nds->ARM9Read16(b + 10) : nds->ARM7Read16(b + 10);
    fwrite(h, 4, 6, f);
  }
  fclose(f); return 0;
}
