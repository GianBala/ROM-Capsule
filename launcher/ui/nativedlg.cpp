#include "nativedlg.hpp"

#ifdef _WIN32
#include <windows.h>
#include <shobjidl.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

namespace {

std::wstring widen(const std::string &s) {
  if (s.empty()) return std::wstring();
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
  if (n <= 0) return std::wstring();
  std::wstring w((size_t)n - 1, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
  return w;
}

std::string narrow(const wchar_t *w) {
  int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 0) return std::string();
  std::string s((size_t)n - 1, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
  return s;
}

// um GUID de cliente por tipo de diálogo: o Windows lembra a última pasta usada em cada um
const GUID kGuidRom = {0x7d1c5a10, 0x3b2e, 0x4c6a, {0x9a, 0x11, 0x5f, 0xc0, 0x9e, 0x21, 0x40, 0x01}};
const GUID kGuidPasta = {0x7d1c5a10, 0x3b2e, 0x4c6a, {0x9a, 0x11, 0x5f, 0xc0, 0x9e, 0x21, 0x40, 0x02}};

struct Req {
  HWND owner;
  bool folder;
  std::wstring title, fname, fspec, all, start;
  std::function<void(DlgResult, std::string)> done;
};

void run(const Req &r) {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  bool inited = SUCCEEDED(hr);
  DlgResult res = DlgResult::Failed;
  std::string path;
  IFileOpenDialog *d = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))) && d) {
    DWORD o = 0;
    d->GetOptions(&o);
    o |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | (r.folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST);
    d->SetOptions(o);
    d->SetClientGuid(r.folder ? kGuidPasta : kGuidRom);
    if (!r.title.empty()) d->SetTitle(r.title.c_str());
    if (!r.folder) {
      COMDLG_FILTERSPEC fs[2] = {{r.fname.c_str(), r.fspec.c_str()}, {r.all.c_str(), L"*.*"}};
      d->SetFileTypes(2, fs);
      d->SetFileTypeIndex(1);
    }
    if (!r.start.empty()) {
      IShellItem *si = nullptr;
      if (SUCCEEDED(SHCreateItemFromParsingName(r.start.c_str(), nullptr, IID_PPV_ARGS(&si))) && si) {
        d->SetFolder(si);
        si->Release();
      }
    }
    HRESULT sh = d->Show(r.owner);
    if (SUCCEEDED(sh)) {
      IShellItem *it = nullptr;
      if (SUCCEEDED(d->GetResult(&it)) && it) {
        PWSTR p = nullptr;
        if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
          path = narrow(p);
          CoTaskMemFree(p);
          res = DlgResult::Chosen;
        }
        it->Release();
      }
    } else if (sh == HRESULT_FROM_WIN32(ERROR_CANCELLED)) res = DlgResult::Canceled;
    d->Release();
  }
  if (inited) CoUninitialize();
  r.done(res, path);
}

}  // namespace

bool winnative_available() { return true; }

void winnative_open(void *hwnd, bool folder, const std::string &title, const std::string &filter_name, const std::string &filter_ext, const std::string &all_files_label,
                    const std::string &start_dir, std::function<void(DlgResult, std::string)> done) {
  auto r = std::make_shared<Req>();
  r->owner = (HWND)hwnd;
  r->folder = folder;
  r->title = widen(title);
  r->fname = widen(filter_name);
  r->fspec = widen("*." + filter_ext);
  r->all = widen(all_files_label);
  r->start = widen(start_dir);
  r->done = std::move(done);
  std::thread([r] { run(*r); }).detach();
}

// ---------------------------------------------------------------- teste

namespace {

struct Find {
  DWORD pid;
  HWND found = nullptr;
  bool direct_ui = false;
  std::wstring title;
};

BOOL CALLBACK child_cb(HWND h, LPARAM lp) {
  wchar_t cls[64];
  GetClassNameW(h, cls, 64);
  if (!wcscmp(cls, L"DirectUIHWND")) { *reinterpret_cast<bool *>(lp) = true; return FALSE; }
  return TRUE;
}

BOOL CALLBACK top_cb(HWND h, LPARAM lp) {
  Find *f = reinterpret_cast<Find *>(lp);
  DWORD pid = 0;
  GetWindowThreadProcessId(h, &pid);
  if (pid != f->pid || !IsWindowVisible(h)) return TRUE;
  wchar_t cls[64], title[256];
  GetClassNameW(h, cls, 64);
  GetWindowTextW(h, title, 256);
  if (wcscmp(cls, L"#32770") != 0 || f->title != title) return TRUE;
  f->found = h;
  f->direct_ui = false;
  EnumChildWindows(h, child_cb, reinterpret_cast<LPARAM>(&f->direct_ui));
  return FALSE;
}

bool one(bool folder, std::string &report) {
  const std::string title = folder ? "PKN teste do dialogo de pasta" : "PKN teste do dialogo de arquivo";
  std::atomic<int> state{-1};
  winnative_open(nullptr, folder, title, "ROM de teste", "gb", "Todos os arquivos", "", [&](DlgResult r, std::string) { state = (int)r; });
  Find f;
  f.pid = GetCurrentProcessId();
  f.title = widen(title);
  for (int i = 0; i < 160 && !f.found; i++) {  // até 8 s para a janela aparecer
    EnumWindows(top_cb, reinterpret_cast<LPARAM>(&f));
    if (!f.found) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  if (!f.found) { report += folder ? " pasta: janela não apareceu;" : " arquivo: janela não apareceu;"; return false; }
  bool modern = f.direct_ui;
  PostMessageW(f.found, WM_CLOSE, 0, 0);  // a janela é deste processo (conferido pelo PID): fecha como se o usuário cancelasse
  for (int i = 0; i < 160 && state.load() < 0; i++) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  bool cancelled = state.load() == (int)DlgResult::Canceled;
  report += std::string(folder ? " pasta" : " arquivo") + ": moderna=" + (modern ? "sim" : "nao") + " cancelada=" + (cancelled ? "sim" : "nao") + ";";
  return modern && cancelled;
}

}  // namespace

bool winnative_selftest(std::string &report) {
  report.clear();
  bool a = one(false, report);
  bool b = one(true, report);
  return a && b;
}

#else  // fora do Windows: o SDL (portal XDG ou zenity) e o navegador do launcher

bool winnative_available() { return false; }
void winnative_open(void *, bool, const std::string &, const std::string &, const std::string &, const std::string &, const std::string &, std::function<void(DlgResult, std::string)> done) {
  done(DlgResult::Failed, std::string());
}
bool winnative_selftest(std::string &report) { report = "só no Windows"; return true; }

#endif
