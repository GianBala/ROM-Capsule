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

static const uint32_t W343_0[] = {0xE0902BA1, 0xEF000009};
static const Seg S343[] = {{0x00200000, 0, 2, W343_0}};
static const Op I343[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xAC235EAE}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E343[] = {{OP_R, 2, 0x159}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W344_0[] = {0xE0502681, 0xEF000009};
static const Seg S344[] = {{0x00200000, 0, 2, W344_0}};
static const Op I344[] = {{OP_R, 0, 0x9C6747FC}, {OP_R, 1, 0xE373AB75}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E344[] = {{OP_R, 2, 0x26F8A7FC}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W345_0[] = {0xE0702161, 0xEF000009};
static const Seg S345[] = {{0x00200000, 0, 2, W345_0}};
static const Op I345[] = {{OP_R, 0, 0x33C5A19A}, {OP_R, 1, 0x72635B40}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E345[] = {{OP_R, 2, 0xE8D33536}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W346_0[] = {0xE0B02AE1, 0xEF000009};
static const Seg S346[] = {{0x00200000, 0, 2, W346_0}};
static const Op I346[] = {{OP_R, 0, 0x1CADAD31}, {OP_R, 1, 0xBDE9B2F}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E346[] = {{OP_R, 2, 0x11872590}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W347_0[] = {0xE0D02061, 0xEF000009};
static const Seg S347[] = {{0x00200000, 0, 2, W347_0}};
static const Op I347[] = {{OP_R, 0, 0xEED1831E}, {OP_R, 1, 0x3D3263C3}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E347[] = {{OP_R, 2, 0xD038513C}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W348_0[] = {0xE0F025E1, 0xEF000009};
static const Seg S348[] = {{0x00200000, 0, 2, W348_0}};
static const Op I348[] = {{OP_R, 0, 0x91A023F1}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E348[] = {{OP_R, 2, 0x6E5FDC0D}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W349_0[] = {0xE0102581, 0xEF000009};
static const Seg S349[] = {{0x00200000, 0, 2, W349_0}};
static const Op I349[] = {{OP_R, 0, 0x2081DAD1}, {OP_R, 1, 0xBF010EB2}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E349[] = {{OP_R, 2, 0x19000}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W350_0[] = {0xE03024E1, 0xEF000009};
static const Seg S350[] = {{0x00200000, 0, 2, W350_0}};
static const Op I350[] = {{OP_R, 0, 0x19799887}, {OP_R, 1, 0x441B47C6}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E350[] = {{OP_R, 2, 0xFA5B9524}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W351_0[] = {0xE1902D01, 0xEF000009};
static const Seg S351[] = {{0x00200000, 0, 2, W351_0}};
static const Op I351[] = {{OP_R, 0, 0xF71F963E}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E351[] = {{OP_R, 2, 0xF71F963E}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W352_0[] = {0xE1D02341, 0xEF000009};
static const Seg S352[] = {{0x00200000, 0, 2, W352_0}};
static const Op I352[] = {{OP_R, 0, 0x9A6D50E7}, {OP_R, 1, 0xAE9AE3F3}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E352[] = {{OP_R, 2, 0x451060}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W353_0[] = {0xE1B02061, 0xEF000009};
static const Seg S353[] = {{0x00200000, 0, 2, W353_0}};
static const Op I353[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E353[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x50000000}, {0}};

static const uint32_t W354_0[] = {0xE1F02C81, 0xEF000009};
static const Seg S354[] = {{0x00200000, 0, 2, W354_0}};
static const Op I354[] = {{OP_R, 0, 0x329A94C8}, {OP_R, 1, 0x82E8EC7A}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E354[] = {{OP_R, 2, 0xBFFFFFF}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W355_0[] = {0xE1500061, 0xEF000009};
static const Seg S355[] = {{0x00200000, 0, 2, W355_0}};
static const Op I355[] = {{OP_R, 0, 0xC96FB9AE}, {OP_R, 1, 0xEB0ACE36}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E355[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W356_0[] = {0xE1700501, 0xEF000009};
static const Seg S356[] = {{0x00200000, 0, 2, W356_0}};
static const Op I356[] = {{OP_R, 0, 0xD59B792F}, {OP_R, 1, 0x3268BF8A}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E356[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W357_0[] = {0xE1100301, 0xEF000009};
static const Seg S357[] = {{0x00200000, 0, 2, W357_0}};
static const Op I357[] = {{OP_R, 0, 0xA34D02E5}, {OP_R, 1, 0x6E3EA0A1}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E357[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W358_0[] = {0xE1300881, 0xEF000009};
static const Seg S358[] = {{0x00200000, 0, 2, W358_0}};
static const Op I358[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x9746D86}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E358[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W359_0[] = {0xE09023A1, 0xEF000009};
static const Seg S359[] = {{0x00200000, 0, 2, W359_0}};
static const Op I359[] = {{OP_R, 0, 0x7F69C7AC}, {OP_R, 1, 0x8E4772E7}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E359[] = {{OP_R, 2, 0x80865691}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W360_0[] = {0xE0502061, 0xEF000009};
static const Seg S360[] = {{0x00200000, 0, 2, W360_0}};
static const Op I360[] = {{OP_R, 0, 0xD7309187}, {OP_R, 1, 0xAB5CF0C5}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E360[] = {{OP_R, 2, 0x1821925}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W361_0[] = {0xE0702941, 0xEF000009};
static const Seg S361[] = {{0x00200000, 0, 2, W361_0}};
static const Op I361[] = {{OP_R, 0, 0xE842E79F}, {OP_R, 1, 0x61399435}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E361[] = {{OP_R, 2, 0x17BD30AF}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W362_0[] = {0xE0B02061, 0xEF000009};
static const Seg S362[] = {{0x00200000, 0, 2, W362_0}};
static const Op I362[] = {{OP_R, 0, 0xB89F6846}, {OP_R, 1, 0x994FFBF6}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E362[] = {{OP_R, 2, 0x5476641}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W363_0[] = {0xE0D02DA1, 0xEF000009};
static const Seg S363[] = {{0x00200000, 0, 2, W363_0}};
static const Op I363[] = {{OP_R, 0, 0x4CCF8E08}, {OP_R, 1, 0xFC581D8F}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E363[] = {{OP_R, 2, 0x4CCF8DE8}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W364_0[] = {0xE0F02EA1, 0xEF000009};
static const Seg S364[] = {{0x00200000, 0, 2, W364_0}};
static const Op I364[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xF21B6507}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E364[] = {{OP_R, 2, 0x6}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W365_0[] = {0xE0102A61, 0xEF000009};
static const Seg S365[] = {{0x00200000, 0, 2, W365_0}};
static const Op I365[] = {{OP_R, 0, 0x44795923}, {OP_R, 1, 0x29A8ED1B}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E365[] = {{OP_R, 2, 0x4511002}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W366_0[] = {0xE0302801, 0xEF000009};
static const Seg S366[] = {{0x00200000, 0, 2, W366_0}};
static const Op I366[] = {{OP_R, 0, 0xC76D21A2}, {OP_R, 1, 0xAC2D896F}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E366[] = {{OP_R, 2, 0x4E0221A2}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W367_0[] = {0xE1902C21, 0xEF000009};
static const Seg S367[] = {{0x00200000, 0, 2, W367_0}};
static const Op I367[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x40679B1}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E367[] = {{OP_R, 2, 0x4}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W368_0[] = {0xE1D023E1, 0xEF000009};
static const Seg S368[] = {{0x00200000, 0, 2, W368_0}};
static const Op I368[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x95FFD313}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E368[] = {{OP_R, 2, 0x58D40059}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W369_0[] = {0xE1B02621, 0xEF000009};
static const Seg S369[] = {{0x00200000, 0, 2, W369_0}};
static const Op I369[] = {{OP_R, 0, 0xCE508764}, {OP_R, 1, 0x8753703D}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E369[] = {{OP_R, 2, 0x87537}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W370_0[] = {0xE1F02301, 0xEF000009};
static const Seg S370[] = {{0x00200000, 0, 2, W370_0}};
static const Op I370[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xEA746390}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E370[] = {{OP_R, 2, 0x62E71BFF}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W371_0[] = {0xE1500EE1, 0xEF000009};
static const Seg S371[] = {{0x00200000, 0, 2, W371_0}};
static const Op I371[] = {{OP_R, 0, 0xDFBE0BB0}, {OP_R, 1, 0x1367E27D}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E371[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W372_0[] = {0xE1700781, 0xEF000009};
static const Seg S372[] = {{0x00200000, 0, 2, W372_0}};
static const Op I372[] = {{OP_R, 0, 0x5CAEFA6D}, {OP_R, 1, 0x911F2F7B}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E372[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W373_0[] = {0xE1100DA1, 0xEF000009};
static const Seg S373[] = {{0x00200000, 0, 2, W373_0}};
static const Op I373[] = {{OP_R, 0, 0xE5871F5D}, {OP_R, 1, 0x4083DE7}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E373[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W374_0[] = {0xE13002E1, 0xEF000009};
static const Seg S374[] = {{0x00200000, 0, 2, W374_0}};
static const Op I374[] = {{OP_R, 0, 0x44283668}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E374[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W375_0[] = {0xE0902061, 0xEF000009};
static const Seg S375[] = {{0x00200000, 0, 2, W375_0}};
static const Op I375[] = {{OP_R, 0, 0xF43075CF}, {OP_R, 1, 0xF1249DFB}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E375[] = {{OP_R, 2, 0x6CC2C4CC}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W376_0[] = {0xE05029A1, 0xEF000009};
static const Seg S376[] = {{0x00200000, 0, 2, W376_0}};
static const Op I376[] = {{OP_R, 0, 0x75C7D275}, {OP_R, 1, 0xC6B7CE8B}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E376[] = {{OP_R, 2, 0x75C7B99F}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W377_0[] = {0xE0702001, 0xEF000009};
static const Seg S377[] = {{0x00200000, 0, 2, W377_0}};
static const Op I377[] = {{OP_R, 0, 0x4B0CB8B4}, {OP_R, 1, 0x4BCB9A27}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E377[] = {{OP_R, 2, 0xBEE173}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W378_0[] = {0xE0B02061, 0xEF000009};
static const Seg S378[] = {{0x00200000, 0, 2, W378_0}};
static const Op I378[] = {{OP_R, 0, 0xE5E5EFD8}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E378[] = {{OP_R, 2, 0xE5E5EFD8}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W379_0[] = {0xE0D02F21, 0xEF000009};
static const Seg S379[] = {{0x00200000, 0, 2, W379_0}};
static const Op I379[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x4A6715BD}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E379[] = {{OP_R, 2, 0x7FFFFFFE}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W380_0[] = {0xE0F02901, 0xEF000009};
static const Seg S380[] = {{0x00200000, 0, 2, W380_0}};
static const Op I380[] = {{OP_R, 0, 0x558ECC38}, {OP_R, 1, 0x4E260D16}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E380[] = {{OP_R, 2, 0xDEC933C7}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W381_0[] = {0xE0102F41, 0xEF000009};
static const Seg S381[] = {{0x00200000, 0, 2, W381_0}};
static const Op I381[] = {{OP_R, 0, 0x872FD99D}, {OP_R, 1, 0x90B41E0A}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E381[] = {{OP_R, 2, 0x872FD99C}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W382_0[] = {0xE0302821, 0xEF000009};
static const Seg S382[] = {{0x00200000, 0, 2, W382_0}};
static const Op I382[] = {{OP_R, 0, 0xE6FF9AB5}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E382[] = {{OP_R, 2, 0xE6FFE54A}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W383_0[] = {0xE1902F21, 0xEF000009};
static const Seg S383[] = {{0x00200000, 0, 2, W383_0}};
static const Op I383[] = {{OP_R, 0, 0xB1E2D507}, {OP_R, 1, 0xCFCAEC34}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E383[] = {{OP_R, 2, 0xB1E2D507}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W384_0[] = {0xE1D02141, 0xEF000009};
static const Seg S384[] = {{0x00200000, 0, 2, W384_0}};
static const Op I384[] = {{OP_R, 0, 0x8C46E642}, {OP_R, 1, 0xA0CB4718}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E384[] = {{OP_R, 2, 0x4442600}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W385_0[] = {0xE1B02541, 0xEF000009};
static const Seg S385[] = {{0x00200000, 0, 2, W385_0}};
static const Op I385[] = {{OP_R, 0, 0x244A37AA}, {OP_R, 1, 0x7029B71C}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E385[] = {{OP_R, 2, 0x1C0A6D}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W386_0[] = {0xE1F02941, 0xEF000009};
static const Seg S386[] = {{0x00200000, 0, 2, W386_0}};
static const Op I386[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x7864522E}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E386[] = {{OP_R, 2, 0xFFFFE1E6}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W387_0[] = {0xE1500061, 0xEF000009};
static const Seg S387[] = {{0x00200000, 0, 2, W387_0}};
static const Op I387[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xB2E8F630}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E387[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W388_0[] = {0xE1700F21, 0xEF000009};
static const Seg S388[] = {{0x00200000, 0, 2, W388_0}};
static const Op I388[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xAC90C789}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E388[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W389_0[] = {0xE1100901, 0xEF000009};
static const Seg S389[] = {{0x00200000, 0, 2, W389_0}};
static const Op I389[] = {{OP_R, 0, 0x9C1FD785}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E389[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W390_0[] = {0xE1300C01, 0xEF000009};
static const Seg S390[] = {{0x00200000, 0, 2, W390_0}};
static const Op I390[] = {{OP_R, 0, 0x95C2384E}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E390[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W391_0[] = {0xE0902861, 0xEF000009};
static const Seg S391[] = {{0x00200000, 0, 2, W391_0}};
static const Op I391[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x2AB7AC5C}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E391[] = {{OP_R, 2, 0xAC5C2AB7}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W392_0[] = {0xE0502061, 0xEF000009};
static const Seg S392[] = {{0x00200000, 0, 2, W392_0}};
static const Op I392[] = {{OP_R, 0, 0x60C4DE3C}, {OP_R, 1, 0x5E0A90BB}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E392[] = {{OP_R, 2, 0xB1BF95DF}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W393_0[] = {0xE0702D81, 0xEF000009};
static const Seg S393[] = {{0x00200000, 0, 2, W393_0}};
static const Op I393[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E393[] = {{OP_R, 2, 0x8000001}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W394_0[] = {0xE0B02E21, 0xEF000009};
static const Seg S394[] = {{0x00200000, 0, 2, W394_0}};
static const Op I394[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0xE3FA0C38}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E394[] = {{OP_R, 2, 0xF}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W395_0[] = {0xE0D021A1, 0xEF000009};
static const Seg S395[] = {{0x00200000, 0, 2, W395_0}};
static const Op I395[] = {{OP_R, 0, 0xF7A1C1F1}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E395[] = {{OP_R, 2, 0xE7A1C1F1}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W396_0[] = {0xE0F02561, 0xEF000009};
static const Seg S396[] = {{0x00200000, 0, 2, W396_0}};
static const Op I396[] = {{OP_R, 0, 0x3ED09047}, {OP_R, 1, 0xB37B84A4}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E396[] = {{OP_R, 2, 0xEA5C4E99}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W397_0[] = {0xE01024C1, 0xEF000009};
static const Seg S397[] = {{0x00200000, 0, 2, W397_0}};
static const Op I397[] = {{OP_R, 0, 0xAE08D848}, {OP_R, 1, 0x91601C2C}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E397[] = {{OP_R, 2, 0xAE089008}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W398_0[] = {0xE0302E01, 0xEF000009};
static const Seg S398[] = {{0x00200000, 0, 2, W398_0}};
static const Op I398[] = {{OP_R, 0, 0x71E2DA80}, {OP_R, 1, 0xD2457C3D}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E398[] = {{OP_R, 2, 0xA1E2DA80}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W399_0[] = {0xE1902501, 0xEF000009};
static const Seg S399[] = {{0x00200000, 0, 2, W399_0}};
static const Op I399[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E399[] = {{OP_R, 2, 0x80000000}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W400_0[] = {0xE1D02021, 0xEF000009};
static const Seg S400[] = {{0x00200000, 0, 2, W400_0}};
static const Op I400[] = {{OP_R, 0, 0x4EBD5740}, {OP_R, 1, 0xEFDA495B}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E400[] = {{OP_R, 2, 0x4EBD5740}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W401_0[] = {0xE1B024C1, 0xEF000009};
static const Seg S401[] = {{0x00200000, 0, 2, W401_0}};
static const Op I401[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0xD1BC3877}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E401[] = {{OP_R, 2, 0xFFE8DE1C}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W402_0[] = {0xE1F02061, 0xEF000009};
static const Seg S402[] = {{0x00200000, 0, 2, W402_0}};
static const Op I402[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0xBE05D5F0}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E402[] = {{OP_R, 2, 0xA0FD1507}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W403_0[] = {0xE1500061, 0xEF000009};
static const Seg S403[] = {{0x00200000, 0, 2, W403_0}};
static const Op I403[] = {{OP_R, 0, 0x95405564}, {OP_R, 1, 0x79235E7}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E403[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W404_0[] = {0xE1700061, 0xEF000009};
static const Seg S404[] = {{0x00200000, 0, 2, W404_0}};
static const Op I404[] = {{OP_R, 0, 0xE29301D0}, {OP_R, 1, 0x5E9ABABE}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E404[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W405_0[] = {0xE11004C1, 0xEF000009};
static const Seg S405[] = {{0x00200000, 0, 2, W405_0}};
static const Op I405[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xC76CFEDC}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E405[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W406_0[] = {0xE1300241, 0xEF000009};
static const Seg S406[] = {{0x00200000, 0, 2, W406_0}};
static const Op I406[] = {{OP_R, 0, 0xDF2D53E5}, {OP_R, 1, 0x27C15700}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E406[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W407_0[] = {0xE0902061, 0xEF000009};
static const Seg S407[] = {{0x00200000, 0, 2, W407_0}};
static const Op I407[] = {{OP_R, 0, 0xD86C86EB}, {OP_R, 1, 0xB42A5332}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E407[] = {{OP_R, 2, 0x3281B084}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W408_0[] = {0xE05020A1, 0xEF000009};
static const Seg S408[] = {{0x00200000, 0, 2, W408_0}};
static const Op I408[] = {{OP_R, 0, 0xDA45E38C}, {OP_R, 1, 0xF10ECE0B}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E408[] = {{OP_R, 2, 0x61BE7C87}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W409_0[] = {0xE0702DC1, 0xEF000009};
static const Seg S409[] = {{0x00200000, 0, 2, W409_0}};
static const Op I409[] = {{OP_R, 0, 0x68BF41C0}, {OP_R, 1, 0xBA3FA759}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E409[] = {{OP_R, 2, 0x9740BE37}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W410_0[] = {0xE0B02061, 0xEF000009};
static const Seg S410[] = {{0x00200000, 0, 2, W410_0}};
static const Op I410[] = {{OP_R, 0, 0x812169FF}, {OP_R, 1, 0x72FC84B8}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E410[] = {{OP_R, 2, 0x3A9FAC5C}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W411_0[] = {0xE0D02341, 0xEF000009};
static const Seg S411[] = {{0x00200000, 0, 2, W411_0}};
static const Op I411[] = {{OP_R, 0, 0xF55FD7DA}, {OP_R, 1, 0x5E1A1D18}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E411[] = {{OP_R, 2, 0xF3E76F66}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W412_0[] = {0xE0F02BE1, 0xEF000009};
static const Seg S412[] = {{0x00200000, 0, 2, W412_0}};
static const Op I412[] = {{OP_R, 0, 0xDDDED7CD}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E412[] = {{OP_R, 2, 0x22212933}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W413_0[] = {0xE01025E1, 0xEF000009};
static const Seg S413[] = {{0x00200000, 0, 2, W413_0}};
static const Op I413[] = {{OP_R, 0, 0xA64DCE7F}, {OP_R, 1, 0xB5DF054A}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E413[] = {{OP_R, 2, 0xA0448A60}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W414_0[] = {0xE0302421, 0xEF000009};
static const Seg S414[] = {{0x00200000, 0, 2, W414_0}};
static const Op I414[] = {{OP_R, 0, 0xCC809D7C}, {OP_R, 1, 0xAA285056}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E414[] = {{OP_R, 2, 0xCC2AB52C}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W415_0[] = {0xE1902041, 0xEF000009};
static const Seg S415[] = {{0x00200000, 0, 2, W415_0}};
static const Op I415[] = {{OP_R, 0, 0x2C0495F5}, {OP_R, 1, 0x6F75BE39}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E415[] = {{OP_R, 2, 0x2C0495F5}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W416_0[] = {0xE1D024C1, 0xEF000009};
static const Seg S416[] = {{0x00200000, 0, 2, W416_0}};
static const Op I416[] = {{OP_R, 0, 0x2A48C609}, {OP_R, 1, 0xDD5E02D8}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E416[] = {{OP_R, 2, 0x4008}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W417_0[] = {0xE1B02E61, 0xEF000009};
static const Seg S417[] = {{0x00200000, 0, 2, W417_0}};
static const Op I417[] = {{OP_R, 0, 0xC9000C8B}, {OP_R, 1, 0x1037CD16}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E417[] = {{OP_R, 2, 0x37CD161}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W418_0[] = {0xE1F021A1, 0xEF000009};
static const Seg S418[] = {{0x00200000, 0, 2, W418_0}};
static const Op I418[] = {{OP_R, 0, 0xAE2DF23}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E418[] = {{OP_R, 2, 0xFFFFFFFF}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W419_0[] = {0xE1500061, 0xEF000009};
static const Seg S419[] = {{0x00200000, 0, 2, W419_0}};
static const Op I419[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x1A9F43E5}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E419[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W420_0[] = {0xE1700061, 0xEF000009};
static const Seg S420[] = {{0x00200000, 0, 2, W420_0}};
static const Op I420[] = {{OP_R, 0, 0x8439F15E}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E420[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W421_0[] = {0xE1100BA1, 0xEF000009};
static const Seg S421[] = {{0x00200000, 0, 2, W421_0}};
static const Op I421[] = {{OP_R, 0, 0x43B9605D}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E421[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x50000000}, {0}};

static const uint32_t W422_0[] = {0xE1300061, 0xEF000009};
static const Seg S422[] = {{0x00200000, 0, 2, W422_0}};
static const Op I422[] = {{OP_R, 0, 0xCF5CDDCC}, {OP_R, 1, 0x98B4A570}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E422[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W423_0[] = {0xE09027A1, 0xEF000009};
static const Seg S423[] = {{0x00200000, 0, 2, W423_0}};
static const Op I423[] = {{OP_R, 0, 0x1A0CED8}, {OP_R, 1, 0x810B2A2A}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E423[] = {{OP_R, 2, 0x1A1D0EE}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W424_0[] = {0xE0502DC1, 0xEF000009};
static const Seg S424[] = {{0x00200000, 0, 2, W424_0}};
static const Op I424[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0xFCEDBA8F}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E424[] = {{OP_R, 2, 0x1}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W425_0[] = {0xE0702061, 0xEF000009};
static const Seg S425[] = {{0x00200000, 0, 2, W425_0}};
static const Op I425[] = {{OP_R, 0, 0x901B5675}, {OP_R, 1, 0x1E57E2C7}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E425[] = {{OP_R, 2, 0x7F109AEE}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W426_0[] = {0xE0B02C01, 0xEF000009};
static const Seg S426[] = {{0x00200000, 0, 2, W426_0}};
static const Op I426[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x266A9312}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E426[] = {{OP_R, 2, 0x12000000}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W427_0[] = {0xE0D02381, 0xEF000009};
static const Seg S427[] = {{0x00200000, 0, 2, W427_0}};
static const Op I427[] = {{OP_R, 0, 0xF3C56013}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E427[] = {{OP_R, 2, 0xF3C56013}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W428_0[] = {0xE0F029A1, 0xEF000009};
static const Seg S428[] = {{0x00200000, 0, 2, W428_0}};
static const Op I428[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x3AACB7CA}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E428[] = {{OP_R, 2, 0x755}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W429_0[] = {0xE0102501, 0xEF000009};
static const Seg S429[] = {{0x00200000, 0, 2, W429_0}};
static const Op I429[] = {{OP_R, 0, 0x1C11BA30}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E429[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x40000000}, {0}};

static const uint32_t W430_0[] = {0xE0302661, 0xEF000009};
static const Seg S430[] = {{0x00200000, 0, 2, W430_0}};
static const Op I430[] = {{OP_R, 0, 0xAB0EEA8C}, {OP_R, 1, 0x1583777E}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E430[] = {{OP_R, 2, 0xDCEFB2BB}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W431_0[] = {0xE1902261, 0xEF000009};
static const Seg S431[] = {{0x00200000, 0, 2, W431_0}};
static const Op I431[] = {{OP_R, 0, 0x963A7468}, {OP_R, 1, 0xA32B7850}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E431[] = {{OP_R, 2, 0x9E3AF7ED}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W432_0[] = {0xE1D02DC1, 0xEF000009};
static const Seg S432[] = {{0x00200000, 0, 2, W432_0}};
static const Op I432[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x7FBA0D24}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E432[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x70000000}, {0}};

static const uint32_t W433_0[] = {0xE1B027E1, 0xEF000009};
static const Seg S433[] = {{0x00200000, 0, 2, W433_0}};
static const Op I433[] = {{OP_R, 0, 0x358B2D97}, {OP_R, 1, 0x591FC309}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E433[] = {{OP_R, 2, 0x8612B23F}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W434_0[] = {0xE1F02441, 0xEF000009};
static const Seg S434[] = {{0x00200000, 0, 2, W434_0}};
static const Op I434[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x9023F440}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E434[] = {{OP_R, 2, 0x6FDC0B}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W435_0[] = {0xE1500841, 0xEF000009};
static const Seg S435[] = {{0x00200000, 0, 2, W435_0}};
static const Op I435[] = {{OP_R, 0, 0xFADA0540}, {OP_R, 1, 0xB7CEF589}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E435[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W436_0[] = {0xE1700C41, 0xEF000009};
static const Seg S436[] = {{0x00200000, 0, 2, W436_0}};
static const Op I436[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x7CA3D3A1}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E436[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W437_0[] = {0xE11007C1, 0xEF000009};
static const Seg S437[] = {{0x00200000, 0, 2, W437_0}};
static const Op I437[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0xA60CAF7E}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E437[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W438_0[] = {0xE13005C1, 0xEF000009};
static const Seg S438[] = {{0x00200000, 0, 2, W438_0}};
static const Op I438[] = {{OP_R, 0, 0xF20E0E64}, {OP_R, 1, 0x747B5A6F}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E438[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W439_0[] = {0xE0902061, 0xEF000009};
static const Seg S439[] = {{0x00200000, 0, 2, W439_0}};
static const Op I439[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E439[] = {{OP_R, 2, 0xBFFFFFFE}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W440_0[] = {0xE0502CE1, 0xEF000009};
static const Seg S440[] = {{0x00200000, 0, 2, W440_0}};
static const Op I440[] = {{OP_R, 0, 0x8AEF180A}, {OP_R, 1, 0xFE54834E}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E440[] = {{OP_R, 2, 0x60AD708B}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W441_0[] = {0xE0702FA1, 0xEF000009};
static const Seg S441[] = {{0x00200000, 0, 2, W441_0}};
static const Op I441[] = {{OP_R, 0, 0x633FC56B}, {OP_R, 1, 0x3FA3460B}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E441[] = {{OP_R, 2, 0x9CC03A95}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W442_0[] = {0xE0B02E81, 0xEF000009};
static const Seg S442[] = {{0x00200000, 0, 2, W442_0}};
static const Op I442[] = {{OP_R, 0, 0xF653B476}, {OP_R, 1, 0xAA374901}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E442[] = {{OP_R, 2, 0x1653B476}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W443_0[] = {0xE0D024E1, 0xEF000009};
static const Seg S443[] = {{0x00200000, 0, 2, W443_0}};
static const Op I443[] = {{OP_R, 0, 0x17E0CB81}, {OP_R, 1, 0x6A41D32}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E443[] = {{OP_R, 2, 0x7EDD7973}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W444_0[] = {0xE0F023C1, 0xEF000009};
static const Seg S444[] = {{0x00200000, 0, 2, W444_0}};
static const Op I444[] = {{OP_R, 0, 0xED2281CB}, {OP_R, 1, 0x6765FFB9}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E444[] = {{OP_R, 2, 0x13AC4A34}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W445_0[] = {0xE01024A1, 0xEF000009};
static const Seg S445[] = {{0x00200000, 0, 2, W445_0}};
static const Op I445[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x7832A378}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E445[] = {{OP_R, 2, 0x3C1951}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W446_0[] = {0xE0302321, 0xEF000009};
static const Seg S446[] = {{0x00200000, 0, 2, W446_0}};
static const Op I446[] = {{OP_R, 0, 0x9CB2F06}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E446[] = {{OP_R, 2, 0x9CB2F06}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W447_0[] = {0xE19026A1, 0xEF000009};
static const Seg S447[] = {{0x00200000, 0, 2, W447_0}};
static const Op I447[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x8AEF11EE}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E447[] = {{OP_R, 2, 0xFFFFFFFF}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W448_0[] = {0xE1D02B61, 0xEF000009};
static const Seg S448[] = {{0x00200000, 0, 2, W448_0}};
static const Op I448[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0xF590B8D9}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E448[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x50000000}, {0}};

static const uint32_t W449_0[] = {0xE1B02061, 0xEF000009};
static const Seg S449[] = {{0x00200000, 0, 2, W449_0}};
static const Op I449[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x919510AD}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E449[] = {{OP_R, 2, 0xC8CA8856}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W450_0[] = {0xE1F02FC1, 0xEF000009};
static const Seg S450[] = {{0x00200000, 0, 2, W450_0}};
static const Op I450[] = {{OP_R, 0, 0x90A7D01}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E450[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x60000000}, {0}};

static const uint32_t W451_0[] = {0xE15005E1, 0xEF000009};
static const Seg S451[] = {{0x00200000, 0, 2, W451_0}};
static const Op I451[] = {{OP_R, 0, 0xCFD31DC7}, {OP_R, 1, 0xA7F3D2EB}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E451[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W452_0[] = {0xE17001C1, 0xEF000009};
static const Seg S452[] = {{0x00200000, 0, 2, W452_0}};
static const Op I452[] = {{OP_R, 0, 0x2255B210}, {OP_R, 1, 0xD8B83A52}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E452[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W453_0[] = {0xE11003E1, 0xEF000009};
static const Seg S453[] = {{0x00200000, 0, 2, W453_0}};
static const Op I453[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0xA6414F6}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E453[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W454_0[] = {0xE1300061, 0xEF000009};
static const Seg S454[] = {{0x00200000, 0, 2, W454_0}};
static const Op I454[] = {{OP_R, 0, 0xBD111A44}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E454[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W455_0[] = {0xE0902461, 0xEF000009};
static const Seg S455[] = {{0x00200000, 0, 2, W455_0}};
static const Op I455[] = {{OP_R, 0, 0x9DC0BBDB}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E455[] = {{OP_R, 2, 0x9E40BBDB}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W456_0[] = {0xE0502DA1, 0xEF000009};
static const Seg S456[] = {{0x00200000, 0, 2, W456_0}};
static const Op I456[] = {{OP_R, 0, 0xD6B5A5F1}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E456[] = {{OP_R, 2, 0xD6B5A5E1}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W457_0[] = {0xE0702721, 0xEF000009};
static const Seg S457[] = {{0x00200000, 0, 2, W457_0}};
static const Op I457[] = {{OP_R, 0, 0xF76792F0}, {OP_R, 1, 0xA7872F56}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E457[] = {{OP_R, 2, 0x89B0B2C}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W458_0[] = {0xE0B02061, 0xEF000009};
static const Seg S458[] = {{0x00200000, 0, 2, W458_0}};
static const Op I458[] = {{OP_R, 0, 0x68EAFBF1}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E458[] = {{OP_R, 2, 0x68EAFBF1}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W459_0[] = {0xE0D024E1, 0xEF000009};
static const Seg S459[] = {{0x00200000, 0, 2, W459_0}};
static const Op I459[] = {{OP_R, 0, 0xE5555391}, {OP_R, 1, 0x16729910}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E459[] = {{OP_R, 2, 0x5D4A1A44}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W460_0[] = {0xE0F02061, 0xEF000009};
static const Seg S460[] = {{0x00200000, 0, 2, W460_0}};
static const Op I460[] = {{OP_R, 0, 0xB8E2539}, {OP_R, 1, 0xA96B67F}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E460[] = {{OP_R, 2, 0xF9BD3605}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W461_0[] = {0xE0102D21, 0xEF000009};
static const Seg S461[] = {{0x00200000, 0, 2, W461_0}};
static const Op I461[] = {{OP_R, 0, 0x492DEB67}, {OP_R, 1, 0x14152BC0}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E461[] = {{OP_R, 2, 0x5}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W462_0[] = {0xE0302A81, 0xEF000009};
static const Seg S462[] = {{0x00200000, 0, 2, W462_0}};
static const Op I462[] = {{OP_R, 0, 0x8F6E9DB5}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E462[] = {{OP_R, 2, 0x8F6E9DB5}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W463_0[] = {0xE1902361, 0xEF000009};
static const Seg S463[] = {{0x00200000, 0, 2, W463_0}};
static const Op I463[] = {{OP_R, 0, 0xB09733E7}, {OP_R, 1, 0xECB1CB13}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E463[] = {{OP_R, 2, 0xFFB7F7EF}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W464_0[] = {0xE1D02B21, 0xEF000009};
static const Seg S464[] = {{0x00200000, 0, 2, W464_0}};
static const Op I464[] = {{OP_R, 0, 0x3356BC79}, {OP_R, 1, 0xB61D40AB}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E464[] = {{OP_R, 2, 0x3356BC21}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W465_0[] = {0xE1B02061, 0xEF000009};
static const Seg S465[] = {{0x00200000, 0, 2, W465_0}};
static const Op I465[] = {{OP_R, 0, 0x39C5E154}, {OP_R, 1, 0x666ABEE1}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E465[] = {{OP_R, 2, 0xB3355F70}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W466_0[] = {0xE1F02201, 0xEF000009};
static const Seg S466[] = {{0x00200000, 0, 2, W466_0}};
static const Op I466[] = {{OP_R, 0, 0x176E5307}, {OP_R, 1, 0xA830D7CC}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E466[] = {{OP_R, 2, 0x7CF2833F}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W467_0[] = {0xE1500BE1, 0xEF000009};
static const Seg S467[] = {{0x00200000, 0, 2, W467_0}};
static const Op I467[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x45B594FA}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E467[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W468_0[] = {0xE1700AE1, 0xEF000009};
static const Seg S468[] = {{0x00200000, 0, 2, W468_0}};
static const Op I468[] = {{OP_R, 0, 0x5365098E}, {OP_R, 1, 0xDE284CE7}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E468[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W469_0[] = {0xE1100F41, 0xEF000009};
static const Seg S469[] = {{0x00200000, 0, 2, W469_0}};
static const Op I469[] = {{OP_R, 0, 0x8914E5E1}, {OP_R, 1, 0xB32CDA8D}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E469[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W470_0[] = {0xE1300B01, 0xEF000009};
static const Seg S470[] = {{0x00200000, 0, 2, W470_0}};
static const Op I470[] = {{OP_R, 0, 0xE89BE66E}, {OP_R, 1, 0x66052E8}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E470[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W471_0[] = {0xE0902DA1, 0xEF000009};
static const Seg S471[] = {{0x00200000, 0, 2, W471_0}};
static const Op I471[] = {{OP_R, 0, 0x3C310399}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E471[] = {{OP_R, 2, 0x3C3103A8}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W472_0[] = {0xE0502061, 0xEF000009};
static const Seg S472[] = {{0x00200000, 0, 2, W472_0}};
static const Op I472[] = {{OP_R, 0, 0xE45E3D52}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E472[] = {{OP_R, 2, 0x645E3D52}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W473_0[] = {0xE0702281, 0xEF000009};
static const Seg S473[] = {{0x00200000, 0, 2, W473_0}};
static const Op I473[] = {{OP_R, 0, 0x399944BE}, {OP_R, 1, 0x7B6C616C}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E473[] = {{OP_R, 2, 0x33F2E8C2}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W474_0[] = {0xE0B02CE1, 0xEF000009};
static const Seg S474[] = {{0x00200000, 0, 2, W474_0}};
static const Op I474[] = {{OP_R, 0, 0x6F47DECE}, {OP_R, 1, 0x53E13876}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E474[] = {{OP_R, 2, 0x5FE419F7}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W475_0[] = {0xE0D021E1, 0xEF000009};
static const Seg S475[] = {{0x00200000, 0, 2, W475_0}};
static const Op I475[] = {{OP_R, 0, 0xFF500EB}, {OP_R, 1, 0x80696BFE}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E475[] = {{OP_R, 2, 0x3FE7D36C}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W476_0[] = {0xE0F020E1, 0xEF000009};
static const Seg S476[] = {{0x00200000, 0, 2, W476_0}};
static const Op I476[] = {{OP_R, 0, 0xD1C5EBC2}, {OP_R, 1, 0xC336FE32}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E476[] = {{OP_R, 2, 0x8FD59356}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W477_0[] = {0xE0102081, 0xEF000009};
static const Seg S477[] = {{0x00200000, 0, 2, W477_0}};
static const Op I477[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x3A962DE3}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E477[] = {{OP_R, 2, 0x752C5BC6}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W478_0[] = {0xE0302061, 0xEF000009};
static const Seg S478[] = {{0x00200000, 0, 2, W478_0}};
static const Op I478[] = {{OP_R, 0, 0x485E1B8C}, {OP_R, 1, 0xA0AD9698}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E478[] = {{OP_R, 2, 0x9808D0C0}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W479_0[] = {0xE1902061, 0xEF000009};
static const Seg S479[] = {{0x00200000, 0, 2, W479_0}};
static const Op I479[] = {{OP_R, 0, 0x7AC46E2C}, {OP_R, 1, 0x84A2ADC}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E479[] = {{OP_R, 2, 0x7EE57F6E}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W480_0[] = {0xE1D02FC1, 0xEF000009};
static const Seg S480[] = {{0x00200000, 0, 2, W480_0}};
static const Op I480[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x313FF38}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E480[] = {{OP_R, 2, 0x80000000}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W481_0[] = {0xE1B02001, 0xEF000009};
static const Seg S481[] = {{0x00200000, 0, 2, W481_0}};
static const Op I481[] = {{OP_R, 0, 0xD2014A3C}, {OP_R, 1, 0xBA3E3B6D}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E481[] = {{OP_R, 2, 0xBA3E3B6D}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W482_0[] = {0xE1F028E1, 0xEF000009};
static const Seg S482[] = {{0x00200000, 0, 2, W482_0}};
static const Op I482[] = {{OP_R, 0, 0x215D1199}, {OP_R, 1, 0x1C84538E}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E482[] = {{OP_R, 2, 0xD638F1BD}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W483_0[] = {0xE15008E1, 0xEF000009};
static const Seg S483[] = {{0x00200000, 0, 2, W483_0}};
static const Op I483[] = {{OP_R, 0, 0x2BD7BE85}, {OP_R, 1, 0xA93C98B2}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E483[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W484_0[] = {0xE1700D01, 0xEF000009};
static const Seg S484[] = {{0x00200000, 0, 2, W484_0}};
static const Op I484[] = {{OP_R, 0, 0x152EEC94}, {OP_R, 1, 0xB10F932F}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E484[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W485_0[] = {0xE11001C1, 0xEF000009};
static const Seg S485[] = {{0x00200000, 0, 2, W485_0}};
static const Op I485[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x4BE281F1}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E485[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x50000000}, {0}};

static const uint32_t W486_0[] = {0xE1300381, 0xEF000009};
static const Seg S486[] = {{0x00200000, 0, 2, W486_0}};
static const Op I486[] = {{OP_R, 0, 0xD0001044}, {OP_R, 1, 0x152A3D03}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E486[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W487_0[] = {0xE0902C41, 0xEF000009};
static const Seg S487[] = {{0x00200000, 0, 2, W487_0}};
static const Op I487[] = {{OP_R, 0, 0x6B61F95E}, {OP_R, 1, 0xCC7CD49D}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E487[] = {{OP_R, 2, 0x6B61F92A}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W488_0[] = {0xE0502901, 0xEF000009};
static const Seg S488[] = {{0x00200000, 0, 2, W488_0}};
static const Op I488[] = {{OP_R, 0, 0xF0D80A16}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E488[] = {{OP_R, 2, 0xF0D80A16}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W489_0[] = {0xE0702AC1, 0xEF000009};
static const Seg S489[] = {{0x00200000, 0, 2, W489_0}};
static const Op I489[] = {{OP_R, 0, 0xF5ED2643}, {OP_R, 1, 0x26AE6A44}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E489[] = {{OP_R, 2, 0xA12DAF2}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W490_0[] = {0xE0B02061, 0xEF000009};
static const Seg S490[] = {{0x00200000, 0, 2, W490_0}};
static const Op I490[] = {{OP_R, 0, 0xBE18747C}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E490[] = {{OP_R, 2, 0xBE18747C}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W491_0[] = {0xE0D02061, 0xEF000009};
static const Seg S491[] = {{0x00200000, 0, 2, W491_0}};
static const Op I491[] = {{OP_R, 0, 0xC2CEDBB5}, {OP_R, 1, 0x3C05227}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E491[] = {{OP_R, 2, 0x40EEB2A2}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W492_0[] = {0xE0F021E1, 0xEF000009};
static const Seg S492[] = {{0x00200000, 0, 2, W492_0}};
static const Op I492[] = {{OP_R, 0, 0x67FB68F5}, {OP_R, 1, 0x8620A0C}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E492[] = {{OP_R, 2, 0x1910D84B}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W493_0[] = {0xE0102641, 0xEF000009};
static const Seg S493[] = {{0x00200000, 0, 2, W493_0}};
static const Op I493[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x55078EFD}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E493[] = {{OP_R, 2, 0x55078}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W494_0[] = {0xE0302561, 0xEF000009};
static const Seg S494[] = {{0x00200000, 0, 2, W494_0}};
static const Op I494[] = {{OP_R, 0, 0x7F45A378}, {OP_R, 1, 0xE813E049}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E494[] = {{OP_R, 2, 0x6D3FA780}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W495_0[] = {0xE19024A1, 0xEF000009};
static const Seg S495[] = {{0x00200000, 0, 2, W495_0}};
static const Op I495[] = {{OP_R, 0, 0x1624104B}, {OP_R, 1, 0x2D04C281}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E495[] = {{OP_R, 2, 0x1636926B}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W496_0[] = {0xE1D02761, 0xEF000009};
static const Seg S496[] = {{0x00200000, 0, 2, W496_0}};
static const Op I496[] = {{OP_R, 0, 0xEB5E2437}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E496[] = {{OP_R, 2, 0x20000}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W497_0[] = {0xE1B02381, 0xEF000009};
static const Seg S497[] = {{0x00200000, 0, 2, W497_0}};
static const Op I497[] = {{OP_R, 0, 0xBB3B5CF1}, {OP_R, 1, 0x9B49A46B}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E497[] = {{OP_R, 2, 0xA4D23580}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W498_0[] = {0xE1F023C1, 0xEF000009};
static const Seg S498[] = {{0x00200000, 0, 2, W498_0}};
static const Op I498[] = {{OP_R, 0, 0xA2269BD5}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E498[] = {{OP_R, 2, 0xFF000000}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W499_0[] = {0xE1500361, 0xEF000009};
static const Seg S499[] = {{0x00200000, 0, 2, W499_0}};
static const Op I499[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E499[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W500_0[] = {0xE1700261, 0xEF000009};
static const Seg S500[] = {{0x00200000, 0, 2, W500_0}};
static const Op I500[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x93DBB984}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E500[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W501_0[] = {0xE1100761, 0xEF000009};
static const Seg S501[] = {{0x00200000, 0, 2, W501_0}};
static const Op I501[] = {{OP_R, 0, 0x6EC3C73D}, {OP_R, 1, 0x8545AEEC}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E501[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W502_0[] = {0xE1300E21, 0xEF000009};
static const Seg S502[] = {{0x00200000, 0, 2, W502_0}};
static const Op I502[] = {{OP_R, 0, 0x4B0E9288}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E502[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W503_0[] = {0xE0902AE1, 0xEF000009};
static const Seg S503[] = {{0x00200000, 0, 2, W503_0}};
static const Op I503[] = {{OP_R, 0, 0xAC4F7207}, {OP_R, 1, 0xEE1DD2FC}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E503[] = {{OP_R, 2, 0x9AE75977}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W504_0[] = {0xE05029E1, 0xEF000009};
static const Seg S504[] = {{0x00200000, 0, 2, W504_0}};
static const Op I504[] = {{OP_R, 0, 0x7A3D7854}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E504[] = {{OP_R, 2, 0x7A3D5854}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W505_0[] = {0xE0702481, 0xEF000009};
static const Seg S505[] = {{0x00200000, 0, 2, W505_0}};
static const Op I505[] = {{OP_R, 0, 0x8028EBD6}, {OP_R, 1, 0x368C56FA}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E505[] = {{OP_R, 2, 0x9885082A}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W506_0[] = {0xE0B02EC1, 0xEF000009};
static const Seg S506[] = {{0x00200000, 0, 2, W506_0}};
static const Op I506[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xD5FB9046}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E506[] = {{OP_R, 2, 0xFFFFFFFE}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W507_0[] = {0xE0D02061, 0xEF000009};
static const Seg S507[] = {{0x00200000, 0, 2, W507_0}};
static const Op I507[] = {{OP_R, 0, 0xD7248ACF}, {OP_R, 1, 0xE7919E6E}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E507[] = {{OP_R, 2, 0x635BBB97}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W508_0[] = {0xE0F02841, 0xEF000009};
static const Seg S508[] = {{0x00200000, 0, 2, W508_0}};
static const Op I508[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E508[] = {{OP_R, 2, 0x80000000}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W509_0[] = {0xE0102EE1, 0xEF000009};
static const Seg S509[] = {{0x00200000, 0, 2, W509_0}};
static const Op I509[] = {{OP_R, 0, 0xBD9168C4}, {OP_R, 1, 0xF426D44B}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E509[] = {{OP_R, 2, 0xA1102044}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W510_0[] = {0xE03023E1, 0xEF000009};
static const Seg S510[] = {{0x00200000, 0, 2, W510_0}};
static const Op I510[] = {{OP_R, 0, 0x90FA3852}, {OP_R, 1, 0x3FF84791}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E510[] = {{OP_R, 2, 0xB285C8DD}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W511_0[] = {0xE1902061, 0xEF000009};
static const Seg S511[] = {{0x00200000, 0, 2, W511_0}};
static const Op I511[] = {{OP_R, 0, 0x5416BFB3}, {OP_R, 1, 0x27D802EC}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E511[] = {{OP_R, 2, 0x57FEBFF7}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W512_0[] = {0xE1D02B41, 0xEF000009};
static const Seg S512[] = {{0x00200000, 0, 2, W512_0}};
static const Op I512[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E512[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x70000000}, {0}};

static const uint32_t W513_0[] = {0xE1B02061, 0xEF000009};
static const Seg S513[] = {{0x00200000, 0, 2, W513_0}};
static const Op I513[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0xFF777530}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E513[] = {{OP_R, 2, 0xFFBBBA98}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W514_0[] = {0xE1F02A81, 0xEF000009};
static const Seg S514[] = {{0x00200000, 0, 2, W514_0}};
static const Op I514[] = {{OP_R, 0, 0x2A2D8EAB}, {OP_R, 1, 0xAD8A22E9}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E514[] = {{OP_R, 2, 0xA2DFFFFF}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W515_0[] = {0xE1500061, 0xEF000009};
static const Seg S515[] = {{0x00200000, 0, 2, W515_0}};
static const Op I515[] = {{OP_R, 0, 0xC3399B10}, {OP_R, 1, 0xDA7504B0}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E515[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W516_0[] = {0xE17009C1, 0xEF000009};
static const Seg S516[] = {{0x00200000, 0, 2, W516_0}};
static const Op I516[] = {{OP_R, 0, 0x766055E0}, {OP_R, 1, 0x95928FDB}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E516[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W517_0[] = {0xE1100781, 0xEF000009};
static const Seg S517[] = {{0x00200000, 0, 2, W517_0}};
static const Op I517[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x1B8ABF19}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E517[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x70000000}, {0}};

static const uint32_t W518_0[] = {0xE1300A21, 0xEF000009};
static const Seg S518[] = {{0x00200000, 0, 2, W518_0}};
static const Op I518[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xD72E5E50}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E518[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W519_0[] = {0xE09028E1, 0xEF000009};
static const Seg S519[] = {{0x00200000, 0, 2, W519_0}};
static const Op I519[] = {{OP_R, 0, 0xE5635F80}, {OP_R, 1, 0xDEDC64C0}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E519[] = {{OP_R, 2, 0x17C3CEEE}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W520_0[] = {0xE0502061, 0xEF000009};
static const Seg S520[] = {{0x00200000, 0, 2, W520_0}};
static const Op I520[] = {{OP_R, 0, 0x5ACE270D}, {OP_R, 1, 0xDD57AB5F}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E520[] = {{OP_R, 2, 0x6C22515E}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W521_0[] = {0xE0702061, 0xEF000009};
static const Seg S521[] = {{0x00200000, 0, 2, W521_0}};
static const Op I521[] = {{OP_R, 0, 0xDB7822A}, {OP_R, 1, 0xCDBB5C72}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E521[] = {{OP_R, 2, 0x59262C0F}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W522_0[] = {0xE0B029C1, 0xEF000009};
static const Seg S522[] = {{0x00200000, 0, 2, W522_0}};
static const Op I522[] = {{OP_R, 0, 0x9F047DDC}, {OP_R, 1, 0x7171ED4D}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E522[] = {{OP_R, 2, 0x9F048C0B}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W523_0[] = {0xE0D02061, 0xEF000009};
static const Seg S523[] = {{0x00200000, 0, 2, W523_0}};
static const Op I523[] = {{OP_R, 0, 0x229A0786}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E523[] = {{OP_R, 2, 0xA29A0786}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W524_0[] = {0xE0F020C1, 0xEF000009};
static const Seg S524[] = {{0x00200000, 0, 2, W524_0}};
static const Op I524[] = {{OP_R, 0, 0xA8751C94}, {OP_R, 1, 0xD6CB0170}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E524[] = {{OP_R, 2, 0x42F06423}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W525_0[] = {0xE01026C1, 0xEF000009};
static const Seg S525[] = {{0x00200000, 0, 2, W525_0}};
static const Op I525[] = {{OP_R, 0, 0xE169EA26}, {OP_R, 1, 0x20437745}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E525[] = {{OP_R, 2, 0x10202}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W526_0[] = {0xE03029A1, 0xEF000009};
static const Seg S526[] = {{0x00200000, 0, 2, W526_0}};
static const Op I526[] = {{OP_R, 0, 0x7938FEEB}, {OP_R, 1, 0xBD9780A5}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E526[] = {{OP_R, 2, 0x7938E959}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W527_0[] = {0xE1902061, 0xEF000009};
static const Seg S527[] = {{0x00200000, 0, 2, W527_0}};
static const Op I527[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x91149178}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E527[] = {{OP_R, 2, 0xC88A48BD}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W528_0[] = {0xE1D02861, 0xEF000009};
static const Seg S528[] = {{0x00200000, 0, 2, W528_0}};
static const Op I528[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E528[] = {{OP_R, 2, 0xFFFF7FFF}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W529_0[] = {0xE1B02DE1, 0xEF000009};
static const Seg S529[] = {{0x00200000, 0, 2, W529_0}};
static const Op I529[] = {{OP_R, 0, 0x318E0536}, {OP_R, 1, 0x90878EF5}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E529[] = {{OP_R, 2, 0x10F1DEB2}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W530_0[] = {0xE1F021E1, 0xEF000009};
static const Seg S530[] = {{0x00200000, 0, 2, W530_0}};
static const Op I530[] = {{OP_R, 0, 0x68B47503}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0}, {0}};
static const Op E530[] = {{OP_R, 2, 0x10000000}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W531_0[] = {0xE1500061, 0xEF000009};
static const Seg S531[] = {{0x00200000, 0, 2, W531_0}};
static const Op I531[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0xA5163702}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E531[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W532_0[] = {0xE1700E81, 0xEF000009};
static const Seg S532[] = {{0x00200000, 0, 2, W532_0}};
static const Op I532[] = {{OP_R, 0, 0x77AEE040}, {OP_R, 1, 0xC084BA1A}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E532[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W533_0[] = {0xE1100761, 0xEF000009};
static const Seg S533[] = {{0x00200000, 0, 2, W533_0}};
static const Op I533[] = {{OP_R, 0, 0x34DE393C}, {OP_R, 1, 0x2A0C84EF}, {OP_R, 2, 0x12345678}, {OP_C, 0xE0000000, 0}, {0}};
static const Op E533[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W534_0[] = {0xE1300061, 0xEF000009};
static const Seg S534[] = {{0x00200000, 0, 2, W534_0}};
static const Op I534[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0xC8AEE6E9}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E534[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W535_0[] = {0xE0902B81, 0xEF000009};
static const Seg S535[] = {{0x00200000, 0, 2, W535_0}};
static const Op I535[] = {{OP_R, 0, 0x8F5CF94}, {OP_R, 1, 0x16B37C7B}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E535[] = {{OP_R, 2, 0x4675CF94}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W536_0[] = {0xE0502CA1, 0xEF000009};
static const Seg S536[] = {{0x00200000, 0, 2, W536_0}};
static const Op I536[] = {{OP_R, 0, 0x2BA882F0}, {OP_R, 1, 0x827D5EB1}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E536[] = {{OP_R, 2, 0x2BA882AF}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W537_0[] = {0xE0702061, 0xEF000009};
static const Seg S537[] = {{0x00200000, 0, 2, W537_0}};
static const Op I537[] = {{OP_R, 0, 0x92C67D81}, {OP_R, 1, 0xC54ABF5F}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E537[] = {{OP_R, 2, 0x4FDEE22E}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W538_0[] = {0xE0B02181, 0xEF000009};
static const Seg S538[] = {{0x00200000, 0, 2, W538_0}};
static const Op I538[] = {{OP_R, 0, 0x3DECD6D3}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E538[] = {{OP_R, 2, 0x3DECD6CB}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W539_0[] = {0xE0D02401, 0xEF000009};
static const Seg S539[] = {{0x00200000, 0, 2, W539_0}};
static const Op I539[] = {{OP_R, 0, 0x4D932971}, {OP_R, 1, 0x345905E5}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E539[] = {{OP_R, 2, 0xF48D4470}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W540_0[] = {0xE0F02C81, 0xEF000009};
static const Seg S540[] = {{0x00200000, 0, 2, W540_0}};
static const Op I540[] = {{OP_R, 0, 0xEA7E9B6C}, {OP_R, 1, 0xF1A7C068}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E540[] = {{OP_R, 2, 0xE5816493}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W541_0[] = {0xE0102081, 0xEF000009};
static const Seg S541[] = {{0x00200000, 0, 2, W541_0}};
static const Op I541[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E541[] = {{OP_R, 2, 0x80000000}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W542_0[] = {0xE0302061, 0xEF000009};
static const Seg S542[] = {{0x00200000, 0, 2, W542_0}};
static const Op I542[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x7755808D}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E542[] = {{OP_R, 2, 0xBBAAC046}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W543_0[] = {0xE1902601, 0xEF000009};
static const Seg S543[] = {{0x00200000, 0, 2, W543_0}};
static const Op I543[] = {{OP_R, 0, 0x9F5102A}, {OP_R, 1, 0x141CCFE6}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E543[] = {{OP_R, 2, 0xCDFF702A}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W544_0[] = {0xE1D02BC1, 0xEF000009};
static const Seg S544[] = {{0x00200000, 0, 2, W544_0}};
static const Op I544[] = {{OP_R, 0, 0x2AE5AF21}, {OP_R, 1, 0x5883C959}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E544[] = {{OP_R, 2, 0x2AE5AF00}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W545_0[] = {0xE1B02A61, 0xEF000009};
static const Seg S545[] = {{0x00200000, 0, 2, W545_0}};
static const Op I545[] = {{OP_R, 0, 0x81D60122}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E545[] = {{OP_R, 2, 0x800}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W546_0[] = {0xE1F02061, 0xEF000009};
static const Seg S546[] = {{0x00200000, 0, 2, W546_0}};
static const Op I546[] = {{OP_R, 0, 0x9165517D}, {OP_R, 1, 0x0}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E546[] = {{OP_R, 2, 0xFFFFFFFF}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W547_0[] = {0xE1500D81, 0xEF000009};
static const Seg S547[] = {{0x00200000, 0, 2, W547_0}};
static const Op I547[] = {{OP_R, 0, 0x2E4AC405}, {OP_R, 1, 0x1E962D62}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E547[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W548_0[] = {0xE1700AC1, 0xEF000009};
static const Seg S548[] = {{0x00200000, 0, 2, W548_0}};
static const Op I548[] = {{OP_R, 0, 0x262CAEE1}, {OP_R, 1, 0x5A6FA526}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E548[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W549_0[] = {0xE1100261, 0xEF000009};
static const Seg S549[] = {{0x00200000, 0, 2, W549_0}};
static const Op I549[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E549[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W550_0[] = {0xE1300E81, 0xEF000009};
static const Seg S550[] = {{0x00200000, 0, 2, W550_0}};
static const Op I550[] = {{OP_R, 0, 0xBBFCB4A2}, {OP_R, 1, 0x725650C0}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E550[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W551_0[] = {0xE0902A01, 0xEF000009};
static const Seg S551[] = {{0x00200000, 0, 2, W551_0}};
static const Op I551[] = {{OP_R, 0, 0xC20EF60C}, {OP_R, 1, 0x82B42C9A}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E551[] = {{OP_R, 2, 0x8BAEF60C}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W552_0[] = {0xE05021E1, 0xEF000009};
static const Seg S552[] = {{0x00200000, 0, 2, W552_0}};
static const Op I552[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xDF48AB82}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E552[] = {{OP_R, 2, 0xA416EA91}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W553_0[] = {0xE0702B01, 0xEF000009};
static const Seg S553[] = {{0x00200000, 0, 2, W553_0}};
static const Op I553[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xD97868EC}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E553[] = {{OP_R, 2, 0x3AFFFFFF}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W554_0[] = {0xE0B02E21, 0xEF000009};
static const Seg S554[] = {{0x00200000, 0, 2, W554_0}};
static const Op I554[] = {{OP_R, 0, 0xA013E0E5}, {OP_R, 1, 0xA84ADA3B}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E554[] = {{OP_R, 2, 0xA013E0F0}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W555_0[] = {0xE0D02061, 0xEF000009};
static const Seg S555[] = {{0x00200000, 0, 2, W555_0}};
static const Op I555[] = {{OP_R, 0, 0xE6D35064}, {OP_R, 1, 0xD605AD1D}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E555[] = {{OP_R, 2, 0x7BD079D5}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W556_0[] = {0xE0F02661, 0xEF000009};
static const Seg S556[] = {{0x00200000, 0, 2, W556_0}};
static const Op I556[] = {{OP_R, 0, 0x937BB4B4}, {OP_R, 1, 0xE8E2549D}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E556[] = {{OP_R, 2, 0xB662D970}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W557_0[] = {0xE0102321, 0xEF000009};
static const Seg S557[] = {{0x00200000, 0, 2, W557_0}};
static const Op I557[] = {{OP_R, 0, 0xF01B98D2}, {OP_R, 1, 0xC202E719}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E557[] = {{OP_R, 2, 0x80890}, {OP_C, 0xF0000000, 0x10000000}, {0}};

static const uint32_t W558_0[] = {0xE0302061, 0xEF000009};
static const Seg S558[] = {{0x00200000, 0, 2, W558_0}};
static const Op I558[] = {{OP_R, 0, 0xAE168F51}, {OP_R, 1, 0x3142A38B}, {OP_R, 2, 0x12345678}, {OP_C, 0xB0000000, 0}, {0}};
static const Op E558[] = {{OP_R, 2, 0x36B7DE94}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W559_0[] = {0xE1902061, 0xEF000009};
static const Seg S559[] = {{0x00200000, 0, 2, W559_0}};
static const Op I559[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x3BE22285}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E559[] = {{OP_R, 2, 0x1DF11143}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W560_0[] = {0xE1D02181, 0xEF000009};
static const Seg S560[] = {{0x00200000, 0, 2, W560_0}};
static const Op I560[] = {{OP_R, 0, 0xF010E6AF}, {OP_R, 1, 0x3F382F61}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E560[] = {{OP_R, 2, 0x1084A7}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W561_0[] = {0xE1B02641, 0xEF000009};
static const Seg S561[] = {{0x00200000, 0, 2, W561_0}};
static const Op I561[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x9C4B4A2B}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E561[] = {{OP_R, 2, 0xFFF9C4B4}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W562_0[] = {0xE1F02021, 0xEF000009};
static const Seg S562[] = {{0x00200000, 0, 2, W562_0}};
static const Op I562[] = {{OP_R, 0, 0x14114BAD}, {OP_R, 1, 0xD9631585}, {OP_R, 2, 0x12345678}, {OP_C, 0x30000000, 0}, {0}};
static const Op E562[] = {{OP_R, 2, 0xFFFFFFFF}, {OP_C, 0xF0000000, 0xB0000000}, {0}};

static const uint32_t W563_0[] = {0xE1500561, 0xEF000009};
static const Seg S563[] = {{0x00200000, 0, 2, W563_0}};
static const Op I563[] = {{OP_R, 0, 0x2880B73A}, {OP_R, 1, 0x3AA6B26E}, {OP_R, 2, 0x12345678}, {OP_C, 0x60000000, 0}, {0}};
static const Op E563[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W564_0[] = {0xE1700D81, 0xEF000009};
static const Seg S564[] = {{0x00200000, 0, 2, W564_0}};
static const Op I564[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x8C6670E5}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E564[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W565_0[] = {0xE1100301, 0xEF000009};
static const Seg S565[] = {{0x00200000, 0, 2, W565_0}};
static const Op I565[] = {{OP_R, 0, 0xDEF94EDD}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0x40000000, 0}, {0}};
static const Op E565[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0xA0000000}, {0}};

static const uint32_t W566_0[] = {0xE1300181, 0xEF000009};
static const Seg S566[] = {{0x00200000, 0, 2, W566_0}};
static const Op I566[] = {{OP_R, 0, 0xD5E3EF18}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E566[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W567_0[] = {0xE0902FE1, 0xEF000009};
static const Seg S567[] = {{0x00200000, 0, 2, W567_0}};
static const Op I567[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x72FF7582}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E567[] = {{OP_R, 2, 0xE5FEEB04}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W568_0[] = {0xE05021C1, 0xEF000009};
static const Seg S568[] = {{0x00200000, 0, 2, W568_0}};
static const Op I568[] = {{OP_R, 0, 0x35606588}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E568[] = {{OP_R, 2, 0x45606588}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W569_0[] = {0xE07021E1, 0xEF000009};
static const Seg S569[] = {{0x00200000, 0, 2, W569_0}};
static const Op I569[] = {{OP_R, 0, 0x91C2D331}, {OP_R, 1, 0x45D48E1E}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E569[] = {{OP_R, 2, 0x36F7BE92}, {OP_C, 0xF0000000, 0x20000000}, {0}};

static const uint32_t W570_0[] = {0xE0B02521, 0xEF000009};
static const Seg S570[] = {{0x00200000, 0, 2, W570_0}};
static const Op I570[] = {{OP_R, 0, 0xB01ED969}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0x70000000, 0}, {0}};
static const Op E570[] = {{OP_R, 2, 0xB01ED96A}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W571_0[] = {0xE0D02181, 0xEF000009};
static const Seg S571[] = {{0x00200000, 0, 2, W571_0}};
static const Op I571[] = {{OP_R, 0, 0x6AEA5784}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E571[] = {{OP_R, 2, 0x6AEA578B}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W572_0[] = {0xE0F02681, 0xEF000009};
static const Seg S572[] = {{0x00200000, 0, 2, W572_0}};
static const Op I572[] = {{OP_R, 0, 0x9A309C30}, {OP_R, 1, 0xA2EBBB7C}, {OP_R, 2, 0x12345678}, {OP_C, 0xC0000000, 0}, {0}};
static const Op E572[] = {{OP_R, 2, 0xDD3EE3CF}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W573_0[] = {0xE01025C1, 0xEF000009};
static const Seg S573[] = {{0x00200000, 0, 2, W573_0}};
static const Op I573[] = {{OP_R, 0, 0xF5D0F08B}, {OP_R, 1, 0x961E08B0}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E573[] = {{OP_R, 2, 0xF5D0C081}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W574_0[] = {0xE03024C1, 0xEF000009};
static const Seg S574[] = {{0x00200000, 0, 2, W574_0}};
static const Op I574[] = {{OP_R, 0, 0xB47451E6}, {OP_R, 1, 0xBAF516E3}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E574[] = {{OP_R, 2, 0x4BA92B6D}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W575_0[] = {0xE1902061, 0xEF000009};
static const Seg S575[] = {{0x00200000, 0, 2, W575_0}};
static const Op I575[] = {{OP_R, 0, 0xA8E84B51}, {OP_R, 1, 0xEB1765A4}, {OP_R, 2, 0x12345678}, {OP_C, 0x80000000, 0}, {0}};
static const Op E575[] = {{OP_R, 2, 0xFDEBFBD3}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W576_0[] = {0xE1D028C1, 0xEF000009};
static const Seg S576[] = {{0x00200000, 0, 2, W576_0}};
static const Op I576[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0xE26BFFEE}, {OP_R, 2, 0x12345678}, {OP_C, 0x90000000, 0}, {0}};
static const Op E576[] = {{OP_R, 2, 0x0}, {OP_C, 0xF0000000, 0x70000000}, {0}};

static const uint32_t W577_0[] = {0xE1B02381, 0xEF000009};
static const Seg S577[] = {{0x00200000, 0, 2, W577_0}};
static const Op I577[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x1}, {OP_R, 2, 0x12345678}, {OP_C, 0x20000000, 0}, {0}};
static const Op E577[] = {{OP_R, 2, 0x80}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W578_0[] = {0xE1F02061, 0xEF000009};
static const Seg S578[] = {{0x00200000, 0, 2, W578_0}};
static const Op I578[] = {{OP_R, 0, 0x609B2A5E}, {OP_R, 1, 0xCC01093A}, {OP_R, 2, 0x12345678}, {OP_C, 0x10000000, 0}, {0}};
static const Op E578[] = {{OP_R, 2, 0x99FF7B62}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W579_0[] = {0xE1500761, 0xEF000009};
static const Seg S579[] = {{0x00200000, 0, 2, W579_0}};
static const Op I579[] = {{OP_R, 0, 0x91778AB5}, {OP_R, 1, 0xED895517}, {OP_R, 2, 0x12345678}, {OP_C, 0x0, 0}, {0}};
static const Op E579[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x30000000}, {0}};

static const uint32_t W580_0[] = {0xE1700D21, 0xEF000009};
static const Seg S580[] = {{0x00200000, 0, 2, W580_0}};
static const Op I580[] = {{OP_R, 0, 0xB2EBD3B9}, {OP_R, 1, 0xA1258F2B}, {OP_R, 2, 0x12345678}, {OP_C, 0x50000000, 0}, {0}};
static const Op E580[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x80000000}, {0}};

static const uint32_t W581_0[] = {0xE11002A1, 0xEF000009};
static const Seg S581[] = {{0x00200000, 0, 2, W581_0}};
static const Op I581[] = {{OP_R, 0, 0x65A8207A}, {OP_R, 1, 0x84C26C81}, {OP_R, 2, 0x12345678}, {OP_C, 0xA0000000, 0}, {0}};
static const Op E581[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x0}, {0}};

static const uint32_t W582_0[] = {0xE1300061, 0xEF000009};
static const Seg S582[] = {{0x00200000, 0, 2, W582_0}};
static const Op I582[] = {{OP_R, 0, 0xED296559}, {OP_R, 1, 0x5FCBB42A}, {OP_R, 2, 0x12345678}, {OP_C, 0xD0000000, 0}, {0}};
static const Op E582[] = {{OP_R, 2, 0x12345678}, {OP_C, 0xF0000000, 0x90000000}, {0}};

static const uint32_t W583_0[] = {0xE0832190, 0xEF000009};
static const Seg S583[] = {{0x00200000, 0, 2, W583_0}};
static const Op I583[] = {{OP_R, 0, 0x9A7C40D3}, {OP_R, 1, 0xA7E377CD}, {OP_R, 2, 0x7FD564E7}, {OP_R, 3, 0xE2399449}, {0}};
static const Op E583[] = {{OP_R, 2, 0x97BAFDF7}, {OP_R, 3, 0x655052C2}, {0}};

static const uint32_t W584_0[] = {0xE0C32190, 0xEF000009};
static const Seg S584[] = {{0x00200000, 0, 2, W584_0}};
static const Op I584[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x3D930493}, {OP_R, 3, 0xF42E49EB}, {0}};
static const Op E584[] = {{OP_R, 2, 0x1}, {OP_R, 3, 0x0}, {0}};

static const uint32_t W585_0[] = {0xE0A32190, 0xEF000009};
static const Seg S585[] = {{0x00200000, 0, 2, W585_0}};
static const Op I585[] = {{OP_R, 0, 0xD35F819D}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0xCAC9FF9B}, {OP_R, 3, 0x27675B95}, {0}};
static const Op E585[] = {{OP_R, 2, 0x4AC9FF9B}, {OP_R, 3, 0x91171C64}, {0}};

static const uint32_t W586_0[] = {0xE0E32190, 0xEF000009};
static const Seg S586[] = {{0x00200000, 0, 2, W586_0}};
static const Op I586[] = {{OP_R, 0, 0x2B36A771}, {OP_R, 1, 0x1}, {OP_R, 2, 0x6D615C07}, {OP_R, 3, 0x1EAC1994}, {0}};
static const Op E586[] = {{OP_R, 2, 0x98980378}, {OP_R, 3, 0x1EAC1994}, {0}};

static const uint32_t W587_0[] = {0xE0832190, 0xEF000009};
static const Seg S587[] = {{0x00200000, 0, 2, W587_0}};
static const Op I587[] = {{OP_R, 0, 0xA15F41C2}, {OP_R, 1, 0x8C772A58}, {OP_R, 2, 0x27F468D7}, {OP_R, 3, 0x5E4B9BE3}, {0}};
static const Op E587[] = {{OP_R, 2, 0xC2B66EB0}, {OP_R, 3, 0x588B35EE}, {0}};

static const uint32_t W588_0[] = {0xE0C32190, 0xEF000009};
static const Seg S588[] = {{0x00200000, 0, 2, W588_0}};
static const Op I588[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x4E636383}, {OP_R, 2, 0x25FA469D}, {OP_R, 3, 0x578EF9D8}, {0}};
static const Op E588[] = {{OP_R, 2, 0x319C9C7D}, {OP_R, 3, 0x2731B1C1}, {0}};

static const uint32_t W589_0[] = {0xE0A32190, 0xEF000009};
static const Seg S589[] = {{0x00200000, 0, 2, W589_0}};
static const Op I589[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x10614256}, {OP_R, 2, 0x41E30A8F}, {OP_R, 3, 0x790BF506}, {0}};
static const Op E589[] = {{OP_R, 2, 0x41E30A8F}, {OP_R, 3, 0x790BF506}, {0}};

static const uint32_t W590_0[] = {0xE0E32190, 0xEF000009};
static const Seg S590[] = {{0x00200000, 0, 2, W590_0}};
static const Op I590[] = {{OP_R, 0, 0xA43CCEF}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0xBCFBCE88}, {OP_R, 3, 0x8FFE8276}, {0}};
static const Op E590[] = {{OP_R, 2, 0xB2B80199}, {OP_R, 3, 0x8FFE8276}, {0}};

static const uint32_t W591_0[] = {0xE0832190, 0xEF000009};
static const Seg S591[] = {{0x00200000, 0, 2, W591_0}};
static const Op I591[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0xA8B87D85}, {OP_R, 2, 0x7AF7C060}, {OP_R, 3, 0xD0FE60E4}, {0}};
static const Op E591[] = {{OP_R, 2, 0xD747827B}, {OP_R, 3, 0x545C3EC1}, {0}};

static const uint32_t W592_0[] = {0xE0C32190, 0xEF000009};
static const Seg S592[] = {{0x00200000, 0, 2, W592_0}};
static const Op I592[] = {{OP_R, 0, 0xA9502727}, {OP_R, 1, 0x468B285B}, {OP_R, 2, 0x17A8F8BC}, {OP_R, 3, 0x65809635}, {0}};
static const Op E592[] = {{OP_R, 2, 0xA1C902DD}, {OP_R, 3, 0xE81CCB8F}, {0}};

static const uint32_t W593_0[] = {0xE0A32190, 0xEF000009};
static const Seg S593[] = {{0x00200000, 0, 2, W593_0}};
static const Op I593[] = {{OP_R, 0, 0x46FC9B80}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0xB6E694E1}, {OP_R, 3, 0xAB3C9D1F}, {0}};
static const Op E593[] = {{OP_R, 2, 0x6FE9F961}, {OP_R, 3, 0xCEBAEADF}, {0}};

static const uint32_t W594_0[] = {0xE0E32190, 0xEF000009};
static const Seg S594[] = {{0x00200000, 0, 2, W594_0}};
static const Op I594[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x5295AEE3}, {OP_R, 2, 0x14294128}, {OP_R, 3, 0xFE9873A0}, {0}};
static const Op E594[] = {{OP_R, 2, 0x14294128}, {OP_R, 3, 0xFE9873A0}, {0}};

static const uint32_t W595_0[] = {0xE0832190, 0xEF000009};
static const Seg S595[] = {{0x00200000, 0, 2, W595_0}};
static const Op I595[] = {{OP_R, 0, 0x697F4F44}, {OP_R, 1, 0xCA4862}, {OP_R, 2, 0x59B1D79D}, {OP_R, 3, 0x8CC91ED4}, {0}};
static const Op E595[] = {{OP_R, 2, 0xBCAF7808}, {OP_R, 3, 0x535C48}, {0}};

static const uint32_t W596_0[] = {0xE0C32190, 0xEF000009};
static const Seg S596[] = {{0x00200000, 0, 2, W596_0}};
static const Op I596[] = {{OP_R, 0, 0xBBE90A87}, {OP_R, 1, 0x12BED897}, {OP_R, 2, 0x4B692F39}, {OP_R, 3, 0xEC59E611}, {0}};
static const Op E596[] = {{OP_R, 2, 0xC5891DA1}, {OP_R, 3, 0xFB03A017}, {0}};

static const uint32_t W597_0[] = {0xE0A32190, 0xEF000009};
static const Seg S597[] = {{0x00200000, 0, 2, W597_0}};
static const Op I597[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0x9EE356F2}, {OP_R, 2, 0x94CAACFD}, {OP_R, 3, 0x59EB741F}, {0}};
static const Op E597[] = {{OP_R, 2, 0xF5E7560B}, {OP_R, 3, 0xF8CECB10}, {0}};

static const uint32_t W598_0[] = {0xE0E32190, 0xEF000009};
static const Seg S598[] = {{0x00200000, 0, 2, W598_0}};
static const Op I598[] = {{OP_R, 0, 0x32B4115F}, {OP_R, 1, 0x7E24A4A0}, {OP_R, 2, 0xAA9D1A88}, {OP_R, 3, 0xF3CAE8F0}, {0}};
static const Op E598[] = {{OP_R, 2, 0xE9A4D1E8}, {OP_R, 3, 0xCC6CB6A}, {0}};

static const uint32_t W599_0[] = {0xE0832190, 0xEF000009};
static const Seg S599[] = {{0x00200000, 0, 2, W599_0}};
static const Op I599[] = {{OP_R, 0, 0x432B5AD3}, {OP_R, 1, 0x3194BF60}, {OP_R, 2, 0xBEB1D7BD}, {OP_R, 3, 0xCB6DE5A4}, {0}};
static const Op E599[] = {{OP_R, 2, 0x6E017C20}, {OP_R, 3, 0xD0253A9}, {0}};

static const uint32_t W600_0[] = {0xE0C32190, 0xEF000009};
static const Seg S600[] = {{0x00200000, 0, 2, W600_0}};
static const Op I600[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x4184F440}, {OP_R, 3, 0xCB7162F5}, {0}};
static const Op E600[] = {{OP_R, 2, 0x80000000}, {OP_R, 3, 0xC0000000}, {0}};

static const uint32_t W601_0[] = {0xE0A32190, 0xEF000009};
static const Seg S601[] = {{0x00200000, 0, 2, W601_0}};
static const Op I601[] = {{OP_R, 0, 0x47CB6F06}, {OP_R, 1, 0x413BE0D5}, {OP_R, 2, 0x32AF4910}, {OP_R, 3, 0x9A9447D6}, {0}};
static const Op E601[] = {{OP_R, 2, 0xC79E90E}, {OP_R, 3, 0xACDFB9F7}, {0}};

static const uint32_t W602_0[] = {0xE0E32190, 0xEF000009};
static const Seg S602[] = {{0x00200000, 0, 2, W602_0}};
static const Op I602[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x627836C9}, {OP_R, 2, 0x70CE40B6}, {OP_R, 3, 0x5B94BD5A}, {0}};
static const Op E602[] = {{OP_R, 2, 0xF0CE40B6}, {OP_R, 3, 0x2A58A1F5}, {0}};

static const uint32_t W603_0[] = {0xE0832190, 0xEF000009};
static const Seg S603[] = {{0x00200000, 0, 2, W603_0}};
static const Op I603[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x641E7A2E}, {OP_R, 2, 0x393D9477}, {OP_R, 3, 0xBB2D00EF}, {0}};
static const Op E603[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x320F3D17}, {0}};

static const uint32_t W604_0[] = {0xE0C32190, 0xEF000009};
static const Seg S604[] = {{0x00200000, 0, 2, W604_0}};
static const Op I604[] = {{OP_R, 0, 0xDD645DD5}, {OP_R, 1, 0x721326FE}, {OP_R, 2, 0xBB6E02E}, {OP_R, 3, 0x46F830AD}, {0}};
static const Op E604[] = {{OP_R, 2, 0x6051B756}, {OP_R, 3, 0xF0941AF6}, {0}};

static const uint32_t W605_0[] = {0xE0A32190, 0xEF000009};
static const Seg S605[] = {{0x00200000, 0, 2, W605_0}};
static const Op I605[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x7DF97E9E}, {OP_R, 2, 0x41FE9FC8}, {OP_R, 3, 0xD2BC00C3}, {0}};
static const Op E605[] = {{OP_R, 2, 0xC405212A}, {OP_R, 3, 0x11B8C011}, {0}};

static const uint32_t W606_0[] = {0xE0E32190, 0xEF000009};
static const Seg S606[] = {{0x00200000, 0, 2, W606_0}};
static const Op I606[] = {{OP_R, 0, 0x5850E022}, {OP_R, 1, 0x91A71188}, {OP_R, 2, 0x2A023A28}, {OP_R, 3, 0x75C0168F}, {0}};
static const Op E606[] = {{OP_R, 2, 0xEC098E38}, {OP_R, 3, 0x4FAEA82E}, {0}};

static const uint32_t W607_0[] = {0xE0832190, 0xEF000009};
static const Seg S607[] = {{0x00200000, 0, 2, W607_0}};
static const Op I607[] = {{OP_R, 0, 0x2313923B}, {OP_R, 1, 0x2BBB77EA}, {OP_R, 2, 0xF40E4C2C}, {OP_R, 3, 0xC4B140B4}, {0}};
static const Op E607[] = {{OP_R, 2, 0xE2F616EE}, {OP_R, 3, 0x5FDF949}, {0}};

static const uint32_t W608_0[] = {0xE0C32190, 0xEF000009};
static const Seg S608[] = {{0x00200000, 0, 2, W608_0}};
static const Op I608[] = {{OP_R, 0, 0xD0712208}, {OP_R, 1, 0xD092D5DD}, {OP_R, 2, 0x348E0092}, {OP_R, 3, 0x11AC2173}, {0}};
static const Op E608[] = {{OP_R, 2, 0xFB8B08E8}, {OP_R, 3, 0x8CF8268}, {0}};

static const uint32_t W609_0[] = {0xE0A32190, 0xEF000009};
static const Seg S609[] = {{0x00200000, 0, 2, W609_0}};
static const Op I609[] = {{OP_R, 0, 0xCCB19577}, {OP_R, 1, 0xF3B018B0}, {OP_R, 2, 0x1E58C5C}, {OP_R, 3, 0x2A6BEFC9}, {0}};
static const Op E609[] = {{OP_R, 2, 0x18CF762C}, {OP_R, 3, 0xED454E7D}, {0}};

static const uint32_t W610_0[] = {0xE0E32190, 0xEF000009};
static const Seg S610[] = {{0x00200000, 0, 2, W610_0}};
static const Op I610[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x43D79A22}, {OP_R, 2, 0x57B2BDC}, {OP_R, 3, 0xEC5CFEFE}, {0}};
static const Op E610[] = {{OP_R, 2, 0x57B2BDC}, {OP_R, 3, 0xCA7131ED}, {0}};

static const uint32_t W611_0[] = {0xE0832190, 0xEF000009};
static const Seg S611[] = {{0x00200000, 0, 2, W611_0}};
static const Op I611[] = {{OP_R, 0, 0xB25F34CB}, {OP_R, 1, 0xB0D2939F}, {OP_R, 2, 0xD10459D3}, {OP_R, 3, 0x64A005A3}, {0}};
static const Op E611[] = {{OP_R, 2, 0x52F85B15}, {OP_R, 3, 0x7B342D40}, {0}};

static const uint32_t W612_0[] = {0xE0C32190, 0xEF000009};
static const Seg S612[] = {{0x00200000, 0, 2, W612_0}};
static const Op I612[] = {{OP_R, 0, 0x2363FD49}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x3DEE76B8}, {OP_R, 3, 0x5C639E28}, {0}};
static const Op E612[] = {{OP_R, 2, 0x5C9C02B7}, {OP_R, 3, 0x11B1FEA4}, {0}};

static const uint32_t W613_0[] = {0xE0A32190, 0xEF000009};
static const Seg S613[] = {{0x00200000, 0, 2, W613_0}};
static const Op I613[] = {{OP_R, 0, 0xB65391C4}, {OP_R, 1, 0x568B1A2F}, {OP_R, 2, 0x76870DAE}, {OP_R, 3, 0x9A623C59}, {0}};
static const Op E613[] = {{OP_R, 2, 0x6A18B8AA}, {OP_R, 3, 0xD8056157}, {0}};

static const uint32_t W614_0[] = {0xE0E32190, 0xEF000009};
static const Seg S614[] = {{0x00200000, 0, 2, W614_0}};
static const Op I614[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x350A0599}, {OP_R, 3, 0xACF5F8EC}, {0}};
static const Op E614[] = {{OP_R, 2, 0xB50A0599}, {OP_R, 3, 0xACF5F8EC}, {0}};

static const uint32_t W615_0[] = {0xE0832190, 0xEF000009};
static const Seg S615[] = {{0x00200000, 0, 2, W615_0}};
static const Op I615[] = {{OP_R, 0, 0x9F0CE44A}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0xAE640524}, {OP_R, 3, 0x6BB4A8B3}, {0}};
static const Op E615[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x4F867225}, {0}};

static const uint32_t W616_0[] = {0xE0C32190, 0xEF000009};
static const Seg S616[] = {{0x00200000, 0, 2, W616_0}};
static const Op I616[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0xE18A95E6}, {OP_R, 3, 0xAF629C4C}, {0}};
static const Op E616[] = {{OP_R, 2, 0x80000000}, {OP_R, 3, 0xFFFFFFFF}, {0}};

static const uint32_t W617_0[] = {0xE0A32190, 0xEF000009};
static const Seg S617[] = {{0x00200000, 0, 2, W617_0}};
static const Op I617[] = {{OP_R, 0, 0xFCCA47CE}, {OP_R, 1, 0x5E493309}, {OP_R, 2, 0xD9C71458}, {OP_R, 3, 0xB95BA6A7}, {0}};
static const Op E617[] = {{OP_R, 2, 0x26EFA496}, {OP_R, 3, 0x16763519}, {0}};

static const uint32_t W618_0[] = {0xE0E32190, 0xEF000009};
static const Seg S618[] = {{0x00200000, 0, 2, W618_0}};
static const Op I618[] = {{OP_R, 0, 0x64AA40BC}, {OP_R, 1, 0xD3903037}, {OP_R, 2, 0xE96BE761}, {OP_R, 3, 0x8B387D57}, {0}};
static const Op E618[] = {{OP_R, 2, 0xD3E30FC5}, {OP_R, 3, 0x79BF42B0}, {0}};

static const uint32_t W619_0[] = {0xE0832190, 0xEF000009};
static const Seg S619[] = {{0x00200000, 0, 2, W619_0}};
static const Op I619[] = {{OP_R, 0, 0xBF9724AB}, {OP_R, 1, 0x25F7652B}, {OP_R, 2, 0xDF2BAACC}, {OP_R, 3, 0x1924543C}, {0}};
static const Op E619[] = {{OP_R, 2, 0xE7D79FB9}, {OP_R, 3, 0x1C69FED7}, {0}};

static const uint32_t W620_0[] = {0xE0C32190, 0xEF000009};
static const Seg S620[] = {{0x00200000, 0, 2, W620_0}};
static const Op I620[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x17FECAD9}, {OP_R, 2, 0x59854ED}, {OP_R, 3, 0x1EDBB51E}, {0}};
static const Op E620[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x0}, {0}};

static const uint32_t W621_0[] = {0xE0A32190, 0xEF000009};
static const Seg S621[] = {{0x00200000, 0, 2, W621_0}};
static const Op I621[] = {{OP_R, 0, 0xBA028A3F}, {OP_R, 1, 0xED6D7B87}, {OP_R, 2, 0x6A9ABA10}, {OP_R, 3, 0xC64D1570}, {0}};
static const Op E621[] = {{OP_R, 2, 0xEA30E649}, {OP_R, 3, 0x72D0FC42}, {0}};

static const uint32_t W622_0[] = {0xE0E32190, 0xEF000009};
static const Seg S622[] = {{0x00200000, 0, 2, W622_0}};
static const Op I622[] = {{OP_R, 0, 0x558006FD}, {OP_R, 1, 0xDF05D8A8}, {OP_R, 2, 0x7085F97E}, {OP_R, 3, 0xF0284ADA}, {0}};
static const Op E622[] = {{OP_R, 2, 0x18610786}, {OP_R, 3, 0xE524BDD0}, {0}};

static const uint32_t W623_0[] = {0xE0832190, 0xEF000009};
static const Seg S623[] = {{0x00200000, 0, 2, W623_0}};
static const Op I623[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0xED6359FA}, {OP_R, 2, 0xCACBC0DE}, {OP_R, 3, 0x2D1D32EF}, {0}};
static const Op E623[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x76B1ACFD}, {0}};

static const uint32_t W624_0[] = {0xE0C32190, 0xEF000009};
static const Seg S624[] = {{0x00200000, 0, 2, W624_0}};
static const Op I624[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x6AD8FAFC}, {OP_R, 2, 0xA97514FA}, {OP_R, 3, 0x4158C83F}, {0}};
static const Op E624[] = {{OP_R, 2, 0x95270504}, {OP_R, 3, 0x356C7D7D}, {0}};

static const uint32_t W625_0[] = {0xE0A32190, 0xEF000009};
static const Seg S625[] = {{0x00200000, 0, 2, W625_0}};
static const Op I625[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0xFAC6F27}, {OP_R, 2, 0xABCBA8CC}, {OP_R, 3, 0x36D8D288}, {0}};
static const Op E625[] = {{OP_R, 2, 0xABCBA8CC}, {OP_R, 3, 0x36D8D288}, {0}};

static const uint32_t W626_0[] = {0xE0E32190, 0xEF000009};
static const Seg S626[] = {{0x00200000, 0, 2, W626_0}};
static const Op I626[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0xDF0B0E1B}, {OP_R, 2, 0x9843965B}, {OP_R, 3, 0x46BCE5AF}, {0}};
static const Op E626[] = {{OP_R, 2, 0x9843965B}, {OP_R, 3, 0x46BCE5AF}, {0}};

static const uint32_t W627_0[] = {0xE0832190, 0xEF000009};
static const Seg S627[] = {{0x00200000, 0, 2, W627_0}};
static const Op I627[] = {{OP_R, 0, 0x204B5F01}, {OP_R, 1, 0xFCD7A0E4}, {OP_R, 2, 0x6340E70C}, {OP_R, 3, 0xAB60DFFC}, {0}};
static const Op E627[] = {{OP_R, 2, 0xA4583CE4}, {OP_R, 3, 0x1FE5651D}, {0}};

static const uint32_t W628_0[] = {0xE0C32190, 0xEF000009};
static const Seg S628[] = {{0x00200000, 0, 2, W628_0}};
static const Op I628[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x0}, {OP_R, 2, 0x6506CB0D}, {OP_R, 3, 0xD5A29C8}, {0}};
static const Op E628[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x0}, {0}};

static const uint32_t W629_0[] = {0xE0A32190, 0xEF000009};
static const Seg S629[] = {{0x00200000, 0, 2, W629_0}};
static const Op I629[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x1686F070}, {OP_R, 2, 0x385842B1}, {OP_R, 3, 0x12FF41E7}, {0}};
static const Op E629[] = {{OP_R, 2, 0x385842B1}, {OP_R, 3, 0x1E42BA1F}, {0}};

static const uint32_t W630_0[] = {0xE0E32190, 0xEF000009};
static const Seg S630[] = {{0x00200000, 0, 2, W630_0}};
static const Op I630[] = {{OP_R, 0, 0xE43505A6}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0xE5DD83F8}, {OP_R, 3, 0x72BAA4D}, {0}};
static const Op E630[] = {{OP_R, 2, 0x1A87E52}, {OP_R, 3, 0xF9462D21}, {0}};

static const uint32_t W631_0[] = {0xE0832190, 0xEF000009};
static const Seg S631[] = {{0x00200000, 0, 2, W631_0}};
static const Op I631[] = {{OP_R, 0, 0xBC9F2740}, {OP_R, 1, 0x48C9547}, {OP_R, 2, 0x4CDFFF66}, {OP_R, 3, 0x25692B83}, {0}};
static const Op E631[] = {{OP_R, 2, 0x68FC22C0}, {OP_R, 3, 0x35A11A3}, {0}};

static const uint32_t W632_0[] = {0xE0C32190, 0xEF000009};
static const Seg S632[] = {{0x00200000, 0, 2, W632_0}};
static const Op I632[] = {{OP_R, 0, 0x4E445AF2}, {OP_R, 1, 0x8E8937C1}, {OP_R, 2, 0x1A074F98}, {OP_R, 3, 0x990490B2}, {0}};
static const Op E632[] = {{OP_R, 2, 0x98948E72}, {OP_R, 3, 0xDD4F8320}, {0}};

static const uint32_t W633_0[] = {0xE0A32190, 0xEF000009};
static const Seg S633[] = {{0x00200000, 0, 2, W633_0}};
static const Op I633[] = {{OP_R, 0, 0xC7A66889}, {OP_R, 1, 0xB47A3035}, {OP_R, 2, 0xAB3471EE}, {OP_R, 3, 0x7444EA7D}, {0}};
static const Op E633[] = {{OP_R, 2, 0x598BC64B}, {OP_R, 3, 0x10536E4}, {0}};

static const uint32_t W634_0[] = {0xE0E32190, 0xEF000009};
static const Seg S634[] = {{0x00200000, 0, 2, W634_0}};
static const Op I634[] = {{OP_R, 0, 0x6084640A}, {OP_R, 1, 0x655B765F}, {OP_R, 2, 0x52E2E8C3}, {OP_R, 3, 0x93CF79C3}, {0}};
static const Op E634[] = {{OP_R, 2, 0xABAEA479}, {OP_R, 3, 0xBA0630EB}, {0}};

static const uint32_t W635_0[] = {0xE0832190, 0xEF000009};
static const Seg S635[] = {{0x00200000, 0, 2, W635_0}};
static const Op I635[] = {{OP_R, 0, 0x285E5218}, {OP_R, 1, 0x7F21870B}, {OP_R, 2, 0x25C4E691}, {OP_R, 3, 0xFDC4AB68}, {0}};
static const Op E635[] = {{OP_R, 2, 0xF6702F08}, {OP_R, 3, 0x140C142D}, {0}};

static const uint32_t W636_0[] = {0xE0C32190, 0xEF000009};
static const Seg S636[] = {{0x00200000, 0, 2, W636_0}};
static const Op I636[] = {{OP_R, 0, 0x374E9ADC}, {OP_R, 1, 0xD9FE085}, {OP_R, 2, 0x36130931}, {OP_R, 3, 0xB265A80D}, {0}};
static const Op E636[] = {{OP_R, 2, 0xDDFAF44C}, {OP_R, 3, 0x2F18830}, {0}};

static const uint32_t W637_0[] = {0xE0A32190, 0xEF000009};
static const Seg S637[] = {{0x00200000, 0, 2, W637_0}};
static const Op I637[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0x5FD2B18A}, {OP_R, 3, 0x2DF43860}, {0}};
static const Op E637[] = {{OP_R, 2, 0x5FD2B18A}, {OP_R, 3, 0x2DF43860}, {0}};

static const uint32_t W638_0[] = {0xE0E32190, 0xEF000009};
static const Seg S638[] = {{0x00200000, 0, 2, W638_0}};
static const Op I638[] = {{OP_R, 0, 0xBA661B66}, {OP_R, 1, 0x1}, {OP_R, 2, 0xB3126EFA}, {OP_R, 3, 0x10A2F52C}, {0}};
static const Op E638[] = {{OP_R, 2, 0x6D788A60}, {OP_R, 3, 0x10A2F52C}, {0}};

static const uint32_t W639_0[] = {0xE0832190, 0xEF000009};
static const Seg S639[] = {{0x00200000, 0, 2, W639_0}};
static const Op I639[] = {{OP_R, 0, 0x2D726B78}, {OP_R, 1, 0xB45AB4A1}, {OP_R, 2, 0x88886844}, {OP_R, 3, 0x69BC0CD1}, {0}};
static const Op E639[] = {{OP_R, 2, 0x30B5F678}, {OP_R, 3, 0x20048DDB}, {0}};

static const uint32_t W640_0[] = {0xE0C32190, 0xEF000009};
static const Seg S640[] = {{0x00200000, 0, 2, W640_0}};
static const Op I640[] = {{OP_R, 0, 0x1DBFB5D7}, {OP_R, 1, 0x1}, {OP_R, 2, 0x52F0632D}, {OP_R, 3, 0x20790CCF}, {0}};
static const Op E640[] = {{OP_R, 2, 0x1DBFB5D7}, {OP_R, 3, 0x0}, {0}};

static const uint32_t W641_0[] = {0xE0A32190, 0xEF000009};
static const Seg S641[] = {{0x00200000, 0, 2, W641_0}};
static const Op I641[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xBC376E19}, {OP_R, 2, 0xAC34F42A}, {OP_R, 3, 0x311D9E5B}, {0}};
static const Op E641[] = {{OP_R, 2, 0xEFFD8611}, {OP_R, 3, 0xED550C73}, {0}};

static const uint32_t W642_0[] = {0xE0E32190, 0xEF000009};
static const Seg S642[] = {{0x00200000, 0, 2, W642_0}};
static const Op I642[] = {{OP_R, 0, 0xCE7004A3}, {OP_R, 1, 0x2246D5A3}, {OP_R, 2, 0xEA5FAC12}, {OP_R, 3, 0xFF6DCE1A}, {0}};
static const Op E642[] = {{OP_R, 2, 0x7A203EDB}, {OP_R, 3, 0xF8CAF7FD}, {0}};

static const uint32_t W643_0[] = {0xE0832190, 0xEF000009};
static const Seg S643[] = {{0x00200000, 0, 2, W643_0}};
static const Op I643[] = {{OP_R, 0, 0x8BDAF08A}, {OP_R, 1, 0xC76E8DB4}, {OP_R, 2, 0xE4A579FC}, {OP_R, 3, 0x689D1CEE}, {0}};
static const Op E643[] = {{OP_R, 2, 0x8DB92308}, {OP_R, 3, 0x6CF39678}, {0}};

static const uint32_t W644_0[] = {0xE0C32190, 0xEF000009};
static const Seg S644[] = {{0x00200000, 0, 2, W644_0}};
static const Op I644[] = {{OP_R, 0, 0xC66E1B0C}, {OP_R, 1, 0x2568CBF6}, {OP_R, 2, 0xA8938870}, {OP_R, 3, 0xD03693FF}, {0}};
static const Op E644[] = {{OP_R, 2, 0xB6208188}, {OP_R, 3, 0xF79658C5}, {0}};

static const uint32_t W645_0[] = {0xE0A32190, 0xEF000009};
static const Seg S645[] = {{0x00200000, 0, 2, W645_0}};
static const Op I645[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0xC17B3A84}, {OP_R, 2, 0x35005090}, {OP_R, 3, 0x10197CFB}, {0}};
static const Op E645[] = {{OP_R, 2, 0x7385160C}, {OP_R, 3, 0x70D71A3C}, {0}};

static const uint32_t W646_0[] = {0xE0E32190, 0xEF000009};
static const Seg S646[] = {{0x00200000, 0, 2, W646_0}};
static const Op I646[] = {{OP_R, 0, 0x98319369}, {OP_R, 1, 0x64BF09EE}, {OP_R, 2, 0xBC84B6A9}, {OP_R, 3, 0x97C1D92A}, {0}};
static const Op E646[] = {{OP_R, 2, 0xF8217347}, {OP_R, 3, 0x6EE7BFB5}, {0}};

static const uint32_t W647_0[] = {0xE0832190, 0xEF000009};
static const Seg S647[] = {{0x00200000, 0, 2, W647_0}};
static const Op I647[] = {{OP_R, 0, 0x7D3C46FA}, {OP_R, 1, 0x8EE732E8}, {OP_R, 2, 0xC777C727}, {OP_R, 3, 0xBE38DAF1}, {0}};
static const Op E647[] = {{OP_R, 2, 0xFC132690}, {OP_R, 3, 0x45E889A9}, {0}};

static const uint32_t W648_0[] = {0xE0C32190, 0xEF000009};
static const Seg S648[] = {{0x00200000, 0, 2, W648_0}};
static const Op I648[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x1}, {OP_R, 2, 0x17D5E205}, {OP_R, 3, 0xB4EA0FFD}, {0}};
static const Op E648[] = {{OP_R, 2, 0x80000000}, {OP_R, 3, 0xFFFFFFFF}, {0}};

static const uint32_t W649_0[] = {0xE0A32190, 0xEF000009};
static const Seg S649[] = {{0x00200000, 0, 2, W649_0}};
static const Op I649[] = {{OP_R, 0, 0x24EC2580}, {OP_R, 1, 0x7440DAEE}, {OP_R, 2, 0xC3C38E4}, {OP_R, 3, 0x152776B3}, {0}};
static const Op E649[] = {{OP_R, 2, 0xD7B615E4}, {OP_R, 3, 0x25EBD24D}, {0}};

static const uint32_t W650_0[] = {0xE0E32190, 0xEF000009};
static const Seg S650[] = {{0x00200000, 0, 2, W650_0}};
static const Op I650[] = {{OP_R, 0, 0x0}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x89A63832}, {OP_R, 3, 0x3AE07451}, {0}};
static const Op E650[] = {{OP_R, 2, 0x89A63832}, {OP_R, 3, 0x3AE07451}, {0}};

static const uint32_t W651_0[] = {0xE0832190, 0xEF000009};
static const Seg S651[] = {{0x00200000, 0, 2, W651_0}};
static const Op I651[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0x4DB25970}, {OP_R, 2, 0xD9D202E8}, {OP_R, 3, 0x491D5C98}, {0}};
static const Op E651[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x26D92CB8}, {0}};

static const uint32_t W652_0[] = {0xE0C32190, 0xEF000009};
static const Seg S652[] = {{0x00200000, 0, 2, W652_0}};
static const Op I652[] = {{OP_R, 0, 0xE46ED063}, {OP_R, 1, 0x0}, {OP_R, 2, 0xAA9EE1D6}, {OP_R, 3, 0xA099D0BB}, {0}};
static const Op E652[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x0}, {0}};

static const uint32_t W653_0[] = {0xE0A32190, 0xEF000009};
static const Seg S653[] = {{0x00200000, 0, 2, W653_0}};
static const Op I653[] = {{OP_R, 0, 0xF8CA29F7}, {OP_R, 1, 0x389B3314}, {OP_R, 2, 0xAAA522B3}, {OP_R, 3, 0x80D5B15F}, {0}};
static const Op E653[] = {{OP_R, 2, 0xD1599EFF}, {OP_R, 3, 0xB7D8BE98}, {0}};

static const uint32_t W654_0[] = {0xE0E32190, 0xEF000009};
static const Seg S654[] = {{0x00200000, 0, 2, W654_0}};
static const Op I654[] = {{OP_R, 0, 0x252B0593}, {OP_R, 1, 0x8E300E4C}, {OP_R, 2, 0x9B10A737}, {OP_R, 3, 0xDFFDC595}, {0}};
static const Op E654[] = {{OP_R, 2, 0x93B458DB}, {OP_R, 3, 0xCF77973E}, {0}};

static const uint32_t W655_0[] = {0xE0832190, 0xEF000009};
static const Seg S655[] = {{0x00200000, 0, 2, W655_0}};
static const Op I655[] = {{OP_R, 0, 0x352F177F}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0xD2D67DA8}, {OP_R, 3, 0x47BAC8EB}, {0}};
static const Op E655[] = {{OP_R, 2, 0xCAD0E881}, {OP_R, 3, 0x352F177E}, {0}};

static const uint32_t W656_0[] = {0xE0C32190, 0xEF000009};
static const Seg S656[] = {{0x00200000, 0, 2, W656_0}};
static const Op I656[] = {{OP_R, 0, 0x6F2F8B92}, {OP_R, 1, 0x45C7B6FC}, {OP_R, 2, 0x1ED3B41F}, {OP_R, 3, 0x943864BA}, {0}};
static const Op E656[] = {{OP_R, 2, 0x18852FB8}, {OP_R, 3, 0x1E4E8E0D}, {0}};

static const uint32_t W657_0[] = {0xE0A32190, 0xEF000009};
static const Seg S657[] = {{0x00200000, 0, 2, W657_0}};
static const Op I657[] = {{OP_R, 0, 0x1}, {OP_R, 1, 0x1}, {OP_R, 2, 0x88E8EEC0}, {OP_R, 3, 0x62549710}, {0}};
static const Op E657[] = {{OP_R, 2, 0x88E8EEC1}, {OP_R, 3, 0x62549710}, {0}};

static const uint32_t W658_0[] = {0xE0E32190, 0xEF000009};
static const Seg S658[] = {{0x00200000, 0, 2, W658_0}};
static const Op I658[] = {{OP_R, 0, 0x54772A55}, {OP_R, 1, 0xEA3532C2}, {OP_R, 2, 0x5D71980D}, {OP_R, 3, 0x1DA34E75}, {0}};
static const Op E658[] = {{OP_R, 2, 0x1B9D4677}, {OP_R, 3, 0x16729E3D}, {0}};

static const uint32_t W659_0[] = {0xE0832190, 0xEF000009};
static const Seg S659[] = {{0x00200000, 0, 2, W659_0}};
static const Op I659[] = {{OP_R, 0, 0x5BE58BFA}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0xA9026001}, {OP_R, 3, 0x9E5E74E7}, {0}};
static const Op E659[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x2DF2C5FD}, {0}};

static const uint32_t W660_0[] = {0xE0C32190, 0xEF000009};
static const Seg S660[] = {{0x00200000, 0, 2, W660_0}};
static const Op I660[] = {{OP_R, 0, 0x3F753F95}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0xD25917F5}, {OP_R, 3, 0x66EA2D2F}, {0}};
static const Op E660[] = {{OP_R, 2, 0x408AC06B}, {OP_R, 3, 0x1FBA9FCA}, {0}};

static const uint32_t W661_0[] = {0xE0A32190, 0xEF000009};
static const Seg S661[] = {{0x00200000, 0, 2, W661_0}};
static const Op I661[] = {{OP_R, 0, 0xB5AEEE0A}, {OP_R, 1, 0x8BBC60C2}, {OP_R, 2, 0xBC5A4D72}, {OP_R, 3, 0x6EF30858}, {0}};
static const Op E661[] = {{OP_R, 2, 0x41867106}, {OP_R, 3, 0xD21EB4BA}, {0}};

static const uint32_t W662_0[] = {0xE0E32190, 0xEF000009};
static const Seg S662[] = {{0x00200000, 0, 2, W662_0}};
static const Op I662[] = {{OP_R, 0, 0x2D2D17D6}, {OP_R, 1, 0x7FFFFFFF}, {OP_R, 2, 0x27503016}, {OP_R, 3, 0x950713DE}, {0}};
static const Op E662[] = {{OP_R, 2, 0xFA231840}, {OP_R, 3, 0xAB9D9FC8}, {0}};

static const uint32_t W663_0[] = {0xE0832190, 0xEF000009};
static const Seg S663[] = {{0x00200000, 0, 2, W663_0}};
static const Op I663[] = {{OP_R, 0, 0xFF981DA5}, {OP_R, 1, 0xFFFFFFFF}, {OP_R, 2, 0xCC4E6A6}, {OP_R, 3, 0xBA6D200C}, {0}};
static const Op E663[] = {{OP_R, 2, 0x67E25B}, {OP_R, 3, 0xFF981DA4}, {0}};

static const uint32_t W664_0[] = {0xE0C32190, 0xEF000009};
static const Seg S664[] = {{0x00200000, 0, 2, W664_0}};
static const Op I664[] = {{OP_R, 0, 0x7CFB25D1}, {OP_R, 1, 0x350012C5}, {OP_R, 2, 0x90A433ED}, {OP_R, 3, 0xB1FD88E6}, {0}};
static const Op E664[] = {{OP_R, 2, 0x1AECCBD5}, {OP_R, 3, 0x19E007FE}, {0}};

static const uint32_t W665_0[] = {0xE0A32190, 0xEF000009};
static const Seg S665[] = {{0x00200000, 0, 2, W665_0}};
static const Op I665[] = {{OP_R, 0, 0xE6DB443A}, {OP_R, 1, 0x100AFCEB}, {OP_R, 2, 0x9EED8F5F}, {OP_R, 3, 0xCC16517F}, {0}};
static const Op E665[] = {{OP_R, 2, 0xABA2489D}, {OP_R, 3, 0xDA8DEE67}, {0}};

static const uint32_t W666_0[] = {0xE0E32190, 0xEF000009};
static const Seg S666[] = {{0x00200000, 0, 2, W666_0}};
static const Op I666[] = {{OP_R, 0, 0xEFE16126}, {OP_R, 1, 0x325994CF}, {OP_R, 2, 0xE19EF9C0}, {OP_R, 3, 0xC383EC06}, {0}};
static const Op E666[] = {{OP_R, 2, 0x573C7F7A}, {OP_R, 3, 0xC0584CFC}, {0}};

static const uint32_t W667_0[] = {0xE0832190, 0xEF000009};
static const Seg S667[] = {{0x00200000, 0, 2, W667_0}};
static const Op I667[] = {{OP_R, 0, 0x7B6985EE}, {OP_R, 1, 0x9CBA57AA}, {OP_R, 2, 0xE59C2BD6}, {OP_R, 3, 0x92AE4D24}, {0}};
static const Op E667[] = {{OP_R, 2, 0x2782D20C}, {OP_R, 3, 0x4B8E228B}, {0}};

static const uint32_t W668_0[] = {0xE0C32190, 0xEF000009};
static const Seg S668[] = {{0x00200000, 0, 2, W668_0}};
static const Op I668[] = {{OP_R, 0, 0xFDFF1EC}, {OP_R, 1, 0xF8EF7032}, {OP_R, 2, 0xC0AC6119}, {OP_R, 3, 0x40BC9D84}, {0}};
static const Op E668[] = {{OP_R, 2, 0x8EE88018}, {OP_R, 3, 0xFF8FD978}, {0}};

static const uint32_t W669_0[] = {0xE0A32190, 0xEF000009};
static const Seg S669[] = {{0x00200000, 0, 2, W669_0}};
static const Op I669[] = {{OP_R, 0, 0x80000000}, {OP_R, 1, 0xA546B9E7}, {OP_R, 2, 0xE5D031F7}, {OP_R, 3, 0xA8C41C5}, {0}};
static const Op E669[] = {{OP_R, 2, 0x65D031F7}, {OP_R, 3, 0x5D2F9EB9}, {0}};

static const uint32_t W670_0[] = {0xE0E32190, 0xEF000009};
static const Seg S670[] = {{0x00200000, 0, 2, W670_0}};
static const Op I670[] = {{OP_R, 0, 0xBFBD7F31}, {OP_R, 1, 0xDA3DD54D}, {OP_R, 2, 0xA4670151}, {OP_R, 3, 0x67B73190}, {0}};
static const Op E670[] = {{OP_R, 2, 0x3E7080E}, {OP_R, 3, 0x71318B4C}, {0}};

static const uint32_t W671_0[] = {0xE0832190, 0xEF000009};
static const Seg S671[] = {{0x00200000, 0, 2, W671_0}};
static const Op I671[] = {{OP_R, 0, 0x90A61140}, {OP_R, 1, 0x22C7419}, {OP_R, 2, 0x3F671DE2}, {OP_R, 3, 0x6A30A31F}, {0}};
static const Op E671[] = {{OP_R, 2, 0xD708AF40}, {OP_R, 3, 0x13A6A46}, {0}};

static const uint32_t W672_0[] = {0xE0C32190, 0xEF000009};
static const Seg S672[] = {{0x00200000, 0, 2, W672_0}};
static const Op I672[] = {{OP_R, 0, 0x1F32A225}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x81ECEFCB}, {OP_R, 3, 0xE527E098}, {0}};
static const Op E672[] = {{OP_R, 2, 0x80000000}, {OP_R, 3, 0xF066AEED}, {0}};

static const uint32_t W673_0[] = {0xE0A32190, 0xEF000009};
static const Seg S673[] = {{0x00200000, 0, 2, W673_0}};
static const Op I673[] = {{OP_R, 0, 0xC4904D68}, {OP_R, 1, 0x3F58EE75}, {OP_R, 2, 0xD2BA0746}, {OP_R, 3, 0x8DE0723}, {0}};
static const Op E673[] = {{OP_R, 2, 0x46417CE}, {OP_R, 3, 0x3981D2E3}, {0}};

static const uint32_t W674_0[] = {0xE0E32190, 0xEF000009};
static const Seg S674[] = {{0x00200000, 0, 2, W674_0}};
static const Op I674[] = {{OP_R, 0, 0xD0828296}, {OP_R, 1, 0x2B476AD8}, {OP_R, 2, 0xE81F2DA1}, {OP_R, 3, 0x4730B53D}, {0}};
static const Op E674[] = {{OP_R, 2, 0x49E97831}, {OP_R, 3, 0x3F29618D}, {0}};

static const uint32_t W675_0[] = {0xE0832190, 0xEF000009};
static const Seg S675[] = {{0x00200000, 0, 2, W675_0}};
static const Op I675[] = {{OP_R, 0, 0x7FFFFFFF}, {OP_R, 1, 0x33B19385}, {OP_R, 2, 0xFC6A2264}, {OP_R, 3, 0xA3DE3883}, {0}};
static const Op E675[] = {{OP_R, 2, 0x4C4E6C7B}, {OP_R, 3, 0x19D8C9C2}, {0}};

static const uint32_t W676_0[] = {0xE0C32190, 0xEF000009};
static const Seg S676[] = {{0x00200000, 0, 2, W676_0}};
static const Op I676[] = {{OP_R, 0, 0xD2F1C4D0}, {OP_R, 1, 0x80000000}, {OP_R, 2, 0x33B10611}, {OP_R, 3, 0xDA016140}, {0}};
static const Op E676[] = {{OP_R, 2, 0x0}, {OP_R, 3, 0x16871D98}, {0}};

static const uint32_t W677_0[] = {0xE0A32190, 0xEF000009};
static const Seg S677[] = {{0x00200000, 0, 2, W677_0}};
static const Op I677[] = {{OP_R, 0, 0xF0B1D95}, {OP_R, 1, 0xB74CE712}, {OP_R, 2, 0xFE808786}, {OP_R, 3, 0xC57F0944}, {0}};
static const Op E677[] = {{OP_R, 2, 0x60360F00}, {OP_R, 3, 0xD044804B}, {0}};

static const uint32_t W678_0[] = {0xE0E32190, 0xEF000009};
static const Seg S678[] = {{0x00200000, 0, 2, W678_0}};
static const Op I678[] = {{OP_R, 0, 0x4AE12E3F}, {OP_R, 1, 0x7CE04B98}, {OP_R, 2, 0x4043BE01}, {OP_R, 3, 0x2B6F0225}, {0}};
static const Op E678[] = {{OP_R, 2, 0xA9A3A869}, {OP_R, 3, 0x4FF5AFB0}, {0}};

static const uint32_t W679_0[] = {0xE0832190, 0xEF000009};
static const Seg S679[] = {{0x00200000, 0, 2, W679_0}};
static const Op I679[] = {{OP_R, 0, 0xFFFFFFFF}, {OP_R, 1, 0xD0CD331A}, {OP_R, 2, 0x1B7488AE}, {OP_R, 3, 0xE87151AB}, {0}};
static const Op E679[] = {{OP_R, 2, 0x2F32CCE6}, {OP_R, 3, 0xD0CD3319}, {0}};

static const uint32_t W680_0[] = {0xE0C32190, 0xEF000009};
static const Seg S680[] = {{0x00200000, 0, 2, W680_0}};
static const Op I680[] = {{OP_R, 0, 0xFDE87232}, {OP_R, 1, 0xEBB154E2}, {OP_R, 2, 0x78130753}, {OP_R, 3, 0x58DDC0CA}, {0}};
static const Op E680[] = {{OP_R, 2, 0x473F3824}, {OP_R, 3, 0x2A7BA7}, {0}};

static const uint32_t W681_0[] = {0xE0A32190, 0xEF000009};
static const Seg S681[] = {{0x00200000, 0, 2, W681_0}};
static const Op I681[] = {{OP_R, 0, 0x90EA1335}, {OP_R, 1, 0xE27D6697}, {OP_R, 2, 0x815EAB1B}, {OP_R, 3, 0xE0A4D3E0}, {0}};
static const Op E681[] = {{OP_R, 2, 0x69F81D5E}, {OP_R, 3, 0x60DA7533}, {0}};

static const uint32_t W682_0[] = {0xE0E32190, 0xEF000009};
static const Seg S682[] = {{0x00200000, 0, 2, W682_0}};
static const Op I682[] = {{OP_R, 0, 0x3895F5BD}, {OP_R, 1, 0x0}, {OP_R, 2, 0xF4D6E2BF}, {OP_R, 3, 0x4FAFDAC7}, {0}};
static const Op E682[] = {{OP_R, 2, 0xF4D6E2BF}, {OP_R, 3, 0x4FAFDAC7}, {0}};

static const uint32_t W683_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S683[] = {{0x00200000, 0, 3, W683_0}};
static const Op I683[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xC3188B5E}, {OP_S, 1, 0x43768B5E}, {0}};
static const Op E683[] = {{OP_S, 2, 0x42BC0000}, {0}};

static const uint32_t W684_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S684[] = {{0x00200000, 0, 3, W684_0}};
static const Op I684[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xBFD00AA6}, {OP_S, 1, 0x67A1EDB1}, {0}};
static const Op E684[] = {{OP_S, 2, 0xE7A1EDB1}, {0}};

static const uint32_t W685_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S685[] = {{0x00200000, 0, 3, W685_0}};
static const Op I685[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x24E4F86A}, {OP_S, 1, 0x2710F98F}, {0}};
static const Op E685[] = {{OP_S, 2, 0xC81AAF1}, {0}};

static const uint32_t W686_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S686[] = {{0x00200000, 0, 3, W686_0}};
static const Op I686[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x23A72512}, {OP_S, 1, 0x25A9119E}, {0}};
static const Op E686[] = {{OP_S, 2, 0x3D7D1632}, {0}};

static const uint32_t W687_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S687[] = {{0x00200000, 0, 3, W687_0}};
static const Op I687[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x5C90E216}, {OP_S, 1, 0x358E3857}, {0}};
static const Op E687[] = {{OP_S, 2, 0x5C90E216}, {0}};

static const uint32_t W688_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S688[] = {{0x00200000, 0, 3, W688_0}};
static const Op I688[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xB3AA3A32}, {OP_S, 1, 0x8EF9A0F4}, {0}};
static const Op E688[] = {{OP_S, 2, 0xB3AA3A32}, {0}};

static const uint32_t W689_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S689[] = {{0x00200000, 0, 3, W689_0}};
static const Op I689[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xCFE078BA}, {OP_S, 1, 0x3E26B98C}, {0}};
static const Op E689[] = {{OP_S, 2, 0xCE9230FB}, {0}};

static const uint32_t W690_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S690[] = {{0x00200000, 0, 3, W690_0}};
static const Op I690[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xB6A6E8CC}, {OP_S, 1, 0x297F1CEF}, {0}};
static const Op E690[] = {{OP_S, 2, 0xCCA77D5B}, {0}};

static const uint32_t W691_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S691[] = {{0x00200000, 0, 3, W691_0}};
static const Op I691[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x9B0B7A85}, {OP_S, 1, 0xC7DFEFF7}, {0}};
static const Op E691[] = {{OP_S, 2, 0xC7DFEFF8}, {0}};

static const uint32_t W692_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S692[] = {{0x00200000, 0, 3, W692_0}};
static const Op I692[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xCF54907A}, {OP_S, 1, 0xCF41907A}, {0}};
static const Op E692[] = {{OP_S, 2, 0xCD980000}, {0}};

static const uint32_t W693_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S693[] = {{0x00200000, 0, 3, W693_0}};
static const Op I693[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x40000000}, {OP_S, 1, 0x4AAD22AD}, {0}};
static const Op E693[] = {{OP_S, 2, 0x4B2D22AD}, {0}};

static const uint32_t W694_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S694[] = {{0x00200000, 0, 3, W694_0}};
static const Op I694[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x4418EDB5}, {OP_S, 1, 0x22F22B2F}, {0}};
static const Op E694[] = {{OP_S, 2, 0x60A1A9B8}, {0}};

static const uint32_t W695_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S695[] = {{0x00200000, 0, 3, W695_0}};
static const Op I695[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xAC263218}, {OP_S, 1, 0x4077F793}, {0}};
static const Op E695[] = {{OP_S, 2, 0x4077F793}, {0}};

static const uint32_t W696_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S696[] = {{0x00200000, 0, 3, W696_0}};
static const Op I696[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x44E4E49C}, {OP_S, 1, 0xDB8CB696}, {0}};
static const Op E696[] = {{OP_S, 2, 0x5B8CB697}, {0}};

static const uint32_t W697_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S697[] = {{0x00200000, 0, 3, W697_0}};
static const Op I697[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xBF000000}, {OP_S, 1, 0xC2E5C48D}, {0}};
static const Op E697[] = {{OP_S, 2, 0x4265C48D}, {0}};

static const uint32_t W698_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S698[] = {{0x00200000, 0, 3, W698_0}};
static const Op I698[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x26A2B388}, {OP_S, 1, 0xCB24EC88}, {0}};
static const Op E698[] = {{OP_S, 2, 0x9AFC8CC7}, {0}};

static const uint32_t W699_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S699[] = {{0x00200000, 0, 3, W699_0}};
static const Op I699[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xE34F7944}, {OP_S, 1, 0xE3167944}, {0}};
static const Op E699[] = {{OP_S, 2, 0xE3B2F944}, {0}};

static const uint32_t W700_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S700[] = {{0x00200000, 0, 3, W700_0}};
static const Op I700[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x1F082503}, {OP_S, 1, 0x668B5DF3}, {0}};
static const Op E700[] = {{OP_S, 2, 0xE68B5DF3}, {0}};

static const uint32_t W701_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S701[] = {{0x00200000, 0, 3, W701_0}};
static const Op I701[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xB4692F83}, {OP_S, 1, 0xD2C78ABD}, {0}};
static const Op E701[] = {{OP_S, 2, 0x47B5C24F}, {0}};

static const uint32_t W702_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S702[] = {{0x00200000, 0, 3, W702_0}};
static const Op I702[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xC5081B3A}, {OP_S, 1, 0xA7EE4B73}, {0}};
static const Op E702[] = {{OP_S, 2, 0x5C923814}, {0}};

static const uint32_t W703_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S703[] = {{0x00200000, 0, 3, W703_0}};
static const Op I703[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xC25767DF}, {OP_S, 1, 0x6DB7CECF}, {0}};
static const Op E703[] = {{OP_S, 2, 0x6DB7CECE}, {0}};

static const uint32_t W704_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S704[] = {{0x00200000, 0, 3, W704_0}};
static const Op I704[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xD1D9C2F7}, {OP_S, 1, 0x6377EB64}, {0}};
static const Op E704[] = {{OP_S, 2, 0xE377EB64}, {0}};

static const uint32_t W705_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S705[] = {{0x00200000, 0, 3, W705_0}};
static const Op I705[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x4701EBA4}, {OP_S, 1, 0xBAC6C50B}, {0}};
static const Op E705[] = {{OP_S, 2, 0xC249C082}, {0}};

static const uint32_t W706_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S706[] = {{0x00200000, 0, 3, W706_0}};
static const Op I706[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xA64B079E}, {OP_S, 1, 0xAD800000}, {0}};
static const Op E706[] = {{OP_S, 2, 0x384B079E}, {0}};

static const uint32_t W707_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S707[] = {{0x00200000, 0, 3, W707_0}};
static const Op I707[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x1DE16EC2}, {OP_S, 1, 0xCB501B5D}, {0}};
static const Op E707[] = {{OP_S, 2, 0xCB501B5D}, {0}};

static const uint32_t W708_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S708[] = {{0x00200000, 0, 3, W708_0}};
static const Op I708[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x3CC4022A}, {OP_S, 1, 0x3CE4022A}, {0}};
static const Op E708[] = {{OP_S, 2, 0xBB800000}, {0}};

static const uint32_t W709_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S709[] = {{0x00200000, 0, 3, W709_0}};
static const Op I709[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x26056B53}, {OP_S, 1, 0xB666F260}, {0}};
static const Op E709[] = {{OP_S, 2, 0x9CF0B97C}, {0}};

static const uint32_t W710_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S710[] = {{0x00200000, 0, 3, W710_0}};
static const Op I710[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xAC6302D7}, {OP_S, 1, 0x21EB67D2}, {0}};
static const Op E710[] = {{OP_S, 2, 0xC9F6DF05}, {0}};

static const uint32_t W711_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S711[] = {{0x00200000, 0, 3, W711_0}};
static const Op I711[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x34245E84}, {OP_S, 1, 0xDDE3E067}, {0}};
static const Op E711[] = {{OP_S, 2, 0xDDE3E066}, {0}};

static const uint32_t W712_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S712[] = {{0x00200000, 0, 3, W712_0}};
static const Op I712[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xC6A0FB04}, {OP_S, 1, 0x48E3B9F2}, {0}};
static const Op E712[] = {{OP_S, 2, 0xC8EDC9A2}, {0}};

static const uint32_t W713_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S713[] = {{0x00200000, 0, 3, W713_0}};
static const Op I713[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xAA0AC6B7}, {OP_S, 1, 0x3E6283EC}, {0}};
static const Op E713[] = {{OP_S, 2, 0xA8F595E2}, {0}};

static const uint32_t W714_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S714[] = {{0x00200000, 0, 3, W714_0}};
static const Op I714[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x531D5C20}, {OP_S, 1, 0x3CE8E6F8}, {0}};
static const Op E714[] = {{OP_S, 2, 0x55ACF741}, {0}};

static const uint32_t W715_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S715[] = {{0x00200000, 0, 3, W715_0}};
static const Op I715[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xE249E7DD}, {OP_S, 1, 0x33C76913}, {0}};
static const Op E715[] = {{OP_S, 2, 0xE249E7DD}, {0}};

static const uint32_t W716_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S716[] = {{0x00200000, 0, 3, W716_0}};
static const Op I716[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xF04F6000}, {OP_S, 1, 0xB4AE4641}, {0}};
static const Op E716[] = {{OP_S, 2, 0xF04F5FFF}, {0}};

static const uint32_t W717_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S717[] = {{0x00200000, 0, 3, W717_0}};
static const Op I717[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x3D800000}, {OP_S, 1, 0x49D87683}, {0}};
static const Op E717[] = {{OP_S, 2, 0x47D87683}, {0}};

static const uint32_t W718_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S718[] = {{0x00200000, 0, 3, W718_0}};
static const Op I718[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xC91E1A36}, {OP_S, 1, 0x29BB3B69}, {0}};
static const Op E718[] = {{OP_S, 2, 0xDED82BDE}, {0}};

static const uint32_t W719_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S719[] = {{0x00200000, 0, 3, W719_0}};
static const Op I719[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x52BFF28B}, {OP_S, 1, 0xDE123A97}, {0}};
static const Op E719[] = {{OP_S, 2, 0xDE123A95}, {0}};

static const uint32_t W720_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S720[] = {{0x00200000, 0, 3, W720_0}};
static const Op I720[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x32511C03}, {OP_S, 1, 0x322E1C03}, {0}};
static const Op E720[] = {{OP_S, 2, 0x310C0000}, {0}};

static const uint32_t W721_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S721[] = {{0x00200000, 0, 3, W721_0}};
static const Op I721[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xD3800000}, {OP_S, 1, 0xD9800000}, {0}};
static const Op E721[] = {{OP_S, 2, 0x6D800000}, {0}};

static const uint32_t W722_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S722[] = {{0x00200000, 0, 3, W722_0}};
static const Op I722[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x3B287E5D}, {OP_S, 1, 0xD0C90A29}, {0}};
static const Op E722[] = {{OP_S, 2, 0xA9D68E73}, {0}};

static const uint32_t W723_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S723[] = {{0x00200000, 0, 3, W723_0}};
static const Op I723[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x9C97D023}, {OP_S, 1, 0x9CA8D023}, {0}};
static const Op E723[] = {{OP_S, 2, 0x9D205023}, {0}};

static const uint32_t W724_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S724[] = {{0x00200000, 0, 3, W724_0}};
static const Op I724[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x1174803E}, {OP_S, 1, 0xE8774B7E}, {0}};
static const Op E724[] = {{OP_S, 2, 0x68774B7E}, {0}};

static const uint32_t W725_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S725[] = {{0x00200000, 0, 3, W725_0}};
static const Op I725[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x54BAE008}, {OP_S, 1, 0x5CE94CAC}, {0}};
static const Op E725[] = {{OP_S, 2, 0x722A4DDF}, {0}};

static const uint32_t W726_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S726[] = {{0x00200000, 0, 3, W726_0}};
static const Op I726[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x59388BC0}, {OP_S, 1, 0x5B40B398}, {0}};
static const Op E726[] = {{OP_S, 2, 0x3D752A57}, {0}};

static const uint32_t W727_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S727[] = {{0x00200000, 0, 3, W727_0}};
static const Op I727[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xB5CF93C0}, {OP_S, 1, 0x648F3DB9}, {0}};
static const Op E727[] = {{OP_S, 2, 0x648F3DB9}, {0}};

static const uint32_t W728_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S728[] = {{0x00200000, 0, 3, W728_0}};
static const Op I728[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xC4654808}, {OP_S, 1, 0x123246E7}, {0}};
static const Op E728[] = {{OP_S, 2, 0xC4654808}, {0}};

static const uint32_t W729_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S729[] = {{0x00200000, 0, 3, W729_0}};
static const Op I729[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xAABA01A0}, {OP_S, 1, 0xA191488B}, {0}};
static const Op E729[] = {{OP_S, 2, 0xCD31F42}, {0}};

static const uint32_t W730_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S730[] = {{0x00200000, 0, 3, W730_0}};
static const Op I730[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xDC26D681}, {OP_S, 1, 0x5B000000}, {0}};
static const Op E730[] = {{OP_S, 2, 0xC0A6D681}, {0}};

static const uint32_t W731_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S731[] = {{0x00200000, 0, 3, W731_0}};
static const Op I731[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x6340B767}, {OP_S, 1, 0xE310B767}, {0}};
static const Op E731[] = {{OP_S, 2, 0x62400000}, {0}};

static const uint32_t W732_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S732[] = {{0x00200000, 0, 3, W732_0}};
static const Op I732[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x6164C165}, {OP_S, 1, 0x99000000}, {0}};
static const Op E732[] = {{OP_S, 2, 0x6164C165}, {0}};

static const uint32_t W733_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S733[] = {{0x00200000, 0, 3, W733_0}};
static const Op I733[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xA86C3C9C}, {OP_S, 1, 0x57000000}, {0}};
static const Op E733[] = {{OP_S, 2, 0xBFEC3C9C}, {0}};

static const uint32_t W734_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S734[] = {{0x00200000, 0, 3, W734_0}};
static const Op I734[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x2BDB384E}, {OP_S, 1, 0x40CC5528}, {0}};
static const Op E734[] = {{OP_S, 2, 0x2A89536B}, {0}};

static const uint32_t W735_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S735[] = {{0x00200000, 0, 3, W735_0}};
static const Op I735[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xC83FA4A8}, {OP_S, 1, 0x18000000}, {0}};
static const Op E735[] = {{OP_S, 2, 0xC83FA4A7}, {0}};

static const uint32_t W736_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S736[] = {{0x00200000, 0, 3, W736_0}};
static const Op I736[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xED98BC95}, {OP_S, 1, 0x9AFB4185}, {0}};
static const Op E736[] = {{OP_S, 2, 0xED98BC94}, {0}};

static const uint32_t W737_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S737[] = {{0x00200000, 0, 3, W737_0}};
static const Op I737[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x44FB6FD1}, {OP_S, 1, 0x4D9E63CD}, {0}};
static const Op E737[] = {{OP_S, 2, 0x531B9108}, {0}};

static const uint32_t W738_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S738[] = {{0x00200000, 0, 3, W738_0}};
static const Op I738[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xB15627C2}, {OP_S, 1, 0xD060C069}, {0}};
static const Op E738[] = {{OP_S, 2, 0x2073EE32}, {0}};

static const uint32_t W739_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S739[] = {{0x00200000, 0, 3, W739_0}};
static const Op I739[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x9AC305C6}, {OP_S, 1, 0x505E4BF8}, {0}};
static const Op E739[] = {{OP_S, 2, 0x505E4BF8}, {0}};

static const uint32_t W740_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S740[] = {{0x00200000, 0, 3, W740_0}};
static const Op I740[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x9D800000}, {OP_S, 1, 0x9DC00000}, {0}};
static const Op E740[] = {{OP_S, 2, 0x1D000000}, {0}};

static const uint32_t W741_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S741[] = {{0x00200000, 0, 3, W741_0}};
static const Op I741[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xB44DA6DA}, {OP_S, 1, 0x4B6871F2}, {0}};
static const Op E741[] = {{OP_S, 2, 0xC03ABABF}, {0}};

static const uint32_t W742_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S742[] = {{0x00200000, 0, 3, W742_0}};
static const Op I742[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xC6A63460}, {OP_S, 1, 0xDAD3C64F}, {0}};
static const Op E742[] = {{OP_S, 2, 0x2B48E9D8}, {0}};

static const uint32_t W743_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S743[] = {{0x00200000, 0, 3, W743_0}};
static const Op I743[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x71BA232F}, {OP_S, 1, 0xB5237AA2}, {0}};
static const Op E743[] = {{OP_S, 2, 0x71BA232E}, {0}};

static const uint32_t W744_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S744[] = {{0x00200000, 0, 3, W744_0}};
static const Op I744[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x2F9E3FA4}, {OP_S, 1, 0x66800000}, {0}};
static const Op E744[] = {{OP_S, 2, 0xE67FFFFF}, {0}};

static const uint32_t W745_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S745[] = {{0x00200000, 0, 3, W745_0}};
static const Op I745[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xC42EFAA6}, {OP_S, 1, 0x26000000}, {0}};
static const Op E745[] = {{OP_S, 2, 0xAAAEFAA6}, {0}};

static const uint32_t W746_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S746[] = {{0x00200000, 0, 3, W746_0}};
static const Op I746[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x4604981A}, {OP_S, 1, 0x30416923}, {0}};
static const Op E746[] = {{OP_S, 2, 0x552F80B2}, {0}};

static const uint32_t W747_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S747[] = {{0x00200000, 0, 3, W747_0}};
static const Op I747[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xA8ACB8E5}, {OP_S, 1, 0x38558E37}, {0}};
static const Op E747[] = {{OP_S, 2, 0x38558E36}, {0}};

static const uint32_t W748_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S748[] = {{0x00200000, 0, 3, W748_0}};
static const Op I748[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xBD539B76}, {OP_S, 1, 0x3D0F9B76}, {0}};
static const Op E748[] = {{OP_S, 2, 0xBDB19B76}, {0}};

static const uint32_t W749_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S749[] = {{0x00200000, 0, 3, W749_0}};
static const Op I749[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x38000000}, {OP_S, 1, 0xA2800000}, {0}};
static const Op E749[] = {{OP_S, 2, 0x9B000000}, {0}};

static const uint32_t W750_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S750[] = {{0x00200000, 0, 3, W750_0}};
static const Op I750[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x21AA5BA1}, {OP_S, 1, 0xB3B49C5D}, {0}};
static const Op E750[] = {{OP_S, 2, 0xAD7177AB}, {0}};

static const uint32_t W751_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S751[] = {{0x00200000, 0, 3, W751_0}};
static const Op I751[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xEDC36DFB}, {OP_S, 1, 0x98D48F92}, {0}};
static const Op E751[] = {{OP_S, 2, 0xEDC36DFB}, {0}};

static const uint32_t W752_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S752[] = {{0x00200000, 0, 3, W752_0}};
static const Op I752[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x54EAB1FA}, {OP_S, 1, 0xF053235A}, {0}};
static const Op E752[] = {{OP_S, 2, 0x7053235A}, {0}};

static const uint32_t W753_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S753[] = {{0x00200000, 0, 3, W753_0}};
static const Op I753[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xC0CA13F9}, {OP_S, 1, 0x36000000}, {0}};
static const Op E753[] = {{OP_S, 2, 0xB74A13F9}, {0}};

static const uint32_t W754_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S754[] = {{0x00200000, 0, 3, W754_0}};
static const Op I754[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x5D800000}, {OP_S, 1, 0xB0800000}, {0}};
static const Op E754[] = {{OP_S, 2, 0xEC800000}, {0}};

static const uint32_t W755_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S755[] = {{0x00200000, 0, 3, W755_0}};
static const Op I755[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xE83D187E}, {OP_S, 1, 0xE81A187E}, {0}};
static const Op E755[] = {{OP_S, 2, 0xE8AB987E}, {0}};

static const uint32_t W756_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S756[] = {{0x00200000, 0, 3, W756_0}};
static const Op I756[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x2E698CA0}, {OP_S, 1, 0x2DFD1B31}, {0}};
static const Op E756[] = {{OP_S, 2, 0x2DD5FE0F}, {0}};

static const uint32_t W757_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S757[] = {{0x00200000, 0, 3, W757_0}};
static const Op I757[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x49000000}, {OP_S, 1, 0xB4192311}, {0}};
static const Op E757[] = {{OP_S, 2, 0xBD992311}, {0}};

static const uint32_t W758_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S758[] = {{0x00200000, 0, 3, W758_0}};
static const Op I758[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x353E9A68}, {OP_S, 1, 0x21DB5D3D}, {0}};
static const Op E758[] = {{OP_S, 2, 0x52DE6F82}, {0}};

static const uint32_t W759_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S759[] = {{0x00200000, 0, 3, W759_0}};
static const Op I759[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xA007AFF8}, {OP_S, 1, 0x471E5BBD}, {0}};
static const Op E759[] = {{OP_S, 2, 0x471E5BBD}, {0}};

static const uint32_t W760_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S760[] = {{0x00200000, 0, 3, W760_0}};
static const Op I760[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x31FDB4DA}, {OP_S, 1, 0xB1F7B4DA}, {0}};
static const Op E760[] = {{OP_S, 2, 0x327AB4DA}, {0}};

static const uint32_t W761_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S761[] = {{0x00200000, 0, 3, W761_0}};
static const Op I761[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xD45DBBEA}, {OP_S, 1, 0x58C93F07}, {0}};
static const Op E761[] = {{OP_S, 2, 0xEDAE4F23}, {0}};

static const uint32_t W762_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S762[] = {{0x00200000, 0, 3, W762_0}};
static const Op I762[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xCCAAD8B7}, {OP_S, 1, 0xACB81752}, {0}};
static const Op E762[] = {{OP_S, 2, 0x5F6D94F8}, {0}};

static const uint32_t W763_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S763[] = {{0x00200000, 0, 3, W763_0}};
static const Op I763[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x35DB8DFF}, {OP_S, 1, 0x4DB6948D}, {0}};
static const Op E763[] = {{OP_S, 2, 0x4DB6948D}, {0}};

static const uint32_t W764_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S764[] = {{0x00200000, 0, 3, W764_0}};
static const Op I764[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x4B4AE3B5}, {OP_S, 1, 0xCB6CE3B5}, {0}};
static const Op E764[] = {{OP_S, 2, 0x4BDBE3B5}, {0}};

static const uint32_t W765_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S765[] = {{0x00200000, 0, 3, W765_0}};
static const Op I765[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xB09C6A7F}, {OP_S, 1, 0x38FE2DCD}, {0}};
static const Op E765[] = {{OP_S, 2, 0xAA1B4DA6}, {0}};

static const uint32_t W766_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S766[] = {{0x00200000, 0, 3, W766_0}};
static const Op I766[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xBC558A8B}, {OP_S, 1, 0xAAFA8383}, {0}};
static const Op E766[] = {{OP_S, 2, 0x50DA37BF}, {0}};

static const uint32_t W767_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S767[] = {{0x00200000, 0, 3, W767_0}};
static const Op I767[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xA5289FDE}, {OP_S, 1, 0x8F000000}, {0}};
static const Op E767[] = {{OP_S, 2, 0xA5289FDE}, {0}};

static const uint32_t W768_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S768[] = {{0x00200000, 0, 3, W768_0}};
static const Op I768[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xD6000000}, {OP_S, 1, 0xF0C3802E}, {0}};
static const Op E768[] = {{OP_S, 2, 0x70C3802D}, {0}};

static const uint32_t W769_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S769[] = {{0x00200000, 0, 3, W769_0}};
static const Op I769[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xA8800000}, {OP_S, 1, 0x35F439E5}, {0}};
static const Op E769[] = {{OP_S, 2, 0x9EF439E5}, {0}};

static const uint32_t W770_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S770[] = {{0x00200000, 0, 3, W770_0}};
static const Op I770[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xC693B1BA}, {OP_S, 1, 0x4F2EF1CD}, {0}};
static const Op E770[] = {{OP_S, 2, 0xB6D81FC4}, {0}};

static const uint32_t W771_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S771[] = {{0x00200000, 0, 3, W771_0}};
static const Op I771[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x396BFE14}, {OP_S, 1, 0x587677EA}, {0}};
static const Op E771[] = {{OP_S, 2, 0x587677EA}, {0}};

static const uint32_t W772_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S772[] = {{0x00200000, 0, 3, W772_0}};
static const Op I772[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x12ACC5AC}, {OP_S, 1, 0x10112237}, {0}};
static const Op E772[] = {{OP_S, 2, 0x12A83C9A}, {0}};

static const uint32_t W773_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S773[] = {{0x00200000, 0, 3, W773_0}};
static const Op I773[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x41EAE0D9}, {OP_S, 1, 0x28591D80}, {0}};
static const Op E773[] = {{OP_S, 2, 0x2AC733A8}, {0}};

static const uint32_t W774_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S774[] = {{0x00200000, 0, 3, W774_0}};
static const Op I774[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xD7800000}, {OP_S, 1, 0x28CC06B1}, {0}};
static const Op E774[] = {{OP_S, 2, 0xEE209B5C}, {0}};

static const uint32_t W775_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S775[] = {{0x00200000, 0, 3, W775_0}};
static const Op I775[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xBD37F24F}, {OP_S, 1, 0x1E7CEF71}, {0}};
static const Op E775[] = {{OP_S, 2, 0xBD37F24E}, {0}};

static const uint32_t W776_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S776[] = {{0x00200000, 0, 3, W776_0}};
static const Op I776[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x6960E125}, {OP_S, 1, 0xE961E125}, {0}};
static const Op E776[] = {{OP_S, 2, 0x69E16125}, {0}};

static const uint32_t W777_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S777[] = {{0x00200000, 0, 3, W777_0}};
static const Op I777[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x58800000}, {OP_S, 1, 0x3952B727}, {0}};
static const Op E777[] = {{OP_S, 2, 0x5252B727}, {0}};

static const uint32_t W778_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S778[] = {{0x00200000, 0, 3, W778_0}};
static const Op I778[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xB7F643FB}, {OP_S, 1, 0xB3CCAB49}, {0}};
static const Op E778[] = {{OP_S, 2, 0x439A03B2}, {0}};

static const uint32_t W779_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S779[] = {{0x00200000, 0, 3, W779_0}};
static const Op I779[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x9EA88864}, {OP_S, 1, 0x9EB38864}, {0}};
static const Op E779[] = {{OP_S, 2, 0x9F2E0864}, {0}};

static const uint32_t W780_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S780[] = {{0x00200000, 0, 3, W780_0}};
static const Op I780[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xA8FEF28C}, {OP_S, 1, 0x99800000}, {0}};
static const Op E780[] = {{OP_S, 2, 0xA8FEF28C}, {0}};

static const uint32_t W781_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S781[] = {{0x00200000, 0, 3, W781_0}};
static const Op I781[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xC795281E}, {OP_S, 1, 0xD74FD7EC}, {0}};
static const Op E781[] = {{OP_S, 2, 0x5F72327C}, {0}};

static const uint32_t W782_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S782[] = {{0x00200000, 0, 3, W782_0}};
static const Op I782[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xB381DE38}, {OP_S, 1, 0xBF429C6D}, {0}};
static const Op E782[] = {{OP_S, 2, 0x33AAD58D}, {0}};

static const uint32_t W783_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S783[] = {{0x00200000, 0, 3, W783_0}};
static const Op I783[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x11410B3B}, {OP_S, 1, 0x11270B3B}, {0}};
static const Op E783[] = {{OP_S, 2, 0x11B40B3B}, {0}};

static const uint32_t W784_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S784[] = {{0x00200000, 0, 3, W784_0}};
static const Op I784[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x198EA406}, {OP_S, 1, 0x54528FB6}, {0}};
static const Op E784[] = {{OP_S, 2, 0xD4528FB5}, {0}};

static const uint32_t W785_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S785[] = {{0x00200000, 0, 3, W785_0}};
static const Op I785[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xC6000000}, {OP_S, 1, 0xDDCB47A8}, {0}};
static const Op E785[] = {{OP_S, 2, 0x644B47A8}, {0}};

static const uint32_t W786_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S786[] = {{0x00200000, 0, 3, W786_0}};
static const Op I786[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x418C6681}, {OP_S, 1, 0xD890A0BF}, {0}};
static const Op E786[] = {{OP_S, 2, 0xA878845D}, {0}};

static const uint32_t W787_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S787[] = {{0x00200000, 0, 3, W787_0}};
static const Op I787[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xDEE8356E}, {OP_S, 1, 0x5EC0356E}, {0}};
static const Op E787[] = {{OP_S, 2, 0xDDA00000}, {0}};

static const uint32_t W788_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S788[] = {{0x00200000, 0, 3, W788_0}};
static const Op I788[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x6A2B8FD1}, {OP_S, 1, 0x6A628FD1}, {0}};
static const Op E788[] = {{OP_S, 2, 0xE95C0000}, {0}};

static const uint32_t W789_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S789[] = {{0x00200000, 0, 3, W789_0}};
static const Op I789[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0xD24E8E59}, {OP_S, 1, 0x4ACBF9F5}, {0}};
static const Op E789[] = {{OP_S, 2, 0xDDA4948F}, {0}};

static const uint32_t W790_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S790[] = {{0x00200000, 0, 3, W790_0}};
static const Op I790[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0x4B9E0BE2}, {OP_S, 1, 0x4AFF6AC7}, {0}};
static const Op E790[] = {{OP_S, 2, 0x401E6838}, {0}};

static const uint32_t W791_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S791[] = {{0x00200000, 0, 3, W791_0}};
static const Op I791[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x7120F1C2}, {OP_S, 1, 0x716BF1C2}, {0}};
static const Op E791[] = {{OP_S, 2, 0x71C671C2}, {0}};

static const uint32_t W792_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S792[] = {{0x00200000, 0, 3, W792_0}};
static const Op I792[] = {{OP_R, 0, 0x0}, {OP_S, 0, 0x15800000}, {OP_S, 1, 0x95CC0000}, {0}};
static const Op E792[] = {{OP_S, 2, 0x16260000}, {0}};

static const uint32_t W793_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S793[] = {{0x00200000, 0, 3, W793_0}};
static const Op I793[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0x2B770BD9}, {OP_S, 1, 0xD95EEAED}, {0}};
static const Op E793[] = {{OP_S, 2, 0xC5571EFB}, {0}};

static const uint32_t W794_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S794[] = {{0x00200000, 0, 3, W794_0}};
static const Op I794[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xCB32E90E}, {OP_S, 1, 0xD406268E}, {0}};
static const Op E794[] = {{OP_S, 2, 0x36AAB525}, {0}};

static const uint32_t W795_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S795[] = {{0x00200000, 0, 3, W795_0}};
static const Op I795[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xC586F510}, {OP_S, 1, 0x4A5A8A70}, {0}};
static const Op E795[] = {{OP_S, 2, 0x4A5A46F6}, {0}};

static const uint32_t W796_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S796[] = {{0x00200000, 0, 3, W796_0}};
static const Op I796[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0xBB000000}, {OP_S, 1, 0x46275936}, {0}};
static const Op E796[] = {{OP_S, 2, 0xC6275938}, {0}};

static const uint32_t W797_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S797[] = {{0x00200000, 0, 3, W797_0}};
static const Op I797[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xCFE990E4}, {OP_S, 1, 0x49B762AA}, {0}};
static const Op E797[] = {{OP_S, 2, 0xDA275097}, {0}};

static const uint32_t W798_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S798[] = {{0x00200000, 0, 3, W798_0}};
static const Op I798[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xA4000000}, {OP_S, 1, 0x3B41BFA9}, {0}};
static const Op E798[] = {{OP_S, 2, 0xA8292056}, {0}};

static const uint32_t W799_0[] = {0xEEE10A10, 0xEE301A20, 0xEF000009};
static const Seg S799[] = {{0x00200000, 0, 3, W799_0}};
static const Op I799[] = {{OP_R, 0, 0x400000}, {OP_S, 0, 0xCC552D7D}, {OP_S, 1, 0x5E7B3D61}, {0}};
static const Op E799[] = {{OP_S, 2, 0x5E7B3D61}, {0}};

static const uint32_t W800_0[] = {0xEEE10A10, 0xEE301A60, 0xEF000009};
static const Seg S800[] = {{0x00200000, 0, 3, W800_0}};
static const Op I800[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x98800000}, {OP_S, 1, 0xC1BF9E66}, {0}};
static const Op E800[] = {{OP_S, 2, 0x41BF9E65}, {0}};

static const uint32_t W801_0[] = {0xEEE10A10, 0xEE201A20, 0xEF000009};
static const Seg S801[] = {{0x00200000, 0, 3, W801_0}};
static const Op I801[] = {{OP_R, 0, 0xC00000}, {OP_S, 0, 0xA40AA07C}, {OP_S, 1, 0x5D3B21F0}, {0}};
static const Op E801[] = {{OP_S, 2, 0xC1CAAB36}, {0}};

static const uint32_t W802_0[] = {0xEEE10A10, 0xEE801A20, 0xEF000009};
static const Seg S802[] = {{0x00200000, 0, 3, W802_0}};
static const Op I802[] = {{OP_R, 0, 0x800000}, {OP_S, 0, 0x332D8404}, {OP_S, 1, 0xD77F9A5B}, {0}};
static const Op E802[] = {{OP_S, 2, 0x9B2DC905}, {0}};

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
  {"rnd_dp_000_adds", 1, S343, 0x00200000, 4, 2, I343, E343},
  {"rnd_dp_001_subs", 1, S344, 0x00200000, 4, 2, I344, E344},
  {"rnd_dp_002_rsbs", 1, S345, 0x00200000, 4, 2, I345, E345},
  {"rnd_dp_003_adcs", 1, S346, 0x00200000, 4, 2, I346, E346},
  {"rnd_dp_004_sbcs", 1, S347, 0x00200000, 4, 2, I347, E347},
  {"rnd_dp_005_rscs", 1, S348, 0x00200000, 4, 2, I348, E348},
  {"rnd_dp_006_ands", 1, S349, 0x00200000, 4, 2, I349, E349},
  {"rnd_dp_007_eors", 1, S350, 0x00200000, 4, 2, I350, E350},
  {"rnd_dp_008_orrs", 1, S351, 0x00200000, 4, 2, I351, E351},
  {"rnd_dp_009_bics", 1, S352, 0x00200000, 4, 2, I352, E352},
  {"rnd_dp_010_movs", 1, S353, 0x00200000, 4, 2, I353, E353},
  {"rnd_dp_011_mvns", 1, S354, 0x00200000, 4, 2, I354, E354},
  {"rnd_dp_012_cmp", 1, S355, 0x00200000, 4, 2, I355, E355},
  {"rnd_dp_013_cmn", 1, S356, 0x00200000, 4, 2, I356, E356},
  {"rnd_dp_014_tst", 1, S357, 0x00200000, 4, 2, I357, E357},
  {"rnd_dp_015_teq", 1, S358, 0x00200000, 4, 2, I358, E358},
  {"rnd_dp_016_adds", 1, S359, 0x00200000, 4, 2, I359, E359},
  {"rnd_dp_017_subs", 1, S360, 0x00200000, 4, 2, I360, E360},
  {"rnd_dp_018_rsbs", 1, S361, 0x00200000, 4, 2, I361, E361},
  {"rnd_dp_019_adcs", 1, S362, 0x00200000, 4, 2, I362, E362},
  {"rnd_dp_020_sbcs", 1, S363, 0x00200000, 4, 2, I363, E363},
  {"rnd_dp_021_rscs", 1, S364, 0x00200000, 4, 2, I364, E364},
  {"rnd_dp_022_ands", 1, S365, 0x00200000, 4, 2, I365, E365},
  {"rnd_dp_023_eors", 1, S366, 0x00200000, 4, 2, I366, E366},
  {"rnd_dp_024_orrs", 1, S367, 0x00200000, 4, 2, I367, E367},
  {"rnd_dp_025_bics", 1, S368, 0x00200000, 4, 2, I368, E368},
  {"rnd_dp_026_movs", 1, S369, 0x00200000, 4, 2, I369, E369},
  {"rnd_dp_027_mvns", 1, S370, 0x00200000, 4, 2, I370, E370},
  {"rnd_dp_028_cmp", 1, S371, 0x00200000, 4, 2, I371, E371},
  {"rnd_dp_029_cmn", 1, S372, 0x00200000, 4, 2, I372, E372},
  {"rnd_dp_030_tst", 1, S373, 0x00200000, 4, 2, I373, E373},
  {"rnd_dp_031_teq", 1, S374, 0x00200000, 4, 2, I374, E374},
  {"rnd_dp_032_adds", 1, S375, 0x00200000, 4, 2, I375, E375},
  {"rnd_dp_033_subs", 1, S376, 0x00200000, 4, 2, I376, E376},
  {"rnd_dp_034_rsbs", 1, S377, 0x00200000, 4, 2, I377, E377},
  {"rnd_dp_035_adcs", 1, S378, 0x00200000, 4, 2, I378, E378},
  {"rnd_dp_036_sbcs", 1, S379, 0x00200000, 4, 2, I379, E379},
  {"rnd_dp_037_rscs", 1, S380, 0x00200000, 4, 2, I380, E380},
  {"rnd_dp_038_ands", 1, S381, 0x00200000, 4, 2, I381, E381},
  {"rnd_dp_039_eors", 1, S382, 0x00200000, 4, 2, I382, E382},
  {"rnd_dp_040_orrs", 1, S383, 0x00200000, 4, 2, I383, E383},
  {"rnd_dp_041_bics", 1, S384, 0x00200000, 4, 2, I384, E384},
  {"rnd_dp_042_movs", 1, S385, 0x00200000, 4, 2, I385, E385},
  {"rnd_dp_043_mvns", 1, S386, 0x00200000, 4, 2, I386, E386},
  {"rnd_dp_044_cmp", 1, S387, 0x00200000, 4, 2, I387, E387},
  {"rnd_dp_045_cmn", 1, S388, 0x00200000, 4, 2, I388, E388},
  {"rnd_dp_046_tst", 1, S389, 0x00200000, 4, 2, I389, E389},
  {"rnd_dp_047_teq", 1, S390, 0x00200000, 4, 2, I390, E390},
  {"rnd_dp_048_adds", 1, S391, 0x00200000, 4, 2, I391, E391},
  {"rnd_dp_049_subs", 1, S392, 0x00200000, 4, 2, I392, E392},
  {"rnd_dp_050_rsbs", 1, S393, 0x00200000, 4, 2, I393, E393},
  {"rnd_dp_051_adcs", 1, S394, 0x00200000, 4, 2, I394, E394},
  {"rnd_dp_052_sbcs", 1, S395, 0x00200000, 4, 2, I395, E395},
  {"rnd_dp_053_rscs", 1, S396, 0x00200000, 4, 2, I396, E396},
  {"rnd_dp_054_ands", 1, S397, 0x00200000, 4, 2, I397, E397},
  {"rnd_dp_055_eors", 1, S398, 0x00200000, 4, 2, I398, E398},
  {"rnd_dp_056_orrs", 1, S399, 0x00200000, 4, 2, I399, E399},
  {"rnd_dp_057_bics", 1, S400, 0x00200000, 4, 2, I400, E400},
  {"rnd_dp_058_movs", 1, S401, 0x00200000, 4, 2, I401, E401},
  {"rnd_dp_059_mvns", 1, S402, 0x00200000, 4, 2, I402, E402},
  {"rnd_dp_060_cmp", 1, S403, 0x00200000, 4, 2, I403, E403},
  {"rnd_dp_061_cmn", 1, S404, 0x00200000, 4, 2, I404, E404},
  {"rnd_dp_062_tst", 1, S405, 0x00200000, 4, 2, I405, E405},
  {"rnd_dp_063_teq", 1, S406, 0x00200000, 4, 2, I406, E406},
  {"rnd_dp_064_adds", 1, S407, 0x00200000, 4, 2, I407, E407},
  {"rnd_dp_065_subs", 1, S408, 0x00200000, 4, 2, I408, E408},
  {"rnd_dp_066_rsbs", 1, S409, 0x00200000, 4, 2, I409, E409},
  {"rnd_dp_067_adcs", 1, S410, 0x00200000, 4, 2, I410, E410},
  {"rnd_dp_068_sbcs", 1, S411, 0x00200000, 4, 2, I411, E411},
  {"rnd_dp_069_rscs", 1, S412, 0x00200000, 4, 2, I412, E412},
  {"rnd_dp_070_ands", 1, S413, 0x00200000, 4, 2, I413, E413},
  {"rnd_dp_071_eors", 1, S414, 0x00200000, 4, 2, I414, E414},
  {"rnd_dp_072_orrs", 1, S415, 0x00200000, 4, 2, I415, E415},
  {"rnd_dp_073_bics", 1, S416, 0x00200000, 4, 2, I416, E416},
  {"rnd_dp_074_movs", 1, S417, 0x00200000, 4, 2, I417, E417},
  {"rnd_dp_075_mvns", 1, S418, 0x00200000, 4, 2, I418, E418},
  {"rnd_dp_076_cmp", 1, S419, 0x00200000, 4, 2, I419, E419},
  {"rnd_dp_077_cmn", 1, S420, 0x00200000, 4, 2, I420, E420},
  {"rnd_dp_078_tst", 1, S421, 0x00200000, 4, 2, I421, E421},
  {"rnd_dp_079_teq", 1, S422, 0x00200000, 4, 2, I422, E422},
  {"rnd_dp_080_adds", 1, S423, 0x00200000, 4, 2, I423, E423},
  {"rnd_dp_081_subs", 1, S424, 0x00200000, 4, 2, I424, E424},
  {"rnd_dp_082_rsbs", 1, S425, 0x00200000, 4, 2, I425, E425},
  {"rnd_dp_083_adcs", 1, S426, 0x00200000, 4, 2, I426, E426},
  {"rnd_dp_084_sbcs", 1, S427, 0x00200000, 4, 2, I427, E427},
  {"rnd_dp_085_rscs", 1, S428, 0x00200000, 4, 2, I428, E428},
  {"rnd_dp_086_ands", 1, S429, 0x00200000, 4, 2, I429, E429},
  {"rnd_dp_087_eors", 1, S430, 0x00200000, 4, 2, I430, E430},
  {"rnd_dp_088_orrs", 1, S431, 0x00200000, 4, 2, I431, E431},
  {"rnd_dp_089_bics", 1, S432, 0x00200000, 4, 2, I432, E432},
  {"rnd_dp_090_movs", 1, S433, 0x00200000, 4, 2, I433, E433},
  {"rnd_dp_091_mvns", 1, S434, 0x00200000, 4, 2, I434, E434},
  {"rnd_dp_092_cmp", 1, S435, 0x00200000, 4, 2, I435, E435},
  {"rnd_dp_093_cmn", 1, S436, 0x00200000, 4, 2, I436, E436},
  {"rnd_dp_094_tst", 1, S437, 0x00200000, 4, 2, I437, E437},
  {"rnd_dp_095_teq", 1, S438, 0x00200000, 4, 2, I438, E438},
  {"rnd_dp_096_adds", 1, S439, 0x00200000, 4, 2, I439, E439},
  {"rnd_dp_097_subs", 1, S440, 0x00200000, 4, 2, I440, E440},
  {"rnd_dp_098_rsbs", 1, S441, 0x00200000, 4, 2, I441, E441},
  {"rnd_dp_099_adcs", 1, S442, 0x00200000, 4, 2, I442, E442},
  {"rnd_dp_100_sbcs", 1, S443, 0x00200000, 4, 2, I443, E443},
  {"rnd_dp_101_rscs", 1, S444, 0x00200000, 4, 2, I444, E444},
  {"rnd_dp_102_ands", 1, S445, 0x00200000, 4, 2, I445, E445},
  {"rnd_dp_103_eors", 1, S446, 0x00200000, 4, 2, I446, E446},
  {"rnd_dp_104_orrs", 1, S447, 0x00200000, 4, 2, I447, E447},
  {"rnd_dp_105_bics", 1, S448, 0x00200000, 4, 2, I448, E448},
  {"rnd_dp_106_movs", 1, S449, 0x00200000, 4, 2, I449, E449},
  {"rnd_dp_107_mvns", 1, S450, 0x00200000, 4, 2, I450, E450},
  {"rnd_dp_108_cmp", 1, S451, 0x00200000, 4, 2, I451, E451},
  {"rnd_dp_109_cmn", 1, S452, 0x00200000, 4, 2, I452, E452},
  {"rnd_dp_110_tst", 1, S453, 0x00200000, 4, 2, I453, E453},
  {"rnd_dp_111_teq", 1, S454, 0x00200000, 4, 2, I454, E454},
  {"rnd_dp_112_adds", 1, S455, 0x00200000, 4, 2, I455, E455},
  {"rnd_dp_113_subs", 1, S456, 0x00200000, 4, 2, I456, E456},
  {"rnd_dp_114_rsbs", 1, S457, 0x00200000, 4, 2, I457, E457},
  {"rnd_dp_115_adcs", 1, S458, 0x00200000, 4, 2, I458, E458},
  {"rnd_dp_116_sbcs", 1, S459, 0x00200000, 4, 2, I459, E459},
  {"rnd_dp_117_rscs", 1, S460, 0x00200000, 4, 2, I460, E460},
  {"rnd_dp_118_ands", 1, S461, 0x00200000, 4, 2, I461, E461},
  {"rnd_dp_119_eors", 1, S462, 0x00200000, 4, 2, I462, E462},
  {"rnd_dp_120_orrs", 1, S463, 0x00200000, 4, 2, I463, E463},
  {"rnd_dp_121_bics", 1, S464, 0x00200000, 4, 2, I464, E464},
  {"rnd_dp_122_movs", 1, S465, 0x00200000, 4, 2, I465, E465},
  {"rnd_dp_123_mvns", 1, S466, 0x00200000, 4, 2, I466, E466},
  {"rnd_dp_124_cmp", 1, S467, 0x00200000, 4, 2, I467, E467},
  {"rnd_dp_125_cmn", 1, S468, 0x00200000, 4, 2, I468, E468},
  {"rnd_dp_126_tst", 1, S469, 0x00200000, 4, 2, I469, E469},
  {"rnd_dp_127_teq", 1, S470, 0x00200000, 4, 2, I470, E470},
  {"rnd_dp_128_adds", 1, S471, 0x00200000, 4, 2, I471, E471},
  {"rnd_dp_129_subs", 1, S472, 0x00200000, 4, 2, I472, E472},
  {"rnd_dp_130_rsbs", 1, S473, 0x00200000, 4, 2, I473, E473},
  {"rnd_dp_131_adcs", 1, S474, 0x00200000, 4, 2, I474, E474},
  {"rnd_dp_132_sbcs", 1, S475, 0x00200000, 4, 2, I475, E475},
  {"rnd_dp_133_rscs", 1, S476, 0x00200000, 4, 2, I476, E476},
  {"rnd_dp_134_ands", 1, S477, 0x00200000, 4, 2, I477, E477},
  {"rnd_dp_135_eors", 1, S478, 0x00200000, 4, 2, I478, E478},
  {"rnd_dp_136_orrs", 1, S479, 0x00200000, 4, 2, I479, E479},
  {"rnd_dp_137_bics", 1, S480, 0x00200000, 4, 2, I480, E480},
  {"rnd_dp_138_movs", 1, S481, 0x00200000, 4, 2, I481, E481},
  {"rnd_dp_139_mvns", 1, S482, 0x00200000, 4, 2, I482, E482},
  {"rnd_dp_140_cmp", 1, S483, 0x00200000, 4, 2, I483, E483},
  {"rnd_dp_141_cmn", 1, S484, 0x00200000, 4, 2, I484, E484},
  {"rnd_dp_142_tst", 1, S485, 0x00200000, 4, 2, I485, E485},
  {"rnd_dp_143_teq", 1, S486, 0x00200000, 4, 2, I486, E486},
  {"rnd_dp_144_adds", 1, S487, 0x00200000, 4, 2, I487, E487},
  {"rnd_dp_145_subs", 1, S488, 0x00200000, 4, 2, I488, E488},
  {"rnd_dp_146_rsbs", 1, S489, 0x00200000, 4, 2, I489, E489},
  {"rnd_dp_147_adcs", 1, S490, 0x00200000, 4, 2, I490, E490},
  {"rnd_dp_148_sbcs", 1, S491, 0x00200000, 4, 2, I491, E491},
  {"rnd_dp_149_rscs", 1, S492, 0x00200000, 4, 2, I492, E492},
  {"rnd_dp_150_ands", 1, S493, 0x00200000, 4, 2, I493, E493},
  {"rnd_dp_151_eors", 1, S494, 0x00200000, 4, 2, I494, E494},
  {"rnd_dp_152_orrs", 1, S495, 0x00200000, 4, 2, I495, E495},
  {"rnd_dp_153_bics", 1, S496, 0x00200000, 4, 2, I496, E496},
  {"rnd_dp_154_movs", 1, S497, 0x00200000, 4, 2, I497, E497},
  {"rnd_dp_155_mvns", 1, S498, 0x00200000, 4, 2, I498, E498},
  {"rnd_dp_156_cmp", 1, S499, 0x00200000, 4, 2, I499, E499},
  {"rnd_dp_157_cmn", 1, S500, 0x00200000, 4, 2, I500, E500},
  {"rnd_dp_158_tst", 1, S501, 0x00200000, 4, 2, I501, E501},
  {"rnd_dp_159_teq", 1, S502, 0x00200000, 4, 2, I502, E502},
  {"rnd_dp_160_adds", 1, S503, 0x00200000, 4, 2, I503, E503},
  {"rnd_dp_161_subs", 1, S504, 0x00200000, 4, 2, I504, E504},
  {"rnd_dp_162_rsbs", 1, S505, 0x00200000, 4, 2, I505, E505},
  {"rnd_dp_163_adcs", 1, S506, 0x00200000, 4, 2, I506, E506},
  {"rnd_dp_164_sbcs", 1, S507, 0x00200000, 4, 2, I507, E507},
  {"rnd_dp_165_rscs", 1, S508, 0x00200000, 4, 2, I508, E508},
  {"rnd_dp_166_ands", 1, S509, 0x00200000, 4, 2, I509, E509},
  {"rnd_dp_167_eors", 1, S510, 0x00200000, 4, 2, I510, E510},
  {"rnd_dp_168_orrs", 1, S511, 0x00200000, 4, 2, I511, E511},
  {"rnd_dp_169_bics", 1, S512, 0x00200000, 4, 2, I512, E512},
  {"rnd_dp_170_movs", 1, S513, 0x00200000, 4, 2, I513, E513},
  {"rnd_dp_171_mvns", 1, S514, 0x00200000, 4, 2, I514, E514},
  {"rnd_dp_172_cmp", 1, S515, 0x00200000, 4, 2, I515, E515},
  {"rnd_dp_173_cmn", 1, S516, 0x00200000, 4, 2, I516, E516},
  {"rnd_dp_174_tst", 1, S517, 0x00200000, 4, 2, I517, E517},
  {"rnd_dp_175_teq", 1, S518, 0x00200000, 4, 2, I518, E518},
  {"rnd_dp_176_adds", 1, S519, 0x00200000, 4, 2, I519, E519},
  {"rnd_dp_177_subs", 1, S520, 0x00200000, 4, 2, I520, E520},
  {"rnd_dp_178_rsbs", 1, S521, 0x00200000, 4, 2, I521, E521},
  {"rnd_dp_179_adcs", 1, S522, 0x00200000, 4, 2, I522, E522},
  {"rnd_dp_180_sbcs", 1, S523, 0x00200000, 4, 2, I523, E523},
  {"rnd_dp_181_rscs", 1, S524, 0x00200000, 4, 2, I524, E524},
  {"rnd_dp_182_ands", 1, S525, 0x00200000, 4, 2, I525, E525},
  {"rnd_dp_183_eors", 1, S526, 0x00200000, 4, 2, I526, E526},
  {"rnd_dp_184_orrs", 1, S527, 0x00200000, 4, 2, I527, E527},
  {"rnd_dp_185_bics", 1, S528, 0x00200000, 4, 2, I528, E528},
  {"rnd_dp_186_movs", 1, S529, 0x00200000, 4, 2, I529, E529},
  {"rnd_dp_187_mvns", 1, S530, 0x00200000, 4, 2, I530, E530},
  {"rnd_dp_188_cmp", 1, S531, 0x00200000, 4, 2, I531, E531},
  {"rnd_dp_189_cmn", 1, S532, 0x00200000, 4, 2, I532, E532},
  {"rnd_dp_190_tst", 1, S533, 0x00200000, 4, 2, I533, E533},
  {"rnd_dp_191_teq", 1, S534, 0x00200000, 4, 2, I534, E534},
  {"rnd_dp_192_adds", 1, S535, 0x00200000, 4, 2, I535, E535},
  {"rnd_dp_193_subs", 1, S536, 0x00200000, 4, 2, I536, E536},
  {"rnd_dp_194_rsbs", 1, S537, 0x00200000, 4, 2, I537, E537},
  {"rnd_dp_195_adcs", 1, S538, 0x00200000, 4, 2, I538, E538},
  {"rnd_dp_196_sbcs", 1, S539, 0x00200000, 4, 2, I539, E539},
  {"rnd_dp_197_rscs", 1, S540, 0x00200000, 4, 2, I540, E540},
  {"rnd_dp_198_ands", 1, S541, 0x00200000, 4, 2, I541, E541},
  {"rnd_dp_199_eors", 1, S542, 0x00200000, 4, 2, I542, E542},
  {"rnd_dp_200_orrs", 1, S543, 0x00200000, 4, 2, I543, E543},
  {"rnd_dp_201_bics", 1, S544, 0x00200000, 4, 2, I544, E544},
  {"rnd_dp_202_movs", 1, S545, 0x00200000, 4, 2, I545, E545},
  {"rnd_dp_203_mvns", 1, S546, 0x00200000, 4, 2, I546, E546},
  {"rnd_dp_204_cmp", 1, S547, 0x00200000, 4, 2, I547, E547},
  {"rnd_dp_205_cmn", 1, S548, 0x00200000, 4, 2, I548, E548},
  {"rnd_dp_206_tst", 1, S549, 0x00200000, 4, 2, I549, E549},
  {"rnd_dp_207_teq", 1, S550, 0x00200000, 4, 2, I550, E550},
  {"rnd_dp_208_adds", 1, S551, 0x00200000, 4, 2, I551, E551},
  {"rnd_dp_209_subs", 1, S552, 0x00200000, 4, 2, I552, E552},
  {"rnd_dp_210_rsbs", 1, S553, 0x00200000, 4, 2, I553, E553},
  {"rnd_dp_211_adcs", 1, S554, 0x00200000, 4, 2, I554, E554},
  {"rnd_dp_212_sbcs", 1, S555, 0x00200000, 4, 2, I555, E555},
  {"rnd_dp_213_rscs", 1, S556, 0x00200000, 4, 2, I556, E556},
  {"rnd_dp_214_ands", 1, S557, 0x00200000, 4, 2, I557, E557},
  {"rnd_dp_215_eors", 1, S558, 0x00200000, 4, 2, I558, E558},
  {"rnd_dp_216_orrs", 1, S559, 0x00200000, 4, 2, I559, E559},
  {"rnd_dp_217_bics", 1, S560, 0x00200000, 4, 2, I560, E560},
  {"rnd_dp_218_movs", 1, S561, 0x00200000, 4, 2, I561, E561},
  {"rnd_dp_219_mvns", 1, S562, 0x00200000, 4, 2, I562, E562},
  {"rnd_dp_220_cmp", 1, S563, 0x00200000, 4, 2, I563, E563},
  {"rnd_dp_221_cmn", 1, S564, 0x00200000, 4, 2, I564, E564},
  {"rnd_dp_222_tst", 1, S565, 0x00200000, 4, 2, I565, E565},
  {"rnd_dp_223_teq", 1, S566, 0x00200000, 4, 2, I566, E566},
  {"rnd_dp_224_adds", 1, S567, 0x00200000, 4, 2, I567, E567},
  {"rnd_dp_225_subs", 1, S568, 0x00200000, 4, 2, I568, E568},
  {"rnd_dp_226_rsbs", 1, S569, 0x00200000, 4, 2, I569, E569},
  {"rnd_dp_227_adcs", 1, S570, 0x00200000, 4, 2, I570, E570},
  {"rnd_dp_228_sbcs", 1, S571, 0x00200000, 4, 2, I571, E571},
  {"rnd_dp_229_rscs", 1, S572, 0x00200000, 4, 2, I572, E572},
  {"rnd_dp_230_ands", 1, S573, 0x00200000, 4, 2, I573, E573},
  {"rnd_dp_231_eors", 1, S574, 0x00200000, 4, 2, I574, E574},
  {"rnd_dp_232_orrs", 1, S575, 0x00200000, 4, 2, I575, E575},
  {"rnd_dp_233_bics", 1, S576, 0x00200000, 4, 2, I576, E576},
  {"rnd_dp_234_movs", 1, S577, 0x00200000, 4, 2, I577, E577},
  {"rnd_dp_235_mvns", 1, S578, 0x00200000, 4, 2, I578, E578},
  {"rnd_dp_236_cmp", 1, S579, 0x00200000, 4, 2, I579, E579},
  {"rnd_dp_237_cmn", 1, S580, 0x00200000, 4, 2, I580, E580},
  {"rnd_dp_238_tst", 1, S581, 0x00200000, 4, 2, I581, E581},
  {"rnd_dp_239_teq", 1, S582, 0x00200000, 4, 2, I582, E582},
  {"rnd_umull_000", 1, S583, 0x00200000, 4, 2, I583, E583},
  {"rnd_smull_001", 1, S584, 0x00200000, 4, 2, I584, E584},
  {"rnd_umlal_002", 1, S585, 0x00200000, 4, 2, I585, E585},
  {"rnd_smlal_003", 1, S586, 0x00200000, 4, 2, I586, E586},
  {"rnd_umull_004", 1, S587, 0x00200000, 4, 2, I587, E587},
  {"rnd_smull_005", 1, S588, 0x00200000, 4, 2, I588, E588},
  {"rnd_umlal_006", 1, S589, 0x00200000, 4, 2, I589, E589},
  {"rnd_smlal_007", 1, S590, 0x00200000, 4, 2, I590, E590},
  {"rnd_umull_008", 1, S591, 0x00200000, 4, 2, I591, E591},
  {"rnd_smull_009", 1, S592, 0x00200000, 4, 2, I592, E592},
  {"rnd_umlal_010", 1, S593, 0x00200000, 4, 2, I593, E593},
  {"rnd_smlal_011", 1, S594, 0x00200000, 4, 2, I594, E594},
  {"rnd_umull_012", 1, S595, 0x00200000, 4, 2, I595, E595},
  {"rnd_smull_013", 1, S596, 0x00200000, 4, 2, I596, E596},
  {"rnd_umlal_014", 1, S597, 0x00200000, 4, 2, I597, E597},
  {"rnd_smlal_015", 1, S598, 0x00200000, 4, 2, I598, E598},
  {"rnd_umull_016", 1, S599, 0x00200000, 4, 2, I599, E599},
  {"rnd_smull_017", 1, S600, 0x00200000, 4, 2, I600, E600},
  {"rnd_umlal_018", 1, S601, 0x00200000, 4, 2, I601, E601},
  {"rnd_smlal_019", 1, S602, 0x00200000, 4, 2, I602, E602},
  {"rnd_umull_020", 1, S603, 0x00200000, 4, 2, I603, E603},
  {"rnd_smull_021", 1, S604, 0x00200000, 4, 2, I604, E604},
  {"rnd_umlal_022", 1, S605, 0x00200000, 4, 2, I605, E605},
  {"rnd_smlal_023", 1, S606, 0x00200000, 4, 2, I606, E606},
  {"rnd_umull_024", 1, S607, 0x00200000, 4, 2, I607, E607},
  {"rnd_smull_025", 1, S608, 0x00200000, 4, 2, I608, E608},
  {"rnd_umlal_026", 1, S609, 0x00200000, 4, 2, I609, E609},
  {"rnd_smlal_027", 1, S610, 0x00200000, 4, 2, I610, E610},
  {"rnd_umull_028", 1, S611, 0x00200000, 4, 2, I611, E611},
  {"rnd_smull_029", 1, S612, 0x00200000, 4, 2, I612, E612},
  {"rnd_umlal_030", 1, S613, 0x00200000, 4, 2, I613, E613},
  {"rnd_smlal_031", 1, S614, 0x00200000, 4, 2, I614, E614},
  {"rnd_umull_032", 1, S615, 0x00200000, 4, 2, I615, E615},
  {"rnd_smull_033", 1, S616, 0x00200000, 4, 2, I616, E616},
  {"rnd_umlal_034", 1, S617, 0x00200000, 4, 2, I617, E617},
  {"rnd_smlal_035", 1, S618, 0x00200000, 4, 2, I618, E618},
  {"rnd_umull_036", 1, S619, 0x00200000, 4, 2, I619, E619},
  {"rnd_smull_037", 1, S620, 0x00200000, 4, 2, I620, E620},
  {"rnd_umlal_038", 1, S621, 0x00200000, 4, 2, I621, E621},
  {"rnd_smlal_039", 1, S622, 0x00200000, 4, 2, I622, E622},
  {"rnd_umull_040", 1, S623, 0x00200000, 4, 2, I623, E623},
  {"rnd_smull_041", 1, S624, 0x00200000, 4, 2, I624, E624},
  {"rnd_umlal_042", 1, S625, 0x00200000, 4, 2, I625, E625},
  {"rnd_smlal_043", 1, S626, 0x00200000, 4, 2, I626, E626},
  {"rnd_umull_044", 1, S627, 0x00200000, 4, 2, I627, E627},
  {"rnd_smull_045", 1, S628, 0x00200000, 4, 2, I628, E628},
  {"rnd_umlal_046", 1, S629, 0x00200000, 4, 2, I629, E629},
  {"rnd_smlal_047", 1, S630, 0x00200000, 4, 2, I630, E630},
  {"rnd_umull_048", 1, S631, 0x00200000, 4, 2, I631, E631},
  {"rnd_smull_049", 1, S632, 0x00200000, 4, 2, I632, E632},
  {"rnd_umlal_050", 1, S633, 0x00200000, 4, 2, I633, E633},
  {"rnd_smlal_051", 1, S634, 0x00200000, 4, 2, I634, E634},
  {"rnd_umull_052", 1, S635, 0x00200000, 4, 2, I635, E635},
  {"rnd_smull_053", 1, S636, 0x00200000, 4, 2, I636, E636},
  {"rnd_umlal_054", 1, S637, 0x00200000, 4, 2, I637, E637},
  {"rnd_smlal_055", 1, S638, 0x00200000, 4, 2, I638, E638},
  {"rnd_umull_056", 1, S639, 0x00200000, 4, 2, I639, E639},
  {"rnd_smull_057", 1, S640, 0x00200000, 4, 2, I640, E640},
  {"rnd_umlal_058", 1, S641, 0x00200000, 4, 2, I641, E641},
  {"rnd_smlal_059", 1, S642, 0x00200000, 4, 2, I642, E642},
  {"rnd_umull_060", 1, S643, 0x00200000, 4, 2, I643, E643},
  {"rnd_smull_061", 1, S644, 0x00200000, 4, 2, I644, E644},
  {"rnd_umlal_062", 1, S645, 0x00200000, 4, 2, I645, E645},
  {"rnd_smlal_063", 1, S646, 0x00200000, 4, 2, I646, E646},
  {"rnd_umull_064", 1, S647, 0x00200000, 4, 2, I647, E647},
  {"rnd_smull_065", 1, S648, 0x00200000, 4, 2, I648, E648},
  {"rnd_umlal_066", 1, S649, 0x00200000, 4, 2, I649, E649},
  {"rnd_smlal_067", 1, S650, 0x00200000, 4, 2, I650, E650},
  {"rnd_umull_068", 1, S651, 0x00200000, 4, 2, I651, E651},
  {"rnd_smull_069", 1, S652, 0x00200000, 4, 2, I652, E652},
  {"rnd_umlal_070", 1, S653, 0x00200000, 4, 2, I653, E653},
  {"rnd_smlal_071", 1, S654, 0x00200000, 4, 2, I654, E654},
  {"rnd_umull_072", 1, S655, 0x00200000, 4, 2, I655, E655},
  {"rnd_smull_073", 1, S656, 0x00200000, 4, 2, I656, E656},
  {"rnd_umlal_074", 1, S657, 0x00200000, 4, 2, I657, E657},
  {"rnd_smlal_075", 1, S658, 0x00200000, 4, 2, I658, E658},
  {"rnd_umull_076", 1, S659, 0x00200000, 4, 2, I659, E659},
  {"rnd_smull_077", 1, S660, 0x00200000, 4, 2, I660, E660},
  {"rnd_umlal_078", 1, S661, 0x00200000, 4, 2, I661, E661},
  {"rnd_smlal_079", 1, S662, 0x00200000, 4, 2, I662, E662},
  {"rnd_umull_080", 1, S663, 0x00200000, 4, 2, I663, E663},
  {"rnd_smull_081", 1, S664, 0x00200000, 4, 2, I664, E664},
  {"rnd_umlal_082", 1, S665, 0x00200000, 4, 2, I665, E665},
  {"rnd_smlal_083", 1, S666, 0x00200000, 4, 2, I666, E666},
  {"rnd_umull_084", 1, S667, 0x00200000, 4, 2, I667, E667},
  {"rnd_smull_085", 1, S668, 0x00200000, 4, 2, I668, E668},
  {"rnd_umlal_086", 1, S669, 0x00200000, 4, 2, I669, E669},
  {"rnd_smlal_087", 1, S670, 0x00200000, 4, 2, I670, E670},
  {"rnd_umull_088", 1, S671, 0x00200000, 4, 2, I671, E671},
  {"rnd_smull_089", 1, S672, 0x00200000, 4, 2, I672, E672},
  {"rnd_umlal_090", 1, S673, 0x00200000, 4, 2, I673, E673},
  {"rnd_smlal_091", 1, S674, 0x00200000, 4, 2, I674, E674},
  {"rnd_umull_092", 1, S675, 0x00200000, 4, 2, I675, E675},
  {"rnd_smull_093", 1, S676, 0x00200000, 4, 2, I676, E676},
  {"rnd_umlal_094", 1, S677, 0x00200000, 4, 2, I677, E677},
  {"rnd_smlal_095", 1, S678, 0x00200000, 4, 2, I678, E678},
  {"rnd_umull_096", 1, S679, 0x00200000, 4, 2, I679, E679},
  {"rnd_smull_097", 1, S680, 0x00200000, 4, 2, I680, E680},
  {"rnd_umlal_098", 1, S681, 0x00200000, 4, 2, I681, E681},
  {"rnd_smlal_099", 1, S682, 0x00200000, 4, 2, I682, E682},
  {"rnd_vfp_000_vadd_m3", 1, S683, 0x00200000, 3, 1, I683, E683},
  {"rnd_vfp_001_vsub_m1", 1, S684, 0x00200000, 3, 1, I684, E684},
  {"rnd_vfp_002_vmul_m0", 1, S685, 0x00200000, 3, 1, I685, E685},
  {"rnd_vfp_003_vdiv_m3", 1, S686, 0x00200000, 3, 1, I686, E686},
  {"rnd_vfp_004_vadd_m3", 1, S687, 0x00200000, 3, 1, I687, E687},
  {"rnd_vfp_005_vsub_m2", 1, S688, 0x00200000, 3, 1, I688, E688},
  {"rnd_vfp_006_vmul_m2", 1, S689, 0x00200000, 3, 1, I689, E689},
  {"rnd_vfp_007_vdiv_m1", 1, S690, 0x00200000, 3, 1, I690, E690},
  {"rnd_vfp_008_vadd_m2", 1, S691, 0x00200000, 3, 1, I691, E691},
  {"rnd_vfp_009_vsub_m3", 1, S692, 0x00200000, 3, 1, I692, E692},
  {"rnd_vfp_010_vmul_m2", 1, S693, 0x00200000, 3, 1, I693, E693},
  {"rnd_vfp_011_vdiv_m1", 1, S694, 0x00200000, 3, 1, I694, E694},
  {"rnd_vfp_012_vadd_m0", 1, S695, 0x00200000, 3, 1, I695, E695},
  {"rnd_vfp_013_vsub_m1", 1, S696, 0x00200000, 3, 1, I696, E696},
  {"rnd_vfp_014_vmul_m0", 1, S697, 0x00200000, 3, 1, I697, E697},
  {"rnd_vfp_015_vdiv_m3", 1, S698, 0x00200000, 3, 1, I698, E698},
  {"rnd_vfp_016_vadd_m3", 1, S699, 0x00200000, 3, 1, I699, E699},
  {"rnd_vfp_017_vsub_m0", 1, S700, 0x00200000, 3, 1, I700, E700},
  {"rnd_vfp_018_vmul_m1", 1, S701, 0x00200000, 3, 1, I701, E701},
  {"rnd_vfp_019_vdiv_m1", 1, S702, 0x00200000, 3, 1, I702, E702},
  {"rnd_vfp_020_vadd_m2", 1, S703, 0x00200000, 3, 1, I703, E703},
  {"rnd_vfp_021_vsub_m3", 1, S704, 0x00200000, 3, 1, I704, E704},
  {"rnd_vfp_022_vmul_m2", 1, S705, 0x00200000, 3, 1, I705, E705},
  {"rnd_vfp_023_vdiv_m3", 1, S706, 0x00200000, 3, 1, I706, E706},
  {"rnd_vfp_024_vadd_m2", 1, S707, 0x00200000, 3, 1, I707, E707},
  {"rnd_vfp_025_vsub_m1", 1, S708, 0x00200000, 3, 1, I708, E708},
  {"rnd_vfp_026_vmul_m0", 1, S709, 0x00200000, 3, 1, I709, E709},
  {"rnd_vfp_027_vdiv_m2", 1, S710, 0x00200000, 3, 1, I710, E710},
  {"rnd_vfp_028_vadd_m3", 1, S711, 0x00200000, 3, 1, I711, E711},
  {"rnd_vfp_029_vsub_m1", 1, S712, 0x00200000, 3, 1, I712, E712},
  {"rnd_vfp_030_vmul_m3", 1, S713, 0x00200000, 3, 1, I713, E713},
  {"rnd_vfp_031_vdiv_m1", 1, S714, 0x00200000, 3, 1, I714, E714},
  {"rnd_vfp_032_vadd_m2", 1, S715, 0x00200000, 3, 1, I715, E715},
  {"rnd_vfp_033_vsub_m3", 1, S716, 0x00200000, 3, 1, I716, E716},
  {"rnd_vfp_034_vmul_m2", 1, S717, 0x00200000, 3, 1, I717, E717},
  {"rnd_vfp_035_vdiv_m0", 1, S718, 0x00200000, 3, 1, I718, E718},
  {"rnd_vfp_036_vadd_m3", 1, S719, 0x00200000, 3, 1, I719, E719},
  {"rnd_vfp_037_vsub_m0", 1, S720, 0x00200000, 3, 1, I720, E720},
  {"rnd_vfp_038_vmul_m3", 1, S721, 0x00200000, 3, 1, I721, E721},
  {"rnd_vfp_039_vdiv_m3", 1, S722, 0x00200000, 3, 1, I722, E722},
  {"rnd_vfp_040_vadd_m2", 1, S723, 0x00200000, 3, 1, I723, E723},
  {"rnd_vfp_041_vsub_m2", 1, S724, 0x00200000, 3, 1, I724, E724},
  {"rnd_vfp_042_vmul_m0", 1, S725, 0x00200000, 3, 1, I725, E725},
  {"rnd_vfp_043_vdiv_m2", 1, S726, 0x00200000, 3, 1, I726, E726},
  {"rnd_vfp_044_vadd_m0", 1, S727, 0x00200000, 3, 1, I727, E727},
  {"rnd_vfp_045_vsub_m3", 1, S728, 0x00200000, 3, 1, I728, E728},
  {"rnd_vfp_046_vmul_m0", 1, S729, 0x00200000, 3, 1, I729, E729},
  {"rnd_vfp_047_vdiv_m2", 1, S730, 0x00200000, 3, 1, I730, E730},
  {"rnd_vfp_048_vadd_m1", 1, S731, 0x00200000, 3, 1, I731, E731},
  {"rnd_vfp_049_vsub_m3", 1, S732, 0x00200000, 3, 1, I732, E732},
  {"rnd_vfp_050_vmul_m0", 1, S733, 0x00200000, 3, 1, I733, E733},
  {"rnd_vfp_051_vdiv_m1", 1, S734, 0x00200000, 3, 1, I734, E734},
  {"rnd_vfp_052_vadd_m1", 1, S735, 0x00200000, 3, 1, I735, E735},
  {"rnd_vfp_053_vsub_m3", 1, S736, 0x00200000, 3, 1, I736, E736},
  {"rnd_vfp_054_vmul_m2", 1, S737, 0x00200000, 3, 1, I737, E737},
  {"rnd_vfp_055_vdiv_m1", 1, S738, 0x00200000, 3, 1, I738, E738},
  {"rnd_vfp_056_vadd_m1", 1, S739, 0x00200000, 3, 1, I739, E739},
  {"rnd_vfp_057_vsub_m1", 1, S740, 0x00200000, 3, 1, I740, E740},
  {"rnd_vfp_058_vmul_m2", 1, S741, 0x00200000, 3, 1, I741, E741},
  {"rnd_vfp_059_vdiv_m3", 1, S742, 0x00200000, 3, 1, I742, E742},
  {"rnd_vfp_060_vadd_m2", 1, S743, 0x00200000, 3, 1, I743, E743},
  {"rnd_vfp_061_vsub_m3", 1, S744, 0x00200000, 3, 1, I744, E744},
  {"rnd_vfp_062_vmul_m1", 1, S745, 0x00200000, 3, 1, I745, E745},
  {"rnd_vfp_063_vdiv_m2", 1, S746, 0x00200000, 3, 1, I746, E746},
  {"rnd_vfp_064_vadd_m2", 1, S747, 0x00200000, 3, 1, I747, E747},
  {"rnd_vfp_065_vsub_m0", 1, S748, 0x00200000, 3, 1, I748, E748},
  {"rnd_vfp_066_vmul_m1", 1, S749, 0x00200000, 3, 1, I749, E749},
  {"rnd_vfp_067_vdiv_m1", 1, S750, 0x00200000, 3, 1, I750, E750},
  {"rnd_vfp_068_vadd_m3", 1, S751, 0x00200000, 3, 1, I751, E751},
  {"rnd_vfp_069_vsub_m0", 1, S752, 0x00200000, 3, 1, I752, E752},
  {"rnd_vfp_070_vmul_m0", 1, S753, 0x00200000, 3, 1, I753, E753},
  {"rnd_vfp_071_vdiv_m3", 1, S754, 0x00200000, 3, 1, I754, E754},
  {"rnd_vfp_072_vadd_m1", 1, S755, 0x00200000, 3, 1, I755, E755},
  {"rnd_vfp_073_vsub_m2", 1, S756, 0x00200000, 3, 1, I756, E756},
  {"rnd_vfp_074_vmul_m3", 1, S757, 0x00200000, 3, 1, I757, E757},
  {"rnd_vfp_075_vdiv_m0", 1, S758, 0x00200000, 3, 1, I758, E758},
  {"rnd_vfp_076_vadd_m1", 1, S759, 0x00200000, 3, 1, I759, E759},
  {"rnd_vfp_077_vsub_m2", 1, S760, 0x00200000, 3, 1, I760, E760},
  {"rnd_vfp_078_vmul_m2", 1, S761, 0x00200000, 3, 1, I761, E761},
  {"rnd_vfp_079_vdiv_m2", 1, S762, 0x00200000, 3, 1, I762, E762},
  {"rnd_vfp_080_vadd_m0", 1, S763, 0x00200000, 3, 1, I763, E763},
  {"rnd_vfp_081_vsub_m1", 1, S764, 0x00200000, 3, 1, I764, E764},
  {"rnd_vfp_082_vmul_m0", 1, S765, 0x00200000, 3, 1, I765, E765},
  {"rnd_vfp_083_vdiv_m0", 1, S766, 0x00200000, 3, 1, I766, E766},
  {"rnd_vfp_084_vadd_m1", 1, S767, 0x00200000, 3, 1, I767, E767},
  {"rnd_vfp_085_vsub_m2", 1, S768, 0x00200000, 3, 1, I768, E768},
  {"rnd_vfp_086_vmul_m2", 1, S769, 0x00200000, 3, 1, I769, E769},
  {"rnd_vfp_087_vdiv_m0", 1, S770, 0x00200000, 3, 1, I770, E770},
  {"rnd_vfp_088_vadd_m3", 1, S771, 0x00200000, 3, 1, I771, E771},
  {"rnd_vfp_089_vsub_m0", 1, S772, 0x00200000, 3, 1, I772, E772},
  {"rnd_vfp_090_vmul_m2", 1, S773, 0x00200000, 3, 1, I773, E773},
  {"rnd_vfp_091_vdiv_m1", 1, S774, 0x00200000, 3, 1, I774, E774},
  {"rnd_vfp_092_vadd_m1", 1, S775, 0x00200000, 3, 1, I775, E775},
  {"rnd_vfp_093_vsub_m2", 1, S776, 0x00200000, 3, 1, I776, E776},
  {"rnd_vfp_094_vmul_m0", 1, S777, 0x00200000, 3, 1, I777, E777},
  {"rnd_vfp_095_vdiv_m1", 1, S778, 0x00200000, 3, 1, I778, E778},
  {"rnd_vfp_096_vadd_m1", 1, S779, 0x00200000, 3, 1, I779, E779},
  {"rnd_vfp_097_vsub_m2", 1, S780, 0x00200000, 3, 1, I780, E780},
  {"rnd_vfp_098_vmul_m3", 1, S781, 0x00200000, 3, 1, I781, E781},
  {"rnd_vfp_099_vdiv_m2", 1, S782, 0x00200000, 3, 1, I782, E782},
  {"rnd_vfp_100_vadd_m0", 1, S783, 0x00200000, 3, 1, I783, E783},
  {"rnd_vfp_101_vsub_m1", 1, S784, 0x00200000, 3, 1, I784, E784},
  {"rnd_vfp_102_vmul_m3", 1, S785, 0x00200000, 3, 1, I785, E785},
  {"rnd_vfp_103_vdiv_m1", 1, S786, 0x00200000, 3, 1, I786, E786},
  {"rnd_vfp_104_vadd_m2", 1, S787, 0x00200000, 3, 1, I787, E787},
  {"rnd_vfp_105_vsub_m3", 1, S788, 0x00200000, 3, 1, I788, E788},
  {"rnd_vfp_106_vmul_m0", 1, S789, 0x00200000, 3, 1, I789, E789},
  {"rnd_vfp_107_vdiv_m1", 1, S790, 0x00200000, 3, 1, I790, E790},
  {"rnd_vfp_108_vadd_m0", 1, S791, 0x00200000, 3, 1, I791, E791},
  {"rnd_vfp_109_vsub_m0", 1, S792, 0x00200000, 3, 1, I792, E792},
  {"rnd_vfp_110_vmul_m3", 1, S793, 0x00200000, 3, 1, I793, E793},
  {"rnd_vfp_111_vdiv_m2", 1, S794, 0x00200000, 3, 1, I794, E794},
  {"rnd_vfp_112_vadd_m1", 1, S795, 0x00200000, 3, 1, I795, E795},
  {"rnd_vfp_113_vsub_m2", 1, S796, 0x00200000, 3, 1, I796, E796},
  {"rnd_vfp_114_vmul_m3", 1, S797, 0x00200000, 3, 1, I797, E797},
  {"rnd_vfp_115_vdiv_m3", 1, S798, 0x00200000, 3, 1, I798, E798},
  {"rnd_vfp_116_vadd_m1", 1, S799, 0x00200000, 3, 1, I799, E799},
  {"rnd_vfp_117_vsub_m2", 1, S800, 0x00200000, 3, 1, I800, E800},
  {"rnd_vfp_118_vmul_m3", 1, S801, 0x00200000, 3, 1, I801, E801},
  {"rnd_vfp_119_vdiv_m2", 1, S802, 0x00200000, 3, 1, I802, E802},
};
enum { NCASES = 803 };
