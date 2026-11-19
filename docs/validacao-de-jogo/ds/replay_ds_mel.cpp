// replay_ds_mel: estratégia E3 (docs/validacao-de-jogo/README.md), injeção de estado no melonDS.
// Lê os .state que o nosso motor grava com -DPOKE_STATECAP (systems/nds/src/statecap.h), põe o MESMO estado de vídeo num melonDS que roda uma ROM ociosa,
// roda quadros e compara a imagem com a que o nosso motor desenhou naquele quadro. Como o estado é o do jogo real num instante qualquer, vale para toda cena
// que o jogo percorrer, sem depender de tempo nem de RNG alinhados entre os dois motores.
//
// Uso: replay_ds_mel IDLE.nds ARQ.state... [--limiar 24] [--dump PASTA] [--tudo]
//   o limiar é o de diferença por canal (padrão 24); --tudo compara também os quadros "sujos" (algo mudou no meio do quadro: efeito de raster, DMA de HBlank, captura).
// Limites desta versão (cada um vira "pulado" ou "sujo" na saída, nunca um falso igual):
//   * a camada 3D é reconstruída a partir da lista de polígonos já pronta do nosso motor (vértices em tela, cores, texturas, Z e W): vale como teste do
//     RASTERIZADOR (texturas, mistura, névoa, bordas, sombras, anti-serrilhado) com polígonos de jogo real, mas NÃO testa a geometria (matrizes, recorte, luz);
//     essa parte é a da estratégia E2 (comparar o fluxo de comandos) e do --polys do mdump_mel;
//   * modo de exibição 3 (FIFO da memória principal) e captura de tela (DISPCAPCNT bit 31) são pulados;
//   * escritas no meio do quadro não são reproduzidas: o quadro "sujo" só entra com --tudo e o resultado não vale como prova.
#include "mel_platform.inc"
#include <vector>
#include <string>
#include <map>

static NDS *g_nds;
static void W8(u32 a, u8 v) { g_nds->ARM9Write8(a, v); }
static void W16(u32 a, u16 v) { g_nds->ARM9Write16(a, v); }
static void W32(u32 a, u32 v) { g_nds->ARM9Write32(a, v); }

struct Estado {
    std::string nome; uint32_t quadro = 0, dispcap = 0; uint16_t powcnt = 0; uint8_t vramcnt[9];
    uint32_t mudou[5]; uint8_t io[2][0x70]; uint8_t pal[0x800], oam[0x800]; std::vector<uint8_t> vram, tela;
    uint32_t h3[12]; uint8_t fog[32]; uint16_t toon[32], edge[8];
    struct P { int32_t h[14]; int32_t v[10][9]; };
    std::vector<P> polis;
};

static bool le(const char *path, Estado &e) {
    FILE *f = fopen(path, "rb"); if (!f) return false;
    char mg[8]; uint8_t pad[3]; uint32_t u32; uint16_t u16;
    bool ok = fread(mg, 1, 8, f) == 8 && !memcmp(mg, "PKCAP3\0\0", 8);
    ok = ok && fread(&e.quadro, 4, 1, f) == 1 && fread(&e.dispcap, 4, 1, f) == 1 && fread(&e.powcnt, 2, 1, f) == 1 && fread(&u16, 2, 1, f) == 1;
    ok = ok && fread(e.vramcnt, 1, 9, f) == 9 && fread(pad, 1, 3, f) == 3 && fread(e.mudou, 4, 5, f) == 5 && fread(e.io, 1, sizeof e.io, f) == sizeof e.io;
    ok = ok && fread(e.pal, 1, 0x800, f) == 0x800 && fread(e.oam, 1, 0x800, f) == 0x800;
    e.vram.resize(0xA4000); e.tela.resize(2 * 256 * 192 * 3);
    ok = ok && fread(e.vram.data(), 1, e.vram.size(), f) == e.vram.size() && fread(e.tela.data(), 1, e.tela.size(), f) == e.tela.size();
    ok = ok && fread(e.h3, 4, 12, f) == 12 && fread(e.fog, 1, 32, f) == 32 && fread(e.toon, 2, 32, f) == 32 && fread(e.edge, 2, 8, f) == 8;
    if (ok) { e.polis.resize(e.h3[0]); for (auto &p : e.polis) if (fread(&p, sizeof(Estado::P), 1, f) != 1) { ok = false; break; } }
    (void)u32; fclose(f); e.nome = path; return ok;
}

static std::vector<u8> g_idle;
static std::unique_ptr<NDS> novo(const char *rom) {
    NDSArgs args; args.JIT = std::nullopt;
    auto nds = std::make_unique<NDS>(std::move(args), nullptr); g_nds = nds.get();
    nds->GPU.SetRenderer(std::make_unique<SoftRenderer>(*nds));
    NDSCart::NDSCartArgs ca;
    auto cart = NDSCart::ParseROM(g_idle.data(), (u32)g_idle.size(), nullptr, std::move(ca)); if (!cart) return nullptr;
    nds->SetNDSCart(std::move(cart)); nds->Reset(); nds->SetupDirectBoot(rom); nds->Start(); nds->SetKeyMask(0xFFF);
    for (int i = 0; i < 4; i++) nds->RunFrame();
    return nds;
}

static void injeta(const Estado &e) {
    static const u32 LCDC[9] = {0x06800000, 0x06820000, 0x06840000, 0x06860000, 0x06880000, 0x06890000, 0x06894000, 0x06898000, 0x068A0000};
    static const u32 VCNT[9] = {0x04000240, 0x04000241, 0x04000242, 0x04000243, 0x04000244, 0x04000245, 0x04000246, 0x04000248, 0x04000249};
    static const u32 TAM[9] = {0x20000, 0x20000, 0x20000, 0x20000, 0x10000, 0x4000, 0x4000, 0x8000, 0x4000};
    static const u32 OFF[9] = {0x00000, 0x20000, 0x40000, 0x60000, 0x80000, 0x90000, 0x94000, 0x98000, 0xA0000};
    W16(0x04000304, e.powcnt | 0x0003 | 0x0200);                       // o POWCNT1 do estado (motores 2D, 3D e troca de telas)
    for (int b = 0; b < 9; b++) W8(VCNT[b], 0x80);                    // todos os bancos em LCDC para gravar o conteúdo
    for (int b = 0; b < 9; b++) for (u32 i = 0; i < TAM[b]; i += 4) { u32 v; memcpy(&v, &e.vram[OFF[b] + i], 4); W32(LCDC[b] + i, v); }
    for (int b = 0; b < 9; b++) W8(VCNT[b], e.vramcnt[b]);            // e agora o mapeamento do jogo
    for (u32 i = 0; i < 0x800; i += 4) { u32 v; memcpy(&v, &e.pal[i], 4); W32(0x05000000 + i, v); memcpy(&v, &e.oam[i], 4); W32(0x07000000 + i, v); }
    for (int m = 0; m < 2; m++) {
        u32 base = m ? 0x04001000 : 0x04000000;
        for (u32 i = 0; i < 0x70; i += 4) {
            if (i == 4 || i == 0x64) continue;                         // DISPSTAT/VCOUNT e DISPCAPCNT não se injetam
            u32 v; memcpy(&v, &e.io[m][i], 4); if (m == 0 && i == 0x60) continue;  // DISP3DCNT mora noutro lugar
            W32(base + i, v);
        }
    }
}

// Reconstrói no melonDS a lista de polígonos que o nosso motor exibia: o VBlank seguinte a monta no renderizador dele como se tivesse vindo da geometria.
static void injeta3d(const Estado &e) {
    auto &g = g_nds->GPU.GPU3D;
    W16(0x04000060, (u16)(e.h3[1] & 0x4FFF));                              // DISP3DCNT que o renderizador usou
    W32(0x04000340, e.h3[2] & 31);                                         // referência do teste de alfa (o bit 2 do DISP3DCNT a liga)
    W32(0x04000350, e.h3[3]); W32(0x04000354, (e.h3[4] & 0x7FFF) | (e.h3[5] << 16));
    W32(0x04000358, e.h3[6]); W32(0x0400035C, (e.h3[7] / 0x200) & 0x7FFF);
    for (int i = 0; i < 32; i += 4) { u32 v; memcpy(&v, &e.fog[i], 4); W32(0x04000360 + i, v); }
    for (int i = 0; i < 8; i += 2) W32(0x04000330 + 2 * i, e.edge[i] | (u32)e.edge[i + 1] << 16);
    for (int i = 0; i < 32; i += 2) W32(0x04000380 + 2 * i, e.toon[i] | (u32)e.toon[i + 1] << 16);
    u32 np = (u32)e.polis.size(), nopaco = 0, nv = 0;
    for (u32 i = 0; i < np; i++) {
        const auto &q = e.polis[i];
        melonDS::Polygon &p = g.CurPolygonRAM[i];
        memset(&p, 0, sizeof p);
        p.NumVertices = (u32)q.h[3]; p.Attr = (u32)q.h[0]; p.TexParam = (u32)q.h[1]; p.TexPalette = (u32)q.h[2];
        u32 fl = (u32)q.h[4];
        p.FacingView = fl & 1; p.Translucent = fl & 2; p.IsShadowMask = fl & 4; p.IsShadow = fl & 8; p.Degenerate = fl & 16; p.WBuffer = fl & 32; p.Type = 0;
        p.VTop = (u32)q.h[5]; p.VBottom = (u32)q.h[6]; p.YTop = q.h[7]; p.YBottom = q.h[8]; p.XTop = q.h[9]; p.XBottom = q.h[10]; p.SortKey = (u32)q.h[11];
        if (!p.Translucent) nopaco++;
        for (u32 k = 0; k < p.NumVertices && k < 10; k++) {
            Vertex &v = g.CurVertexRAM[nv++];
            memset(&v, 0, sizeof v);
            v.FinalPosition[0] = q.v[k][0]; v.FinalPosition[1] = q.v[k][1];
            v.FinalColor[0] = q.v[k][2]; v.FinalColor[1] = q.v[k][3]; v.FinalColor[2] = q.v[k][4];
            v.TexCoords[0] = (s16)q.v[k][5]; v.TexCoords[1] = (s16)q.v[k][6];
            v.HiresPosition[0] = v.FinalPosition[0] << 4; v.HiresPosition[1] = v.FinalPosition[1] << 4;
            p.Vertices[k] = &v; p.FinalZ[k] = q.v[k][7]; p.FinalW[k] = q.v[k][8];
        }
    }
    g.NumPolygons = np; g.NumVertices = nv; g.NumOpaquePolygons = nopaco;
    g.FlushAttributes = (e.h3[8] & 2) | 1;                                  // a lista já vem na ordem de desenho: só a ordenação dos opacos, que é estável
    g.FlushRequest = 1;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: %s IDLE.nds ARQ.state... [--limiar N] [--dump PASTA] [--tudo]\n", argv[0]); return 2; }
    std::ifstream rf(argv[1], std::ios::binary); g_idle.assign((std::istreambuf_iterator<char>(rf)), std::istreambuf_iterator<char>());
    int lim = 24; bool tudo = false; const char *dump = nullptr; std::vector<std::string> arqs;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--limiar") lim = atoi(argv[++i]); else if (a == "--dump") dump = argv[++i]; else if (a == "--tudo") tudo = true; else arqs.push_back(a);
    }
    int n_ok = 0, n_pulado = 0, n_sujo = 0, n_cmp = 0, n_dif = 0;
    for (auto &p : arqs) {
        Estado e; if (!le(p.c_str(), e)) { printf("%s: arquivo inválido\n", p.c_str()); continue; }
        bool sujo = e.mudou[0] || e.mudou[1] || e.mudou[2] || e.mudou[4] || e.mudou[3];
        bool captura = e.dispcap >> 31 & 1;
        uint32_t da, db; memcpy(&da, &e.io[0][0], 4); memcpy(&db, &e.io[1][0], 4);
        bool a3d = (da & 0x108) == 0x108, modo3a = ((da >> 16) & 3) == 3, modo3b = ((db >> 16) & 3) == 3;
        bool a_em_cima = e.powcnt & 0x8000;
        if (captura || (!tudo && sujo)) {
            printf("quadro %6u: %s (mudou: io %u, pal %u, oam %u, vram %u bytes)\n", e.quadro, captura ? "captura de tela ligada: pulado" : "sujo: algo mudou no meio do quadro, pulado", e.mudou[0], e.mudou[1], e.mudou[2], e.mudou[3]);
            captura ? n_pulado++ : n_sujo++; continue;
        }
        auto nds = novo(argv[1]); if (!nds) { fprintf(stderr, "ROM ociosa inválida\n"); return 2; }
        injeta(e);
        if ((a3d || (db & 0x108) == 0x108) && !getenv("REPLAY_SEM_3D")) injeta3d(e); // REPLAY_SEM_3D: prova de que o teste não é vazio
        for (int i = 0; i < 3; i++) nds->RunFrame();
        void *top = nullptr, *bot = nullptr; nds->GPU.GetFramebuffers(&top, &bot);
        int n_tela[2] = {-1, -1}; bool pul[2] = {a_em_cima ? modo3a : modo3b, a_em_cima ? modo3b : modo3a};
        for (int s = 0; s < 2; s++) {
            if (pul[s]) continue;
            const u32 *fb = (const u32 *)(s == 0 ? top : bot); int d = 0;
            for (int i = 0; i < 256 * 192; i++) {
                u32 c = fb[i]; int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
                const uint8_t *o = &e.tela[((size_t)s * 256 * 192 + i) * 3];
                if (abs(r - o[0]) > lim || abs(g - o[1]) > lim || abs(b - o[2]) > lim) d++;
            }
            n_tela[s] = d;
        }
        printf("quadro %6u: topo %s base %s%s%s%s\n", e.quadro,
               n_tela[0] < 0 ? "pulado (FIFO)" : (std::to_string(100.0 * n_tela[0] / (256 * 192)).substr(0, 5) + "%").c_str(),
               n_tela[1] < 0 ? "pulado (FIFO)" : (std::to_string(100.0 * n_tela[1] / (256 * 192)).substr(0, 5) + "%").c_str(), sujo ? " [sujo]" : "", "", "");
        for (int s = 0; s < 2; s++) if (n_tela[s] >= 0) { n_cmp++; if (n_tela[s] * 1000 > 256 * 192) { n_dif++; }
            if (dump && n_tela[s] * 1000 > 256 * 192) {
                char nm[1200]; snprintf(nm, sizeof nm, "%s/dif_%u_%s.ppm", dump, e.quadro, s ? "base" : "topo"); FILE *f = fopen(nm, "wb");
                if (f) { fprintf(f, "P6\n512 192\n255\n"); const u32 *fb = (const u32 *)(s == 0 ? top : bot);
                    for (int y = 0; y < 192; y++) { for (int x = 0; x < 256; x++) { const uint8_t *o = &e.tela[((size_t)s * 256 * 192 + y * 256 + x) * 3]; fputc(o[0], f); fputc(o[1], f); fputc(o[2], f); }
                        for (int x = 0; x < 256; x++) { u32 c = fb[y * 256 + x]; fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } }
                    fclose(f); } } }
        n_ok++;
    }
    printf("== %d quadros processados, %d telas comparadas, %d com mais de 0,1%% de pixels diferentes; pulados: %d com captura, %d sujos\n", n_ok, n_cmp, n_dif, n_pulado, n_sujo);
    return 0;
}
