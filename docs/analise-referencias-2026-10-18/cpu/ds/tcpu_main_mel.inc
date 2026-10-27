/* (22/10/2026) diferencial de TEMPO da CPU do DS contra o melonDS: o mesmo programa aleatório de dsgen.h, uma instrução por passo; grava (pc, ciclos do ARM9 gastos) de cada passo.
 * Compila-se com o início de cpu_ds_mel.cpp (a camada Platform): ver build.sh. Variáveis: T_CODE e T_BASE (endereços do código e da base de dados, em hexa), T_CTRL (registrador de controle do CP15). */
#define CG_RELOC 1
#include "dsgen.h"
static NDS *g_nds;
int main(int argc, char **argv) {
  const char *rom = argv[1]; int cpu9 = atoi(argv[2]), thumb = atoi(argv[3]); unsigned s0 = atoi(argv[4]), n = atoi(argv[5]); const char *out = argv[6]; int steps = atoi(argv[7]);
  if (getenv("T_CODE")) cg_prog_v = strtoul(getenv("T_CODE"), 0, 16);
  if (getenv("T_BASE")) cg_base_v = strtoul(getenv("T_BASE"), 0, 16);
  std::ifstream rf(rom, std::ios::binary); std::vector<u8> rdata((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
  NDSArgs args; args.JIT = std::nullopt;
  auto nds = std::make_unique<NDS>(std::move(args), nullptr); g_nds = nds.get();
  nds->GPU.SetRenderer(std::make_unique<SoftRenderer>(*nds));
  NDSCart::NDSCartArgs ca;
  auto cart = NDSCart::ParseROM(rdata.data(), (u32)rdata.size(), nullptr, std::move(ca)); if (!cart) { fprintf(stderr, "ROM não aceita\n"); return 2; }
  nds->SetNDSCart(std::move(cart)); nds->Reset(); nds->SetupDirectBoot(rom); nds->Start();
  nds->SetKeyMask(0xFFF);
  for (int i = 0; i < 4; i++) nds->RunFrame();
  if (getenv("T_WRAM")) { nds->MapSharedWRAM(strtoul(getenv("T_WRAM"), 0, 0)); }
  if (getenv("T_CTRL")) nds->ARM9.CP15Write(0x100, strtoul(getenv("T_CTRL"), 0, 16));
  if (getenv("T_CP15")) { /* "endereço=valor,..." em hexa: o endereço é (crn << 8) | (crm << 4) | opc2, como no CP15Write do melonDS */
    char buf[512]; snprintf(buf, sizeof buf, "%s", getenv("T_CP15"));
    for (char *tok = strtok(buf, ","); tok; tok = strtok(nullptr, ",")) { unsigned a, v; if (sscanf(tok, "%x=%x", &a, &v) == 2) nds->ARM9.CP15Write(a, v); }
  }
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb");
  static CgProg p;
  ARM *cpu = cpu9 ? (ARM *)&nds->ARM9 : (ARM *)&nds->ARM7;
  auto W32 = [&](u32 a, u32 v) { if (cpu9) nds->ARM9.DataWrite32(a, v); else nds->ARM7Write32(a, v); }; /* DataWrite32 do CPU enxerga as TCMs (ARM9Write32, do barramento, não) */
  for (unsigned s = s0; s < s0 + n; s++) {
    cg_make(&p, s, thumb);
    if (getenv("T_PROGFILE")) { /* programa e registradores de um arquivo: 15 registradores, cpsr e até 64 palavras (ver tprog.py) */
      FILE *pf = fopen(getenv("T_PROGFILE"), "rb"); if (!pf) return 3;
      uint32_t hdr[16]; if (fread(hdr, 4, 16, pf) != 16) return 3;
      memset(p.words, 0, sizeof p.words); fread(p.words, 4, 64, pf); fclose(pf);
      for (int i = 0; i < 15; i++) p.r[i] = hdr[i]; p.cpsr = hdr[15];
    }
    for (int i = 0; i < 0x800; i += 4) W32(CG_BASE - 0x400 + i, *(uint32_t *)&p.scratch[i]);
    if (getenv("T_WORD")) { uint32_t w = strtoul(getenv("T_WORD"), 0, 16); for (int i = 0; i < 24; i++) p.words[i] = w; }
    for (int i = 0; i < 64; i++) W32(CG_PROG + 4 * i, p.words[i]);
    if (getenv("T_DATA")) { /* "arquivo@endereço": bytes carregados (de palavra em palavra) antes de rodar, para dados de entrada de chamadas do BIOS */
      char buf[600]; snprintf(buf, sizeof buf, "%s", getenv("T_DATA")); char *at = strrchr(buf, '@'); *at = 0;
      FILE *df = fopen(buf, "rb"); uint32_t base = strtoul(at + 1, 0, 16), w;
      if (df) { for (uint32_t k = 0; fread(&w, 4, 1, df) == 1; k += 4) W32(base + k, w); fclose(df); }
    }
    for (int i = 0; i < 15; i++) cpu->R[i] = p.r[i];
    cpu->CPSR = p.cpsr | (thumb ? 0x20 : 0);
    if (cpu9) nds->ARM9.JumpTo(CG_PROG | (thumb ? 1 : 0)); else nds->ARM7.JumpTo(CG_PROG | (thumb ? 1 : 0));
    u64 t0 = cpu9 ? nds->ARM9Timestamp : nds->ARM7Timestamp;
    for (int st = 0; st < steps; st++) {
      u64 before = cpu9 ? nds->ARM9Timestamp : nds->ARM7Timestamp;
      uint32_t pcb = cpu->R[15] - (thumb ? 2 : 4); /* endereço da instrução que vai executar (antes do passo, R15 aponta para a seguinte) */
      if (cpu9) { nds->ARM9Target = nds->ARM9Timestamp + 1; nds->ARM9.Execute<CPUExecuteMode::Interpreter>(); }
      else { nds->ARM7Target = nds->ARM7Timestamp + 1; nds->ARM7.Execute<CPUExecuteMode::Interpreter>(); }
      u64 after = cpu9 ? nds->ARM9Timestamp : nds->ARM7Timestamp;
      uint32_t rec[2] = { pcb, (uint32_t)(after - before) };
      fwrite(rec, 4, 2, f);
    }
    (void)t0;
  }
  fclose(f); return 0;
}
