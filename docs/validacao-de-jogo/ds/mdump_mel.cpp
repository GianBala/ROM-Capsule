// mdump: executor do melonDS (oráculo, só leitura da referência) que roda um jogo real e despeja o que se vê e o que o 3D recebeu.
// Uso: mdump ROM [--save ARQ] [--clock AAAA-MM-DDTHH:MM] --frames N [--press F:botao[:dur]]... [--touch F:x:y[:dur]]... [--shot F:arq.ppm]... [--polys F:arq.txt]... [--stat arq.txt]
//      [--cmp F:nosso.ppm]... [--win W] [--dump PASTA]: para cada captura nossa, o melhor quadro do melonDS (todos, nao so os amostrados) em +-W quadros; --dump grava esse melhor quadro.
// Compilar: build_oracle_win.sh exec ds/mdump_mel.cpp SAIDA.exe (o mel_platform.inc, ao lado, e a camada Platform minima copiada de cap3d_mel.cpp). So le a referencia; nada dela entra no motor.
#include "mel_platform.inc"
#include <map>
#include <vector>
#include <string>

static uint32_t btn(const char *n) {
  static const char *names[] = {"a", "b", "select", "start", "right", "left", "up", "down", "r", "l", "x", "y"};
  for (int i = 0; i < 12; i++) if (!strcmp(n, names[i])) return 1u << i;
  return 0;
}
struct Press { int f, d; uint32_t m; };
struct Touch { int f, d, x, y; };
int main(int argc, char **argv) {
  const char *rom = nullptr, *sav = nullptr, *stat = nullptr; const char *clk = nullptr; int frames = 100;
  std::vector<Press> pr; std::vector<Touch> tc; std::vector<std::pair<int, std::string>> shots, polys, cmps; int win = 150; const char *dumpdir = nullptr;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--save") sav = argv[++i];
    else if (a == "--frames") frames = atoi(argv[++i]);
    else if (a == "--stat") stat = argv[++i];
    else if (a == "--win") win = atoi(argv[++i]);
    else if (a == "--clock") clk = argv[++i];
    else if (a == "--dump") dumpdir = argv[++i];
    else if (a == "--cmp") { std::string s = argv[++i]; size_t c = s.find(':'); cmps.push_back({atoi(s.substr(0, c).c_str()), s.substr(c + 1)}); }
    else if (a == "--press") { char nm[16]; int f, d = 5; if (sscanf(argv[++i], "%d:%15[a-z]:%d", &f, nm, &d) < 2) return 2; pr.push_back({f, d, btn(nm)}); }
    else if (a == "--touch") { int f, x, y, d = 6; if (sscanf(argv[++i], "%d:%d:%d:%d", &f, &x, &y, &d) < 3) return 2; tc.push_back({f, d, x, y}); }
    else if (a == "--shot" || a == "--polys") { std::string s = argv[++i]; size_t c = s.find(':'); (a == "--shot" ? shots : polys).push_back({atoi(s.substr(0, c).c_str()), s.substr(c + 1)}); }
    else if (a[0] != '-') rom = argv[i];
  }
  if (!rom) return 2;
  std::ifstream rf(rom, std::ios::binary); std::vector<u8> rdata((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
  NDSArgs args; args.JIT = std::nullopt;
  auto nds = std::make_unique<NDS>(std::move(args), nullptr);
  nds->GPU.SetRenderer(std::make_unique<SoftRenderer>(*nds));
  NDSCart::NDSCartArgs ca;
  if (sav) { std::ifstream sf(sav, std::ios::binary); std::vector<u8> sd((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>());
    if (!sd.empty()) { ca.SRAM = std::make_unique<u8[]>(sd.size()); memcpy(ca.SRAM.get(), sd.data(), sd.size()); ca.SRAMLength = (u32)sd.size(); } }
  auto cart = NDSCart::ParseROM(rdata.data(), (u32)rdata.size(), nullptr, std::move(ca)); if (!cart) { fprintf(stderr, "ROM invalida\n"); return 2; }
  nds->SetNDSCart(std::move(cart)); nds->Reset(); nds->SetupDirectBoot(rom); nds->Start();
  if (clk) { int Y, M, D, h, m; if (sscanf(clk, "%d-%d-%dT%d:%d", &Y, &M, &D, &h, &m) == 5) nds->RTC.SetDateTime(Y, M, D, h, m, 0); }
  FILE *sf = stat ? fopen(stat, "w") : nullptr;
  const int RING = 2 * win + 2; std::vector<std::vector<uint8_t>> ring(cmps.empty() ? 0 : RING, std::vector<uint8_t>(256 * 384 * 3));
  std::vector<std::vector<uint8_t>> refs;
  for (auto &c : cmps) { std::vector<uint8_t> r(256 * 384 * 3, 0); FILE *f = fopen(c.second.c_str(), "rb"); if (f) { int w, h, mx; if (fscanf(f, "P6 %d %d %d", &w, &h, &mx) == 3) { fgetc(f); if (fread(r.data(), 1, r.size(), f) != r.size()) fprintf(stderr, "ppm curto\n"); } fclose(f); } refs.push_back(r); }
  for (int fr = 0; fr < frames; fr++) {
    uint32_t keys = 0xFFF; bool touch = false; int tx = 0, ty = 0;
    for (auto &p : pr) if (fr >= p.f && fr < p.f + p.d) keys &= ~p.m;
    for (auto &t : tc) if (fr >= t.f && fr < t.f + t.d) { touch = true; tx = t.x; ty = t.y; }
    nds->SetKeyMask(keys);
    if (touch) nds->TouchScreen((u16)tx, (u16)ty); else nds->ReleaseScreen();
    nds->RunFrame();
    if (sf) fprintf(sf, "%d %u\n", fr, nds->GPU.GPU3D.RenderNumPolygons);
    if (!cmps.empty()) {
      void *top = nullptr, *bot = nullptr; nds->GPU.GetFramebuffers(&top, &bot);
      auto &dst = ring[fr % RING];
      for (int scr = 0; scr < 2; scr++) { const u32 *p = (const u32 *)(scr ? bot : top);
        for (int i = 0; i < 256 * 192; i++) { u32 c = p[i]; size_t o = ((size_t)scr * 256 * 192 + i) * 3; dst[o] = (c >> 16) & 255; dst[o + 1] = (c >> 8) & 255; dst[o + 2] = c & 255; } }
      for (size_t k = 0; k < cmps.size(); k++) if (cmps[k].first + win == fr) {
        int F = cmps[k].first, best = 1 << 30, bj = -1, same = -1;
        for (int j = F - win; j <= F + win; j++) { if (j < 0) continue; auto &fb = ring[j % RING]; int n = 0;
          for (size_t q = 0; q < fb.size(); q += 3) { int d = abs(fb[q] - refs[k][q]), d1 = abs(fb[q + 1] - refs[k][q + 1]), d2 = abs(fb[q + 2] - refs[k][q + 2]); if (d > 24 || d1 > 24 || d2 > 24) n++; }
          if (j == F) same = n;
          if (n < best) { best = n; bj = j; } }
        printf("quadro %6d: melhor melon@%6d %6.2f%%  mesmo-quadro %6.2f%%\n", F, bj, 100.0 * best / (256 * 384), 100.0 * same / (256 * 384));
        fflush(stdout);
        if (dumpdir && bj >= 0) { char nm[1100]; snprintf(nm, sizeof nm, "%s/best_%d_%d.ppm", dumpdir, F, bj); FILE *f = fopen(nm, "wb"); if (f) { fprintf(f, "P6\n256 384\n255\n"); fwrite(ring[bj % RING].data(), 1, ring[bj % RING].size(), f); fclose(f); } }
      }
    }
    for (auto &s : shots) if (s.first == fr) {
      void *top = nullptr, *bot = nullptr; nds->GPU.GetFramebuffers(&top, &bot);
      FILE *f = fopen(s.second.c_str(), "wb"); if (!f || !top) continue;
      fprintf(f, "P6\n256 384\n255\n");
      for (int scr = 0; scr < 2; scr++) { const u32 *p = (const u32 *)(scr ? bot : top);
        for (int i = 0; i < 256 * 192; i++) { u32 c = p[i]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } }
      fclose(f);
    }
    for (auto &s : polys) if (s.first == fr) {
      FILE *f = fopen(s.second.c_str(), "w"); if (!f) continue;
      auto &g = nds->GPU.GPU3D;
      fprintf(f, "# frame %d npoly %u\n", fr, g.RenderNumPolygons);
      for (u32 i = 0; i < g.RenderNumPolygons; i++) {
        auto *p = g.RenderPolygonRAM[i];
        fprintf(f, "P %u attr=%08X tex=%08X pal=%X nv=%u fz=%d wb=%d tr=%d face=%d deg=%d shm=%d sh=%d ytop=%d ybot=%d\n", i, p->Attr, p->TexParam, p->TexPalette, p->NumVertices, p->FinalZ[0], p->WBuffer, p->Translucent, p->FacingView, p->Degenerate, p->IsShadowMask, p->IsShadow, p->YTop, p->YBottom);
        for (u32 k = 0; k < p->NumVertices; k++) { auto *v = p->Vertices[k];
          fprintf(f, "  V %d,%d col=%d,%d,%d tc=%d,%d z=%d w=%d\n", v->FinalPosition[0], v->FinalPosition[1], v->FinalColor[0], v->FinalColor[1], v->FinalColor[2], v->TexCoords[0], v->TexCoords[1], p->FinalZ[k], p->FinalW[k]); }
      }
      fclose(f);
    }
  }
  if (sf) fclose(sf);
  return 0;
}
