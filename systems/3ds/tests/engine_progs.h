/* Gerado por scripts/gen-test-progs.py. Não editar. */

enum { OP_R = 1, OP_M, OP_S, OP_F, OP_C, OP_T };
typedef struct { int kind; uint32_t a, b; } Op;
typedef struct { uint32_t addr; int thumb, n; const void *words; } Seg;
typedef struct { const char *name; int nseg; const Seg *seg; uint32_t entry; int ninit, nexp; const Op *init, *exp; } Case;

static const uint32_t W0_0[] = {0xE0902001, 0xEF000009};
static const Seg S0[] = {{0x00200000, 0, 2, W0_0}};
static const Op I0[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x1}, {0}};
static const Op E0[] = {{OP_R, 2, 0x80000000}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W1_0[] = {0xE0902001, 0xEF000009};
static const Seg S1[] = {{0x00200000, 0, 2, W1_0}};
static const Op I1[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x1}, {0}};
static const Op E1[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W2_0[] = {0xE0502001, 0xEF000009};
static const Seg S2[] = {{0x00200000, 0, 2, W2_0}};
static const Op I2[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x1}, {0}};
static const Op E2[] = {{OP_R, 2, 0xFFFFFFFF}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W3_0[] = {0xE0502001, 0xEF000009};
static const Seg S3[] = {{0x00200000, 0, 2, W3_0}};
static const Op I3[] = {{OP_R, 0, 0x7}, {OP_R, 1, 0x7}, {0}};
static const Op E3[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W4_0[] = {0xE0502001, 0xEF000009};
static const Seg S4[] = {{0x00200000, 0, 2, W4_0}};
static const Op I4[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x1}, {0}};
static const Op E4[] = {{OP_R, 2, 0x7FFFFFFF}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W5_0[] = {0xE0902001, 0xE0A43005, 0xEF000009};
static const Seg S5[] = {{0x00200000, 0, 3, W5_0}};
static const Op I5[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x1}, {OP_R, 4, 0x5}, {OP_R, 5, 0x6}, {0}};
static const Op E5[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0xC}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W6_0[] = {0xE1500001, 0xE0C32004, 0xEF000009};
static const Seg S6[] = {{0x00200000, 0, 3, W6_0}};
static const Op I6[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x2}, {OP_R, 3, 0xA}, {OP_R, 4, 0x3}, {0}};
static const Op E6[] = {{OP_R, 2, 0x6}, {0}};

static const uint32_t W7_0[] = {0xE270200A, 0xE2E03014, 0xEF000009};
static const Seg S7[] = {{0x00200000, 0, 3, W7_0}};
static const Op I7[] = {{OP_R, 0, 0x3}, {0}};
static const Op E7[] = {{OP_R, 2, 0x7}, {OP_R, 3, 0x11}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W8_0[] = {0xE1B01080, 0xEF000009};
static const Seg S8[] = {{0x00200000, 0, 2, W8_0}};
static const Op I8[] = {{OP_R, 0, 0x80000001}, {0}};
static const Op E8[] = {{OP_R, 1, 0x2}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W9_0[] = {0xE1B01020, 0xEF000009};
static const Seg S9[] = {{0x00200000, 0, 2, W9_0}};
static const Op I9[] = {{OP_R, 0, 0x80000000}, {0}};
static const Op E9[] = {{OP_R, 1, 0x0}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W10_0[] = {0xE1B01040, 0xEF000009};
static const Seg S10[] = {{0x00200000, 0, 2, W10_0}};
static const Op I10[] = {{OP_R, 0, 0x80000000}, {0}};
static const Op E10[] = {{OP_R, 1, 0xFFFFFFFF}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W11_0[] = {0xE3A03000, 0xE2933000, 0xE1B01060, 0xEF000009};
static const Seg S11[] = {{0x00200000, 0, 4, W11_0}};
static const Op I11[] = {{OP_R, 0, 0x3}, {0}};
static const Op E11[] = {{OP_R, 1, 0x1}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W12_0[] = {0xE1520002, 0xE1B01060, 0xEF000009};
static const Seg S12[] = {{0x00200000, 0, 3, W12_0}};
static const Op I12[] = {{OP_R, 0, 0x2}, {OP_R, 2, 0x0}, {0}};
static const Op E12[] = {{OP_R, 1, 0x80000001}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W13_0[] = {0xE3A05020, 0xE3A06021, 0xE3A07028, 0xE1A01510, 0xE1A02630, 0xE1A03750, 0xE3A04024, 0xE1A08470, 0xEF000009};
static const Seg S13[] = {{0x00200000, 0, 9, W13_0}};
static const Op I13[] = {{OP_R, 0, 0x80000001}, {0}};
static const Op E13[] = {{OP_R, 1, 0x0}, {OP_R, 2, 0x0}, {OP_R, 3, 0xFFFFFFFF}, {OP_R, 8, 0x18000000}, {0}};

static const uint32_t W14_0[] = {0xE3A02020, 0xE1B01210, 0xEF000009};
static const Seg S14[] = {{0x00200000, 0, 3, W14_0}};
static const Op I14[] = {{OP_R, 0, 0x3}, {0}};
static const Op E14[] = {{OP_R, 1, 0x0}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W15_0[] = {0xE3B00102, 0xEF000009};
static const Seg S15[] = {{0x00200000, 0, 2, W15_0}};
static const Op I15[] = {{0}};
static const Op E15[] = {{OP_R, 0, 0x80000000}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W16_0[] = {0xE0002001, 0xE0203001, 0xE1804001, 0xE1C05001, 0xE1E06000, 0xE3A07005, 0xEF000009};
static const Seg S16[] = {{0x00200000, 0, 7, W16_0}};
static const Op I16[] = {{OP_R, 0, 0xF0F0F0F0}, {OP_R, 1, 0xFF00FF00}, {0}};
static const Op E16[] = {{OP_R, 2, 0xF000F000}, {OP_R, 3, 0xFF00FF0}, {OP_R, 4, 0xFFF0FFF0}, {OP_R, 5, 0xF000F0}, {OP_R, 6, 0xF0F0F0F}, {OP_R, 7, 0x5}, {0}};

static const uint32_t W17_0[] = {0xE1100001, 0xE3A02000, 0x3A02001, 0xE1300000, 0x13A02009, 0xE1700003, 0x23A02007, 0xEF000009};
static const Seg S17[] = {{0x00200000, 0, 8, W17_0}};
static const Op I17[] = {{OP_R, 0, 0xF0}, {OP_R, 1, 0xF}, {OP_R, 3, 0xFFFFFF10}, {0}};
static const Op E17[] = {{OP_R, 2, 0x7}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W18_0[] = {0xE1A0000F, 0xE3A01000, 0xE1A0211F, 0xE28F3000, 0xEF000009};
static const Seg S18[] = {{0x00200000, 0, 5, W18_0}};
static const Op I18[] = {{0}};
static const Op E18[] = {{OP_R, 0, 0x200008}, {OP_R, 2, 0x200014}, {OP_R, 3, 0x200014}, {0}};

static const uint32_t W19_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S19[] = {{0x00200000, 0, 17, W19_0}};
static const Op I19[] = {{OP_R, 0, 0x5}, {OP_R, 1, 0x5}, {0}};
static const Op E19[] = {{OP_R, 2, 0x26A5}, {0}};

static const uint32_t W20_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S20[] = {{0x00200000, 0, 17, W20_0}};
static const Op I20[] = {{OP_R, 0, 0x3}, {OP_R, 1, 0x7}, {0}};
static const Op E20[] = {{OP_R, 2, 0x2A9A}, {0}};

static const uint32_t W21_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S21[] = {{0x00200000, 0, 17, W21_0}};
static const Op I21[] = {{OP_R, 0, 0x7}, {OP_R, 1, 0x3}, {0}};
static const Op E21[] = {{OP_R, 2, 0x15A6}, {0}};

static const uint32_t W22_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S22[] = {{0x00200000, 0, 17, W22_0}};
static const Op I22[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x1}, {0}};
static const Op E22[] = {{OP_R, 2, 0x2966}, {0}};

static const uint32_t W23_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S23[] = {{0x00200000, 0, 17, W23_0}};
static const Op I23[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x80000000}, {0}};
static const Op E23[] = {{OP_R, 2, 0x165A}, {0}};

static const uint32_t W24_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S24[] = {{0x00200000, 0, 17, W24_0}};
static const Op I24[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {0}};
static const Op E24[] = {{OP_R, 2, 0x26A5}, {0}};

static const uint32_t W25_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S25[] = {{0x00200000, 0, 17, W25_0}};
static const Op I25[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {0}};
static const Op E25[] = {{OP_R, 2, 0x165A}, {0}};

static const uint32_t W26_0[] = {0xE3A02000, 0xE1500001, 0x3822001, 0x13822002, 0x23822004, 0x33822008, 0x43822010, 0x53822020, 0x63822040, 0x73822080, 0x83822C01, 0x93822C02, 0xA3822B01, 0xB3822B02, 0xC3822A01, 0xD3822A02, 0xEF000009};
static const Seg S26[] = {{0x00200000, 0, 17, W26_0}};
static const Op I26[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x80000000}, {0}};
static const Op E26[] = {{OP_R, 2, 0x165A}, {0}};

static const uint32_t W27_0[] = {0xE0120190, 0xE0234190, 0xEF000009};
static const Seg S27[] = {{0x00200000, 0, 3, W27_0}};
static const Op I27[] = {{OP_R, 0, 0x10001}, {OP_R, 1, 0x10001}, {OP_R, 4, 0x5}, {0}};
static const Op E27[] = {{OP_R, 2, 0x20001}, {OP_R, 3, 0x20006}, {0}};

static const uint32_t W28_0[] = {0xE0120190, 0xEF000009};
static const Seg S28[] = {{0x00200000, 0, 2, W28_0}};
static const Op I28[] = {{OP_R, 0, 0x10000}, {OP_R, 1, 0x10000}, {0}};
static const Op E28[] = {{OP_R, 2, 0x0}, {OP_C, 0xC0000000, 0x40000000}, {0}};

static const uint32_t W29_0[] = {0xE0832190, 0xEF000009};
static const Seg S29[] = {{0x00200000, 0, 2, W29_0}};
static const Op I29[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E29[] = {{OP_R, 2, 0x1}, {OP_R, 3, 0xFFFFFFFE}, {0}};

static const uint32_t W30_0[] = {0xE0832190, 0xEF000009};
static const Seg S30[] = {{0x00200000, 0, 2, W30_0}};
static const Op I30[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x3}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E30[] = {{OP_R, 2, 0x80000000}, {OP_R, 3, 0x1}, {0}};

static const uint32_t W31_0[] = {0xE0832190, 0xEF000009};
static const Seg S31[] = {{0x00200000, 0, 2, W31_0}};
static const Op I31[] = {{OP_R, 0, 0x75BCD15}, {OP_R, 1, 0x3ADE68B1}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E31[] = {{OP_R, 2, 0xFBFF5385}, {OP_R, 3, 0x1B13114}, {0}};

static const uint32_t W32_0[] = {0xE0C32190, 0xEF000009};
static const Seg S32[] = {{0x00200000, 0, 2, W32_0}};
static const Op I32[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E32[] = {{OP_R, 2, 0x1}, {OP_R, 3, 0x0}, {0}};

static const uint32_t W33_0[] = {0xE0C32190, 0xEF000009};
static const Seg S33[] = {{0x00200000, 0, 2, W33_0}};
static const Op I33[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x3}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E33[] = {{OP_R, 2, 0x80000000}, {OP_R, 3, 0xFFFFFFFE}, {0}};

static const uint32_t W34_0[] = {0xE0C32190, 0xEF000009};
static const Seg S34[] = {{0x00200000, 0, 2, W34_0}};
static const Op I34[] = {{OP_R, 0, 0x75BCD15}, {OP_R, 1, 0x3ADE68B1}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E34[] = {{OP_R, 2, 0xFBFF5385}, {OP_R, 3, 0x1B13114}, {0}};

static const uint32_t W35_0[] = {0xE0A32190, 0xEF000009};
static const Seg S35[] = {{0x00200000, 0, 2, W35_0}};
static const Op I35[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E35[] = {{OP_R, 2, 0x11111112}, {OP_R, 3, 0x22222220}, {0}};

static const uint32_t W36_0[] = {0xE0A32190, 0xEF000009};
static const Seg S36[] = {{0x00200000, 0, 2, W36_0}};
static const Op I36[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x3}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E36[] = {{OP_R, 2, 0x91111111}, {OP_R, 3, 0x22222223}, {0}};

static const uint32_t W37_0[] = {0xE0A32190, 0xEF000009};
static const Seg S37[] = {{0x00200000, 0, 2, W37_0}};
static const Op I37[] = {{OP_R, 0, 0x75BCD15}, {OP_R, 1, 0x3ADE68B1}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E37[] = {{OP_R, 2, 0xD106496}, {OP_R, 3, 0x23D35337}, {0}};

static const uint32_t W38_0[] = {0xE0E32190, 0xEF000009};
static const Seg S38[] = {{0x00200000, 0, 2, W38_0}};
static const Op I38[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E38[] = {{OP_R, 2, 0x11111112}, {OP_R, 3, 0x22222222}, {0}};

static const uint32_t W39_0[] = {0xE0E32190, 0xEF000009};
static const Seg S39[] = {{0x00200000, 0, 2, W39_0}};
static const Op I39[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x3}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E39[] = {{OP_R, 2, 0x91111111}, {OP_R, 3, 0x22222220}, {0}};

static const uint32_t W40_0[] = {0xE0E32190, 0xEF000009};
static const Seg S40[] = {{0x00200000, 0, 2, W40_0}};
static const Op I40[] = {{OP_R, 0, 0x75BCD15}, {OP_R, 1, 0x3ADE68B1}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {0}};
static const Op E40[] = {{OP_R, 2, 0xD106496}, {OP_R, 3, 0x23D35337}, {0}};

static const uint32_t W41_0[] = {0xE0432190, 0xEF000009};
static const Seg S41[] = {{0x00200000, 0, 2, W41_0}};
static const Op I41[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x10}, {OP_R, 3, 0x20}, {0}};
static const Op E41[] = {{OP_R, 2, 0x31}, {OP_R, 3, 0xFFFFFFFE}, {0}};

static const uint32_t W42_0[] = {0xE1620180, 0xEF000009};
static const Seg S42[] = {{0x00200000, 0, 2, W42_0}};
static const Op I42[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {0}};
static const Op E42[] = {{OP_R, 2, 0xF6E60000}, {0}};

static const uint32_t W43_0[] = {0xE1023180, 0xEF000009};
static const Seg S43[] = {{0x00200000, 0, 2, W43_0}};
static const Op I43[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E43[] = {{OP_R, 2, 0x76E5FFF0}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W44_0[] = {0xE1620180, 0xEF000009};
static const Seg S44[] = {{0x00200000, 0, 2, W44_0}};
static const Op I44[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {0}};
static const Op E44[] = {{OP_R, 2, 0x8000}, {0}};

static const uint32_t W45_0[] = {0xE1023180, 0xEF000009};
static const Seg S45[] = {{0x00200000, 0, 2, W45_0}};
static const Op I45[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E45[] = {{OP_R, 2, 0x80007FF0}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W46_0[] = {0xE16201C0, 0xEF000009};
static const Seg S46[] = {{0x00200000, 0, 2, W46_0}};
static const Op I46[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {0}};
static const Op E46[] = {{OP_R, 2, 0xC0008000}, {0}};

static const uint32_t W47_0[] = {0xE10231C0, 0xEF000009};
static const Seg S47[] = {{0x00200000, 0, 2, W47_0}};
static const Op I47[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E47[] = {{OP_R, 2, 0x40007FF0}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W48_0[] = {0xE16201C0, 0xEF000009};
static const Seg S48[] = {{0x00200000, 0, 2, W48_0}};
static const Op I48[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {0}};
static const Op E48[] = {{OP_R, 2, 0x8000}, {0}};

static const uint32_t W49_0[] = {0xE10231C0, 0xEF000009};
static const Seg S49[] = {{0x00200000, 0, 2, W49_0}};
static const Op I49[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E49[] = {{OP_R, 2, 0x80007FF0}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W50_0[] = {0xE16201A0, 0xEF000009};
static const Seg S50[] = {{0x00200000, 0, 2, W50_0}};
static const Op I50[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {0}};
static const Op E50[] = {{OP_R, 2, 0x14B5A90}, {0}};

static const uint32_t W51_0[] = {0xE10231A0, 0xEF000009};
static const Seg S51[] = {{0x00200000, 0, 2, W51_0}};
static const Op I51[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E51[] = {{OP_R, 2, 0x814B5A80}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W52_0[] = {0xE16201A0, 0xEF000009};
static const Seg S52[] = {{0x00200000, 0, 2, W52_0}};
static const Op I52[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {0}};
static const Op E52[] = {{OP_R, 2, 0x40000000}, {0}};

static const uint32_t W53_0[] = {0xE10231A0, 0xEF000009};
static const Seg S53[] = {{0x00200000, 0, 2, W53_0}};
static const Op I53[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E53[] = {{OP_R, 2, 0xBFFFFFF0}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W54_0[] = {0xE16201E0, 0xEF000009};
static const Seg S54[] = {{0x00200000, 0, 2, W54_0}};
static const Op I54[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {0}};
static const Op E54[] = {{OP_R, 2, 0x919EDCC}, {0}};

static const uint32_t W55_0[] = {0xE10231E0, 0xEF000009};
static const Seg S55[] = {{0x00200000, 0, 2, W55_0}};
static const Op I55[] = {{OP_R, 0, 0x12348000}, {OP_R, 1, 0x7FFF1234}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E55[] = {{OP_R, 2, 0x8919EDBC}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W56_0[] = {0xE16201E0, 0xEF000009};
static const Seg S56[] = {{0x00200000, 0, 2, W56_0}};
static const Op I56[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {0}};
static const Op E56[] = {{OP_R, 2, 0x40000000}, {0}};

static const uint32_t W57_0[] = {0xE10231E0, 0xEF000009};
static const Seg S57[] = {{0x00200000, 0, 2, W57_0}};
static const Op I57[] = {{OP_R, 0, 0x8000FFFF}, {OP_R, 1, 0x80008000}, {OP_R, 3, 0x7FFFFFF0}, {0}};
static const Op E57[] = {{OP_R, 2, 0xBFFFFFF0}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W58_0[] = {0xE12201A0, 0xEF000009};
static const Seg S58[] = {{0x00200000, 0, 2, W58_0}};
static const Op I58[] = {{OP_R, 0, 0x12345678}, {OP_R, 1, 0x7FFF0002}, {0}};
static const Op E58[] = {{OP_R, 2, 0x2468}, {0}};

static const uint32_t W59_0[] = {0xE1223180, 0xEF000009};
static const Seg S59[] = {{0x00200000, 0, 2, W59_0}};
static const Op I59[] = {{OP_R, 0, 0x12345678}, {OP_R, 1, 0x7FFF0002}, {OP_R, 3, 0x64}, {0}};
static const Op E59[] = {{OP_R, 2, 0x24CC}, {0}};

static const uint32_t W60_0[] = {0xE12201A0, 0xEF000009};
static const Seg S60[] = {{0x00200000, 0, 2, W60_0}};
static const Op I60[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x8000FFFF}, {0}};
static const Op E60[] = {{OP_R, 2, 0x8000}, {0}};

static const uint32_t W61_0[] = {0xE1223180, 0xEF000009};
static const Seg S61[] = {{0x00200000, 0, 2, W61_0}};
static const Op I61[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x8000FFFF}, {OP_R, 3, 0x64}, {0}};
static const Op E61[] = {{OP_R, 2, 0x8064}, {0}};

static const uint32_t W62_0[] = {0xE12201E0, 0xEF000009};
static const Seg S62[] = {{0x00200000, 0, 2, W62_0}};
static const Op I62[] = {{OP_R, 0, 0x12345678}, {OP_R, 1, 0x7FFF0002}, {0}};
static const Op E62[] = {{OP_R, 2, 0x91A1907}, {0}};

static const uint32_t W63_0[] = {0xE12231C0, 0xEF000009};
static const Seg S63[] = {{0x00200000, 0, 2, W63_0}};
static const Op I63[] = {{OP_R, 0, 0x12345678}, {OP_R, 1, 0x7FFF0002}, {OP_R, 3, 0x64}, {0}};
static const Op E63[] = {{OP_R, 2, 0x91A196B}, {0}};

static const uint32_t W64_0[] = {0xE12201E0, 0xEF000009};
static const Seg S64[] = {{0x00200000, 0, 2, W64_0}};
static const Op I64[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x8000FFFF}, {0}};
static const Op E64[] = {{OP_R, 2, 0x40000000}, {0}};

static const uint32_t W65_0[] = {0xE12231C0, 0xEF000009};
static const Seg S65[] = {{0x00200000, 0, 2, W65_0}};
static const Op I65[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x8000FFFF}, {OP_R, 3, 0x64}, {0}};
static const Op E65[] = {{OP_R, 2, 0x40000064}, {0}};

static const uint32_t W66_0[] = {0xE1432180, 0xEF000009};
static const Seg S66[] = {{0x00200000, 0, 2, W66_0}};
static const Op I66[] = {{OP_R, 0, 0xFFFE}, {OP_R, 1, 0x3}, {OP_R, 2, 0x5}, {OP_R, 3, 0x0}, {0}};
static const Op E66[] = {{OP_R, 2, 0xFFFFFFFF}, {OP_R, 3, 0xFFFFFFFF}, {0}};

static const uint32_t W67_0[] = {0xE14321E0, 0xEF000009};
static const Seg S67[] = {{0x00200000, 0, 2, W67_0}};
static const Op I67[] = {{OP_R, 0, 0x7FFF0000}, {OP_R, 1, 0x7FFF0000}, {OP_R, 2, 0xFFFFFFFF}, {OP_R, 3, 0x0}, {0}};
static const Op E67[] = {{OP_R, 2, 0x3FFF0000}, {OP_R, 3, 0x1}, {0}};

static const uint32_t W68_0[] = {0xE702F110, 0xEF000009};
static const Seg S68[] = {{0x00200000, 0, 2, W68_0}};
static const Op I68[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {0}};
static const Op E68[] = {{OP_R, 2, 0xE}, {0}};

static const uint32_t W69_0[] = {0xE702F150, 0xEF000009};
static const Seg S69[] = {{0x00200000, 0, 2, W69_0}};
static const Op I69[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {0}};
static const Op E69[] = {{OP_R, 2, 0x1A}, {0}};

static const uint32_t W70_0[] = {0xE7023110, 0xEF000009};
static const Seg S70[] = {{0x00200000, 0, 2, W70_0}};
static const Op I70[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 3, 0x3E8}, {0}};
static const Op E70[] = {{OP_R, 2, 0x3F6}, {0}};

static const uint32_t W71_0[] = {0xE7023150, 0xEF000009};
static const Seg S71[] = {{0x00200000, 0, 2, W71_0}};
static const Op I71[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 3, 0x3E8}, {0}};
static const Op E71[] = {{OP_R, 2, 0x402}, {0}};

static const uint32_t W72_0[] = {0xE7432110, 0xEF000009};
static const Seg S72[] = {{0x00200000, 0, 2, W72_0}};
static const Op I72[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 2, 0xFFFFFFF0}, {OP_R, 3, 0x1}, {0}};
static const Op E72[] = {{OP_R, 2, 0xFFFFFFFE}, {OP_R, 3, 0x1}, {0}};

static const uint32_t W73_0[] = {0xE7432150, 0xEF000009};
static const Seg S73[] = {{0x00200000, 0, 2, W73_0}};
static const Op I73[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 2, 0xFFFFFFF0}, {OP_R, 3, 0x1}, {0}};
static const Op E73[] = {{OP_R, 2, 0xA}, {OP_R, 3, 0x2}, {0}};

static const uint32_t W74_0[] = {0xE702F130, 0xEF000009};
static const Seg S74[] = {{0x00200000, 0, 2, W74_0}};
static const Op I74[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {0}};
static const Op E74[] = {{OP_R, 2, 0x7}, {0}};

static const uint32_t W75_0[] = {0xE702F170, 0xEF000009};
static const Seg S75[] = {{0x00200000, 0, 2, W75_0}};
static const Op I75[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {0}};
static const Op E75[] = {{OP_R, 2, 0xFFFFFFE9}, {0}};

static const uint32_t W76_0[] = {0xE7023130, 0xEF000009};
static const Seg S76[] = {{0x00200000, 0, 2, W76_0}};
static const Op I76[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 3, 0x3E8}, {0}};
static const Op E76[] = {{OP_R, 2, 0x3EF}, {0}};

static const uint32_t W77_0[] = {0xE7023170, 0xEF000009};
static const Seg S77[] = {{0x00200000, 0, 2, W77_0}};
static const Op I77[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 3, 0x3E8}, {0}};
static const Op E77[] = {{OP_R, 2, 0x3D1}, {0}};

static const uint32_t W78_0[] = {0xE7432130, 0xEF000009};
static const Seg S78[] = {{0x00200000, 0, 2, W78_0}};
static const Op I78[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 2, 0xFFFFFFF0}, {OP_R, 3, 0x1}, {0}};
static const Op E78[] = {{OP_R, 2, 0xFFFFFFF7}, {OP_R, 3, 0x1}, {0}};

static const uint32_t W79_0[] = {0xE7432170, 0xEF000009};
static const Seg S79[] = {{0x00200000, 0, 2, W79_0}};
static const Op I79[] = {{OP_R, 0, 0x30004}, {OP_R, 1, 0xFFFE0005}, {OP_R, 2, 0xFFFFFFF0}, {OP_R, 3, 0x1}, {0}};
static const Op E79[] = {{OP_R, 2, 0xFFFFFFD9}, {OP_R, 3, 0x1}, {0}};

static const uint32_t W80_0[] = {0xE702F110, 0xEF000009};
static const Seg S80[] = {{0x00200000, 0, 2, W80_0}};
static const Op I80[] = {{OP_R, 0, 0x80008000}, {OP_R, 1, 0x80008000}, {0}};
static const Op E80[] = {{OP_R, 2, 0x80000000}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W81_0[] = {0xE752F110, 0xEF000009};
static const Seg S81[] = {{0x00200000, 0, 2, W81_0}};
static const Op I81[] = {{OP_R, 0, 0x40000000}, {OP_R, 1, 0x4}, {0}};
static const Op E81[] = {{OP_R, 2, 0x1}, {0}};

static const uint32_t W82_0[] = {0xE752F130, 0xEF000009};
static const Seg S82[] = {{0x00200000, 0, 2, W82_0}};
static const Op I82[] = {{OP_R, 0, 0x40000000}, {OP_R, 1, 0x4}, {0}};
static const Op E82[] = {{OP_R, 2, 0x1}, {0}};

static const uint32_t W83_0[] = {0xE7523110, 0xEF000009};
static const Seg S83[] = {{0x00200000, 0, 2, W83_0}};
static const Op I83[] = {{OP_R, 0, 0x40000000}, {OP_R, 1, 0x4}, {OP_R, 3, 0x7}, {0}};
static const Op E83[] = {{OP_R, 2, 0x8}, {0}};

static const uint32_t W84_0[] = {0xE75231D0, 0xEF000009};
static const Seg S84[] = {{0x00200000, 0, 2, W84_0}};
static const Op I84[] = {{OP_R, 0, 0x40000000}, {OP_R, 1, 0x4}, {OP_R, 3, 0x7}, {0}};
static const Op E84[] = {{OP_R, 2, 0x6}, {0}};

static const uint32_t W85_0[] = {0xE752F110, 0xEF000009};
static const Seg S85[] = {{0x00200000, 0, 2, W85_0}};
static const Op I85[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x10000}, {0}};
static const Op E85[] = {{OP_R, 2, 0xFFFFFFFF}, {0}};

static const uint32_t W86_0[] = {0xE752F130, 0xEF000009};
static const Seg S86[] = {{0x00200000, 0, 2, W86_0}};
static const Op I86[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x10000}, {0}};
static const Op E86[] = {{OP_R, 2, 0x0}, {0}};

static const uint32_t W87_0[] = {0xE7523110, 0xEF000009};
static const Seg S87[] = {{0x00200000, 0, 2, W87_0}};
static const Op I87[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x10000}, {OP_R, 3, 0x20000000}, {0}};
static const Op E87[] = {{OP_R, 2, 0x1FFFFFFF}, {0}};

static const uint32_t W88_0[] = {0xE75231D0, 0xEF000009};
static const Seg S88[] = {{0x00200000, 0, 2, W88_0}};
static const Op I88[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x10000}, {OP_R, 3, 0x20000000}, {0}};
static const Op E88[] = {{OP_R, 2, 0x20000000}, {0}};

static const uint32_t W89_0[] = {0xE1012050, 0xEF000009};
static const Seg S89[] = {{0x00200000, 0, 2, W89_0}};
static const Op I89[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x1}, {0}};
static const Op E89[] = {{OP_R, 2, 0x7FFFFFFF}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W90_0[] = {0xE1012050, 0xEF000009};
static const Seg S90[] = {{0x00200000, 0, 2, W90_0}};
static const Op I90[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x80000000}, {0}};
static const Op E90[] = {{OP_R, 2, 0x80000000}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W91_0[] = {0xE1012050, 0xEF000009};
static const Seg S91[] = {{0x00200000, 0, 2, W91_0}};
static const Op I91[] = {{OP_R, 0, 0x5}, {OP_R, 1, 0x6}, {0}};
static const Op E91[] = {{OP_R, 2, 0xB}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W92_0[] = {0xE1212050, 0xEF000009};
static const Seg S92[] = {{0x00200000, 0, 2, W92_0}};
static const Op I92[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x1}, {0}};
static const Op E92[] = {{OP_R, 2, 0x80000000}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W93_0[] = {0xE1412050, 0xEF000009};
static const Seg S93[] = {{0x00200000, 0, 2, W93_0}};
static const Op I93[] = {{OP_R, 0, 0xA}, {OP_R, 1, 0x50000000}, {0}};
static const Op E93[] = {{OP_R, 2, 0x7FFFFFFF}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W94_0[] = {0xE1612050, 0xEF000009};
static const Seg S94[] = {{0x00200000, 0, 2, W94_0}};
static const Op I94[] = {{OP_R, 0, 0xA}, {OP_R, 1, 0x50000000}, {0}};
static const Op E94[] = {{OP_R, 2, 0x8000000B}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W95_0[] = {0xE6A72010, 0xEF000009};
static const Seg S95[] = {{0x00200000, 0, 2, W95_0}};
static const Op I95[] = {{OP_R, 0, 0x12C}, {0}};
static const Op E95[] = {{OP_R, 2, 0x7F}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W96_0[] = {0xE6E82010, 0xEF000009};
static const Seg S96[] = {{0x00200000, 0, 2, W96_0}};
static const Op I96[] = {{OP_R, 0, 0x12C}, {0}};
static const Op E96[] = {{OP_R, 2, 0xFF}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W97_0[] = {0xE6A72010, 0xEF000009};
static const Seg S97[] = {{0x00200000, 0, 2, W97_0}};
static const Op I97[] = {{OP_R, 0, 0xFFFFFED4}, {0}};
static const Op E97[] = {{OP_R, 2, 0xFFFFFF80}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W98_0[] = {0xE6E82010, 0xEF000009};
static const Seg S98[] = {{0x00200000, 0, 2, W98_0}};
static const Op I98[] = {{OP_R, 0, 0xFFFFFED4}, {0}};
static const Op E98[] = {{OP_R, 2, 0x0}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W99_0[] = {0xE6A72010, 0xEF000009};
static const Seg S99[] = {{0x00200000, 0, 2, W99_0}};
static const Op I99[] = {{OP_R, 0, 0x64}, {0}};
static const Op E99[] = {{OP_R, 2, 0x64}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W100_0[] = {0xE6E82010, 0xEF000009};
static const Seg S100[] = {{0x00200000, 0, 2, W100_0}};
static const Op I100[] = {{OP_R, 0, 0x64}, {0}};
static const Op E100[] = {{OP_R, 2, 0x64}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W101_0[] = {0xE6A72010, 0xEF000009};
static const Seg S101[] = {{0x00200000, 0, 2, W101_0}};
static const Op I101[] = {{OP_R, 0, 0x7FFFFFFF}, {0}};
static const Op E101[] = {{OP_R, 2, 0x7F}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W102_0[] = {0xE6E82010, 0xEF000009};
static const Seg S102[] = {{0x00200000, 0, 2, W102_0}};
static const Op I102[] = {{OP_R, 0, 0x7FFFFFFF}, {0}};
static const Op E102[] = {{OP_R, 2, 0xFF}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W103_0[] = {0xE6AF2010, 0xEF000009};
static const Seg S103[] = {{0x00200000, 0, 2, W103_0}};
static const Op I103[] = {{OP_R, 0, 0x12C}, {0}};
static const Op E103[] = {{OP_R, 2, 0x12C}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W104_0[] = {0xE6F02010, 0xEF000009};
static const Seg S104[] = {{0x00200000, 0, 2, W104_0}};
static const Op I104[] = {{OP_R, 0, 0x12C}, {0}};
static const Op E104[] = {{OP_R, 2, 0x12C}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W105_0[] = {0xE6AF2010, 0xEF000009};
static const Seg S105[] = {{0x00200000, 0, 2, W105_0}};
static const Op I105[] = {{OP_R, 0, 0xFFFFFED4}, {0}};
static const Op E105[] = {{OP_R, 2, 0xFFFFFED4}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W106_0[] = {0xE6F02010, 0xEF000009};
static const Seg S106[] = {{0x00200000, 0, 2, W106_0}};
static const Op I106[] = {{OP_R, 0, 0xFFFFFED4}, {0}};
static const Op E106[] = {{OP_R, 2, 0x0}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W107_0[] = {0xE6AF2010, 0xEF000009};
static const Seg S107[] = {{0x00200000, 0, 2, W107_0}};
static const Op I107[] = {{OP_R, 0, 0x64}, {0}};
static const Op E107[] = {{OP_R, 2, 0x64}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W108_0[] = {0xE6F02010, 0xEF000009};
static const Seg S108[] = {{0x00200000, 0, 2, W108_0}};
static const Op I108[] = {{OP_R, 0, 0x64}, {0}};
static const Op E108[] = {{OP_R, 2, 0x64}, {OP_C, 0x8000000, 0x0}, {0}};

static const uint32_t W109_0[] = {0xE6AF2010, 0xEF000009};
static const Seg S109[] = {{0x00200000, 0, 2, W109_0}};
static const Op I109[] = {{OP_R, 0, 0x7FFFFFFF}, {0}};
static const Op E109[] = {{OP_R, 2, 0x7FFF}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W110_0[] = {0xE6F02010, 0xEF000009};
static const Seg S110[] = {{0x00200000, 0, 2, W110_0}};
static const Op I110[] = {{OP_R, 0, 0x7FFFFFFF}, {0}};
static const Op E110[] = {{OP_R, 2, 0xFFFF}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W111_0[] = {0xE6A72210, 0xEF000009};
static const Seg S111[] = {{0x00200000, 0, 2, W111_0}};
static const Op I111[] = {{OP_R, 0, 0x20}, {0}};
static const Op E111[] = {{OP_R, 2, 0x7F}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W112_0[] = {0xE6A72F30, 0xEF000009};
static const Seg S112[] = {{0x00200000, 0, 2, W112_0}};
static const Op I112[] = {{OP_R, 0, 0xFF00012C}, {0}};
static const Op E112[] = {{OP_R, 2, 0xFF80007F}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W113_0[] = {0xE6E82F30, 0xEF000009};
static const Seg S113[] = {{0x00200000, 0, 2, W113_0}};
static const Op I113[] = {{OP_R, 0, 0xFF00012C}, {0}};
static const Op E113[] = {{OP_R, 2, 0xFF}, {OP_C, 0x8000000, 0x8000000}, {0}};

static const uint32_t W114_0[] = {0xE6102F11, 0xEF000009};
static const Seg S114[] = {{0x00200000, 0, 2, W114_0}};
static const Op I114[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E114[] = {{OP_R, 2, 0x80000001}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W115_0[] = {0xE6502F11, 0xEF000009};
static const Seg S115[] = {{0x00200000, 0, 2, W115_0}};
static const Op I115[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E115[] = {{OP_R, 2, 0x80000001}, {OP_C, 0xF0000, 0x30000}, {0}};

static const uint32_t W116_0[] = {0xE6202F11, 0xEF000009};
static const Seg S116[] = {{0x00200000, 0, 2, W116_0}};
static const Op I116[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E116[] = {{OP_R, 2, 0x7FFF8000}, {0}};

static const uint32_t W117_0[] = {0xE6602F11, 0xEF000009};
static const Seg S117[] = {{0x00200000, 0, 2, W117_0}};
static const Op I117[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E117[] = {{OP_R, 2, 0x8000FFFF}, {0}};

static const uint32_t W118_0[] = {0xE6302F11, 0xEF000009};
static const Seg S118[] = {{0x00200000, 0, 2, W118_0}};
static const Op I118[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E118[] = {{OP_R, 2, 0x40008000}, {0}};

static const uint32_t W119_0[] = {0xE6702F11, 0xEF000009};
static const Seg S119[] = {{0x00200000, 0, 2, W119_0}};
static const Op I119[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E119[] = {{OP_R, 2, 0x40008000}, {0}};

static const uint32_t W120_0[] = {0xE6102F11, 0xEF000009};
static const Seg S120[] = {{0x00200000, 0, 2, W120_0}};
static const Op I120[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E120[] = {{OP_R, 2, 0x1000000}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W121_0[] = {0xE6502F11, 0xEF000009};
static const Seg S121[] = {{0x00200000, 0, 2, W121_0}};
static const Op I121[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E121[] = {{OP_R, 2, 0x1000000}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W122_0[] = {0xE6202F11, 0xEF000009};
static const Seg S122[] = {{0x00200000, 0, 2, W122_0}};
static const Op I122[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E122[] = {{OP_R, 2, 0x1000000}, {0}};

static const uint32_t W123_0[] = {0xE6602F11, 0xEF000009};
static const Seg S123[] = {{0x00200000, 0, 2, W123_0}};
static const Op I123[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E123[] = {{OP_R, 2, 0xFFFFFFFF}, {0}};

static const uint32_t W124_0[] = {0xE6302F11, 0xEF000009};
static const Seg S124[] = {{0x00200000, 0, 2, W124_0}};
static const Op I124[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E124[] = {{OP_R, 2, 0x800000}, {0}};

static const uint32_t W125_0[] = {0xE6702F11, 0xEF000009};
static const Seg S125[] = {{0x00200000, 0, 2, W125_0}};
static const Op I125[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E125[] = {{OP_R, 2, 0x80808000}, {0}};

static const uint32_t W126_0[] = {0xE6102F11, 0xEF000009};
static const Seg S126[] = {{0x00200000, 0, 2, W126_0}};
static const Op I126[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E126[] = {{OP_R, 2, 0xFF00}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W127_0[] = {0xE6502F11, 0xEF000009};
static const Seg S127[] = {{0x00200000, 0, 2, W127_0}};
static const Op I127[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E127[] = {{OP_R, 2, 0xFF00}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W128_0[] = {0xE6202F11, 0xEF000009};
static const Seg S128[] = {{0x00200000, 0, 2, W128_0}};
static const Op I128[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E128[] = {{OP_R, 2, 0x7FFF}, {0}};

static const uint32_t W129_0[] = {0xE6602F11, 0xEF000009};
static const Seg S129[] = {{0x00200000, 0, 2, W129_0}};
static const Op I129[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E129[] = {{OP_R, 2, 0xFFFFFF00}, {0}};

static const uint32_t W130_0[] = {0xE6302F11, 0xEF000009};
static const Seg S130[] = {{0x00200000, 0, 2, W130_0}};
static const Op I130[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E130[] = {{OP_R, 2, 0x7F80}, {0}};

static const uint32_t W131_0[] = {0xE6702F11, 0xEF000009};
static const Seg S131[] = {{0x00200000, 0, 2, W131_0}};
static const Op I131[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E131[] = {{OP_R, 2, 0x80007F80}, {0}};

static const uint32_t W132_0[] = {0xE6102F31, 0xEF000009};
static const Seg S132[] = {{0x00200000, 0, 2, W132_0}};
static const Op I132[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E132[] = {{OP_R, 2, 0xFFFF8000}, {OP_C, 0xF0000, 0x0}, {0}};

static const uint32_t W133_0[] = {0xE6502F31, 0xEF000009};
static const Seg S133[] = {{0x00200000, 0, 2, W133_0}};
static const Op I133[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E133[] = {{OP_R, 2, 0xFFFF8000}, {OP_C, 0xF0000, 0x30000}, {0}};

static const uint32_t W134_0[] = {0xE6202F31, 0xEF000009};
static const Seg S134[] = {{0x00200000, 0, 2, W134_0}};
static const Op I134[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E134[] = {{OP_R, 2, 0xFFFF8000}, {0}};

static const uint32_t W135_0[] = {0xE6602F31, 0xEF000009};
static const Seg S135[] = {{0x00200000, 0, 2, W135_0}};
static const Op I135[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E135[] = {{OP_R, 2, 0xFFFF8000}, {0}};

static const uint32_t W136_0[] = {0xE6302F31, 0xEF000009};
static const Seg S136[] = {{0x00200000, 0, 2, W136_0}};
static const Op I136[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E136[] = {{OP_R, 2, 0xFFFFC000}, {0}};

static const uint32_t W137_0[] = {0xE6702F31, 0xEF000009};
static const Seg S137[] = {{0x00200000, 0, 2, W137_0}};
static const Op I137[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E137[] = {{OP_R, 2, 0x7FFF4000}, {0}};

static const uint32_t W138_0[] = {0xE6102F31, 0xEF000009};
static const Seg S138[] = {{0x00200000, 0, 2, W138_0}};
static const Op I138[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E138[] = {{OP_R, 2, 0x81FC81}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W139_0[] = {0xE6502F31, 0xEF000009};
static const Seg S139[] = {{0x00200000, 0, 2, W139_0}};
static const Op I139[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E139[] = {{OP_R, 2, 0x81FC81}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W140_0[] = {0xE6202F31, 0xEF000009};
static const Seg S140[] = {{0x00200000, 0, 2, W140_0}};
static const Op I140[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E140[] = {{OP_R, 2, 0x81FC81}, {0}};

static const uint32_t W141_0[] = {0xE6602F31, 0xEF000009};
static const Seg S141[] = {{0x00200000, 0, 2, W141_0}};
static const Op I141[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E141[] = {{OP_R, 2, 0xFFFFFC81}, {0}};

static const uint32_t W142_0[] = {0xE6302F31, 0xEF000009};
static const Seg S142[] = {{0x00200000, 0, 2, W142_0}};
static const Op I142[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E142[] = {{OP_R, 2, 0x40FE40}, {0}};

static const uint32_t W143_0[] = {0xE6702F31, 0xEF000009};
static const Seg S143[] = {{0x00200000, 0, 2, W143_0}};
static const Op I143[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E143[] = {{OP_R, 2, 0x80407E40}, {0}};

static const uint32_t W144_0[] = {0xE6102F31, 0xEF000009};
static const Seg S144[] = {{0x00200000, 0, 2, W144_0}};
static const Op I144[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E144[] = {{OP_R, 2, 0xFE0000}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W145_0[] = {0xE6502F31, 0xEF000009};
static const Seg S145[] = {{0x00200000, 0, 2, W145_0}};
static const Op I145[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E145[] = {{OP_R, 2, 0xFE0000}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W146_0[] = {0xE6202F31, 0xEF000009};
static const Seg S146[] = {{0x00200000, 0, 2, W146_0}};
static const Op I146[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E146[] = {{OP_R, 2, 0xFE0000}, {0}};

static const uint32_t W147_0[] = {0xE6602F31, 0xEF000009};
static const Seg S147[] = {{0x00200000, 0, 2, W147_0}};
static const Op I147[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E147[] = {{OP_R, 2, 0xFFFF0000}, {0}};

static const uint32_t W148_0[] = {0xE6302F31, 0xEF000009};
static const Seg S148[] = {{0x00200000, 0, 2, W148_0}};
static const Op I148[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E148[] = {{OP_R, 2, 0x7F0000}, {0}};

static const uint32_t W149_0[] = {0xE6702F31, 0xEF000009};
static const Seg S149[] = {{0x00200000, 0, 2, W149_0}};
static const Op I149[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E149[] = {{OP_R, 2, 0x807F0000}, {0}};

static const uint32_t W150_0[] = {0xE6102F51, 0xEF000009};
static const Seg S150[] = {{0x00200000, 0, 2, W150_0}};
static const Op I150[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E150[] = {{OP_R, 2, 0xFFFF8002}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W151_0[] = {0xE6502F51, 0xEF000009};
static const Seg S151[] = {{0x00200000, 0, 2, W151_0}};
static const Op I151[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E151[] = {{OP_R, 2, 0xFFFF8002}, {OP_C, 0xF0000, 0x0}, {0}};

static const uint32_t W152_0[] = {0xE6202F51, 0xEF000009};
static const Seg S152[] = {{0x00200000, 0, 2, W152_0}};
static const Op I152[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E152[] = {{OP_R, 2, 0x7FFF8002}, {0}};

static const uint32_t W153_0[] = {0xE6602F51, 0xEF000009};
static const Seg S153[] = {{0x00200000, 0, 2, W153_0}};
static const Op I153[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E153[] = {{OP_R, 2, 0x8002}, {0}};

static const uint32_t W154_0[] = {0xE6302F51, 0xEF000009};
static const Seg S154[] = {{0x00200000, 0, 2, W154_0}};
static const Op I154[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E154[] = {{OP_R, 2, 0x7FFFC001}, {0}};

static const uint32_t W155_0[] = {0xE6702F51, 0xEF000009};
static const Seg S155[] = {{0x00200000, 0, 2, W155_0}};
static const Op I155[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E155[] = {{OP_R, 2, 0xFFFF4001}, {0}};

static const uint32_t W156_0[] = {0xE6102F51, 0xEF000009};
static const Seg S156[] = {{0x00200000, 0, 2, W156_0}};
static const Op I156[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E156[] = {{OP_R, 2, 0xFD81007F}, {OP_C, 0xF0000, 0x30000}, {0}};

static const uint32_t W157_0[] = {0xE6502F51, 0xEF000009};
static const Seg S157[] = {{0x00200000, 0, 2, W157_0}};
static const Op I157[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E157[] = {{OP_R, 2, 0xFD81007F}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W158_0[] = {0xE6202F51, 0xEF000009};
static const Seg S158[] = {{0x00200000, 0, 2, W158_0}};
static const Op I158[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E158[] = {{OP_R, 2, 0xFD81007F}, {0}};

static const uint32_t W159_0[] = {0xE6602F51, 0xEF000009};
static const Seg S159[] = {{0x00200000, 0, 2, W159_0}};
static const Op I159[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E159[] = {{OP_R, 2, 0xFD81FFFF}, {0}};

static const uint32_t W160_0[] = {0xE6302F51, 0xEF000009};
static const Seg S160[] = {{0x00200000, 0, 2, W160_0}};
static const Op I160[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E160[] = {{OP_R, 2, 0xFEC0003F}, {0}};

static const uint32_t W161_0[] = {0xE6702F51, 0xEF000009};
static const Seg S161[] = {{0x00200000, 0, 2, W161_0}};
static const Op I161[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E161[] = {{OP_R, 2, 0x7EC0803F}, {0}};

static const uint32_t W162_0[] = {0xE6102F51, 0xEF000009};
static const Seg S162[] = {{0x00200000, 0, 2, W162_0}};
static const Op I162[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E162[] = {{OP_R, 2, 0x100FE02}, {OP_C, 0xF0000, 0x30000}, {0}};

static const uint32_t W163_0[] = {0xE6502F51, 0xEF000009};
static const Seg S163[] = {{0x00200000, 0, 2, W163_0}};
static const Op I163[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E163[] = {{OP_R, 2, 0x100FE02}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W164_0[] = {0xE6202F51, 0xEF000009};
static const Seg S164[] = {{0x00200000, 0, 2, W164_0}};
static const Op I164[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E164[] = {{OP_R, 2, 0x80007FFF}, {0}};

static const uint32_t W165_0[] = {0xE6602F51, 0xEF000009};
static const Seg S165[] = {{0x00200000, 0, 2, W165_0}};
static const Op I165[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E165[] = {{OP_R, 2, 0x100FE02}, {0}};

static const uint32_t W166_0[] = {0xE6302F51, 0xEF000009};
static const Seg S166[] = {{0x00200000, 0, 2, W166_0}};
static const Op I166[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E166[] = {{OP_R, 2, 0x80807F01}, {0}};

static const uint32_t W167_0[] = {0xE6702F51, 0xEF000009};
static const Seg S167[] = {{0x00200000, 0, 2, W167_0}};
static const Op I167[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E167[] = {{OP_R, 2, 0x807F01}, {0}};

static const uint32_t W168_0[] = {0xE6102F71, 0xEF000009};
static const Seg S168[] = {{0x00200000, 0, 2, W168_0}};
static const Op I168[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E168[] = {{OP_R, 2, 0x7FFE0001}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W169_0[] = {0xE6502F71, 0xEF000009};
static const Seg S169[] = {{0x00200000, 0, 2, W169_0}};
static const Op I169[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E169[] = {{OP_R, 2, 0x7FFE0001}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W170_0[] = {0xE6202F71, 0xEF000009};
static const Seg S170[] = {{0x00200000, 0, 2, W170_0}};
static const Op I170[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E170[] = {{OP_R, 2, 0x7FFE0001}, {0}};

static const uint32_t W171_0[] = {0xE6602F71, 0xEF000009};
static const Seg S171[] = {{0x00200000, 0, 2, W171_0}};
static const Op I171[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E171[] = {{OP_R, 2, 0x7FFE0001}, {0}};

static const uint32_t W172_0[] = {0xE6302F71, 0xEF000009};
static const Seg S172[] = {{0x00200000, 0, 2, W172_0}};
static const Op I172[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E172[] = {{OP_R, 2, 0x3FFF0000}, {0}};

static const uint32_t W173_0[] = {0xE6702F71, 0xEF000009};
static const Seg S173[] = {{0x00200000, 0, 2, W173_0}};
static const Op I173[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E173[] = {{OP_R, 2, 0x3FFF0000}, {0}};

static const uint32_t W174_0[] = {0xE6102F71, 0xEF000009};
static const Seg S174[] = {{0x00200000, 0, 2, W174_0}};
static const Op I174[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E174[] = {{OP_R, 2, 0xFD02FD00}, {OP_C, 0xF0000, 0x0}, {0}};

static const uint32_t W175_0[] = {0xE6502F71, 0xEF000009};
static const Seg S175[] = {{0x00200000, 0, 2, W175_0}};
static const Op I175[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E175[] = {{OP_R, 2, 0xFD02FD00}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W176_0[] = {0xE6202F71, 0xEF000009};
static const Seg S176[] = {{0x00200000, 0, 2, W176_0}};
static const Op I176[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E176[] = {{OP_R, 2, 0xFD02FD00}, {0}};

static const uint32_t W177_0[] = {0xE6602F71, 0xEF000009};
static const Seg S177[] = {{0x00200000, 0, 2, W177_0}};
static const Op I177[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E177[] = {{OP_R, 2, 0xFD02FD00}, {0}};

static const uint32_t W178_0[] = {0xE6302F71, 0xEF000009};
static const Seg S178[] = {{0x00200000, 0, 2, W178_0}};
static const Op I178[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E178[] = {{OP_R, 2, 0xFE81FE80}, {0}};

static const uint32_t W179_0[] = {0xE6702F71, 0xEF000009};
static const Seg S179[] = {{0x00200000, 0, 2, W179_0}};
static const Op I179[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E179[] = {{OP_R, 2, 0x7E817E80}, {0}};

static const uint32_t W180_0[] = {0xE6102F71, 0xEF000009};
static const Seg S180[] = {{0x00200000, 0, 2, W180_0}};
static const Op I180[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E180[] = {{OP_R, 2, 0x1FEFF02}, {OP_C, 0xF0000, 0x0}, {0}};

static const uint32_t W181_0[] = {0xE6502F71, 0xEF000009};
static const Seg S181[] = {{0x00200000, 0, 2, W181_0}};
static const Op I181[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E181[] = {{OP_R, 2, 0x1FEFF02}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W182_0[] = {0xE6202F71, 0xEF000009};
static const Seg S182[] = {{0x00200000, 0, 2, W182_0}};
static const Op I182[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E182[] = {{OP_R, 2, 0x8000FF02}, {0}};

static const uint32_t W183_0[] = {0xE6602F71, 0xEF000009};
static const Seg S183[] = {{0x00200000, 0, 2, W183_0}};
static const Op I183[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E183[] = {{OP_R, 2, 0x1FE0000}, {0}};

static const uint32_t W184_0[] = {0xE6302F71, 0xEF000009};
static const Seg S184[] = {{0x00200000, 0, 2, W184_0}};
static const Op I184[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E184[] = {{OP_R, 2, 0x80FFFF81}, {0}};

static const uint32_t W185_0[] = {0xE6702F71, 0xEF000009};
static const Seg S185[] = {{0x00200000, 0, 2, W185_0}};
static const Op I185[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E185[] = {{OP_R, 2, 0xFFFF81}, {0}};

static const uint32_t W186_0[] = {0xE6102F91, 0xEF000009};
static const Seg S186[] = {{0x00200000, 0, 2, W186_0}};
static const Op I186[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E186[] = {{OP_R, 2, 0x7F000001}, {OP_C, 0xF0000, 0xD0000}, {0}};

static const uint32_t W187_0[] = {0xE6502F91, 0xEF000009};
static const Seg S187[] = {{0x00200000, 0, 2, W187_0}};
static const Op I187[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E187[] = {{OP_R, 2, 0x7F000001}, {OP_C, 0xF0000, 0x60000}, {0}};

static const uint32_t W188_0[] = {0xE6202F91, 0xEF000009};
static const Seg S188[] = {{0x00200000, 0, 2, W188_0}};
static const Op I188[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E188[] = {{OP_R, 2, 0x7F008001}, {0}};

static const uint32_t W189_0[] = {0xE6602F91, 0xEF000009};
static const Seg S189[] = {{0x00200000, 0, 2, W189_0}};
static const Op I189[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E189[] = {{OP_R, 2, 0x7FFFFF01}, {0}};

static const uint32_t W190_0[] = {0xE6302F91, 0xEF000009};
static const Seg S190[] = {{0x00200000, 0, 2, W190_0}};
static const Op I190[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E190[] = {{OP_R, 2, 0x3F008000}, {0}};

static const uint32_t W191_0[] = {0xE6702F91, 0xEF000009};
static const Seg S191[] = {{0x00200000, 0, 2, W191_0}};
static const Op I191[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E191[] = {{OP_R, 2, 0x3F808000}, {0}};

static const uint32_t W192_0[] = {0xE6102F91, 0xEF000009};
static const Seg S192[] = {{0x00200000, 0, 2, W192_0}};
static const Op I192[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E192[] = {{OP_R, 2, 0xFF00}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W193_0[] = {0xE6502F91, 0xEF000009};
static const Seg S193[] = {{0x00200000, 0, 2, W193_0}};
static const Op I193[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E193[] = {{OP_R, 2, 0xFF00}, {OP_C, 0xF0000, 0xD0000}, {0}};

static const uint32_t W194_0[] = {0xE6202F91, 0xEF000009};
static const Seg S194[] = {{0x00200000, 0, 2, W194_0}};
static const Op I194[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E194[] = {{OP_R, 2, 0xFF80}, {0}};

static const uint32_t W195_0[] = {0xE6602F91, 0xEF000009};
static const Seg S195[] = {{0x00200000, 0, 2, W195_0}};
static const Op I195[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E195[] = {{OP_R, 2, 0xFFFFFFFF}, {0}};

static const uint32_t W196_0[] = {0xE6302F91, 0xEF000009};
static const Seg S196[] = {{0x00200000, 0, 2, W196_0}};
static const Op I196[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E196[] = {{OP_R, 2, 0xFF80}, {0}};

static const uint32_t W197_0[] = {0xE6702F91, 0xEF000009};
static const Seg S197[] = {{0x00200000, 0, 2, W197_0}};
static const Op I197[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E197[] = {{OP_R, 2, 0x80807F80}, {0}};

static const uint32_t W198_0[] = {0xE6102F91, 0xEF000009};
static const Seg S198[] = {{0x00200000, 0, 2, W198_0}};
static const Op I198[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E198[] = {{OP_R, 2, 0xFF00FE00}, {OP_C, 0xF0000, 0x70000}, {0}};

static const uint32_t W199_0[] = {0xE6502F91, 0xEF000009};
static const Seg S199[] = {{0x00200000, 0, 2, W199_0}};
static const Op I199[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E199[] = {{OP_R, 2, 0xFF00FE00}, {OP_C, 0xF0000, 0x50000}, {0}};

static const uint32_t W200_0[] = {0xE6202F91, 0xEF000009};
static const Seg S200[] = {{0x00200000, 0, 2, W200_0}};
static const Op I200[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E200[] = {{OP_R, 2, 0xFF007F00}, {0}};

static const uint32_t W201_0[] = {0xE6602F91, 0xEF000009};
static const Seg S201[] = {{0x00200000, 0, 2, W201_0}};
static const Op I201[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E201[] = {{OP_R, 2, 0xFFFFFEFF}, {0}};

static const uint32_t W202_0[] = {0xE6302F91, 0xEF000009};
static const Seg S202[] = {{0x00200000, 0, 2, W202_0}};
static const Op I202[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E202[] = {{OP_R, 2, 0xFF007F00}, {0}};

static const uint32_t W203_0[] = {0xE6702F91, 0xEF000009};
static const Seg S203[] = {{0x00200000, 0, 2, W203_0}};
static const Op I203[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E203[] = {{OP_R, 2, 0x7F807F80}, {0}};

static const uint32_t W204_0[] = {0xE6102FF1, 0xEF000009};
static const Seg S204[] = {{0x00200000, 0, 2, W204_0}};
static const Op I204[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E204[] = {{OP_R, 2, 0x7FFE0001}, {OP_C, 0xF0000, 0xB0000}, {0}};

static const uint32_t W205_0[] = {0xE6502FF1, 0xEF000009};
static const Seg S205[] = {{0x00200000, 0, 2, W205_0}};
static const Op I205[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E205[] = {{OP_R, 2, 0x7FFE0001}, {OP_C, 0xF0000, 0xF0000}, {0}};

static const uint32_t W206_0[] = {0xE6202FF1, 0xEF000009};
static const Seg S206[] = {{0x00200000, 0, 2, W206_0}};
static const Op I206[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E206[] = {{OP_R, 2, 0x7FFE0001}, {0}};

static const uint32_t W207_0[] = {0xE6602FF1, 0xEF000009};
static const Seg S207[] = {{0x00200000, 0, 2, W207_0}};
static const Op I207[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E207[] = {{OP_R, 2, 0x7FFE0001}, {0}};

static const uint32_t W208_0[] = {0xE6302FF1, 0xEF000009};
static const Seg S208[] = {{0x00200000, 0, 2, W208_0}};
static const Op I208[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E208[] = {{OP_R, 2, 0x3FFF0000}, {0}};

static const uint32_t W209_0[] = {0xE6702FF1, 0xEF000009};
static const Seg S209[] = {{0x00200000, 0, 2, W209_0}};
static const Op I209[] = {{OP_R, 0, 0x7FFF8001}, {OP_R, 1, 0x18000}, {0}};
static const Op E209[] = {{OP_R, 2, 0x3F7F0000}, {0}};

static const uint32_t W210_0[] = {0xE6102FF1, 0xEF000009};
static const Seg S210[] = {{0x00200000, 0, 2, W210_0}};
static const Op I210[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E210[] = {{OP_R, 2, 0xFE02FD00}, {OP_C, 0xF0000, 0x50000}, {0}};

static const uint32_t W211_0[] = {0xE6502FF1, 0xEF000009};
static const Seg S211[] = {{0x00200000, 0, 2, W211_0}};
static const Op I211[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E211[] = {{OP_R, 2, 0xFE02FD00}, {OP_C, 0xF0000, 0xB0000}, {0}};

static const uint32_t W212_0[] = {0xE6202FF1, 0xEF000009};
static const Seg S212[] = {{0x00200000, 0, 2, W212_0}};
static const Op I212[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E212[] = {{OP_R, 2, 0xFE02FD00}, {0}};

static const uint32_t W213_0[] = {0xE6602FF1, 0xEF000009};
static const Seg S213[] = {{0x00200000, 0, 2, W213_0}};
static const Op I213[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E213[] = {{OP_R, 2, 0xFE00FD00}, {0}};

static const uint32_t W214_0[] = {0xE6302FF1, 0xEF000009};
static const Seg S214[] = {{0x00200000, 0, 2, W214_0}};
static const Op I214[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E214[] = {{OP_R, 2, 0xFF01FE00}, {0}};

static const uint32_t W215_0[] = {0xE6702FF1, 0xEF000009};
static const Seg S215[] = {{0x00200000, 0, 2, W215_0}};
static const Op I215[] = {{OP_R, 0, 0xFF01FE80}, {OP_R, 1, 0x1FF0180}, {0}};
static const Op E215[] = {{OP_R, 2, 0x7F817E00}, {0}};

static const uint32_t W216_0[] = {0xE6102FF1, 0xEF000009};
static const Seg S216[] = {{0x00200000, 0, 2, W216_0}};
static const Op I216[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E216[] = {{OP_R, 2, 0x1FE0002}, {OP_C, 0xF0000, 0x30000}, {0}};

static const uint32_t W217_0[] = {0xE6502FF1, 0xEF000009};
static const Seg S217[] = {{0x00200000, 0, 2, W217_0}};
static const Op I217[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E217[] = {{OP_R, 2, 0x1FE0002}, {OP_C, 0xF0000, 0xE0000}, {0}};

static const uint32_t W218_0[] = {0xE6202FF1, 0xEF000009};
static const Seg S218[] = {{0x00200000, 0, 2, W218_0}};
static const Op I218[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E218[] = {{OP_R, 2, 0x80FE0002}, {0}};

static const uint32_t W219_0[] = {0xE6602FF1, 0xEF000009};
static const Seg S219[] = {{0x00200000, 0, 2, W219_0}};
static const Op I219[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E219[] = {{OP_R, 2, 0x1FE0000}, {0}};

static const uint32_t W220_0[] = {0xE6302FF1, 0xEF000009};
static const Seg S220[] = {{0x00200000, 0, 2, W220_0}};
static const Op I220[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E220[] = {{OP_R, 2, 0x80FF0001}, {0}};

static const uint32_t W221_0[] = {0xE6702FF1, 0xEF000009};
static const Seg S221[] = {{0x00200000, 0, 2, W221_0}};
static const Op I221[] = {{OP_R, 0, 0x80FF7F01}, {OP_R, 1, 0x7F017FFF}, {0}};
static const Op E221[] = {{OP_R, 2, 0x7F0081}, {0}};

static const uint32_t W222_0[] = {0xE6503F91, 0xE6842FB5, 0xEF000009};
static const Seg S222[] = {{0x00200000, 0, 3, W222_0}};
static const Op I222[] = {{OP_R, 0, 0xFFFF0101}, {OP_R, 1, 0x1010101}, {OP_R, 4, 0xAAAAAAAA}, {OP_R, 5, 0x55555555}, {0}};
static const Op E222[] = {{OP_R, 2, 0xAAAA5555}, {OP_C, 0xF0000, 0xC0000}, {0}};

static const uint32_t W223_0[] = {0xE782F110, 0xE7834110, 0xEF000009};
static const Seg S223[] = {{0x00200000, 0, 3, W223_0}};
static const Op I223[] = {{OP_R, 0, 0x10203040}, {OP_R, 1, 0x40302010}, {OP_R, 4, 0x3E8}, {0}};
static const Op E223[] = {{OP_R, 2, 0x80}, {OP_R, 3, 0x468}, {0}};

static const uint32_t W224_0[] = {0xE6802411, 0xEF000009};
static const Seg S224[] = {{0x00200000, 0, 2, W224_0}};
static const Op I224[] = {{OP_R, 0, 0x1111AAAA}, {OP_R, 1, 0xBBCC22}, {0}};
static const Op E224[] = {{OP_R, 2, 0xBBCCAAAA}, {0}};

static const uint32_t W225_0[] = {0xE6802451, 0xEF000009};
static const Seg S225[] = {{0x00200000, 0, 2, W225_0}};
static const Op I225[] = {{OP_R, 0, 0x1111AAAA}, {OP_R, 1, 0x8BBCC22D}, {0}};
static const Op E225[] = {{OP_R, 2, 0x1111BCC2}, {0}};

static const uint32_t W226_0[] = {0xE6AF2070, 0xEF000009};
static const Seg S226[] = {{0x00200000, 0, 2, W226_0}};
static const Op I226[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E226[] = {{OP_R, 2, 0xFFFFFFF3}, {0}};

static const uint32_t W227_0[] = {0xE6EF2070, 0xEF000009};
static const Seg S227[] = {{0x00200000, 0, 2, W227_0}};
static const Op I227[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E227[] = {{OP_R, 2, 0xF3}, {0}};

static const uint32_t W228_0[] = {0xE6BF2070, 0xEF000009};
static const Seg S228[] = {{0x00200000, 0, 2, W228_0}};
static const Op I228[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E228[] = {{OP_R, 2, 0xFFFFF2F3}, {0}};

static const uint32_t W229_0[] = {0xE6FF2070, 0xEF000009};
static const Seg S229[] = {{0x00200000, 0, 2, W229_0}};
static const Op I229[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E229[] = {{OP_R, 2, 0xF2F3}, {0}};

static const uint32_t W230_0[] = {0xE68F2070, 0xEF000009};
static const Seg S230[] = {{0x00200000, 0, 2, W230_0}};
static const Op I230[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E230[] = {{OP_R, 2, 0xFF81FFF3}, {0}};

static const uint32_t W231_0[] = {0xE6CF2070, 0xEF000009};
static const Seg S231[] = {{0x00200000, 0, 2, W231_0}};
static const Op I231[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E231[] = {{OP_R, 2, 0x8100F3}, {0}};

static const uint32_t W232_0[] = {0xE6AF2470, 0xEF000009};
static const Seg S232[] = {{0x00200000, 0, 2, W232_0}};
static const Op I232[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E232[] = {{OP_R, 2, 0xFFFFFFF2}, {0}};

static const uint32_t W233_0[] = {0xE6EF2470, 0xEF000009};
static const Seg S233[] = {{0x00200000, 0, 2, W233_0}};
static const Op I233[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E233[] = {{OP_R, 2, 0xF2}, {0}};

static const uint32_t W234_0[] = {0xE6BF2470, 0xEF000009};
static const Seg S234[] = {{0x00200000, 0, 2, W234_0}};
static const Op I234[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E234[] = {{OP_R, 2, 0xFFFF81F2}, {0}};

static const uint32_t W235_0[] = {0xE6FF2470, 0xEF000009};
static const Seg S235[] = {{0x00200000, 0, 2, W235_0}};
static const Op I235[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E235[] = {{OP_R, 2, 0x81F2}, {0}};

static const uint32_t W236_0[] = {0xE68F2470, 0xEF000009};
static const Seg S236[] = {{0x00200000, 0, 2, W236_0}};
static const Op I236[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E236[] = {{OP_R, 2, 0xFF80FFF2}, {0}};

static const uint32_t W237_0[] = {0xE6CF2470, 0xEF000009};
static const Seg S237[] = {{0x00200000, 0, 2, W237_0}};
static const Op I237[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E237[] = {{OP_R, 2, 0x8000F2}, {0}};

static const uint32_t W238_0[] = {0xE6AF2870, 0xEF000009};
static const Seg S238[] = {{0x00200000, 0, 2, W238_0}};
static const Op I238[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E238[] = {{OP_R, 2, 0xFFFFFF81}, {0}};

static const uint32_t W239_0[] = {0xE6EF2870, 0xEF000009};
static const Seg S239[] = {{0x00200000, 0, 2, W239_0}};
static const Op I239[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E239[] = {{OP_R, 2, 0x81}, {0}};

static const uint32_t W240_0[] = {0xE6BF2870, 0xEF000009};
static const Seg S240[] = {{0x00200000, 0, 2, W240_0}};
static const Op I240[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E240[] = {{OP_R, 2, 0xFFFF8081}, {0}};

static const uint32_t W241_0[] = {0xE6FF2870, 0xEF000009};
static const Seg S241[] = {{0x00200000, 0, 2, W241_0}};
static const Op I241[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E241[] = {{OP_R, 2, 0x8081}, {0}};

static const uint32_t W242_0[] = {0xE68F2870, 0xEF000009};
static const Seg S242[] = {{0x00200000, 0, 2, W242_0}};
static const Op I242[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E242[] = {{OP_R, 2, 0xFFF3FF81}, {0}};

static const uint32_t W243_0[] = {0xE6CF2870, 0xEF000009};
static const Seg S243[] = {{0x00200000, 0, 2, W243_0}};
static const Op I243[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E243[] = {{OP_R, 2, 0xF30081}, {0}};

static const uint32_t W244_0[] = {0xE6AF2C70, 0xEF000009};
static const Seg S244[] = {{0x00200000, 0, 2, W244_0}};
static const Op I244[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E244[] = {{OP_R, 2, 0xFFFFFF80}, {0}};

static const uint32_t W245_0[] = {0xE6EF2C70, 0xEF000009};
static const Seg S245[] = {{0x00200000, 0, 2, W245_0}};
static const Op I245[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E245[] = {{OP_R, 2, 0x80}, {0}};

static const uint32_t W246_0[] = {0xE6BF2C70, 0xEF000009};
static const Seg S246[] = {{0x00200000, 0, 2, W246_0}};
static const Op I246[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E246[] = {{OP_R, 2, 0xFFFFF380}, {0}};

static const uint32_t W247_0[] = {0xE6FF2C70, 0xEF000009};
static const Seg S247[] = {{0x00200000, 0, 2, W247_0}};
static const Op I247[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E247[] = {{OP_R, 2, 0xF380}, {0}};

static const uint32_t W248_0[] = {0xE68F2C70, 0xEF000009};
static const Seg S248[] = {{0x00200000, 0, 2, W248_0}};
static const Op I248[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E248[] = {{OP_R, 2, 0xFFF2FF80}, {0}};

static const uint32_t W249_0[] = {0xE6CF2C70, 0xEF000009};
static const Seg S249[] = {{0x00200000, 0, 2, W249_0}};
static const Op I249[] = {{OP_R, 0, 0x8081F2F3}, {0}};
static const Op E249[] = {{OP_R, 2, 0xF20080}, {0}};

static const uint32_t W250_0[] = {0xE6A12070, 0xEF000009};
static const Seg S250[] = {{0x00200000, 0, 2, W250_0}};
static const Op I250[] = {{OP_R, 0, 0x80}, {OP_R, 1, 0x3E8}, {0}};
static const Op E250[] = {{OP_R, 2, 0x368}, {0}};

static const uint32_t W251_0[] = {0xE6F12070, 0xEF000009};
static const Seg S251[] = {{0x00200000, 0, 2, W251_0}};
static const Op I251[] = {{OP_R, 0, 0x18001}, {OP_R, 1, 0x10000}, {0}};
static const Op E251[] = {{OP_R, 2, 0x18001}, {0}};

static const uint32_t W252_0[] = {0xE6812070, 0xEF000009};
static const Seg S252[] = {{0x00200000, 0, 2, W252_0}};
static const Op I252[] = {{OP_R, 0, 0xFF0080}, {OP_R, 1, 0x10002}, {0}};
static const Op E252[] = {{OP_R, 2, 0xFF82}, {0}};

static const uint32_t W253_0[] = {0xE6C12070, 0xEF000009};
static const Seg S253[] = {{0x00200000, 0, 2, W253_0}};
static const Op I253[] = {{OP_R, 0, 0xFF0080}, {OP_R, 1, 0x10002}, {0}};
static const Op E253[] = {{OP_R, 2, 0x1000082}, {0}};

static const uint32_t W254_0[] = {0xE6BF2F30, 0xE6BF3FB0, 0xE6FF4FB0, 0xEF000009};
static const Seg S254[] = {{0x00200000, 0, 4, W254_0}};
static const Op I254[] = {{OP_R, 0, 0x12348796}, {0}};
static const Op E254[] = {{OP_R, 2, 0x96873412}, {OP_R, 3, 0x34129687}, {OP_R, 4, 0xFFFF9687}, {0}};

static const uint32_t W255_0[] = {0xE16F2F10, 0xE16F3F11, 0xE16F4F15, 0xEF000009};
static const Seg S255[] = {{0x00200000, 0, 4, W255_0}};
static const Op I255[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x1}, {OP_R, 5, 0x10000}, {0}};
static const Op E255[] = {{OP_R, 2, 0x20}, {OP_R, 3, 0x1F}, {OP_R, 4, 0xF}, {0}};

static const uint32_t W256_0[] = {0xE5901000, 0xE5801008, 0xE5B02004, 0xE5802008, 0xE4903004, 0xEF000009};
static const Seg S256[] = {{0x00200000, 0, 6, W256_0}};
static const Op I256[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0xAABBCCDD}, {OP_M, 0x4, 0x11223344}, {0}};
static const Op E256[] = {{OP_R, 0, 0x300008}, {OP_R, 1, 0xAABBCCDD}, {OP_R, 2, 0x11223344}, {OP_R, 3, 0x11223344}, {OP_M, 0x8, 0xAABBCCDD}, {OP_M, 0xC, 0x11223344}, {0}};

static const uint32_t W257_0[] = {0xE5901001, 0xE5902003, 0xE1D030B1, 0xEF000009};
static const Seg S257[] = {{0x00200000, 0, 4, W257_0}};
static const Op I257[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x44332211}, {OP_M, 0x4, 0x88776655}, {0}};
static const Op E257[] = {{OP_R, 1, 0x55443322}, {OP_R, 2, 0x77665544}, {OP_R, 3, 0x3322}, {0}};

static const uint32_t W258_0[] = {0xE5801001, 0xEF000009};
static const Seg S258[] = {{0x00200000, 0, 2, W258_0}};
static const Op I258[] = {{OP_R, 0, 0x300000}, {OP_R, 1, 0xAABBCCDD}, {OP_M, 0x0, 0x0}, {OP_M, 0x4, 0x0}, {0}};
static const Op E258[] = {{OP_M, 0x0, 0xBBCCDD00}, {OP_M, 0x4, 0xAA}, {0}};

static const uint32_t W259_0[] = {0xE5D01001, 0xE1D020D2, 0xE1D030B4, 0xE1D040F6, 0xE5C01008, 0xE1C030BA, 0xEF000009};
static const Seg S259[] = {{0x00200000, 0, 7, W259_0}};
static const Op I259[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x80FF7F00}, {OP_M, 0x4, 0x8000ABCD}, {0}};
static const Op E259[] = {{OP_R, 1, 0x7F}, {OP_R, 2, 0xFFFFFFFF}, {OP_R, 3, 0xABCD}, {OP_R, 4, 0xFFFF8000}, {OP_M, 0x8, 0xABCD007F}, {0}};

static const uint32_t W260_0[] = {0xE1C020D0, 0xE1C020F8, 0xE1E040D8, 0xEF000009};
static const Seg S260[] = {{0x00200000, 0, 4, W260_0}};
static const Op I260[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x11111111}, {OP_M, 0x4, 0x22222222}, {0}};
static const Op E260[] = {{OP_R, 0, 0x300008}, {OP_R, 2, 0x11111111}, {OP_R, 3, 0x22222222}, {OP_R, 4, 0x11111111}, {OP_R, 5, 0x22222222}, {OP_M, 0x8, 0x11111111}, {OP_M, 0xC, 0x22222222}, {0}};

static const uint32_t W261_0[] = {0xE8A0000E, 0xE3A01000, 0xE3A02000, 0xE3A03000, 0xE1A00004, 0xE8B000E0, 0xEF000009};
static const Seg S261[] = {{0x00200000, 0, 7, W261_0}};
static const Op I261[] = {{OP_R, 0, 0x300020}, {OP_R, 1, 0x111}, {OP_R, 2, 0x222}, {OP_R, 3, 0x333}, {OP_R, 4, 0x300020}, {0}};
static const Op E261[] = {{OP_R, 0, 0x30002C}, {OP_R, 5, 0x111}, {OP_R, 6, 0x222}, {OP_R, 7, 0x333}, {OP_M, 0x20, 0x111}, {OP_M, 0x24, 0x222}, {OP_M, 0x28, 0x333}, {0}};

static const uint32_t W262_0[] = {0xE9A0000E, 0xE3A01000, 0xE3A02000, 0xE3A03000, 0xE1A00004, 0xE9B000E0, 0xEF000009};
static const Seg S262[] = {{0x00200000, 0, 7, W262_0}};
static const Op I262[] = {{OP_R, 0, 0x300020}, {OP_R, 1, 0x111}, {OP_R, 2, 0x222}, {OP_R, 3, 0x333}, {OP_R, 4, 0x300020}, {0}};
static const Op E262[] = {{OP_R, 0, 0x30002C}, {OP_R, 5, 0x111}, {OP_R, 6, 0x222}, {OP_R, 7, 0x333}, {OP_M, 0x24, 0x111}, {OP_M, 0x28, 0x222}, {OP_M, 0x2C, 0x333}, {0}};

static const uint32_t W263_0[] = {0xE820000E, 0xE3A01000, 0xE3A02000, 0xE3A03000, 0xE1A00004, 0xE83000E0, 0xEF000009};
static const Seg S263[] = {{0x00200000, 0, 7, W263_0}};
static const Op I263[] = {{OP_R, 0, 0x300020}, {OP_R, 1, 0x111}, {OP_R, 2, 0x222}, {OP_R, 3, 0x333}, {OP_R, 4, 0x300020}, {0}};
static const Op E263[] = {{OP_R, 0, 0x300014}, {OP_R, 5, 0x111}, {OP_R, 6, 0x222}, {OP_R, 7, 0x333}, {OP_M, 0x18, 0x111}, {OP_M, 0x1C, 0x222}, {OP_M, 0x20, 0x333}, {0}};

static const uint32_t W264_0[] = {0xE920000E, 0xE3A01000, 0xE3A02000, 0xE3A03000, 0xE1A00004, 0xE93000E0, 0xEF000009};
static const Seg S264[] = {{0x00200000, 0, 7, W264_0}};
static const Op I264[] = {{OP_R, 0, 0x300020}, {OP_R, 1, 0x111}, {OP_R, 2, 0x222}, {OP_R, 3, 0x333}, {OP_R, 4, 0x300020}, {0}};
static const Op E264[] = {{OP_R, 0, 0x300014}, {OP_R, 5, 0x111}, {OP_R, 6, 0x222}, {OP_R, 7, 0x333}, {OP_M, 0x14, 0x111}, {OP_M, 0x18, 0x222}, {OP_M, 0x1C, 0x333}, {0}};

static const uint32_t W265_0[] = {0xE92D4003, 0xE3A00000, 0xE3A01000, 0xE8BD001C, 0xEF000009};
static const Seg S265[] = {{0x00200000, 0, 5, W265_0}};
static const Op I265[] = {{OP_R, 0, 0xA0}, {OP_R, 1, 0xB0}, {OP_R, 14, 0xC0}, {0}};
static const Op E265[] = {{OP_R, 2, 0xA0}, {OP_R, 3, 0xB0}, {OP_R, 4, 0xC0}, {0}};

static const uint32_t W266_0[] = {0xE1002091, 0xE1403094, 0xEF000009};
static const Seg S266[] = {{0x00200000, 0, 3, W266_0}};
static const Op I266[] = {{OP_R, 0, 0x300000}, {OP_R, 1, 0x11223344}, {OP_R, 4, 0xAB}, {OP_M, 0x0, 0xDDCCBBAA}, {0}};
static const Op E266[] = {{OP_R, 2, 0xDDCCBBAA}, {OP_R, 3, 0x44}, {OP_M, 0x0, 0x112233AB}, {0}};

static const uint32_t W267_0[] = {0xE1901F9F, 0xE2811001, 0xE1802F91, 0xE1803F91, 0xEF000009};
static const Seg S267[] = {{0x00200000, 0, 5, W267_0}};
static const Op I267[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x29}, {0}};
static const Op E267[] = {{OP_R, 1, 0x2A}, {OP_R, 2, 0x0}, {OP_R, 3, 0x1}, {OP_M, 0x0, 0x2A}, {0}};

static const uint32_t W268_0[] = {0xE1901F9F, 0xF57FF01F, 0xE1802F91, 0xEF000009};
static const Seg S268[] = {{0x00200000, 0, 4, W268_0}};
static const Op I268[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x5}, {0}};
static const Op E268[] = {{OP_R, 2, 0x1}, {0}};

static const uint32_t W269_0[] = {0xE1D01F9F, 0xE1C02F91, 0xE1F83F9F, 0xE1E84F93, 0xE1B96F9F, 0xE1A95F96, 0xEF000009};
static const Seg S269[] = {{0x00200000, 0, 7, W269_0}};
static const Op I269[] = {{OP_R, 0, 0x300000}, {OP_R, 8, 0x300004}, {OP_R, 9, 0x300008}, {OP_M, 0x0, 0x7F}, {OP_M, 0x4, 0x1234}, {OP_M, 0x8, 0xAAAA}, {OP_M, 0xC, 0xBBBB}, {0}};
static const Op E269[] = {{OP_R, 1, 0x7F}, {OP_R, 2, 0x0}, {OP_R, 3, 0x1234}, {OP_R, 4, 0x0}, {OP_R, 5, 0x0}, {OP_R, 6, 0xAAAA}, {OP_R, 7, 0xBBBB}, {0}};

static const uint32_t W270_0[] = {0xE59F0000, 0xEA000000, 0xCAFEBABE, 0xE320F000, 0xEF000009};
static const Seg S270[] = {{0x00200000, 0, 5, W270_0}};
static const Op I270[] = {{0}};
static const Op E270[] = {{OP_R, 0, 0xCAFEBABE}, {0}};

static const uint32_t W271_0[] = {0xE8908002, 0xE3A02063, 0xEA000001, 0xE320F000, 0xE3A02005, 0xE320F000, 0xEF000009};
static const Seg S271[] = {{0x00200000, 0, 7, W271_0}};
static const Op I271[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x7}, {OP_M, 0x4, 0x200010}, {0}};
static const Op E271[] = {{OP_R, 1, 0x7}, {OP_R, 2, 0x5}, {0}};

static const uint32_t W272_0[] = {0xEB000001, 0xE3A02002, 0xEA000001, 0xE3A01001, 0xE12FFF1E, 0xE320F000, 0xEF000009};
static const Seg S272[] = {{0x00200000, 0, 7, W272_0}};
static const Op I272[] = {{0}};
static const Op E272[] = {{OP_R, 1, 0x1}, {OP_R, 2, 0x2}, {OP_R, 14, 0x200004}, {0}};

static const uint32_t W273_0[] = {0xE28F0008, 0xE12FFF30, 0xE3A02002, 0xEA000001, 0xE3A01001, 0xE12FFF1E, 0xE320F000, 0xEF000009};
static const Seg S273[] = {{0x00200000, 0, 8, W273_0}};
static const Op I273[] = {{0}};
static const Op E273[] = {{OP_R, 1, 0x1}, {OP_R, 2, 0x2}, {0}};

static const uint32_t W274_0[] = {0xE1500001, 0x1A000000, 0xE3A02001, 0xE3A03002, 0xEF000009};
static const Seg S274[] = {{0x00200000, 0, 5, W274_0}};
static const Op I274[] = {{OP_R, 0, 0x5}, {OP_R, 1, 0x5}, {0}};
static const Op E274[] = {{OP_R, 2, 0x1}, {OP_R, 3, 0x2}, {0}};

static const uint32_t W275_0[] = {0xE3A01000, 0xE0811000, 0xE2500001, 0x1AFFFFFC, 0xEF000009};
static const Seg S275[] = {{0x00200000, 0, 5, W275_0}};
static const Op I275[] = {{OP_R, 0, 0x64}, {0}};
static const Op E275[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x13BA}, {0}};

static const uint32_t W276_0[] = {0xEE1D0F70, 0xF57FF05F, 0xF57FF04F, 0xF57FF06F, 0xE3A01007, 0xEF000009};
static const Seg S276[] = {{0x00200000, 0, 6, W276_0}};
static const Op I276[] = {{0}};
static const Op E276[] = {{OP_T, 0, 0}, {OP_R, 1, 0x7}, {0}};

static const uint32_t W277_0[] = {0xE59F000C, 0xE12FFF30, 0xE3A02004, 0xEF000009, 0xEF000009, 0x200101};
static const uint16_t W277_1[] = {0x210B, 0x1C49, 0x4770};
static const Seg S277[] = {{0x00200000, 0, 6, W277_0}, {0x00200100, 1, 3, W277_1}};
static const Op I277[] = {{0}};
static const Op E277[] = {{OP_R, 1, 0xC}, {OP_R, 2, 0x4}, {0}};

static const uint16_t W278_0[] = {0x20C8, 0x1801, 0x2200, 0x1E52, 0x2990, 0xD000, 0x2301, 0x2404, 0xDF09};
static const Seg S278[] = {{0x00200000, 1, 9, W278_0}};
static const Op I278[] = {{0}};
static const Op E278[] = {{OP_R, 0, 0xC8}, {OP_R, 1, 0x190}, {OP_R, 2, 0xFFFFFFFF}, {OP_R, 3, 0x1}, {OP_R, 4, 0x4}, {0}};

static const uint16_t W279_0[] = {0x2001, 0x7C1, 0xFCA, 0x17CB, 0x2424, 0x41E1, 0x2500, 0x426D, 0xDF09};
static const Seg S279[] = {{0x00200000, 1, 9, W279_0}};
static const Op I279[] = {{0}};
static const Op E279[] = {{OP_R, 1, 0x8000000}, {OP_R, 2, 0x1}, {OP_R, 3, 0xFFFFFFFF}, {OP_R, 5, 0x0}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint16_t W280_0[] = {0x20F0, 0x213C, 0x4602, 0x400A, 0x4603, 0x404B, 0x4604, 0x430C, 0x4605, 0x438D, 0x43CE, 0x4607, 0x434F, 0xDF09};
static const Seg S280[] = {{0x00200000, 1, 14, W280_0}};
static const Op I280[] = {{0}};
static const Op E280[] = {{OP_R, 2, 0x30}, {OP_R, 3, 0xCC}, {OP_R, 4, 0xFC}, {OP_R, 5, 0xC0}, {OP_R, 6, 0xFFFFFFC3}, {OP_R, 7, 0x3840}, {0}};

static const uint16_t W281_0[] = {0x2000, 0x43C0, 0x2101, 0x1842, 0x2305, 0x2406, 0x4163, 0x250A, 0x2603, 0x41B5, 0xDF09};
static const Seg S281[] = {{0x00200000, 1, 11, W281_0}};
static const Op I281[] = {{0}};
static const Op E281[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0xC}, {OP_R, 5, 0x6}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint16_t W282_0[] = {0x2005, 0x4680, 0x44C0, 0x4641, 0x466A, 0x4468, 0x4588, 0xDF09};
static const Seg S282[] = {{0x00200000, 1, 8, W282_0}};
static const Op I282[] = {{0}};
static const Op E282[] = {{OP_R, 0, 0x10000005}, {OP_R, 1, 0xA}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint16_t W283_0[] = {0x6801, 0x6842, 0x6081, 0x2301, 0x5CC4, 0x7304, 0x8885, 0x81C5, 0x2600, 0x5786, 0x2704, 0x5FC7, 0xDF09};
static const Seg S283[] = {{0x00200000, 1, 13, W283_0}};
static const Op I283[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x800000FF}, {OP_M, 0x4, 0x1234F5A5}, {0}};
static const Op E283[] = {{OP_R, 1, 0x800000FF}, {OP_R, 2, 0x1234F5A5}, {OP_R, 4, 0x0}, {OP_R, 5, 0xF5A5}, {OP_R, 6, 0xFFFFFFFF}, {OP_R, 7, 0xFFFFF5A5}, {OP_M, 0x8, 0x800000FF}, {OP_M, 0xC, 0xF5A50000}, {0}};

static const uint16_t W284_0[] = {0x4802, 0xA902, 0xB084, 0xB002, 0x9B00, 0xDF09, 0x5A5A, 0x5A5A};
static const Seg S284[] = {{0x00200000, 1, 8, W284_0}};
static const Op I284[] = {{0}};
static const Op E284[] = {{OP_R, 0, 0x5A5A5A5A}, {OP_R, 1, 0x10000008}, {OP_R, 3, 0x0}, {OP_R, 13, 0xFFFFFF8}, {0}};

static const uint16_t W285_0[] = {0x2101, 0x4801, 0x2202, 0xDF09, 0x5A5A, 0x5A5A};
static const Seg S285[] = {{0x00200000, 1, 6, W285_0}};
static const Op I285[] = {{0}};
static const Op E285[] = {{OP_R, 0, 0x5A5A5A5A}, {OP_R, 1, 0x1}, {OP_R, 2, 0x2}, {0}};

static const uint16_t W286_0[] = {0x2001, 0x2102, 0xB403, 0x2000, 0x2100, 0xBC0C, 0x4C01, 0xC40C, 0xCC60, 0xDF09, 0x0, 0x30};
static const Seg S286[] = {{0x00200000, 1, 12, W286_0}};
static const Op I286[] = {{OP_M, 0x8, 0x77}, {OP_M, 0xC, 0x88}, {0}};
static const Op E286[] = {{OP_R, 2, 0x1}, {OP_R, 3, 0x2}, {OP_R, 4, 0x300010}, {OP_R, 5, 0x77}, {OP_R, 6, 0x88}, {OP_M, 0x0, 0x1}, {OP_M, 0x4, 0x2}, {0}};

static const uint32_t W287_0[] = {0xE3A01000, 0xE08F3110, 0xEF000009};
static const Seg S287[] = {{0x00200000, 0, 3, W287_0}};
static const Op I287[] = {{OP_R, 0, 0x1}, {0}};
static const Op E287[] = {{OP_R, 3, 0x200011}, {0}};

static const uint32_t W288_0[] = {0xE8908002, 0xEF000009, 0xEF000009};
static const uint16_t W288_1[] = {0x2209, 0xDF09};
static const Seg S288[] = {{0x00200000, 0, 3, W288_0}, {0x00200100, 1, 2, W288_1}};
static const Op I288[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x7}, {OP_M, 0x4, 0x200101}, {0}};
static const Op E288[] = {{OP_R, 1, 0x7}, {OP_R, 2, 0x9}, {0}};

static const uint16_t W289_0[] = {0xF001, 0xFFFE, 0x2203, 0xDF09, 0xDF09};
static const uint16_t W289_1[] = {0x2107, 0x4770};
static const Seg S289[] = {{0x00200000, 1, 5, W289_0}, {0x00202000, 1, 2, W289_1}};
static const Op I289[] = {{0}};
static const Op E289[] = {{OP_R, 1, 0x7}, {OP_R, 2, 0x3}, {0}};

static const uint16_t W290_0[] = {0xF7FE, 0xF87E, 0x2204, 0xDF09, 0xDF09};
static const uint16_t W290_1[] = {0x2108, 0x4770};
static const Seg S290[] = {{0x00202000, 1, 5, W290_0}, {0x00200100, 1, 2, W290_1}};
static const Op I290[] = {{0}};
static const Op E290[] = {{OP_R, 1, 0x8}, {OP_R, 2, 0x4}, {0}};

static const uint16_t W291_0[] = {0x2000, 0xD000, 0x2101, 0xF000, 0xF802, 0x2303, 0xE001, 0x2202, 0x4770, 0xBF00, 0xDF09};
static const Seg S291[] = {{0x00200000, 1, 11, W291_0}};
static const Op I291[] = {{0}};
static const Op E291[] = {{OP_R, 0, 0x0}, {OP_R, 2, 0x2}, {OP_R, 3, 0x3}, {0}};

static const uint16_t W292_0[] = {0x2080, 0xB241, 0xB2C2, 0xB203, 0xB284, 0xBA05, 0xBA46, 0xBAC7, 0xDF09};
static const Seg S292[] = {{0x00200000, 1, 9, W292_0}};
static const Op I292[] = {{0}};
static const Op E292[] = {{OP_R, 1, 0xFFFFFF80}, {OP_R, 2, 0x80}, {OP_R, 3, 0x80}, {OP_R, 4, 0x80}, {OP_R, 5, 0x80000000}, {OP_R, 6, 0x8000}, {OP_R, 7, 0xFFFF8000}, {0}};

static const uint32_t W293_0[] = {0xEE301A20, 0xEE701A60, 0xEE202A20, 0xEEC02A20, 0xEEB13AC0, 0xEEF03AC4, 0xEEF14A40, 0xEF000009};
static const Seg S293[] = {{0x00200000, 0, 8, W293_0}};
static const Op I293[] = {{OP_S, 0, 0x41100000}, {OP_S, 1, 0x40000000}, {OP_S, 8, 0xC0600000}, {0}};
static const Op E293[] = {{OP_S, 2, 0x41300000}, {OP_S, 3, 0x40E00000}, {OP_S, 4, 0x41900000}, {OP_S, 5, 0x40900000}, {OP_S, 6, 0x40400000}, {OP_S, 7, 0x40600000}, {OP_S, 9, 0xC1100000}, {0}};

static const uint32_t W294_0[] = {0xEE001A20, 0xEE402A60, 0xEE104A60, 0xEE505A20, 0xEE207A60, 0xEF000009};
static const Seg S294[] = {{0x00200000, 0, 6, W294_0}};
static const Op I294[] = {{OP_S, 0, 0x40400000}, {OP_S, 1, 0x40800000}, {OP_S, 2, 0x41200000}, {OP_S, 5, 0x41200000}, {OP_S, 8, 0x41200000}, {OP_S, 11, 0x41200000}, {0}};
static const Op E294[] = {{OP_S, 2, 0x41B00000}, {OP_S, 5, 0xC0000000}, {OP_S, 8, 0xC1B00000}, {OP_S, 11, 0x40000000}, {OP_S, 14, 0xC1400000}, {0}};

static const uint32_t W295_0[] = {0xEE302B01, 0xEE203B01, 0xEE804B01, 0xEEB15BC0, 0xEEB76BC1, 0xEEB77AC6, 0xEF000009};
static const Seg S295[] = {{0x00200000, 0, 7, W295_0}};
static const Op I295[] = {{OP_S, 0, 0x0}, {OP_S, 1, 0x40000000}, {OP_S, 2, 0x0}, {OP_S, 3, 0x3FE00000}, {0}};
static const Op E295[] = {{OP_S, 4, 0x0}, {OP_S, 5, 0x40040000}, {OP_S, 6, 0x0}, {OP_S, 7, 0x3FF00000}, {OP_S, 8, 0x0}, {OP_S, 9, 0x40100000}, {OP_S, 10, 0x667F3BCD}, {OP_S, 11, 0x3FF6A09E}, {OP_S, 12, 0x3F000000}, {OP_S, 14, 0x0}, {OP_S, 15, 0x3FE00000}, {0}};

static const uint32_t W296_0[] = {0xEEB70A00, 0xEEF80A04, 0xEEB61B00, 0xEF000009};
static const Seg S296[] = {{0x00200000, 0, 4, W296_0}};
static const Op I296[] = {{0}};
static const Op E296[] = {{OP_S, 0, 0x3F800000}, {OP_S, 1, 0xC0200000}, {OP_S, 2, 0x0}, {OP_S, 3, 0x3FE00000}, {0}};

static const uint32_t W297_0[] = {0xEE000A10, 0xEE101A10, 0xEC432A11, 0xEC554A11, 0xEE046B10, 0xEE247B10, 0xEE348B10, 0xEF000009};
static const Seg S297[] = {{0x00200000, 0, 8, W297_0}};
static const Op I297[] = {{OP_R, 0, 0xDEADBEEF}, {OP_R, 2, 0x1}, {OP_R, 3, 0x2}, {OP_R, 6, 0xAAAA}, {OP_R, 7, 0xBBBB}, {0}};
static const Op E297[] = {{OP_R, 1, 0xDEADBEEF}, {OP_R, 4, 0x1}, {OP_R, 5, 0x2}, {OP_R, 8, 0xBBBB}, {OP_S, 0, 0xDEADBEEF}, {OP_S, 2, 0x1}, {OP_S, 3, 0x2}, {OP_S, 8, 0xAAAA}, {OP_S, 9, 0xBBBB}, {0}};

static const uint32_t W298_0[] = {0xEEB40A60, 0xEEF1FA10, 0xEF000009};
static const Seg S298[] = {{0x00200000, 0, 3, W298_0}};
static const Op I298[] = {{OP_S, 0, 0x3F800000}, {OP_S, 1, 0x40000000}, {0}};
static const Op E298[] = {{OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W299_0[] = {0xEEB40A60, 0xEEF1FA10, 0xEF000009};
static const Seg S299[] = {{0x00200000, 0, 3, W299_0}};
static const Op I299[] = {{OP_S, 0, 0x40400000}, {OP_S, 1, 0x40000000}, {0}};
static const Op E299[] = {{OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W300_0[] = {0xEEB40A60, 0xEEF1FA10, 0xEF000009};
static const Seg S300[] = {{0x00200000, 0, 3, W300_0}};
static const Op I300[] = {{OP_S, 0, 0x40000000}, {OP_S, 1, 0x40000000}, {0}};
static const Op E300[] = {{OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W301_0[] = {0xEEB40A60, 0xEEF1FA10, 0xEF000009};
static const Seg S301[] = {{0x00200000, 0, 3, W301_0}};
static const Op I301[] = {{OP_S, 0, 0x7FC00000}, {OP_S, 1, 0x3F800000}, {0}};
static const Op E301[] = {{OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W302_0[] = {0xEEB50A40, 0xEEF1FA10, 0xEF000009};
static const Seg S302[] = {{0x00200000, 0, 3, W302_0}};
static const Op I302[] = {{OP_S, 0, 0x0}, {0}};
static const Op E302[] = {{OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W303_0[] = {0xEEBD1AC0, 0xEEFD1A40, 0xEF000009};
static const Seg S303[] = {{0x00200000, 0, 3, W303_0}};
static const Op I303[] = {{OP_S, 0, 0x406CCCCD}, {0}};
static const Op E303[] = {{OP_S, 2, 0x3}, {OP_S, 3, 0x4}, {0}};

static const uint32_t W304_0[] = {0xEEBD1AC0, 0xEEFD1A40, 0xEF000009};
static const Seg S304[] = {{0x00200000, 0, 3, W304_0}};
static const Op I304[] = {{OP_S, 0, 0xC06CCCCD}, {0}};
static const Op E304[] = {{OP_S, 2, 0xFFFFFFFD}, {OP_S, 3, 0xFFFFFFFC}, {0}};

static const uint32_t W305_0[] = {0xEEBD1AC0, 0xEEFD1A40, 0xEF000009};
static const Seg S305[] = {{0x00200000, 0, 3, W305_0}};
static const Op I305[] = {{OP_S, 0, 0x40200000}, {0}};
static const Op E305[] = {{OP_S, 2, 0x2}, {OP_S, 3, 0x2}, {0}};

static const uint32_t W306_0[] = {0xEEBD1AC0, 0xEEFD1A40, 0xEF000009};
static const Seg S306[] = {{0x00200000, 0, 3, W306_0}};
static const Op I306[] = {{OP_S, 0, 0x501502F9}, {0}};
static const Op E306[] = {{OP_S, 2, 0x7FFFFFFF}, {OP_S, 3, 0x7FFFFFFF}, {0}};

static const uint32_t W307_0[] = {0xEEBD1AC0, 0xEEFD1A40, 0xEF000009};
static const Seg S307[] = {{0x00200000, 0, 3, W307_0}};
static const Op I307[] = {{OP_S, 0, 0xD01502F9}, {0}};
static const Op E307[] = {{OP_S, 2, 0x80000000}, {OP_S, 3, 0x80000000}, {0}};

static const uint32_t W308_0[] = {0xEEBD1AC0, 0xEEFD1A40, 0xEF000009};
static const Seg S308[] = {{0x00200000, 0, 3, W308_0}};
static const Op I308[] = {{OP_S, 0, 0x0}, {0}};
static const Op E308[] = {{OP_S, 2, 0x0}, {OP_S, 3, 0x0}, {0}};

static const uint32_t W309_0[] = {0xEEBC1AC0, 0xEEFC1AE0, 0xEF000009};
static const Seg S309[] = {{0x00200000, 0, 3, W309_0}};
static const Op I309[] = {{OP_S, 0, 0xC0A00000}, {OP_S, 1, 0x4F32D05E}, {0}};
static const Op E309[] = {{OP_S, 2, 0x0}, {OP_S, 3, 0xB2D05E00}, {0}};

static const uint32_t W310_0[] = {0xEEB81AC0, 0xEEF81A60, 0xEEB83BC0, 0xEF000009};
static const Seg S310[] = {{0x00200000, 0, 4, W310_0}};
static const Op I310[] = {{OP_S, 0, 0xFFFFFFF9}, {OP_S, 1, 0xEE6B2800}, {0}};
static const Op E310[] = {{OP_S, 2, 0xC0E00000}, {OP_S, 3, 0x4F6E6B28}, {OP_S, 6, 0x0}, {OP_S, 7, 0xC01C0000}, {0}};

static const uint32_t W311_0[] = {0xEEBD1AC0, 0xEF000009};
static const Seg S311[] = {{0x00200000, 0, 2, W311_0}};
static const Op I311[] = {{OP_S, 0, 0x7FC00000}, {0}};
static const Op E311[] = {{OP_S, 2, 0x0}, {0}};

static const uint32_t W312_0[] = {0xED900A01, 0xED800A02, 0xED901B04, 0xEDD02A00, 0xEF000009};
static const Seg S312[] = {{0x00200000, 0, 5, W312_0}};
static const Op I312[] = {{OP_R, 0, 0x300000}, {OP_M, 0x0, 0x3FC00000}, {OP_M, 0x4, 0x40200000}, {OP_M, 0x10, 0x0}, {OP_M, 0x14, 0x40190000}, {0}};
static const Op E312[] = {{OP_M, 0x8, 0x40200000}, {OP_S, 0, 0x40200000}, {OP_S, 2, 0x0}, {OP_S, 3, 0x40190000}, {OP_S, 5, 0x3FC00000}, {0}};

static const uint32_t W313_0[] = {0xECA00A03, 0xECB02A02, 0xED200A02, 0xED2D1B02, 0xECBD6B02, 0xEF000009};
static const Seg S313[] = {{0x00200000, 0, 6, W313_0}};
static const Op I313[] = {{OP_R, 0, 0x300000}, {OP_M, 0xC, 0x40E00000}, {OP_M, 0x10, 0x41000000}, {OP_S, 0, 0x3F800000}, {OP_S, 1, 0x40000000}, {OP_S, 2, 0x40400000}, {0}};
static const Op E313[] = {{OP_R, 0, 0x30000C}, {OP_R, 13, 0x10000000}, {OP_M, 0x0, 0x3F800000}, {OP_M, 0x4, 0x40000000}, {OP_M, 0x8, 0x40400000}, {OP_M, 0xC, 0x3F800000}, {OP_M, 0x10, 0x40000000}, {OP_S, 4, 0x40E00000}, {OP_S, 5, 0x41000000}, {OP_S, 12, 0x40400000}, {OP_S, 13, 0x0}, {0}};

static const uint32_t W314_0[] = {0xEEE10A10, 0xEEF11A10, 0xEF000009};
static const Seg S314[] = {{0x00200000, 0, 3, W314_0}};
static const Op I314[] = {{OP_R, 0, 0x3C00000}, {0}};
static const Op E314[] = {{OP_R, 1, 0x3C00000}, {0}};

static const uint32_t W315_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S315[] = {{0x00200000, 0, 3, W315_0}};
static const Op I315[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x3F800000}, {OP_S, 1, 0x40400000}, {0}};
static const Op E315[] = {{OP_S, 2, 0x3EAAAAAB}, {0}};

static const uint32_t W316_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S316[] = {{0x00200000, 0, 3, W316_0}};
static const Op I316[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x3F800000}, {OP_S, 1, 0x40400000}, {0}};
static const Op E316[] = {{OP_S, 2, 0x3EAAAAAA}, {0}};

static const uint32_t W317_0[] = {0xEEE10A10, 0xEE801A20, 0xEE621A22, 0xEF000009};
static const Seg S317[] = {{0x00200000, 0, 4, W317_0}};
static const Op I317[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x3F800000}, {OP_S, 1, 0x40400000}, {OP_S, 4, 0xBF800000}, {OP_S, 5, 0x40400000}, {0}};
static const Op E317[] = {{OP_S, 2, 0x3EAAAAAA}, {OP_S, 3, 0xC0400000}, {0}};

static const uint32_t W318_0[] = {0xEE801A20, 0xEF000009};
static const Seg S318[] = {{0x00200000, 0, 2, W318_0}};
static const Op I318[] = {{OP_S, 0, 0x3F800000}, {OP_S, 1, 0x40400000}, {0}};
static const Op E318[] = {{OP_S, 2, 0x3EAAAAAB}, {0}};

static const uint32_t W319_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S319[] = {{0x00200000, 0, 3, W319_0}};
static const Op I319[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xBF800000}, {OP_S, 1, 0x40400000}, {0}};
static const Op E319[] = {{OP_S, 2, 0xBEAAAAAA}, {0}};

static const uint32_t W320_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S320[] = {{0x00200000, 0, 3, W320_0}};
static const Op I320[] = {{OP_R, 0, 0x1000000}, {OP_S, 0, 0x800000}, {OP_S, 1, 0x3E800000}, {0}};
static const Op E320[] = {{OP_S, 2, 0x0}, {0}};

static const uint32_t W321_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S321[] = {{0x00200000, 0, 3, W321_0}};
static const Op I321[] = {{OP_R, 0, 0x2000000}, {OP_S, 0, 0x7FA00001}, {OP_S, 1, 0x3F800000}, {0}};
static const Op E321[] = {{OP_S, 2, 0x7FC00000}, {0}};

static const uint32_t W322_0[] = {0xEE301A60, 0xEF000009};
static const Seg S322[] = {{0x00200000, 0, 2, W322_0}};
static const Op I322[] = {{OP_S, 0, 0x7F800000}, {OP_S, 1, 0x7F800000}, {0}};
static const Op E322[] = {{OP_S, 2, 0x7FC00000}, {0}};

static const uint32_t W323_0[] = {0xEE100A10, 0xEEF11A10, 0xE3811802, 0xEEE11A10, 0xEE384A0C, 0xEF000009};
static const Seg S323[] = {{0x00200000, 0, 6, W323_0}};
static const Op I323[] = {{OP_S, 16, 0x3F800000}, {OP_S, 17, 0x40000000}, {OP_S, 18, 0x40400000}, {OP_S, 24, 0x41200000}, {OP_S, 25, 0x41A00000}, {OP_S, 26, 0x41F00000}, {0}};
static const Op E323[] = {{OP_S, 8, 0x41300000}, {OP_S, 9, 0x41B00000}, {OP_S, 10, 0x42040000}, {0}};

static const uint32_t W324_0[] = {0xEEF11A10, 0xE3811803, 0xEEE11A10, 0xEE284A01, 0xEF000009};
static const Seg S324[] = {{0x00200000, 0, 5, W324_0}};
static const Op I324[] = {{OP_S, 2, 0x40000000}, {OP_S, 16, 0x3F800000}, {OP_S, 17, 0x40000000}, {OP_S, 18, 0x40400000}, {OP_S, 19, 0x40800000}, {0}};
static const Op E324[] = {{OP_S, 8, 0x40000000}, {OP_S, 9, 0x40800000}, {OP_S, 10, 0x40C00000}, {OP_S, 11, 0x41000000}, {0}};

static const uint32_t W325_0[] = {0xEEF11A10, 0xE3811831, 0xEEE11A10, 0xEE384A0C, 0xEF000009};
static const Seg S325[] = {{0x00200000, 0, 5, W325_0}};
static const Op I325[] = {{OP_S, 16, 0x3F800000}, {OP_S, 18, 0x40000000}, {OP_S, 24, 0x41200000}, {OP_S, 26, 0x41A00000}, {0}};
static const Op E325[] = {{OP_S, 8, 0x41300000}, {OP_S, 10, 0x41B00000}, {0}};

static const uint32_t W326_0[] = {0xE59F503C, 0xE3A00030, 0xE28F1024, 0xE59F2034, 0xE2853B02, 0xE3E04001, 0xEF000008, 0xE1A00001, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE5850004, 0xEF000009, 0xE59F5010, 0xE5850000, 0xEF000009, 0xEF000009, 0x300000, 0x1234, 0x300000};
static const Seg S326[] = {{0x00200000, 0, 20, W326_0}};
static const Op I326[] = {{OP_M, 0x4, 0xFFFF}, {0}};
static const Op E326[] = {{OP_M, 0x0, 0x1234}, {OP_M, 0x4, 0x0}, {0}};

static const uint32_t W327_0[] = {0xE59F505C, 0xE3A01000, 0xEF000017, 0xE5851010, 0xE3A00030, 0xE28F102C, 0xE3A02000, 0xE2853B02, 0xE3E04001, 0xEF000008, 0xE5950010, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE5850004, 0xE3A00002, 0xE5850008, 0xEF000009, 0xE59F5018, 0xE3A00001, 0xE5850000, 0xE5950010, 0xEF000018, 0xEF000009, 0xEF000009, 0x300000, 0x300000};
static const Seg S327[] = {{0x00200000, 0, 27, W327_0}};
static const Op I327[] = {{OP_M, 0x4, 0xFFFF}, {0}};
static const Op E327[] = {{OP_M, 0x0, 0x1}, {OP_M, 0x4, 0x0}, {OP_M, 0x8, 0x2}, {OP_M, 0x10, 0x1001}, {0}};

static const uint32_t W328_0[] = {0xE59F5020, 0xE3A01000, 0xEF000017, 0xE1A00001, 0xE59F2014, 0xE3A03000, 0xEF000024, 0xE5850000, 0xEF000009, 0xEF000009, 0x300000, 0xF4240};
static const Seg S328[] = {{0x00200000, 0, 12, W328_0}};
static const Op I328[] = {{0}};
static const Op E328[] = {{OP_M, 0x0, 0x9401BFE}, {0}};

static const uint32_t W329_0[] = {0xE59F5018, 0xE59F0018, 0xE3A02000, 0xE3A03000, 0xEF000024, 0xE5850000, 0xEF000009, 0xEF000009, 0x300000, 0x7777};
static const Seg S329[] = {{0x00200000, 0, 10, W329_0}};
static const Op I329[] = {{0}};
static const Op E329[] = {{OP_M, 0x0, 0xD8E007F7}, {0}};

static const uint32_t W330_0[] = {0xE59F507C, 0xE3A01000, 0xE3A02002, 0xEF000015, 0xE5851010, 0xE3A00030, 0xE28F104C, 0xE3A02000, 0xE2853B02, 0xE3E04001, 0xEF000008, 0xE5950010, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE5850000, 0xE5950010, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE5850004, 0xE5950010, 0xE3A02000, 0xE3A03000, 0xEF000024, 0xE5850008, 0xEF000009, 0xE59F5014, 0xE5951010, 0xE3A02002, 0xEF000016, 0xEF000009, 0xEF000009, 0x300000, 0x300000};
static const Seg S330[] = {{0x00200000, 0, 35, W330_0}};
static const Op I330[] = {{OP_M, 0x0, 0xFFFF}, {OP_M, 0x4, 0xFFFF}, {OP_M, 0x8, 0xFFFF}, {0}};
static const Op E330[] = {{OP_M, 0x0, 0x0}, {OP_M, 0x4, 0x0}, {OP_M, 0x8, 0x9401BFE}, {0}};

static const uint32_t W331_0[] = {0xE59F5094, 0xE3A01001, 0xEF000013, 0xE5851010, 0xE3A00030, 0xE28F1050, 0xE3A02000, 0xE2853B02, 0xE3E04001, 0xEF000008, 0xE3A00001, 0xE3A01000, 0xEF00000A, 0xE3A00001, 0xE5850000, 0xE5950010, 0xEF000014, 0xE5850004, 0xE3A00001, 0xE3A01000, 0xEF00000A, 0xE5950010, 0xE3A02000, 0xE3A03000, 0xEF000024, 0xE585000C, 0xEF000009, 0xE59F502C, 0xE5950010, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE5951000, 0xE5851008, 0xE59F0014, 0xE3A01000, 0xEF00000A, 0xEF000009, 0xEF000009, 0x300000, 0x300000, 0x4C4B40};
static const Seg S331[] = {{0x00200000, 0, 42, W331_0}};
static const Op I331[] = {{0}};
static const Op E331[] = {{OP_M, 0x0, 0x1}, {OP_M, 0x4, 0x0}, {OP_M, 0x8, 0x1}, {OP_M, 0xC, 0x9401BFE}, {0}};

static const uint32_t W332_0[] = {0xE59F5068, 0xE3A01000, 0xEF000013, 0xE5851010, 0xE3A00030, 0xE28F1038, 0xE3A02000, 0xE2853B02, 0xE3E04001, 0xEF000008, 0xE1A06001, 0xE1A00006, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE5950010, 0xE3A02000, 0xE3A03000, 0xEF000024, 0xE5850000, 0xEF000009, 0xE59F5018, 0xE5950010, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xEF000009, 0xEF000009, 0x300000, 0x300000};
static const Seg S332[] = {{0x00200000, 0, 30, W332_0}};
static const Op I332[] = {{0}};
static const Op E332[] = {{OP_M, 0x0, 0x0}, {0}};

static const uint32_t W333_0[] = {0xE59F5034, 0xEF000021, 0xE1A00001, 0xE2851020, 0xE3A02001, 0xE3A03001, 0xE3A04000, 0xE3A05000, 0xEF000022, 0xE59F5014, 0xE5850000, 0xE3A00063, 0xE5850004, 0xEF000009, 0xEF000009, 0x300000, 0x300000};
static const Seg S333[] = {{0x00200000, 0, 17, W333_0}};
static const Op I333[] = {{OP_M, 0x20, 0x1}, {0}};
static const Op E333[] = {{OP_M, 0x0, 0x0}, {OP_M, 0x4, 0x63}, {0}};

static const uint32_t W334_0[] = {0xE59F5018, 0xE3A00000, 0xE3A02000, 0xE3A03000, 0xEF000024, 0xE5850000, 0xEF000009, 0xEF000009, 0x300000};
static const Seg S334[] = {{0x00200000, 0, 9, W334_0}};
static const Op I334[] = {{0}};
static const Op E334[] = {{OP_M, 0x0, 0xD8E007F7}, {0}};

static const uint32_t W335_0[] = {0xE59F504C, 0xE2851040, 0xEF00002D, 0xE1A06001, 0xEE1D8F70, 0xE59F003C, 0xE5880080, 0xE59F0038, 0xE5880084, 0xE3A00058, 0xE5880088, 0xE3A00005, 0xE588008C, 0xE3A00000, 0xE5880090, 0xE1A00006, 0xEF000032, 0xE5980084, 0xE5850000, 0xEF000009, 0xEF000009, 0x300000, 0x50100, 0x3A545041};
static const Seg S335[] = {{0x00200000, 0, 24, W335_0}};
static const Op I335[] = {{OP_M, 0x40, 0x3A767273}, {0}};
static const Op E335[] = {{OP_M, 0x0, 0xD8E06406}, {0}};

static const uint32_t W336_0[] = {0xE59F5074, 0xEF000021, 0xE5851010, 0xE3A00030, 0xE28F103C, 0xE3A02000, 0xE2853B02, 0xE3E04001, 0xEF000008, 0xE5950010, 0xE2851020, 0xE3A02001, 0xE3A03001, 0xE3A04000, 0xE3A05000, 0xEF000022, 0xE59F5038, 0xE5951020, 0xE5851004, 0xE5850000, 0xEF000009, 0xE59F5028, 0xE3A00007, 0xE5850020, 0xE5950010, 0xE2851020, 0xE3A02000, 0xE3A03001, 0xEF000022, 0xEF000009, 0xEF000009, 0x300000, 0x300000, 0x300000};
static const Seg S336[] = {{0x00200000, 0, 34, W336_0}};
static const Op I336[] = {{0}};
static const Op E336[] = {{OP_M, 0x0, 0x0}, {OP_M, 0x4, 0x7}, {0}};

static const uint32_t W337_0[] = {0xEF000028, 0xE1A06000, 0xE59F0030, 0xE3A01000, 0xEF00000A, 0xEF000028, 0xE0407006, 0xE3A05000, 0xE59F201C, 0xE1570002, 0x3A000002, 0xE59F2014, 0xE1570002, 0x33A05001, 0xE320F000, 0xEF000009, 0x989680, 0x28E91E, 0x2932E0};
static const Seg S337[] = {{0x00200000, 0, 19, W337_0}};
static const Op I337[] = {{0}};
static const Op E337[] = {{OP_R, 5, 0x1}, {0}};

static const uint32_t W338_0[] = {0xEF000028, 0xE1A06000, 0xE3A01000, 0xEF00001A, 0xE1A09001, 0xE1A00009, 0xE3A01000, 0xE59F2048, 0xE3A03000, 0xE3A04000, 0xEF00001B, 0xE1A00009, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE1A08000, 0xEF000028, 0xE0407006, 0xE3A05000, 0xE59F201C, 0xE1570002, 0x3A000002, 0xE59F2014, 0xE1570002, 0x33A05001, 0xE320F000, 0xEF000009, 0x4C4B40, 0x14748F, 0x14C080};
static const Seg S338[] = {{0x00200000, 0, 30, W338_0}};
static const Op I338[] = {{0}};
static const Op E338[] = {{OP_R, 5, 0x1}, {OP_R, 8, 0x0}, {0}};

static const uint32_t W339_0[] = {0xE59F5094, 0xE3A00003, 0xE59F1090, 0xE3A02000, 0xE59F308C, 0xE3A04003, 0xEF000001, 0xE5850000, 0xE5851004, 0xE59F607C, 0xE3A07055, 0xE5867FFC, 0xE5968FFC, 0xE5858008, 0xE3A00003, 0xE59F1068, 0xE3A02000, 0xE59F3064, 0xE3A04003, 0xEF000001, 0xE585000C, 0xE3A00001, 0xE59F1054, 0xE3A02000, 0xE59F3050, 0xE3A04000, 0xEF000001, 0xE5850010, 0xE3A00003, 0xE59F1040, 0xE3A02000, 0xE59F303C, 0xE3A04003, 0xE3800801, 0xEF000001, 0xE5850014, 0xE5851018, 0xEF000009, 0xEF000009, 0x300000, 0x8000000, 0x2000, 0x8001000, 0x8001000, 0x1000, 0x8000000, 0x2000, 0x14000000, 0x1000};
static const Seg S339[] = {{0x00200000, 0, 49, W339_0}};
static const Op I339[] = {{0}};
static const Op E339[] = {{OP_M, 0x0, 0x0}, {OP_M, 0x4, 0x8000000}, {OP_M, 0x8, 0x55}, {OP_M, 0xC, 0xE0A01BF5}, {OP_M, 0x10, 0x0}, {OP_M, 0x14, 0x0}, {0}};

static const uint32_t W340_0[] = {0xE59F50C0, 0xE2851040, 0xEF00002D, 0xE5850000, 0xE1A06001, 0xEE1D8F70, 0xE59F00AC, 0xE5880080, 0xE3A00020, 0xE5880084, 0xE3A00000, 0xE5880088, 0xE1A00006, 0xEF000032, 0xE5980084, 0xE5850004, 0xE59F0088, 0xE5880080, 0xE59F0084, 0xE5880084, 0xE3A00055, 0xE5880088, 0xE3A00005, 0xE588008C, 0xE3A00000, 0xE5880090, 0xE1A00006, 0xEF000032, 0xE5980084, 0xE5850008, 0xE598008C, 0xE585000C, 0xE5980080, 0xE5850014, 0xE59F0048, 0xE5880080, 0xE59F0044, 0xE5880084, 0xE3A00000, 0xE5880088, 0xE3A00004, 0xE588008C, 0xE3A00000, 0xE5880090, 0xE1A00006, 0xEF000032, 0xE5980084, 0xE5850010, 0xEF000009, 0xEF000009, 0x300000, 0x10002, 0x50100, 0x3A545041, 0x50100, 0x3A7A7A7A};
static const Seg S340[] = {{0x00200000, 0, 56, W340_0}};
static const Op I340[] = {{OP_M, 0x40, 0x3A767273}, {0}};
static const Op E340[] = {{OP_M, 0x0, 0x0}, {OP_M, 0x4, 0x0}, {OP_M, 0x8, 0x0}, {OP_M, 0xC, 0x1002}, {OP_M, 0x10, 0xD8E06406}, {OP_M, 0x14, 0x50042}, {0}};

static const uint32_t W341_0[] = {0xE59F5018, 0xE5951000, 0xE0811002, 0xE0222001, 0xE5851000, 0xE2500001, 0x1AFFFFF9, 0xEF000009, 0x300000};
static const Seg S341[] = {{0x00200000, 0, 9, W341_0}};
static const Op I341[] = {{OP_R, 0, 0x2DC6C0}, {0}};
static const Op E341[] = {{OP_R, 0, 0x0}, {0}};

static const uint32_t W342_0[] = {0xE59F500C, 0xEF00007F, 0xE5850000, 0xEF000009, 0xEF000009, 0x300000};
static const Seg S342[] = {{0x00200000, 0, 6, W342_0}};
static const Op I342[] = {{0}};
static const Op E342[] = {{OP_M, 0x0, 0xD900182F}, {0}};

static const Case CASES[] = {
  {"adds_overflow", 1, S0, 0x00200000, 2, 2, I0, E0},
  {"adds_carry_zero", 1, S1, 0x00200000, 2, 2, I1, E1},
  {"subs_borrow", 1, S2, 0x00200000, 2, 2, I2, E2},
  {"subs_equal", 1, S3, 0x00200000, 2, 2, I3, E3},
  {"subs_signed_ovf", 1, S4, 0x00200000, 2, 2, I4, E4},
  {"adc_chain", 1, S5, 0x00200000, 4, 3, I5, E5},
  {"sbc_borrow", 1, S6, 0x00200000, 4, 1, I6, E6},
  {"rsb_rsc", 1, S7, 0x00200000, 1, 3, I7, E7},
  {"movs_lsl1", 1, S8, 0x00200000, 1, 2, I8, E8},
  {"movs_lsr32", 1, S9, 0x00200000, 1, 2, I9, E9},
  {"movs_asr32", 1, S10, 0x00200000, 1, 2, I10, E10},
  {"rrx", 1, S11, 0x00200000, 1, 2, I11, E11},
  {"rrx_carry_in", 1, S12, 0x00200000, 2, 2, I12, E12},
  {"shift_reg_ge32", 1, S13, 0x00200000, 1, 4, I13, E13},
  {"shift_reg_carry", 1, S14, 0x00200000, 1, 2, I14, E14},
  {"imm_rotate_carry", 1, S15, 0x00200000, 0, 2, I15, E15},
  {"logic_ops", 1, S16, 0x00200000, 2, 6, I16, E16},
  {"tst_teq_cmn", 1, S17, 0x00200000, 3, 2, I17, E17},
  {"pc_reads", 1, S18, 0x00200000, 0, 3, I18, E18},
  {"cond_5_5", 1, S19, 0x00200000, 2, 1, I19, E19},
  {"cond_3_7", 1, S20, 0x00200000, 2, 1, I20, E20},
  {"cond_7_3", 1, S21, 0x00200000, 2, 1, I21, E21},
  {"cond_80000000_1", 1, S22, 0x00200000, 2, 1, I22, E22},
  {"cond_1_80000000", 1, S23, 0x00200000, 2, 1, I23, E23},
  {"cond_ffffffff_ffffffff", 1, S24, 0x00200000, 2, 1, I24, E24},
  {"cond_7fffffff_ffffffff", 1, S25, 0x00200000, 2, 1, I25, E25},
  {"cond_0_80000000", 1, S26, 0x00200000, 2, 1, I26, E26},
  {"mul_mla", 1, S27, 0x00200000, 3, 2, I27, E27},
  {"muls_flags", 1, S28, 0x00200000, 2, 2, I28, E28},
  {"umull_ffffffff_ffffffff", 1, S29, 0x00200000, 4, 2, I29, E29},
  {"umull_80000000_3", 1, S30, 0x00200000, 4, 2, I30, E30},
  {"umull_75bcd15_3ade68b1", 1, S31, 0x00200000, 4, 2, I31, E31},
  {"smull_ffffffff_ffffffff", 1, S32, 0x00200000, 4, 2, I32, E32},
  {"smull_80000000_3", 1, S33, 0x00200000, 4, 2, I33, E33},
  {"smull_75bcd15_3ade68b1", 1, S34, 0x00200000, 4, 2, I34, E34},
  {"umlal_ffffffff_ffffffff", 1, S35, 0x00200000, 4, 2, I35, E35},
  {"umlal_80000000_3", 1, S36, 0x00200000, 4, 2, I36, E36},
  {"umlal_75bcd15_3ade68b1", 1, S37, 0x00200000, 4, 2, I37, E37},
  {"smlal_ffffffff_ffffffff", 1, S38, 0x00200000, 4, 2, I38, E38},
  {"smlal_80000000_3", 1, S39, 0x00200000, 4, 2, I39, E39},
  {"smlal_75bcd15_3ade68b1", 1, S40, 0x00200000, 4, 2, I40, E40},
  {"umaal", 1, S41, 0x00200000, 4, 2, I41, E41},
  {"smulbb_12348000_7fff1234", 1, S42, 0x00200000, 2, 1, I42, E42},
  {"smlabb_12348000_7fff1234", 1, S43, 0x00200000, 3, 2, I43, E43},
  {"smulbb_8000ffff_80008000", 1, S44, 0x00200000, 2, 1, I44, E44},
  {"smlabb_8000ffff_80008000", 1, S45, 0x00200000, 3, 2, I45, E45},
  {"smulbt_12348000_7fff1234", 1, S46, 0x00200000, 2, 1, I46, E46},
  {"smlabt_12348000_7fff1234", 1, S47, 0x00200000, 3, 2, I47, E47},
  {"smulbt_8000ffff_80008000", 1, S48, 0x00200000, 2, 1, I48, E48},
  {"smlabt_8000ffff_80008000", 1, S49, 0x00200000, 3, 2, I49, E49},
  {"smultb_12348000_7fff1234", 1, S50, 0x00200000, 2, 1, I50, E50},
  {"smlatb_12348000_7fff1234", 1, S51, 0x00200000, 3, 2, I51, E51},
  {"smultb_8000ffff_80008000", 1, S52, 0x00200000, 2, 1, I52, E52},
  {"smlatb_8000ffff_80008000", 1, S53, 0x00200000, 3, 2, I53, E53},
  {"smultt_12348000_7fff1234", 1, S54, 0x00200000, 2, 1, I54, E54},
  {"smlatt_12348000_7fff1234", 1, S55, 0x00200000, 3, 2, I55, E55},
  {"smultt_8000ffff_80008000", 1, S56, 0x00200000, 2, 1, I56, E56},
  {"smlatt_8000ffff_80008000", 1, S57, 0x00200000, 3, 2, I57, E57},
  {"smulwb_12345678_7fff0002", 1, S58, 0x00200000, 2, 1, I58, E58},
  {"smlawb_12345678_7fff0002", 1, S59, 0x00200000, 3, 1, I59, E59},
  {"smulwb_80000000_8000ffff", 1, S60, 0x00200000, 2, 1, I60, E60},
  {"smlawb_80000000_8000ffff", 1, S61, 0x00200000, 3, 1, I61, E61},
  {"smulwt_12345678_7fff0002", 1, S62, 0x00200000, 2, 1, I62, E62},
  {"smlawt_12345678_7fff0002", 1, S63, 0x00200000, 3, 1, I63, E63},
  {"smulwt_80000000_8000ffff", 1, S64, 0x00200000, 2, 1, I64, E64},
  {"smlawt_80000000_8000ffff", 1, S65, 0x00200000, 3, 1, I65, E65},
  {"smlalbb", 1, S66, 0x00200000, 4, 2, I66, E66},
  {"smlaltt", 1, S67, 0x00200000, 4, 2, I67, E67},
  {"smuad", 1, S68, 0x00200000, 2, 1, I68, E68},
  {"smusd", 1, S69, 0x00200000, 2, 1, I69, E69},
  {"smlad", 1, S70, 0x00200000, 3, 1, I70, E70},
  {"smlsd", 1, S71, 0x00200000, 3, 1, I71, E71},
  {"smlald", 1, S72, 0x00200000, 4, 2, I72, E72},
  {"smlsld", 1, S73, 0x00200000, 4, 2, I73, E73},
  {"smuadx", 1, S74, 0x00200000, 2, 1, I74, E74},
  {"smusdx", 1, S75, 0x00200000, 2, 1, I75, E75},
  {"smladx", 1, S76, 0x00200000, 3, 1, I76, E76},
  {"smlsdx", 1, S77, 0x00200000, 3, 1, I77, E77},
  {"smlaldx", 1, S78, 0x00200000, 4, 2, I78, E78},
  {"smlsldx", 1, S79, 0x00200000, 4, 2, I79, E79},
  {"smuad_q", 1, S80, 0x00200000, 2, 2, I80, E80},
  {"smmul_40000000", 1, S81, 0x00200000, 2, 1, I81, E81},
  {"smmulr_40000000", 1, S82, 0x00200000, 2, 1, I82, E82},
  {"smmla_40000000", 1, S83, 0x00200000, 3, 1, I83, E83},
  {"smmls_40000000", 1, S84, 0x00200000, 3, 1, I84, E84},
  {"smmul_ffffffff", 1, S85, 0x00200000, 2, 1, I85, E85},
  {"smmulr_ffffffff", 1, S86, 0x00200000, 2, 1, I86, E86},
  {"smmla_ffffffff", 1, S87, 0x00200000, 3, 1, I87, E87},
  {"smmls_ffffffff", 1, S88, 0x00200000, 3, 1, I88, E88},
  {"qadd", 1, S89, 0x00200000, 2, 2, I89, E89},
  {"qadd_n", 1, S90, 0x00200000, 2, 2, I90, E90},
  {"qadd_ok", 1, S91, 0x00200000, 2, 2, I91, E91},
  {"qsub", 1, S92, 0x00200000, 2, 2, I92, E92},
  {"qdadd", 1, S93, 0x00200000, 2, 2, I93, E93},
  {"qdsub", 1, S94, 0x00200000, 2, 2, I94, E94},
  {"ssat8_300", 1, S95, 0x00200000, 1, 2, I95, E95},
  {"usat8_300", 1, S96, 0x00200000, 1, 2, I96, E96},
  {"ssat8_-300", 1, S97, 0x00200000, 1, 2, I97, E97},
  {"usat8_-300", 1, S98, 0x00200000, 1, 2, I98, E98},
  {"ssat8_100", 1, S99, 0x00200000, 1, 2, I99, E99},
  {"usat8_100", 1, S100, 0x00200000, 1, 2, I100, E100},
  {"ssat8_2147483647", 1, S101, 0x00200000, 1, 2, I101, E101},
  {"usat8_2147483647", 1, S102, 0x00200000, 1, 2, I102, E102},
  {"ssat16_300", 1, S103, 0x00200000, 1, 2, I103, E103},
  {"usat16_300", 1, S104, 0x00200000, 1, 2, I104, E104},
  {"ssat16_-300", 1, S105, 0x00200000, 1, 2, I105, E105},
  {"usat16_-300", 1, S106, 0x00200000, 1, 2, I106, E106},
  {"ssat16_100", 1, S107, 0x00200000, 1, 2, I107, E107},
  {"usat16_100", 1, S108, 0x00200000, 1, 2, I108, E108},
  {"ssat16_2147483647", 1, S109, 0x00200000, 1, 2, I109, E109},
  {"usat16_2147483647", 1, S110, 0x00200000, 1, 2, I110, E110},
  {"ssat_shift", 1, S111, 0x00200000, 1, 2, I111, E111},
  {"ssat16", 1, S112, 0x00200000, 1, 2, I112, E112},
  {"usat16", 1, S113, 0x00200000, 1, 2, I113, E113},
  {"sadd16_7fff8001_18000", 1, S114, 0x00200000, 2, 2, I114, E114},
  {"uadd16_7fff8001_18000", 1, S115, 0x00200000, 2, 2, I115, E115},
  {"qadd16_7fff8001_18000", 1, S116, 0x00200000, 2, 1, I116, E116},
  {"uqadd16_7fff8001_18000", 1, S117, 0x00200000, 2, 1, I117, E117},
  {"shadd16_7fff8001_18000", 1, S118, 0x00200000, 2, 1, I118, E118},
  {"uhadd16_7fff8001_18000", 1, S119, 0x00200000, 2, 1, I119, E119},
  {"sadd16_ff01fe80_1ff0180", 1, S120, 0x00200000, 2, 2, I120, E120},
  {"uadd16_ff01fe80_1ff0180", 1, S121, 0x00200000, 2, 2, I121, E121},
  {"qadd16_ff01fe80_1ff0180", 1, S122, 0x00200000, 2, 1, I122, E122},
  {"uqadd16_ff01fe80_1ff0180", 1, S123, 0x00200000, 2, 1, I123, E123},
  {"shadd16_ff01fe80_1ff0180", 1, S124, 0x00200000, 2, 1, I124, E124},
  {"uhadd16_ff01fe80_1ff0180", 1, S125, 0x00200000, 2, 1, I125, E125},
  {"sadd16_80ff7f01_7f017fff", 1, S126, 0x00200000, 2, 2, I126, E126},
  {"uadd16_80ff7f01_7f017fff", 1, S127, 0x00200000, 2, 2, I127, E127},
  {"qadd16_80ff7f01_7f017fff", 1, S128, 0x00200000, 2, 1, I128, E128},
  {"uqadd16_80ff7f01_7f017fff", 1, S129, 0x00200000, 2, 1, I129, E129},
  {"shadd16_80ff7f01_7f017fff", 1, S130, 0x00200000, 2, 1, I130, E130},
  {"uhadd16_80ff7f01_7f017fff", 1, S131, 0x00200000, 2, 1, I131, E131},
  {"sasx_7fff8001_18000", 1, S132, 0x00200000, 2, 2, I132, E132},
  {"uasx_7fff8001_18000", 1, S133, 0x00200000, 2, 2, I133, E133},
  {"qasx_7fff8001_18000", 1, S134, 0x00200000, 2, 1, I134, E134},
  {"uqasx_7fff8001_18000", 1, S135, 0x00200000, 2, 1, I135, E135},
  {"shasx_7fff8001_18000", 1, S136, 0x00200000, 2, 1, I136, E136},
  {"uhasx_7fff8001_18000", 1, S137, 0x00200000, 2, 1, I137, E137},
  {"sasx_ff01fe80_1ff0180", 1, S138, 0x00200000, 2, 2, I138, E138},
  {"uasx_ff01fe80_1ff0180", 1, S139, 0x00200000, 2, 2, I139, E139},
  {"qasx_ff01fe80_1ff0180", 1, S140, 0x00200000, 2, 1, I140, E140},
  {"uqasx_ff01fe80_1ff0180", 1, S141, 0x00200000, 2, 1, I141, E141},
  {"shasx_ff01fe80_1ff0180", 1, S142, 0x00200000, 2, 1, I142, E142},
  {"uhasx_ff01fe80_1ff0180", 1, S143, 0x00200000, 2, 1, I143, E143},
  {"sasx_80ff7f01_7f017fff", 1, S144, 0x00200000, 2, 2, I144, E144},
  {"uasx_80ff7f01_7f017fff", 1, S145, 0x00200000, 2, 2, I145, E145},
  {"qasx_80ff7f01_7f017fff", 1, S146, 0x00200000, 2, 1, I146, E146},
  {"uqasx_80ff7f01_7f017fff", 1, S147, 0x00200000, 2, 1, I147, E147},
  {"shasx_80ff7f01_7f017fff", 1, S148, 0x00200000, 2, 1, I148, E148},
  {"uhasx_80ff7f01_7f017fff", 1, S149, 0x00200000, 2, 1, I149, E149},
  {"ssax_7fff8001_18000", 1, S150, 0x00200000, 2, 2, I150, E150},
  {"usax_7fff8001_18000", 1, S151, 0x00200000, 2, 2, I151, E151},
  {"qsax_7fff8001_18000", 1, S152, 0x00200000, 2, 1, I152, E152},
  {"uqsax_7fff8001_18000", 1, S153, 0x00200000, 2, 1, I153, E153},
  {"shsax_7fff8001_18000", 1, S154, 0x00200000, 2, 1, I154, E154},
  {"uhsax_7fff8001_18000", 1, S155, 0x00200000, 2, 1, I155, E155},
  {"ssax_ff01fe80_1ff0180", 1, S156, 0x00200000, 2, 2, I156, E156},
  {"usax_ff01fe80_1ff0180", 1, S157, 0x00200000, 2, 2, I157, E157},
  {"qsax_ff01fe80_1ff0180", 1, S158, 0x00200000, 2, 1, I158, E158},
  {"uqsax_ff01fe80_1ff0180", 1, S159, 0x00200000, 2, 1, I159, E159},
  {"shsax_ff01fe80_1ff0180", 1, S160, 0x00200000, 2, 1, I160, E160},
  {"uhsax_ff01fe80_1ff0180", 1, S161, 0x00200000, 2, 1, I161, E161},
  {"ssax_80ff7f01_7f017fff", 1, S162, 0x00200000, 2, 2, I162, E162},
  {"usax_80ff7f01_7f017fff", 1, S163, 0x00200000, 2, 2, I163, E163},
  {"qsax_80ff7f01_7f017fff", 1, S164, 0x00200000, 2, 1, I164, E164},
  {"uqsax_80ff7f01_7f017fff", 1, S165, 0x00200000, 2, 1, I165, E165},
  {"shsax_80ff7f01_7f017fff", 1, S166, 0x00200000, 2, 1, I166, E166},
  {"uhsax_80ff7f01_7f017fff", 1, S167, 0x00200000, 2, 1, I167, E167},
  {"ssub16_7fff8001_18000", 1, S168, 0x00200000, 2, 2, I168, E168},
  {"usub16_7fff8001_18000", 1, S169, 0x00200000, 2, 2, I169, E169},
  {"qsub16_7fff8001_18000", 1, S170, 0x00200000, 2, 1, I170, E170},
  {"uqsub16_7fff8001_18000", 1, S171, 0x00200000, 2, 1, I171, E171},
  {"shsub16_7fff8001_18000", 1, S172, 0x00200000, 2, 1, I172, E172},
  {"uhsub16_7fff8001_18000", 1, S173, 0x00200000, 2, 1, I173, E173},
  {"ssub16_ff01fe80_1ff0180", 1, S174, 0x00200000, 2, 2, I174, E174},
  {"usub16_ff01fe80_1ff0180", 1, S175, 0x00200000, 2, 2, I175, E175},
  {"qsub16_ff01fe80_1ff0180", 1, S176, 0x00200000, 2, 1, I176, E176},
  {"uqsub16_ff01fe80_1ff0180", 1, S177, 0x00200000, 2, 1, I177, E177},
  {"shsub16_ff01fe80_1ff0180", 1, S178, 0x00200000, 2, 1, I178, E178},
  {"uhsub16_ff01fe80_1ff0180", 1, S179, 0x00200000, 2, 1, I179, E179},
  {"ssub16_80ff7f01_7f017fff", 1, S180, 0x00200000, 2, 2, I180, E180},
  {"usub16_80ff7f01_7f017fff", 1, S181, 0x00200000, 2, 2, I181, E181},
  {"qsub16_80ff7f01_7f017fff", 1, S182, 0x00200000, 2, 1, I182, E182},
  {"uqsub16_80ff7f01_7f017fff", 1, S183, 0x00200000, 2, 1, I183, E183},
  {"shsub16_80ff7f01_7f017fff", 1, S184, 0x00200000, 2, 1, I184, E184},
  {"uhsub16_80ff7f01_7f017fff", 1, S185, 0x00200000, 2, 1, I185, E185},
  {"sadd8_7fff8001_18000", 1, S186, 0x00200000, 2, 2, I186, E186},
  {"uadd8_7fff8001_18000", 1, S187, 0x00200000, 2, 2, I187, E187},
  {"qadd8_7fff8001_18000", 1, S188, 0x00200000, 2, 1, I188, E188},
  {"uqadd8_7fff8001_18000", 1, S189, 0x00200000, 2, 1, I189, E189},
  {"shadd8_7fff8001_18000", 1, S190, 0x00200000, 2, 1, I190, E190},
  {"uhadd8_7fff8001_18000", 1, S191, 0x00200000, 2, 1, I191, E191},
  {"sadd8_ff01fe80_1ff0180", 1, S192, 0x00200000, 2, 2, I192, E192},
  {"uadd8_ff01fe80_1ff0180", 1, S193, 0x00200000, 2, 2, I193, E193},
  {"qadd8_ff01fe80_1ff0180", 1, S194, 0x00200000, 2, 1, I194, E194},
  {"uqadd8_ff01fe80_1ff0180", 1, S195, 0x00200000, 2, 1, I195, E195},
  {"shadd8_ff01fe80_1ff0180", 1, S196, 0x00200000, 2, 1, I196, E196},
  {"uhadd8_ff01fe80_1ff0180", 1, S197, 0x00200000, 2, 1, I197, E197},
  {"sadd8_80ff7f01_7f017fff", 1, S198, 0x00200000, 2, 2, I198, E198},
  {"uadd8_80ff7f01_7f017fff", 1, S199, 0x00200000, 2, 2, I199, E199},
  {"qadd8_80ff7f01_7f017fff", 1, S200, 0x00200000, 2, 1, I200, E200},
  {"uqadd8_80ff7f01_7f017fff", 1, S201, 0x00200000, 2, 1, I201, E201},
  {"shadd8_80ff7f01_7f017fff", 1, S202, 0x00200000, 2, 1, I202, E202},
  {"uhadd8_80ff7f01_7f017fff", 1, S203, 0x00200000, 2, 1, I203, E203},
  {"ssub8_7fff8001_18000", 1, S204, 0x00200000, 2, 2, I204, E204},
  {"usub8_7fff8001_18000", 1, S205, 0x00200000, 2, 2, I205, E205},
  {"qsub8_7fff8001_18000", 1, S206, 0x00200000, 2, 1, I206, E206},
  {"uqsub8_7fff8001_18000", 1, S207, 0x00200000, 2, 1, I207, E207},
  {"shsub8_7fff8001_18000", 1, S208, 0x00200000, 2, 1, I208, E208},
  {"uhsub8_7fff8001_18000", 1, S209, 0x00200000, 2, 1, I209, E209},
  {"ssub8_ff01fe80_1ff0180", 1, S210, 0x00200000, 2, 2, I210, E210},
  {"usub8_ff01fe80_1ff0180", 1, S211, 0x00200000, 2, 2, I211, E211},
  {"qsub8_ff01fe80_1ff0180", 1, S212, 0x00200000, 2, 1, I212, E212},
  {"uqsub8_ff01fe80_1ff0180", 1, S213, 0x00200000, 2, 1, I213, E213},
  {"shsub8_ff01fe80_1ff0180", 1, S214, 0x00200000, 2, 1, I214, E214},
  {"uhsub8_ff01fe80_1ff0180", 1, S215, 0x00200000, 2, 1, I215, E215},
  {"ssub8_80ff7f01_7f017fff", 1, S216, 0x00200000, 2, 2, I216, E216},
  {"usub8_80ff7f01_7f017fff", 1, S217, 0x00200000, 2, 2, I217, E217},
  {"qsub8_80ff7f01_7f017fff", 1, S218, 0x00200000, 2, 1, I218, E218},
  {"uqsub8_80ff7f01_7f017fff", 1, S219, 0x00200000, 2, 1, I219, E219},
  {"shsub8_80ff7f01_7f017fff", 1, S220, 0x00200000, 2, 1, I220, E220},
  {"uhsub8_80ff7f01_7f017fff", 1, S221, 0x00200000, 2, 1, I221, E221},
  {"sel", 1, S222, 0x00200000, 4, 2, I222, E222},
  {"usad8", 1, S223, 0x00200000, 3, 2, I223, E223},
  {"pkhbt", 1, S224, 0x00200000, 2, 1, I224, E224},
  {"pkhtb", 1, S225, 0x00200000, 2, 1, I225, E225},
  {"sxtb_ror0", 1, S226, 0x00200000, 1, 1, I226, E226},
  {"uxtb_ror0", 1, S227, 0x00200000, 1, 1, I227, E227},
  {"sxth_ror0", 1, S228, 0x00200000, 1, 1, I228, E228},
  {"uxth_ror0", 1, S229, 0x00200000, 1, 1, I229, E229},
  {"sxtb16_ror0", 1, S230, 0x00200000, 1, 1, I230, E230},
  {"uxtb16_ror0", 1, S231, 0x00200000, 1, 1, I231, E231},
  {"sxtb_ror8", 1, S232, 0x00200000, 1, 1, I232, E232},
  {"uxtb_ror8", 1, S233, 0x00200000, 1, 1, I233, E233},
  {"sxth_ror8", 1, S234, 0x00200000, 1, 1, I234, E234},
  {"uxth_ror8", 1, S235, 0x00200000, 1, 1, I235, E235},
  {"sxtb16_ror8", 1, S236, 0x00200000, 1, 1, I236, E236},
  {"uxtb16_ror8", 1, S237, 0x00200000, 1, 1, I237, E237},
  {"sxtb_ror16", 1, S238, 0x00200000, 1, 1, I238, E238},
  {"uxtb_ror16", 1, S239, 0x00200000, 1, 1, I239, E239},
  {"sxth_ror16", 1, S240, 0x00200000, 1, 1, I240, E240},
  {"uxth_ror16", 1, S241, 0x00200000, 1, 1, I241, E241},
  {"sxtb16_ror16", 1, S242, 0x00200000, 1, 1, I242, E242},
  {"uxtb16_ror16", 1, S243, 0x00200000, 1, 1, I243, E243},
  {"sxtb_ror24", 1, S244, 0x00200000, 1, 1, I244, E244},
  {"uxtb_ror24", 1, S245, 0x00200000, 1, 1, I245, E245},
  {"sxth_ror24", 1, S246, 0x00200000, 1, 1, I246, E246},
  {"uxth_ror24", 1, S247, 0x00200000, 1, 1, I247, E247},
  {"sxtb16_ror24", 1, S248, 0x00200000, 1, 1, I248, E248},
  {"uxtb16_ror24", 1, S249, 0x00200000, 1, 1, I249, E249},
  {"sxtab", 1, S250, 0x00200000, 2, 1, I250, E250},
  {"uxtah", 1, S251, 0x00200000, 2, 1, I251, E251},
  {"sxtab16", 1, S252, 0x00200000, 2, 1, I252, E252},
  {"uxtab16", 1, S253, 0x00200000, 2, 1, I253, E253},
  {"rev_family", 1, S254, 0x00200000, 1, 3, I254, E254},
  {"clz", 1, S255, 0x00200000, 3, 3, I255, E255},
  {"ldr_str_word", 1, S256, 0x00200000, 3, 6, I256, E256},
  {"ldr_unaligned", 1, S257, 0x00200000, 3, 3, I257, E257},
  {"str_unaligned", 1, S258, 0x00200000, 4, 2, I258, E258},
  {"byte_half_ops", 1, S259, 0x00200000, 3, 5, I259, E259},
  {"ldrd_strd", 1, S260, 0x00200000, 3, 7, I260, E260},
  {"stm_ldm_ia", 1, S261, 0x00200000, 5, 7, I261, E261},
  {"stm_ldm_ib", 1, S262, 0x00200000, 5, 7, I262, E262},
  {"stm_ldm_da", 1, S263, 0x00200000, 5, 7, I263, E263},
  {"stm_ldm_db", 1, S264, 0x00200000, 5, 7, I264, E264},
  {"push_pop", 1, S265, 0x00200000, 3, 3, I265, E265},
  {"swp", 1, S266, 0x00200000, 4, 3, I266, E266},
  {"ldrex_strex", 1, S267, 0x00200000, 2, 4, I267, E267},
  {"clrex", 1, S268, 0x00200000, 2, 1, I268, E268},
  {"ldrexb_h_d", 1, S269, 0x00200000, 7, 7, I269, E269},
  {"ldr_pc_literal", 1, S270, 0x00200000, 0, 1, I270, E270},
  {"ldm_with_pc", 1, S271, 0x00200000, 3, 2, I271, E271},
  {"bl_bx_lr", 1, S272, 0x00200000, 0, 3, I272, E272},
  {"blx_reg", 1, S273, 0x00200000, 0, 2, I273, E273},
  {"conditional_branch", 1, S274, 0x00200000, 2, 2, I274, E274},
  {"loop_sum", 1, S275, 0x00200000, 1, 2, I275, E275},
  {"cp15_tls_dmb", 1, S276, 0x00200000, 0, 2, I276, E276},
  {"arm_thumb_interwork", 2, S277, 0x00200000, 0, 2, I277, E277},
  {"thumb_alu_flags", 1, S278, 0x00200001, 0, 5, I278, E278},
  {"thumb_shift_ops", 1, S279, 0x00200001, 0, 5, I279, E279},
  {"thumb_alu_ops", 1, S280, 0x00200001, 0, 6, I280, E280},
  {"thumb_adc_sbc", 1, S281, 0x00200001, 0, 4, I281, E281},
  {"thumb_hireg", 1, S282, 0x00200001, 0, 3, I282, E282},
  {"thumb_ldst", 1, S283, 0x00200001, 3, 8, I283, E283},
  {"thumb_sp_rel", 1, S284, 0x00200001, 0, 4, I284, E284},
  {"thumb_ldr_literal_misaligned", 1, S285, 0x00200001, 0, 3, I285, E285},
  {"thumb_push_pop_ldm_stm", 1, S286, 0x00200001, 2, 7, I286, E286},
  {"pc_as_first_operand_with_register_shift", 1, S287, 0x00200000, 1, 1, I287, E287},
  {"ldm_pc_with_thumb_address", 2, S288, 0x00200000, 3, 2, I288, E288},
  {"thumb_bl_forward_8k", 2, S289, 0x00200001, 0, 2, I289, E289},
  {"thumb_bl_backward_8k", 2, S290, 0x00202001, 0, 2, I290, E290},
  {"thumb_branches", 1, S291, 0x00200001, 0, 3, I291, E291},
  {"thumb_ext_rev", 1, S292, 0x00200001, 0, 7, I292, E292},
  {"vfp_add_sub_mul_div_f32", 1, S293, 0x00200000, 3, 7, I293, E293},
  {"vfp_fma_family", 1, S294, 0x00200000, 6, 5, I294, E294},
  {"vfp_double_ops", 1, S295, 0x00200000, 4, 11, I295, E295},
  {"vfp_vmov_imm", 1, S296, 0x00200000, 0, 4, I296, E296},
  {"vfp_vmov_core", 1, S297, 0x00200000, 5, 9, I297, E297},
  {"vfp_vcmp_lt", 1, S298, 0x00200000, 2, 1, I298, E298},
  {"vfp_vcmp_gt", 1, S299, 0x00200000, 2, 1, I299, E299},
  {"vfp_vcmp_eq", 1, S300, 0x00200000, 2, 1, I300, E300},
  {"vfp_vcmp_un", 1, S301, 0x00200000, 2, 1, I301, E301},
  {"vfp_vcmp_zero", 1, S302, 0x00200000, 1, 1, I302, E302},
  {"vfp_vcvt_to_int_3p7", 1, S303, 0x00200000, 1, 2, I303, E303},
  {"vfp_vcvt_to_int_m3p7", 1, S304, 0x00200000, 1, 2, I304, E304},
  {"vfp_vcvt_to_int_2p5", 1, S305, 0x00200000, 1, 2, I305, E305},
  {"vfp_vcvt_to_int_10000000000p0", 1, S306, 0x00200000, 1, 2, I306, E306},
  {"vfp_vcvt_to_int_m10000000000p0", 1, S307, 0x00200000, 1, 2, I307, E307},
  {"vfp_vcvt_to_int_0p0", 1, S308, 0x00200000, 1, 2, I308, E308},
  {"vfp_vcvt_to_uint", 1, S309, 0x00200000, 2, 2, I309, E309},
  {"vfp_vcvt_from_int", 1, S310, 0x00200000, 2, 4, I310, E310},
  {"vfp_vcvt_nan_to_int", 1, S311, 0x00200000, 1, 1, I311, E311},
  {"vfp_vldr_vstr", 1, S312, 0x00200000, 5, 5, I312, E312},
  {"vfp_vldm_vstm", 1, S313, 0x00200000, 6, 11, I313, E313},
  {"vfp_vmrs_vmsr", 1, S314, 0x00200000, 1, 1, I314, E314},
  {"vfp_round_up", 1, S315, 0x00200000, 3, 1, I315, E315},
  {"vfp_round_down", 1, S316, 0x00200000, 3, 1, I316, E316},
  {"vfp_round_zero", 1, S317, 0x00200000, 5, 2, I317, E317},
  {"vfp_round_nearest", 1, S318, 0x00200000, 2, 1, I318, E318},
  {"vfp_round_up_negative", 1, S319, 0x00200000, 3, 1, I319, E319},
  {"vfp_flush_to_zero", 1, S320, 0x00200000, 3, 1, I320, E320},
  {"vfp_default_nan", 1, S321, 0x00200000, 3, 1, I321, E321},
  {"vfp_new_nan_is_default", 1, S322, 0x00200000, 2, 1, I322, E322},
  {"vfp_vector_add", 1, S323, 0x00200000, 6, 3, I323, E323},
  {"vfp_vector_scalar_src", 1, S324, 0x00200000, 5, 4, I324, E324},
  {"vfp_vector_stride2", 1, S325, 0x00200000, 4, 2, I325, E325},
  {"k_thread_join", 1, S326, 0x00200000, 1, 2, I326, E326},
  {"k_event_wakes_waiter", 1, S327, 0x00200000, 1, 4, I327, E327},
  {"k_wait_timeout", 1, S328, 0x00200000, 0, 1, I328, E328},
  {"k_wait_invalid_handle", 1, S329, 0x00200000, 0, 1, I329, E329},
  {"k_semaphore", 1, S330, 0x00200000, 3, 3, I330, E330},
  {"k_mutex", 1, S331, 0x00200000, 0, 4, I331, E331},
  {"k_mutex_released_on_thread_exit", 1, S332, 0x00200000, 0, 1, I332, E332},
  {"k_arbiter_equal_does_not_wait", 1, S333, 0x00200000, 1, 2, I333, E333},
  {"k_wait_handle_zero", 1, S334, 0x00200000, 0, 1, I334, E334},
  {"k_srv_name_prefix_is_not_the_service", 1, S335, 0x00200000, 1, 1, I335, E335},
  {"k_arbiter", 1, S336, 0x00200000, 0, 2, I336, E336},
  {"k_sleep_timing", 1, S337, 0x00200000, 0, 1, I337, E337},
  {"k_timer", 1, S338, 0x00200000, 0, 2, I338, E338},
  {"k_control_memory", 1, S339, 0x00200000, 0, 6, I339, E339},
  {"k_srv_ipc", 1, S340, 0x00200000, 1, 6, I340, E340},
  {"bench_loop", 1, S341, 0x00200000, 1, 1, I341, E341},
  {"k_unsupported_svc", 1, S342, 0x00200000, 0, 1, I342, E342},
};
enum { NCASES = 343 };
