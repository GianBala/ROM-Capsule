/* Os desenhos da GPU do 3DS refeitos na placa de vídeo, em resolução maior (hires.h). O motor continua rasterizando tudo em software: a memória do jogo não muda, e daqui só sai a imagem da
 * janela. Cada alvo de renderização tem um par na placa de vídeo, reconhecido pelo endereço e conferido pelo resumo (hash) da memória: se o conteúdo mudou por um caminho que o espelho não
 * acompanha (a CPU, uma cópia crua, um recurso raro da GPU), o par é refeito a partir da memória, na resolução do aparelho. Assim um caso não previsto só perde nitidez, nunca mostra outra
 * imagem.
 *
 * As contas do fragmento (luz, combinadores, névoa) são as de pica_rast.inc. As imagens ficam na orientação das texturas: a linha 0 é a última da memória. */
#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gpuload.h"
#include "hires.h"
#include "pica_rast.h"
#include "reslimit.h"

/* ------------------------------------------------------------------ funções do OpenGL */
#define GLF(X) \
  X(PFNGLGETSTRINGPROC_, GetString) X(PFNGLGETINTEGERVPROC_, GetIntegerv) X(PFNGLGETERRORPROC_, GetError) X(PFNGLENABLEPROC_, Enable) X(PFNGLDISABLEPROC_, Disable) \
  X(PFNGLVIEWPORTPROC_, Viewport) X(PFNGLSCISSORPROC_, Scissor) X(PFNGLCOLORMASKPROC_, ColorMask) X(PFNGLDEPTHMASKPROC_, DepthMask) X(PFNGLDEPTHFUNCPROC_, DepthFunc) \
  X(PFNGLSTENCILFUNCPROC_, StencilFunc) X(PFNGLSTENCILOPPROC_, StencilOp) X(PFNGLSTENCILMASKPROC_, StencilMask) X(PFNGLLOGICOPPROC_, LogicOp) X(PFNGLDRAWARRAYSPROC_, DrawArrays) \
  X(PFNGLREADPIXELSPROC_, ReadPixels) X(PFNGLPIXELSTOREIPROC_, PixelStorei) X(PFNGLGENTEXTURESPROC_, GenTextures) X(PFNGLDELETETEXTURESPROC_, DeleteTextures) \
  X(PFNGLBINDTEXTUREPROC_, BindTexture) X(PFNGLTEXIMAGE2DPROC_, TexImage2D) X(PFNGLTEXPARAMETERIPROC_, TexParameteri) X(PFNGLFLUSHPROC_, Flush) X(PFNGLFLUSHPROC_, Finish) \
  X(PFNGLACTIVETEXTUREPROC, ActiveTexture) X(PFNGLBLENDFUNCSEPARATEPROC, BlendFuncSeparate) X(PFNGLBLENDEQUATIONSEPARATEPROC, BlendEquationSeparate) X(PFNGLBLENDCOLORPROC, BlendColor) \
  X(PFNGLGENBUFFERSPROC, GenBuffers) X(PFNGLDELETEBUFFERSPROC, DeleteBuffers) X(PFNGLBINDBUFFERPROC, BindBuffer) X(PFNGLBUFFERDATAPROC, BufferData) X(PFNGLMAPBUFFERRANGEPROC, MapBufferRange) \
  X(PFNGLUNMAPBUFFERPROC, UnmapBuffer) X(PFNGLBINDBUFFERRANGEPROC, BindBufferRange) X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) \
  X(PFNGLCOMPILESHADERPROC, CompileShader) X(PFNGLGETSHADERIVPROC, GetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) X(PFNGLDELETESHADERPROC, DeleteShader) \
  X(PFNGLCREATEPROGRAMPROC, CreateProgram) X(PFNGLATTACHSHADERPROC, AttachShader) X(PFNGLLINKPROGRAMPROC, LinkProgram) X(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
  X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog) X(PFNGLUSEPROGRAMPROC, UseProgram) X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) X(PFNGLUNIFORM1IPROC, Uniform1i) \
  X(PFNGLUNIFORM4FPROC, Uniform4f) X(PFNGLGETUNIFORMBLOCKINDEXPROC, GetUniformBlockIndex) X(PFNGLUNIFORMBLOCKBINDINGPROC, UniformBlockBinding) \
  X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) \
  X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) \
  X(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
  X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) X(PFNGLBLITFRAMEBUFFERPROC, BlitFramebuffer) X(PFNGLCLEARBUFFERFVPROC, ClearBufferfv) X(PFNGLCLEARBUFFERFIPROC, ClearBufferfi) \
  X(PFNGLGENSAMPLERSPROC, GenSamplers) X(PFNGLDELETESAMPLERSPROC, DeleteSamplers) X(PFNGLBINDSAMPLERPROC, BindSampler) X(PFNGLSAMPLERPARAMETERIPROC, SamplerParameteri) \
  X(PFNGLSAMPLERPARAMETERFPROC, SamplerParameterf) X(PFNGLSAMPLERPARAMETERFVPROC, SamplerParameterfv) \
  X(PFNGLGETSTRINGIPROC, GetStringi) X(PFNGLGENQUERIESPROC, GenQueries) X(PFNGLBEGINQUERYPROC, BeginQuery) X(PFNGLENDQUERYPROC, EndQuery) X(PFNGLGETQUERYOBJECTIVPROC, GetQueryObjectiv) X(PFNGLGETQUERYOBJECTUI64VPROC, GetQueryObjectui64v) \
  X(PFNGLFENCESYNCPROC, FenceSync) X(PFNGLDELETESYNCPROC, DeleteSync) X(PFNGLCLIENTWAITSYNCPROC, ClientWaitSync)

/* as do OpenGL 1.1 não têm tipo pronto em SDL_opengl_glext.h */
typedef const GLubyte *(APIENTRY *PFNGLGETSTRINGPROC_)(GLenum); typedef void (APIENTRY *PFNGLGETINTEGERVPROC_)(GLenum, GLint *); typedef GLenum (APIENTRY *PFNGLGETERRORPROC_)(void);
typedef void (APIENTRY *PFNGLENABLEPROC_)(GLenum); typedef void (APIENTRY *PFNGLDISABLEPROC_)(GLenum); typedef void (APIENTRY *PFNGLVIEWPORTPROC_)(GLint, GLint, GLsizei, GLsizei);
typedef void (APIENTRY *PFNGLSCISSORPROC_)(GLint, GLint, GLsizei, GLsizei); typedef void (APIENTRY *PFNGLCOLORMASKPROC_)(GLboolean, GLboolean, GLboolean, GLboolean);
typedef void (APIENTRY *PFNGLDEPTHMASKPROC_)(GLboolean); typedef void (APIENTRY *PFNGLDEPTHFUNCPROC_)(GLenum); typedef void (APIENTRY *PFNGLSTENCILFUNCPROC_)(GLenum, GLint, GLuint);
typedef void (APIENTRY *PFNGLSTENCILOPPROC_)(GLenum, GLenum, GLenum); typedef void (APIENTRY *PFNGLSTENCILMASKPROC_)(GLuint); typedef void (APIENTRY *PFNGLLOGICOPPROC_)(GLenum);
typedef void (APIENTRY *PFNGLDRAWARRAYSPROC_)(GLenum, GLint, GLsizei); typedef void (APIENTRY *PFNGLREADPIXELSPROC_)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
typedef void (APIENTRY *PFNGLPIXELSTOREIPROC_)(GLenum, GLint); typedef void (APIENTRY *PFNGLGENTEXTURESPROC_)(GLsizei, GLuint *); typedef void (APIENTRY *PFNGLDELETETEXTURESPROC_)(GLsizei, const GLuint *);
typedef void (APIENTRY *PFNGLBINDTEXTUREPROC_)(GLenum, GLuint); typedef void (APIENTRY *PFNGLTEXPARAMETERIPROC_)(GLenum, GLenum, GLint); typedef void (APIENTRY *PFNGLFLUSHPROC_)(void);
typedef void (APIENTRY *PFNGLTEXIMAGE2DPROC_)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);

#define X(t, n) static t p##n;
GLF(X)
#undef X

/* ------------------------------------------------------------------ programas */
/* O estado do desenho (St) e o das luzes (Lt) vão em blocos uniformes: o mesmo layout das estruturas StU e LtU abaixo.
 * O programa que lê a configuração inteira dos blocos (GEN) serve a qualquer desenho, mas a interpreta em cada pixel. Para cada configuração que aparece é compilado outro, com ela escrita como
 * constante (spec_source), que faz as mesmas contas em uma fração do tempo; enquanto ele não fica pronto, o geral desenha. */
static const char VS[] =
  "#version 330 core\n"
  "layout(location=0) in vec4 p; layout(location=1) in float z; layout(location=2) in vec4 c; layout(location=3) in vec4 ta; layout(location=4) in vec3 tb; layout(location=5) in vec4 q;\n"
  "layout(location=6) in vec3 v; layout(location=7) in vec4 r;\n"
  "out vec4 vc; out vec4 vta; out vec3 vtb; out vec4 vq; out vec3 vv; noperspective out float vz; flat out vec4 vr;\n"
  "void main() { gl_Position = p; vz = z; vc = c; vta = ta; vtb = tb; vq = q; vv = v; vr = r; }\n";

static const char GEN[] =
  "#define FL m.y\n#define KIND m.z\n#define ATEST (m.w & 15u)\n#define GF g.y\n#define GTEX g.z\n#define GSH g.w\n#define UA ua\n#define UB ub\n"
  "#define STAGES for (int s = 0; s < 6; s++) stage(tev[s].xyz, tev[s].w);\n#define LAMPS for (int i = 0; i < int(g.x); i++) lamp(i, int(g.x), l[i].f.x, int(l[i].f.y));\n";

static const char FS[] =
  "in vec4 vc; in vec4 vta; in vec3 vtb; in vec4 vq; in vec3 vv; noperspective in float vz; flat in vec4 vr;\n"
  "out vec4 o;\n"
  "layout(std140) uniform St { uvec4 tev[6]; uvec4 m; ivec4 ex; vec4 fogc; uvec4 bord; ivec4 dim; };\n"
  "struct L { vec4 lv, spot, c0, c1, cd, ca, da; uvec4 f; };\n"
  "layout(std140) uniform Lt { L l[8]; vec4 ga; uvec4 g; uvec4 ua; uvec4 ub; vec4 sa; vec4 sb; };\n"
  "uniform sampler2D t0, t1, t2, lutT, fogT;\n"
  "bool bit(uint v, int b) { return ((v >> b) & 1u) != 0u; }\n"
  "ivec4 unpack(uint v) { return ivec4(uvec4(v, v >> 8, v >> 16, v >> 24) & 255u); }\n"
  "ivec4 by(vec4 v) { return ivec4(clamp(v, 0.0, 1.0) * 255.0 + 0.5); }\n"
  /* iluminação (light8) */
  "vec3 rot(vec4 q, vec3 v) { vec3 a = cross(q.xyz, v) + q.w * v; return v + 2.0 * cross(q.xyz, a); }\n"
  "vec3 nrm(vec3 a) { float n = length(a); return n > 0.0 ? a / n : a; }\n"
  "vec3 N, T, V, Ld, H; float nv, ln;\n"
  "float lin(int i, int s) { switch (s) { case 0: return dot(N, H); case 1: return dot(V, H); case 2: return nv; case 3: return ln; case 4: return dot(Ld, l[i].spot.xyz);\n"
  "  case 5: return bit(GF, 20) ? dot(H - N * dot(N, H), T) : 0.0; default: return 0.0; } }\n"
  "float lut(int t, int i, float d) { vec2 e = texelFetch(lutT, ivec2(i, t), 0).xy; return e.x + e.y * d; }\n"
  /* u: bit 0 = usada, bit 1 = só a parte positiva, bits 2-4 = a entrada */
  "float smp(uint u, float sc, int tb, int i, bool two) { float r = lin(i, int((u >> 2) & 7u));\n"
  "  if (bit(u, 1)) { r = (two ? abs(r) : max(r, 0.0)) * 256.0; int k = int(clamp(r, 0.0, 255.0)); return lut(tb, k, clamp(r - float(k), -1.0, 1.0)) * sc; }\n"
  "  r = clamp(r * 128.0, -128.0, 128.0); int k = min(int(floor(r)), 127); return lut(tb, k & 255, r - float(k)) * sc; }\n"
  "vec4 sh, ds, ss;\n"
  "void lamp(int i, int n, uint f, int num) {\n"
  "    uint fl = GF; bool two = bit(f, 1);\n"
  "    vec3 D = bit(f, 0) ? l[i].lv.xyz : vv + l[i].lv.xyz; float len = length(D); Ld = len > 0.0 ? D / len : D; vec3 h = V + Ld; H = nrm(h); ln = dot(Ld, N);\n"
  "    float att = 1.0;\n"
  "    if (!bit(f, 4)) { float s = clamp(len * l[i].da.y + l[i].da.x, 0.0, 1.0) * 256.0; int k = min(int(s), 255); att = lut(16 + num, k, s - float(k)); }\n"
  "    if (bit(f, 5)) att *= smp(UB.z, sb.z, 8 + num, i, two);\n"
  "    float g0 = bit(UA.x, 0) ? smp(UA.x, sa.x, 0, i, two) : 1.0, g1 = bit(UA.y, 0) ? smp(UA.y, sa.y, 1, i, two) : 1.0;\n"
  "    vec3 rf; rf.r = bit(UA.w, 0) ? smp(UA.w, sa.w, 6, i, two) : 1.0; rf.g = bit(UB.x, 0) ? smp(UB.x, sb.x, 5, i, two) : rf.r; rf.b = bit(UB.y, 0) ? smp(UB.y, sb.y, 4, i, two) : rf.r;\n"
  "    if (i == n - 1 && bit(UA.z, 0) && (fl & 0x300u) != 0u) { float fr = smp(UA.z, sa.z, 3, i, two); if (bit(fl, 8)) ds.a = fr; if (bit(fl, 9)) ss.a = fr; }\n"
  "    float nl = two ? abs(ln) : max(ln, 0.0);\n"
  "    if ((f & 12u) != 0u) { float g2 = dot(h, h), gf = g2 == 0.0 ? 0.0 : min(nl / g2, 1.0); if (bit(f, 2)) g0 *= gf; if (bit(f, 3)) g1 *= gf; }\n"
  "    float sat = bit(fl, 10) && nl == 0.0 ? 0.0 : att;\n"
  "    vec3 dk = nl * l[i].cd.rgb, sk = (g0 * l[i].c0.rgb + g1 * rf * l[i].c1.rgb) * sat;\n"
  "    if (bit(f, 6)) { if (bit(fl, 4)) dk *= sh.rgb; if (bit(fl, 5)) sk *= sh.rgb; }\n"
  "    ds.rgb += (dk + l[i].ca.rgb) * att; ss.rgb += sk;\n"
  "}\n"
  "void light(ivec4 bump, ivec4 shad, out ivec4 dif, out ivec4 spe) {\n"
  "  float ql = length(vq); vec4 q = ql > 0.0 ? vq / ql : vec4(0, 0, 0, 1);\n"
  "  vec3 nn = vec3(0, 0, 1), tt = vec3(1, 0, 0); uint fl = GF; uint bm = fl & 3u;\n"
  "  if (bm != 0u) { vec3 p = vec3(bump.rgb) / 127.5 - 1.0; if (bm == 1u) { if (bit(fl, 2)) p.z = sqrt(max(1.0 - p.x * p.x - p.y * p.y, 0.0)); nn = p; } else tt = p; }\n"
  "  N = rot(q, nn); T = bit(fl, 20) ? rot(q, tt) : tt; V = nrm(vv); nv = dot(N, V);\n"
  "  sh = vec4(1.0); if (bit(fl, 3)) { sh = vec4(shad) / 255.0; if (bit(fl, 6)) sh = 1.0 - sh; }\n"
  "  ds = vec4(ga.rgb, 1.0); ss = vec4(0, 0, 0, 1);\n"
  "  LAMPS\n"
  "  if (bit(fl, 3) && bit(fl, 7)) { if (bit(fl, 8)) ds.a *= sh.a; if (bit(fl, 9)) ss.a *= sh.a; }\n"
  "  dif = by(ds); spe = by(ss);\n"
  "}\n"
  /* combinadores (tev8) */
  "ivec3 opc(ivec4 c, uint op) { ivec3 r; switch (int(op & 14u)) { case 2: r = c.aaa; break; case 4: r = c.rrr; break; case 8: r = c.ggg; break; case 12: r = c.bbb; break; default: r = c.rgb; break; }\n"
  "  return (op & 1u) != 0u ? 255 - r : r; }\n"
  "int opa(ivec4 c, uint op) { int r; switch (int(op & 6u)) { case 0: r = c.a; break; case 2: r = c.r; break; case 4: r = c.g; break; default: r = c.b; break; } return (op & 1u) != 0u ? 255 - r : r; }\n"
  "ivec4 d255(ivec4 v) { v += 128; return (v + (v >> 8)) >> 8; }\n"
  "ivec4 comb(uint op, ivec4 a, ivec4 b, ivec4 c) { switch (int(op)) { case 1: return d255(a * b); case 2: return min(a + b, ivec4(255)); case 3: return clamp(a + b - 128, ivec4(0), ivec4(255));\n"
  "  case 4: return d255(a * c + b * (255 - c)); case 5: return max(a - b, ivec4(0)); case 8: return min(d255(a * b) + c, ivec4(255)); case 9: return d255(min(a + b, ivec4(255)) * c); default: return a; } }\n"
  "ivec4 sv[7], prv, buf, nx, kc;\n"
  "ivec4 src(uint k) { return k <= 6u ? sv[int(k)] : k == 13u ? buf : k == 14u ? kc : prv; }\n"
  "void stage(uvec3 t, uint w) {\n"
  "    uint k = t.z;\n"
  "    if (bit(k, 14)) { buf = nx; return; }\n"
  "    kc = unpack(w); ivec4 a, b, c; uint S = t.x, O = t.y;\n"
  "    a = ivec4(opc(src(S & 15u), O & 15u), opa(src((S >> 12) & 15u), (O >> 12) & 7u));\n"
  "    b = ivec4(opc(src((S >> 4) & 15u), (O >> 4) & 15u), opa(src((S >> 16) & 15u), (O >> 16) & 7u));\n"
  "    c = ivec4(opc(src((S >> 8) & 15u), (O >> 8) & 15u), opa(src((S >> 20) & 15u), (O >> 20) & 7u));\n"
  "    uint rop = k & 15u, aop = (k >> 4) & 15u; ivec4 r;\n"
  "    if (rop == 6u || rop == 7u) { ivec3 p = (a.rgb * 2 - 255) * (b.rgb * 2 - 255) + 128; p = (p + ((p >> 31) & 255)) >> 8; r = ivec4(clamp(p.x + p.y + p.z, 0, 255)); if (rop == 6u) r.a = comb(aop, a, b, c).a; }\n"
  "    else { r = comb(rop, a, b, c); if (aop != rop) r.a = comb(aop, a, b, c).a; }\n"
  "    r = min(ivec4(r.rgb << int((k >> 8) & 3u), r.a << int((k >> 10) & 3u)), ivec4(255));\n"
  "    prv = r; buf = nx;\n"
  "    if (bit(k, 12)) nx.rgb = r.rgb; if (bit(k, 13)) nx.a = r.a;\n"
  "}\n"
  "ivec4 combine() { prv = ivec4(0); buf = ivec4(0); nx = unpack(m.x); STAGES return prv; }\n"
  "bool cmp(uint f, int a, int b) { switch (int(f)) { case 0: return false; case 1: return true; case 2: return a == b; case 3: return a != b; case 4: return a < b; case 5: return a <= b; case 6: return a > b; default: return a >= b; } }\n"
  /* uma textura do jogo num desenho 2D: a leitura não passa da borda da imagem (hires_edges); o nível continua o da coordenada de verdade */
  "vec4 tex(sampler2D t, vec2 c, int k) {\n"
  "  if (!bit(KIND, 6 + k) || vr.x > vr.z) return texture(t, c);\n"
  "  vec2 dx = dFdx(c), dy = dFdy(c), p = gl_FragCoord.xy / float(dim.x), d = (clamp(p, vr.xy, vr.zw) - p) * float(dim.x);\n"
  "  c += dx * d.x + dy * d.y;\n"
  "  if (!bit(KIND, 9 + k)) return textureGrad(t, c, dx, dy);\n"
  /* a cor pesada pela opacidade (hires_weighted): os quatro texels em volta, cada um lido no meio, para o amostrador resolver as bordas */
  "  vec2 n = vec2(textureSize(t, 0)), q = c * n - 0.5, i = floor(q), f = q - i;\n"
  "  vec4 a = textureLod(t, (i + 0.5) / n, 0.0), b = textureLod(t, (i + vec2(1.5, 0.5)) / n, 0.0), e = textureLod(t, (i + vec2(0.5, 1.5)) / n, 0.0), g = textureLod(t, (i + 1.5) / n, 0.0);\n"
  "  vec4 w = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y), s = w * vec4(a.a, b.a, e.a, g.a);\n"
  "  float o = s.x + s.y + s.z + s.w;\n"
  "  if (o <= 0.0) s = w;\n"
  "  return vec4((a.rgb * s.x + b.rgb * s.y + e.rgb * s.z + g.rgb * s.w) / (s.x + s.y + s.z + s.w), o); }\n"
  "void main() {\n"
  "  uint fl = FL;\n"
  "  if (bit(fl, 5)) { ivec2 p = ivec2(gl_FragCoord.xy) / dim.x; if (bit(fl, 6)) p.y = dim.y - 1 - p.y; if (p.x >= ex.x && p.x <= ex.z && p.y >= ex.y && p.y <= ex.w) discard; }\n"
  "  float z = vz;\n"
  "#ifdef WBUF\n"
  "  z = clamp(z / gl_FragCoord.w, 0.0, 1.0); gl_FragDepth = z;\n"
  "#endif\n"
  "  z = clamp(z, 0.0, 1.0);\n"
  "  for (int i = 1; i < 7; i++) sv[i] = ivec4(0);\n"
  "  sv[0] = by(vc);\n"
  /* unidades: 0 desligada, 1 imagem, 2 projeção, 3 uma cor só */
  "  uint k0 = KIND & 3u, k1 = (KIND >> 2) & 3u, k2 = (KIND >> 4) & 3u;\n"
  "  if (k0 == 1u) sv[3] = by(tex(t0, vta.xy, 0)); else if (k0 == 2u) sv[3] = by(textureLod(t0, vta.xy / (vtb.z == 0.0 ? 1.0 : vtb.z), 0.0)); else if (k0 == 3u) sv[3] = unpack(bord.x);\n"
  "  if (k1 == 1u) sv[4] = by(tex(t1, vta.zw, 1)); else if (k1 == 3u) sv[4] = unpack(bord.y);\n"
  "  if (k2 == 1u) sv[5] = by(tex(t2, bit(fl, 0) ? vta.zw : vtb.xy, 2)); else if (k2 == 3u) sv[5] = unpack(bord.z);\n"
  "  if (bit(fl, 1)) light(sv[3 + int(GTEX)], sv[3 + int(GSH)], sv[1], sv[2]);\n"
  "  ivec4 c = combine();\n"
  "  if (bit(ATEST, 0) && !cmp((ATEST >> 1) & 7u, c.a, int((m.w >> 8) & 255u))) discard;\n"
  "  if (bit(fl, 3)) { float fi = (bit(fl, 4) ? 1.0 - z : z) * 128.0; int i = min(int(fi), 127); vec2 e = texelFetch(fogT, ivec2(i, 0), 0).xy; float f = clamp(e.x + e.y * (fi - float(i)), 0.0, 1.0);\n"
  "    c.rgb = ivec3(f * vec3(c.rgb) + (1.0 - f) * fogc.rgb + 0.5); }\n"
  "  o = vec4(c) / 255.0;\n"
  "}\n";

/* a tela: cada linha da imagem do aparelho é uma coluna, de baixo para cima. Cada pixel da janela é a média da área que ele cobre (até 4 x 4 leituras, cada uma já a média de 4 texels) */
static const char VS2[] = "#version 330 core\nvoid main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }\n";
static const char FS2[] =
  "#version 330 core\n"
  "uniform sampler2D t; uniform vec4 a, b; uniform int k; out vec4 o;\n" /* a: 1 / largura e altura da saída; b: a coordenada de origem e a escala */
  "void main() { vec3 s = vec3(0.0); for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) { vec2 p = (floor(gl_FragCoord.xy) + (vec2(i, j) + 0.5) / float(k)) * a.xy;\n"
  "  s += textureLod(t, vec2(b.x - p.y * b.z, b.y - p.x * b.w), 0.0).rgb; } o = vec4(s / float(k * k), 1.0); }\n";

/* A profundidade e o estêncil lidos como uma imagem RGBA8 (todos os jogos fazem isto para achar as bordas e desenhar o contorno dos personagens): R é o estêncil, e G, B e A os três bytes da
 * profundidade, do mais alto ao mais baixo. O estêncil é outra passada (FS4), com a extensão ARB_stencil_texturing, que todo driver atual tem. Sem ela o OpenGL 3.3 não lê o estêncil num programa, e cada
 * bit dele vira uma passada com o teste de estêncil, somada às outras: com os 8 bits em uso, a tela dos iniciais do X e do Y fazia mais de cem passadas de tela cheia por imagem. */
static const char FS3[] =
  "#version 330 core\n"
  "uniform sampler2D t; uniform vec4 a; out vec4 o;\n"
  "void main() { if (a.x > 0.0) { o = vec4(a.x, 0.0, 0.0, 0.0); return; } uint d = uint(texelFetch(t, ivec2(gl_FragCoord.xy), 0).r * 16777215.0 + 0.5);\n"
  "  o = vec4(0.0, vec3(uvec3(d >> 16, d >> 8, d) & 255u) / 255.0); }\n";

static const char FS4[] =
  "#version 330 core\n"
  "uniform usampler2D t; out vec4 o;\n"
  "void main() { o = vec4(float(texelFetch(t, ivec2(gl_FragCoord.xy), 0).r) / 255.0, 0.0, 0.0, 0.0); }\n";

/* ------------------------------------------------------------------ estado */
typedef struct { uint32_t tev[6][4], m[4]; int32_t ex[4]; float fogc[4]; uint32_t bord[4]; int32_t dim[4]; } StU;
typedef struct { float lv[4], spot[4], c0[4], c1[4], cd[4], ca[4], da[4]; uint32_t f[4]; } LU;
typedef struct { LU l[8]; float ga[4]; uint32_t g[4], ua[4], ub[4]; float sa[4], sb[4]; } LtU;
typedef struct { float p[4], z, c[4], t[6], tw, q[4], v[3], r[4]; } Vtx;
_Static_assert(sizeof(Vtx) == 27 * 4 && sizeof(StU) == 11 * 16 && sizeof(LU) == 8 * 16, "o layout dos blocos uniformes");

/* o par de uma imagem da memória do console */
typedef struct {
  const uint8_t *p;               /* onde ela está; NULL = vaga */
  uint32_t w, h, bytes;
  int fmt;                        /* 0 a 4: formato de cor, na ordem das texturas; -1 a -4: profundidade (-1 - formato) */
  bool linear;                    /* em linhas (a saída para a tela), e não em blocos 8x8 */
  GLuint tex;
  uint64_t hash; uint32_t gen;    /* o resumo da memória depois da última operação, e a última vez em que foi conferido */
  bool ok, rich;                  /* corresponde à memória; tem desenho em alta resolução (e não só a ampliação do que estava na memória) */
  bool touched;                   /* mudou nesta lista: o resumo é refeito no fim dela */
  uint32_t used;
  GLsync fence; GLuint pbo; uint32_t pbo_n;     /* a imagem já reduzida ao tamanho da janela, a caminho da memória (screen_pass) */
  int sw, sh; uint32_t row, cols; bool sent;
  GLuint alias; bool alias_ok;    /* a profundidade convertida para RGBA8 (depth_image) */
  GLuint alt, alt_alias; int alt_s; /* as mesmas imagens na outra escala, prontas para set_scale: criar uma espera a placa acabar o que tem na fila */
  uint32_t seq;                   /* o número da imagem mandada para a memória */
  uint8_t st_bits;                /* os bits do estêncil que podem estar ligados */
  uint32_t made; bool cut;        /* a transferência que fez esta imagem de tela, e se a cena não continua a anterior (quadro extra) */
} Surf;
enum { MAX_SURF = 64, TEX_CAP = 8192, SMP_CAP = 256, RING_V = 24 << 20, RING_U = 4 << 20, MAX_S = 12 };
typedef struct { uint64_t key; GLuint tex; uint32_t bytes, used; } TexGl;
typedef struct { uint64_t key; uint32_t border; GLuint id; } SmpGl;
enum { RING_PARTS = 4 };
typedef struct { GLuint buf; GLenum target; uint32_t size, at; bool used[RING_PARTS]; GLsync done[RING_PARTS]; } Ring; /* de cada parte: se recebeu dados desde que o anel entrou nela, e o sinal de que a placa já os leu */
/* a parte do estado que escolhe o programa: o que muda de quadro em quadro (cores, posições, tabelas) fica de fora */
typedef struct { uint32_t tev[6][3], fl, kind, atest, wbuf, g[4], ua[4], ub[4], lf[8][2]; } Spec;
typedef struct { Spec k; SDL_atomic_t state, px, taken; GLuint prog; } SpecP; /* state: 0 = na fila, 1 = pronto, 2 = o driver recusou; px: a área que ele desenharia no último quadro que o pediu */
enum { TIMERS = 256 };
typedef struct { GLuint id; uint64_t frame; int s; GpuPx px; } Timer; /* uma fila cujo tempo a placa ainda vai dizer */
enum { SPEC_CAP = 1024 };
#define COARSE_S 4 /* a escala das cenas novas; menos (H.rough) na placa que não a sustenta */
#define LIMIT_MS 4.0 /* a espera pela imagem que cabe num quadro */
#define LATE_MS 5.0 /* quanto um quadro espera pela imagem antes de repetir a anterior; mais que o limite de hires_paced, para o limitador enxergar o atraso */
enum { STEADY = 15 }; /* em quantos quadros sem programa por compilar a cena deixa de ser nova */

static struct {
  bool on, current;
  char why[200];
  SDL_Window *win; SDL_GLContext ctx;
  SDL_Window *old_win; SDL_GLContext old_ctx;
  GLuint prog[2], prog2, prog3, prog4 /* 0 = sem ARB_stencil_texturing */, vao, vao0, fbo, fbo2, dummy, out_tex, scratch[2]; /* o rascunho de cada escala: a cheia e a das cenas novas */
  GLint u_a, u_b, u_k, u_a3;
  int out_w, out_h, scratch_w[2], scratch_h[2];
  int S, full, cap, max_tex, uba;
  uint32_t gen, frame, seq;
  Surf sets[2][MAX_SURF], *surf;  /* as imagens do jogo e as do quadro extra, no meio do caminho entre duas cenas; `surf` é o conjunto em uso */
  /* o quadro extra: ligado; o conjunto 1 acompanha as operações (`live`), e há quantas telas de cima (`age`); a tela mostra o conjunto 1 neste quadro */
  N3DS *n; bool extra, live, use_mid[2]; int age;
  struct { const uint8_t *p; uint32_t made; int age, gap[2]; } shown[2]; /* a imagem que cada tela mostra, há quantos quadros, e quantos as últimas duas duraram */
  uint32_t made;
  struct { const uint8_t *p; uint32_t n; uint64_t h; } memo[16]; int memos; /* resumos da operação atual: os dois conjuntos espelham a mesma memória */
  TexGl *tex; uint32_t tex_n; uint64_t tex_bytes;
  SmpGl smp[SMP_CAP]; int smp_n;
  Ring v, u;
  double wait, wait_ms;           /* a espera pela imagem: neste quadro e a média (hires_paced) */
  double left;                    /* o que sobrava do quadro antes de a janela ser desenhada (hires_left) */
  struct { Surf *s; uint32_t seq; } owed[2]; /* a imagem que a tela deixou de mostrar por não estar pronta */
  int want; ResLimit limit;
  GpuLoad load; Timer timer[TIMERS]; uint32_t timer_a, timer_b; /* o tempo da placa (gpuload.h) */
  GpuPx px, scene; uint64_t px_frame; double spent; /* a área deste quadro do jogo e a do último inteiro que desenhou, e o custo previsto do que já foi mandado neste */
  int rough; bool in_rough; uint64_t skipped;    /* a escala das cenas novas nesta placa, e as filas que ficaram com a imagem do aparelho */
  bool automatic, coarse; int pending, steady; /* pouca resolução enquanto os programas da cena não ficam prontos; os desenhos deste quadro que esperam por um, e há quantos quadros nenhum espera */
  uint64_t flushes, natives, uploads, screens, misses, generic, repeats, mids;
  HrLate late[2];                 /* quantas vezes seguidas a imagem da tela não chegou a tempo */
  /* os programas por configuração, compilados por uma thread com o seu próprio contexto, que divide os objetos com o principal */
  SpecP *spec; uint32_t spec_n, spec_asked; int16_t *spec_at;
  SDL_Window *cwin; SDL_GLContext cctx; SDL_Thread *cth; SDL_sem *csem; SDL_atomic_t cquit, spec_ready; /* spec_ready: quantas configurações a thread já pode ver */
} H;

const char *hires_reason(void) { return H.why; }
int hires_scale(void) { return !H.on ? 0 : H.coarse && H.full > H.S ? H.full : H.S; } /* a pouca resolução de uma cena nova dura menos de um segundo: a janela não muda por ela */
void hires_left(double ms) { H.left = ms; }

static bool fail(const char *m) { snprintf(H.why, sizeof H.why, "%s", m); return false; }

static void enter(void) {
  if (H.current) return;
  H.old_win = SDL_GL_GetCurrentWindow(); H.old_ctx = SDL_GL_GetCurrentContext();
  SDL_GL_MakeCurrent(H.win, H.ctx);
  H.current = true;
}
void hires_done(void) {
  if (!H.current) return;
  if (H.old_ctx) SDL_GL_MakeCurrent(H.old_win, H.old_ctx);
  H.current = false;
}

static GLuint shader(GLenum type, const char *a, const char *b) {
  GLuint s = pCreateShader(type);
  const char *v[2] = {a, b};
  pShaderSource(s, 2, v, NULL);
  pCompileShader(s);
  GLint ok = 0;
  pGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char log[1500] = ""; pGetShaderInfoLog(s, sizeof log, NULL, log); fprintf(stderr, "hires: %s\n", log); }
  return s;
}
static void prepare(GLuint p) { /* as texturas e os blocos do programa, sempre nas mesmas unidades */
  static const char *const T[5] = {"t0", "t1", "t2", "lutT", "fogT"};
  pUseProgram(p);
  for (int i = 0; i < 5; i++) pUniform1i(pGetUniformLocation(p, T[i]), i);
  GLuint st = pGetUniformBlockIndex(p, "St"), lt = pGetUniformBlockIndex(p, "Lt");
  if (st != GL_INVALID_INDEX) pUniformBlockBinding(p, st, 0);
  if (lt != GL_INVALID_INDEX) pUniformBlockBinding(p, lt, 1); /* o programa de um desenho sem luz não tem o bloco */
}
static GLuint program(const char *vs, const char *fa, const char *fb) {
  GLuint p = pCreateProgram(), a = shader(GL_VERTEX_SHADER, vs, ""), b = shader(GL_FRAGMENT_SHADER, fa, fb);
  pAttachShader(p, a); pAttachShader(p, b);
  pLinkProgram(p);
  pDeleteShader(a); pDeleteShader(b);
  GLint ok = 0;
  pGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) { char log[1500] = ""; pGetProgramInfoLog(p, sizeof log, NULL, log); fprintf(stderr, "hires: %s\n", log); return 0; }
  return p;
}

static void ring_seal(Ring *r, int from, int to) { /* o anel saiu das partes fora de from..to: elas ficam livres quando a placa acabar o que já foi pedido */
  for (int i = 0; i < RING_PARTS; i++) if (r->used[i] && (i < from || i > to)) { r->done[i] = pFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); r->used[i] = false; }
}
/* Um pedaço do anel, para escrever. Os dados de um desenho ainda em uso pela placa nunca são sobrescritos: o anel só entra numa parte depois de a placa a ter lido, o que
 * quase sempre já aconteceu (é a parte de uma volta atrás). Sem GL_MAP_INVALIDATE_RANGE_BIT: com ele o driver da NVIDIA guarda uma cópia por pedaço (mais de 1,3 GB num voo do Alpha Sapphire). */
static void *ring_map(Ring *r, uint32_t n, uint32_t align, uint32_t *off) {
  uint32_t at = (r->at + align - 1) / align * align;
  pBindBuffer(r->target, r->buf);
  if (n > r->size) { /* não cabe no anel inteiro: outra memória, maior */
    for (int i = 0; i < RING_PARTS; i++) { if (r->done[i]) pDeleteSync(r->done[i]); r->done[i] = 0; r->used[i] = false; }
    r->size = n; at = 0;
    pBufferData(r->target, r->size, NULL, GL_STREAM_DRAW);
  } else if (at + n > r->size) { ring_seal(r, RING_PARTS, 0); at = 0; }
  uint32_t part = (r->size + RING_PARTS - 1) / RING_PARTS;
  int from = (int)(at / part), to = (int)((at + (n ? n - 1 : 0)) / part);
  ring_seal(r, from, to);
  for (int i = from; i <= to; i++) {
    r->used[i] = true;
    if (!r->done[i]) continue;
    while (pClientWaitSync(r->done[i], GL_SYNC_FLUSH_COMMANDS_BIT, 100000000) == GL_TIMEOUT_EXPIRED) {}
    pDeleteSync(r->done[i]); r->done[i] = 0;
  }
  void *p = pMapBufferRange(r->target, at, n, GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
  *off = at; r->at = at + n;
  return p;
}

/* ------------------------------------------------------------------ superfícies */
static bool is_depth(const Surf *s) { return s->fmt < 0; }
static bool opaque(int fmt) { return fmt == 1 || fmt == 3; }
static int bpp_of(int fmt) { return fmt == 0 ? 4 : fmt == 1 ? 3 : fmt > 1 ? 2 : fmt == -1 ? 2 : fmt == -3 ? 3 : 4; }

static void tex_params(GLint filter) {
  pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
  pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
}
static GLuint image(int w, int h, bool depth, const void *px) {
  GLuint t = 0;
  pGenTextures(1, &t);
  pBindTexture(GL_TEXTURE_2D, t);
  if (depth) pTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, w, h, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, px);
  else pTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
  tex_params(depth ? GL_NEAREST : GL_LINEAR);
  return t;
}

static void drop(GLuint *t) { if (*t) pDeleteTextures(1, t); *t = 0; }
static void surf_free(Surf *s) { drop(&s->tex); drop(&s->alias); drop(&s->alt); drop(&s->alt_alias); if (s->pbo) pDeleteBuffers(1, &s->pbo); if (s->fence) pDeleteSync(s->fence); memset(s, 0, sizeof *s); }

static Surf *surf_find(const uint8_t *p, uint32_t w, uint32_t h, int fmt, bool linear) {
  for (int i = 0; i < MAX_SURF; i++) { Surf *s = &H.surf[i]; if (s->p == p && s->w == w && s->h == h && s->fmt == fmt && s->linear == linear) return s; }
  return NULL;
}
static Surf *surf_get(const uint8_t *p, uint32_t w, uint32_t h, int fmt, bool linear) {
  Surf *s = surf_find(p, w, h, fmt, linear);
  if (!s) {
    s = &H.surf[0];
    for (int i = 0; i < MAX_SURF; i++) { if (!H.surf[i].p) { s = &H.surf[i]; break; } if (H.surf[i].used < s->used) s = &H.surf[i]; }
    surf_free(s);
    s->p = p; s->w = w; s->h = h; s->fmt = fmt; s->linear = linear;
    s->bytes = w * h * (uint32_t)bpp_of(fmt);
    s->tex = image((int)w * H.S, (int)h * H.S, fmt < 0, NULL);
    if (H.S > H.rough) { s->alt_s = H.rough; s->alt = image((int)w * H.rough, (int)h * H.rough, fmt < 0, NULL); }
  }
  s->used = H.gen;
  return s;
}
/* o resumo de um pedaço da memória, que não muda dentro de uma operação */
static uint64_t mem_hash(const uint8_t *p, uint32_t n) {
  if (!H.live) return pica_mem_hash(p, n);
  for (int i = 0; i < H.memos; i++) if (H.memo[i].p == p && H.memo[i].n == n) return H.memo[i].h;
  uint64_t h = pica_mem_hash(p, n);
  if (H.memos < 16) { H.memo[H.memos].p = p; H.memo[H.memos].n = n; H.memo[H.memos++].h = h; }
  return h;
}
/* uma operação do jogo: `f` nas imagens dele e, com o quadro extra, nas do meio do caminho, que a janela mostra primeiro */
#define BOTH(f) do { H.memos = 0; if (H.live) { H.surf = H.sets[1]; f; } H.surf = H.sets[0]; f; } while (0)

/* o que foi escrito em `s` estraga as outras imagens que ocupam a mesma memória */
static void clobber(const Surf *s) {
  for (int i = 0; i < MAX_SURF; i++) { Surf *o = &H.surf[i]; if (o != s && o->p && o->p < s->p + s->bytes && s->p < o->p + o->bytes) o->ok = false; }
}
static bool surf_ok(Surf *s) {
  if (s->ok && s->gen != H.gen) { s->ok = mem_hash(s->p, s->bytes) == s->hash; s->gen = H.gen; }
  return s->ok;
}
static void surf_seal(Surf *s) { s->sent = false; s->hash = mem_hash(s->p, s->bytes); s->gen = H.gen; s->ok = true; s->touched = false; }

static void attach(GLuint fbo, const Surf *c, const Surf *d) {
  pBindFramebuffer(GL_FRAMEBUFFER, fbo);
  pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, c ? c->tex : 0, 0);
  pFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, d ? d->tex : 0, 0);
}

static void blit(GLuint src, GLuint dst, bool depth, const int a[4], const int b[4], GLenum filter) {
  GLenum at = depth ? GL_DEPTH_STENCIL_ATTACHMENT : GL_COLOR_ATTACHMENT0;
  pBindFramebuffer(GL_READ_FRAMEBUFFER, H.fbo2);
  pFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
  pFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
  pFramebufferTexture2D(GL_READ_FRAMEBUFFER, at, GL_TEXTURE_2D, src, 0);
  pBindFramebuffer(GL_DRAW_FRAMEBUFFER, H.fbo);
  pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
  pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
  pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, at, GL_TEXTURE_2D, dst, 0);
  pDisable(GL_SCISSOR_TEST);
  pColorMask(1, 1, 1, 1); pDepthMask(1); pStencilMask(255);
  pBlitFramebuffer(a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3], depth ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : GL_COLOR_BUFFER_BIT, depth ? GL_NEAREST : filter);
}

static uint32_t px_rgba(const uint8_t *p, int fmt) {
  uint32_t v = p[0] | (uint32_t)p[1] << 8, r, g, b, a = 255;
  switch (fmt) {
  case 0: return p[3] | (uint32_t)p[2] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[0] << 24;
  case 1: return p[2] | (uint32_t)p[1] << 8 | (uint32_t)p[0] << 16 | 0xFF000000u;
  case 2: r = v >> 11 & 31; g = v >> 6 & 31; b = v >> 1 & 31; a = (v & 1) * 255; r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2; break;
  case 3: r = v >> 11 & 31; g = v >> 5 & 63; b = v & 31; r = r << 3 | r >> 2; g = g << 2 | g >> 4; b = b << 3 | b >> 2; break;
  default: r = (v >> 12 & 15) * 17; g = (v >> 8 & 15) * 17; b = (v >> 4 & 15) * 17; a = (v & 15) * 17; break;
  }
  return r | g << 8 | b << 16 | a << 24;
}
/* a profundidade como o OpenGL a quer: 24 bits em cima e o estêncil embaixo */
static uint32_t px_depth(uint32_t v, int fmt) { return fmt == -1 ? ((v & 0xFFFF) * 0x10001u) & 0xFFFFFF00u : fmt == -3 ? v << 8 : v << 8 | v >> 24; }

/* refaz o par a partir da memória, na resolução do aparelho */
static void surf_load(Surf *s) {
  static const uint8_t MX[8] = {0, 1, 4, 5, 16, 17, 20, 21};
  uint32_t *px = malloc((size_t)s->w * s->h * 4);
  if (!px) return;
  int b = bpp_of(s->fmt);
  for (uint32_t y = 0; y < s->h; y++) {
    uint32_t *d = px + (size_t)(s->h - 1 - y) * s->w;
    for (uint32_t x = 0; x < s->w; x++) {
      size_t i = s->linear ? (size_t)y * s->w + x : ((size_t)(y >> 3) * (s->w >> 3) + (x >> 3)) * 64 + MX[x & 7] + MX[y & 7] * 2u;
      const uint8_t *p = s->p + i * (size_t)b;
      d[x] = s->fmt >= 0 ? px_rgba(p, s->fmt) : px_depth(p[0] | (uint32_t)p[1] << 8 | (b > 2 ? (uint32_t)p[2] << 16 : 0) | (b > 3 ? (uint32_t)p[3] << 24 : 0), s->fmt);
    }
  }
  GLuint t = image((int)s->w, (int)s->h, is_depth(s), px);
  free(px);
  blit(t, s->tex, is_depth(s), (int[]){0, 0, (int)s->w, (int)s->h}, (int[]){0, 0, (int)s->w * H.S, (int)s->h * H.S}, GL_NEAREST);
  pDeleteTextures(1, &t);
  H.uploads++;
  surf_seal(s);
  s->rich = s->alias_ok = false;
  s->st_bits = 255;
}

/* ------------------------------------------------------------------ texturas */
static TexGl *tex_slot(uint64_t key) {
  uint32_t k = (uint32_t)(key ^ key >> 32) % TEX_CAP;
  while (H.tex[k].tex && H.tex[k].key != key) k = (k + 1) % TEX_CAP;
  return &H.tex[k];
}
static void tex_trim(uint32_t age) { /* solta o que não foi usado nos últimos `age` quadros */
  TexGl *old = H.tex;
  H.tex = calloc(TEX_CAP, sizeof *H.tex);
  if (!H.tex) { H.tex = old; return; }
  H.tex_n = 0; H.tex_bytes = 0;
  for (int i = 0; i < TEX_CAP; i++) if (old[i].tex) {
    if (H.frame - old[i].used > age) { pDeleteTextures(1, &old[i].tex); continue; }
    *tex_slot(old[i].key) = old[i];
    H.tex_n++; H.tex_bytes += old[i].bytes;
  }
  free(old);
}
static GLuint tex_put(uint64_t key, GLuint t, uint32_t bytes) {
  *tex_slot(key) = (TexGl){key, t, bytes, H.frame};
  H.tex_n++; H.tex_bytes += bytes;
  return t;
}
static GLuint tex_native(const RTex *t) {
  uint64_t key = (t->hash ^ ((uint64_t)t->w << 40 | (uint64_t)t->h << 20 | (uint64_t)t->nlev << 8 | (uint64_t)t->fmt)) * 0x9FB21C651E98DF25ull;
  TexGl *e = tex_slot(key);
  if (e->tex) { e->used = H.frame; return e->tex; }
  GLuint id = 0;
  pGenTextures(1, &id);
  pBindTexture(GL_TEXTURE_2D, id);
  uint32_t n = 0;
  for (int l = 0; l < t->nlev; l++) { pTexImage2D(GL_TEXTURE_2D, l, GL_RGBA8, t->w >> l, t->h >> l, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->pix[0] + t->off[l]); n += (uint32_t)(t->w >> l) * (uint32_t)(t->h >> l) * 4; }
  pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, t->nlev - 1);
  return tex_put(key, id, n);
}
/* uma tabela de pares (valor, diferença) como imagem de ponto flutuante */
static GLuint tex_table(const void *p, int w, int h) {
  uint32_t n = (uint32_t)(w * h) * 8;
  uint64_t key = pica_mem_hash(p, n) ^ 0x5555555555555555ull;
  TexGl *e = tex_slot(key);
  if (e->tex) { e->used = H.frame; return e->tex; }
  GLuint id = 0;
  pGenTextures(1, &id);
  pBindTexture(GL_TEXTURE_2D, id);
  pTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, w, h, 0, GL_RG, GL_FLOAT, p);
  tex_params(GL_NEAREST);
  return tex_put(key, id, n);
}

static GLuint sampler(const RTex *t, bool one) { /* one: a imagem só tem um nível (um alvo de renderização) */
  static const GLint WRAP[8] = {GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER, GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER, GL_REPEAT, GL_REPEAT};
  int nl = one ? 1 : t->nlev, bias = (int)lrintf(t->bias * 256.0f);
  uint64_t key = (uint64_t)t->ws | (uint64_t)t->wt << 3 | (uint64_t)t->mag << 6 | (uint64_t)t->min << 7 | (uint64_t)t->mip << 8 | (uint64_t)(nl > 1) << 9 | (uint64_t)t->lmin << 10 | (uint64_t)t->lmax << 14 |
                 (uint64_t)(uint16_t)bias << 18;
  uint32_t border = t->ws == 1 || t->wt == 1 || t->ws == 5 || t->wt == 5 ? t->border : 0;
  for (int i = 0; i < H.smp_n; i++) if (H.smp[i].key == key && H.smp[i].border == border) return H.smp[i].id;
  if (H.smp_n == SMP_CAP) { for (int i = 0; i < SMP_CAP; i++) pDeleteSamplers(1, &H.smp[i].id); H.smp_n = 0; }
  GLuint id = 0;
  pGenSamplers(1, &id);
  pSamplerParameteri(id, GL_TEXTURE_WRAP_S, WRAP[t->ws]); pSamplerParameteri(id, GL_TEXTURE_WRAP_T, WRAP[t->wt]);
  pSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, t->mag ? GL_LINEAR : GL_NEAREST);
  if (nl == 1) pSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, t->min ? GL_LINEAR : GL_NEAREST);
  else {
    pSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, t->mip ? (t->min ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR) : t->min ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST);
    pSamplerParameterf(id, GL_TEXTURE_MIN_LOD, (float)t->lmin); pSamplerParameterf(id, GL_TEXTURE_MAX_LOD, (float)t->lmax);
    pSamplerParameterf(id, GL_TEXTURE_LOD_BIAS, t->bias);
  }
  const float bc[4] = {(float)(border & 255) / 255.0f, (float)(border >> 8 & 255) / 255.0f, (float)(border >> 16 & 255) / 255.0f, (float)(border >> 24) / 255.0f};
  pSamplerParameterfv(id, GL_TEXTURE_BORDER_COLOR, bc);
  H.smp[H.smp_n++] = (SmpGl){key, border, id};
  return id;
}

/* uma cópia de um pedaço de `s` (linhas de memória `row` a `row + h`): a textura que o jogo lê é o próprio alvo do desenho, ou só uma parte da imagem */
static GLuint scratch_copy(const Surf *s, uint32_t row, uint32_t h) {
  int w = (int)s->w * H.S, hh = (int)h * H.S;
  int k = H.in_rough;
  if (H.scratch_w[k] != w || H.scratch_h[k] != hh) { drop(&H.scratch[k]); H.scratch[k] = image(w, hh, false, NULL); H.scratch_w[k] = w; H.scratch_h[k] = hh; }
  int y0 = (int)(s->h - row - h) * H.S;
  blit(s->tex, H.scratch[k], false, (int[]){0, y0, w, y0 + hh}, (int[]){0, 0, w, hh}, GL_NEAREST);
  return H.scratch[k];
}

/* o tempo da placa até timer_end entra na conta do quadro (gpuload.h); NULL = a placa está atrasada demais para mais uma medida */
static Timer *timer_begin(GpuPx px) {
  if (H.timer_b - H.timer_a >= TIMERS) return NULL;
  Timer *t = &H.timer[H.timer_b % TIMERS];
  if (!t->id) pGenQueries(1, &t->id);
  t->frame = H.n ? H.n->frames : 0; t->s = H.S; t->px = px;
  pBeginQuery(GL_TIME_ELAPSED, t->id);
  return t;
}
static void timer_end(Timer *t) { if (t) { pEndQuery(GL_TIME_ELAPSED); H.timer_b++; } }

static GLuint depth_image(Surf *s) {
  if (s->alias_ok) return s->alias;
  int w = (int)s->w * H.S, h = (int)s->h * H.S;
  if (!s->alias) s->alias = image(w, h, false, NULL);
  Timer *tm = timer_begin((GpuPx){0});
  attach(H.fbo, &(Surf){.tex = s->alias}, NULL);
  pViewport(0, 0, w, h);
  pDisable(GL_SCISSOR_TEST); pDisable(GL_DEPTH_TEST); pDisable(GL_STENCIL_TEST); pDisable(GL_BLEND); pDisable(GL_COLOR_LOGIC_OP);
  pColorMask(1, 1, 1, 1);
  pUseProgram(H.prog3);
  pBindVertexArray(H.vao0);
  pActiveTexture(GL_TEXTURE0);
  pBindTexture(GL_TEXTURE_2D, s->tex);
  pUniform4f(H.u_a3, 0, 0, 0, 0);
  pDrawArrays(GL_TRIANGLES, 0, 3);
  pBindTexture(GL_TEXTURE_2D, H.dummy);
  if (s->st_bits && H.prog4) {
    pBindTexture(GL_TEXTURE_2D, s->tex);
    pTexParameteri(GL_TEXTURE_2D, GL_DEPTH_STENCIL_TEXTURE_MODE, GL_STENCIL_INDEX);
    pUseProgram(H.prog4);
    pColorMask(1, 0, 0, 0);
    pDrawArrays(GL_TRIANGLES, 0, 3);
    pTexParameteri(GL_TEXTURE_2D, GL_DEPTH_STENCIL_TEXTURE_MODE, GL_DEPTH_COMPONENT);
    pBindTexture(GL_TEXTURE_2D, H.dummy);
  } else if (s->st_bits) {
    attach(H.fbo, &(Surf){.tex = s->alias}, s);
    pDepthMask(0); pStencilMask(0); pColorMask(1, 0, 0, 0);
    pEnable(GL_STENCIL_TEST); pStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    pEnable(GL_BLEND); pBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD); pBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
    for (int b = 0; b < 8; b++) if ((s->st_bits >> b) & 1) {
      pStencilFunc(GL_EQUAL, 255, 1u << b);
      pUniform4f(H.u_a3, (float)(1 << b) / 255.0f, 0, 0, 0);
      pDrawArrays(GL_TRIANGLES, 0, 3);
    }
    pDisable(GL_STENCIL_TEST); pDisable(GL_BLEND);
  }
  pActiveTexture(GL_TEXTURE0 + 5);
  timer_end(tm);
  s->alias_ok = true;
  return s->alias;
}

/* a textura é a imagem de um alvo? Então vale o par em alta resolução. `target` é o alvo do desenho atual */
static GLuint tex_surface(const RTex *t, const Surf *target, bool *copied) {
  if (t->fmt > 4 || t->nlev != 1) return 0;
  for (int i = 0; i < MAX_SURF; i++) {
    Surf *s = &H.surf[i];
    if (s->fmt == -4 && t->fmt == 0 && s->p == t->src && s->w == (uint32_t)t->w && s->h == (uint32_t)t->h && surf_ok(s) && s->rich) { s->used = H.gen; return depth_image(s); }
    if (!s->p || s->fmt != t->fmt || s->linear || s->w != (uint32_t)t->w || t->src < s->p || t->src + t->bytes > s->p + s->bytes || (s != target && !surf_ok(s)) || !s->rich) continue;
    uint32_t line = s->w * 8 * (uint32_t)bpp_of(s->fmt), d = (uint32_t)(t->src - s->p);
    if (d % line) continue;
    s->used = H.gen;
    if (s != target && !d && s->h == (uint32_t)t->h) return s->tex;
    if (*copied) return 0; /* só há um rascunho por desenho */
    *copied = true;
    return scratch_copy(s, d / line * 8, (uint32_t)t->h);
  }
  return 0;
}

/* ------------------------------------------------------------------ os desenhos */
static void list_begin(void) {
  H.gen++;
  /* o conjunto do quadro extra só acompanha quando ele vai ser visto: com as cenas durando dois quadros ou mais. De volta, o que ele tinha não vale */
  bool live = H.extra && (SDL_min(H.shown[0].gap[0], H.shown[0].gap[1]) > 1 || SDL_min(H.shown[1].gap[0], H.shown[1].gap[1]) > 1);
  if (live && !H.live) { for (int i = 0; i < MAX_SURF; i++) H.sets[1][i].ok = false; H.age = 0; }
  H.live = live;
  if (H.n) H.n->hr_extra = !H.extra ? 0 : live ? 2 : 1;
}
static void seal_all(void) { for (int i = 0; i < MAX_SURF; i++) if (H.surf[i].p && H.surf[i].touched) surf_seal(&H.surf[i]); }
static void list_end(void) { BOTH(seal_all()); }

/* a fila fica só na memória: o par em alta resolução é refeito de lá quando fizer falta */
static void draw_native(const FB *f, int df) {
  Surf *c = surf_find(f->color, f->w, f->h, f->cfmt, false), *d = f->depth ? surf_find(f->depth, f->w, f->h, df, false) : NULL;
  if (c) { c->ok = false; clobber(c); }
  if (d) { d->ok = false; clobber(d); }
}

static bool supported(const RQueue *q) {
  for (uint32_t i = 0; i < q->nst; i++) {
    const RState *s = &q->st[i];
    if ((s->tex_used & 8) || s->shadow_out) return false;
    for (int k = 0; k < 3; k++) if (((s->tex_used >> k) & 1) && (s->tex[k].type == 1 || s->tex[k].type == 2 || s->tex[k].type == 4)) return false;
  }
  return true;
}

static uint32_t lut_bits(const LutUse *u) { return (uint32_t)u->on | (uint32_t)u->abs << 1 | (uint32_t)u->in << 2; }
static void light_block(const LightS *l, LtU *o) {
  memset(o, 0, sizeof *o);
  for (int i = 0; i < l->n; i++) {
    const LightC *c = &l->c[i];
    LU *u = &o->l[i];
    memcpy(u->lv, c->lv, 12); memcpy(u->spot, c->spot, 12); memcpy(u->c0, c->c0, 12); memcpy(u->c1, c->c1, 12); memcpy(u->cd, c->cd, 12); memcpy(u->ca, c->ca, 12); memcpy(u->da, c->da, 8);
    u->f[0] = (uint32_t)c->dir | (uint32_t)c->two << 1 | (uint32_t)c->geo0 << 2 | (uint32_t)c->geo1 << 3 | (uint32_t)c->dist_off << 4 | (uint32_t)c->spot_on << 5 | (uint32_t)c->shadow << 6;
    u->f[1] = (uint32_t)c->num;
  }
  memcpy(o->ga, l->ga, 12);
  o->g[0] = (uint32_t)l->n;
  o->g[1] = (uint32_t)l->bump | (uint32_t)l->renorm << 2 | (uint32_t)l->shadow << 3 | (uint32_t)l->sh_pri << 4 | (uint32_t)l->sh_sec << 5 | (uint32_t)l->sh_inv << 6 | (uint32_t)l->sh_alpha << 7 | (uint32_t)l->fr_d << 8 |
            (uint32_t)l->fr_s << 9 | (uint32_t)l->hi_clamp << 10 | (uint32_t)(l->config == 8) << 20;
  o->g[2] = (uint32_t)(l->bump_tex > 2 ? 2 : l->bump_tex); o->g[3] = (uint32_t)(l->sh_tex > 2 ? 2 : l->sh_tex);
  const LutUse *u[7] = {&l->d0, &l->d1, &l->fr, &l->rr, &l->rg, &l->rb, &l->sp};
  for (int i = 0; i < 7; i++) { (i < 4 ? o->ua : o->ub)[i & 3] = lut_bits(u[i]); (i < 4 ? o->sa : o->sb)[i & 3] = u[i]->scale; }
}

static void state_block(const RState *s, const uint32_t kind[3], StU *o) {
  memset(o, 0, sizeof *o);
  for (int i = 0; i < 6; i++) {
    const TevCfg *t = &s->tev[i];
    for (int k = 0; k < 3; k++) { o->tev[i][0] |= (uint32_t)t->rs[k] << (4 * k) | (uint32_t)t->as[k] << (12 + 4 * k); o->tev[i][1] |= (uint32_t)t->ro[k] << (4 * k) | (uint32_t)t->ao[k] << (12 + 4 * k); }
    o->tev[i][2] = (uint32_t)t->rop | (uint32_t)t->aop << 4 | (uint32_t)t->rscale << 8 | (uint32_t)t->ascale << 10 | (uint32_t)t->updc << 12 | (uint32_t)t->upda << 13 | (uint32_t)s->tev_skip[i] << 14;
    memcpy(&o->tev[i][3], t->cst, 4);
  }
  o->m[0] = s->tev_buf;
  o->m[1] = (uint32_t)(s->coord2 == 1) | (uint32_t)s->light_on << 1 | (uint32_t)(s->fog != NULL) << 3 | (uint32_t)s->fog_flip << 4 | (uint32_t)s->scis_out << 5 | (uint32_t)!s->fb.flip << 6;
  for (int k = 0; k < 3; k++) o->m[2] |= (kind[k] & 3) << (2 * k) | (kind[k] >> 2 & 1) << (6 + k) | (kind[k] >> 3) << (9 + k);
  o->m[3] = (uint32_t)s->at_on | (uint32_t)s->at_f << 1 | (uint32_t)s->at_ref << 8;
  o->ex[0] = s->ex0; o->ex[1] = s->ey0; o->ex[2] = s->ex1; o->ex[3] = s->ey1;
  for (int k = 0; k < 3; k++) { o->fogc[k] = (float)(s->fog_col >> (8 * k) & 255); o->bord[k] = s->tex[k].border; }
  o->dim[0] = H.S; o->dim[1] = (int32_t)s->fb.h;
}

/* ------------------------------------------------------------------ um programa por configuração */
static void spec_key(const StU *s, const LtU *l, bool wbuf, Spec *k) {
  memset(k, 0, sizeof *k);
  for (int i = 0; i < 6; i++) memcpy(k->tev[i], s->tev[i], 12);
  k->fl = s->m[1]; k->kind = s->m[2]; k->atest = s->m[3] & 15; k->wbuf = wbuf;
  if (!(k->fl & 2)) return;
  memcpy(k->g, l->g, 16); memcpy(k->ua, l->ua, 16); memcpy(k->ub, l->ub, 16);
  for (uint32_t i = 0; i < l->g[0] && i < 8; i++) { k->lf[i][0] = l->l[i].f[0]; k->lf[i][1] = l->l[i].f[1]; }
}

static void spec_source(const Spec *k, char *o, size_t cap) {
  int n = snprintf(o, cap, "#version 330 core\n%s#define FL %uu\n#define KIND %uu\n#define ATEST %uu\n#define GF %uu\n#define GTEX %uu\n#define GSH %uu\n#define UA uvec4(%uu,%uu,%uu,%uu)\n#define UB uvec4(%uu,%uu,%uu,%uu)\n#define STAGES ",
                   k->wbuf ? "#define WBUF\n" : "", k->fl, k->kind, k->atest, k->g[1], k->g[2], k->g[3], k->ua[0], k->ua[1], k->ua[2], k->ua[3], k->ub[0], k->ub[1], k->ub[2], k->ub[3]);
  for (int i = 0; i < 6; i++) n += snprintf(o + n, cap - (size_t)n, "stage(uvec3(%uu,%uu,%uu),tev[%d].w);", k->tev[i][0], k->tev[i][1], k->tev[i][2], i);
  n += snprintf(o + n, cap - (size_t)n, "\n#define LAMPS ");
  for (uint32_t i = 0; i < k->g[0]; i++) n += snprintf(o + n, cap - (size_t)n, "lamp(%u,%u,%uu,%u);", i, k->g[0], k->lf[i][0], k->lf[i][1]);
  snprintf(o + n, cap - (size_t)n, "\n");
}

static int spec_thread(void *u) {
  (void)u;
  SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
  bool ok = SDL_GL_MakeCurrent(H.cwin, H.cctx) == 0;
  for (;;) {
    SDL_SemWait(H.csem);
    if (SDL_AtomicGet(&H.cquit)) break;
    SpecP *s = NULL; /* o que cobre mais da tela primeiro: poucos programas fazem quase toda a cena */
    for (int i = 0, n = SDL_AtomicGet(&H.spec_ready), best = -1; i < n; i++) {
      int px = SDL_AtomicGet(&H.spec[i].px);
      if (px > best && !SDL_AtomicGet(&H.spec[i].taken)) best = px, s = &H.spec[i];
    }
    if (!s) continue;
    SDL_AtomicSet(&s->taken, 1);
    char src[2048];
    if (ok) {
      spec_source(&s->k, src, sizeof src);
      s->prog = program(VS, src, FS);
      if (s->prog) { prepare(s->prog); pUseProgram(0); }
      /* só depois da marca o outro contexto pode usá-lo. Um glFinish aqui seguraria o driver, e com ele o jogo, até a placa acabar o que o jogo pediu */
      GLsync done = pFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
      while (!SDL_AtomicGet(&H.cquit) && pClientWaitSync(done, GL_SYNC_FLUSH_COMMANDS_BIT, 0) == GL_TIMEOUT_EXPIRED) SDL_Delay(1);
      pDeleteSync(done);
    }
    SDL_AtomicSet(&s->state, s->prog ? 1 : 2);
  }
  SDL_GL_MakeCurrent(H.cwin, NULL);
  return 0;
}

/* o programa da configuração, ou 0 enquanto ele não existe */
static GLuint spec_program(const StU *st, const LtU *l, bool wbuf, double px) {
  if (!H.cth) return 0;
  Spec k;
  spec_key(st, l, wbuf, &k);
  uint32_t h = (uint32_t)pica_mem_hash((const uint8_t *)&k, sizeof k) % (2 * SPEC_CAP);
  for (; H.spec_at[h]; h = (h + 1) % (2 * SPEC_CAP)) {
    SpecP *s = &H.spec[H.spec_at[h] - 1];
    if (memcmp(&s->k, &k, sizeof k)) continue;
    int state = SDL_AtomicGet(&s->state);
    if (state == 0) { H.pending++; SDL_AtomicSet(&s->px, (int)(px < 1e9 ? px : 1e9)); }
    return state == 1 ? s->prog : 0;
  }
  if (H.spec_n == SPEC_CAP) return 0;
  H.pending++;
  H.spec[H.spec_n].k = k;
  SDL_AtomicSet(&H.spec[H.spec_n].px, (int)(px < 1e9 ? px : 1e9));
  H.spec_at[h] = (int16_t)++H.spec_n;
  return 0;
}

static void spec_start(void) { /* com o contexto principal em uso; sem a thread, o programa geral desenha tudo */
  H.spec = calloc(SPEC_CAP, sizeof *H.spec); H.spec_at = calloc(2 * SPEC_CAP, sizeof *H.spec_at);
  SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1);
  H.cwin = SDL_CreateWindow("hires", 0, 0, 16, 16, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  H.cctx = H.cwin ? SDL_GL_CreateContext(H.cwin) : NULL;
  SDL_GL_MakeCurrent(H.win, H.ctx); /* o contexto novo nasce em uso nesta thread */
  H.csem = SDL_CreateSemaphore(0);
  if (H.spec && H.spec_at && H.cctx && H.csem) H.cth = SDL_CreateThread(spec_thread, "hires_prog", NULL);
}
static void spec_stop(void) {
  if (H.cth) { SDL_AtomicSet(&H.cquit, 1); SDL_SemPost(H.csem); SDL_WaitThread(H.cth, NULL); }
  if (H.csem) SDL_DestroySemaphore(H.csem);
  if (H.cctx) SDL_GL_DeleteContext(H.cctx);
  if (H.cwin) SDL_DestroyWindow(H.cwin);
  free(H.spec); free(H.spec_at);
}

/* só depois do envio: compilando durante o das texturas, a thread seguraria o driver */
static void spec_ask(void) {
  SDL_AtomicSet(&H.spec_ready, (int)H.spec_n);
  for (; H.spec_asked < H.spec_n; H.spec_asked++) SDL_SemPost(H.csem);
}

static void enable(GLenum cap, bool on) { if (on) pEnable(cap); else pDisable(cap); }

static void fixed_state(const RState *s) {
  static const GLenum CMP[8] = {GL_NEVER, GL_ALWAYS, GL_EQUAL, GL_NOTEQUAL, GL_LESS, GL_LEQUAL, GL_GREATER, GL_GEQUAL};
  static const GLenum FAC[16] = {GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA,
                                 GL_CONSTANT_COLOR, GL_ONE_MINUS_CONSTANT_COLOR, GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA, GL_SRC_ALPHA_SATURATE, GL_ONE};
  static const GLenum EQ[8] = {GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX, GL_FUNC_ADD, GL_FUNC_ADD, GL_FUNC_ADD};
  static const GLenum LOGIC[16] = {GL_CLEAR, GL_AND, GL_AND_REVERSE, GL_COPY, GL_SET, GL_COPY_INVERTED, GL_NOOP, GL_INVERT, GL_NAND, GL_OR, GL_NOR, GL_XOR, GL_EQUIV, GL_AND_INVERTED, GL_OR_REVERSE, GL_OR_INVERTED};
  static const GLenum STOP[8] = {GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP};
  enable(GL_DEPTH_TEST, s->dt_on || s->wdepth);
  pDepthFunc(s->dt_on ? CMP[s->dt_f] : GL_ALWAYS);
  pDepthMask(s->wdepth);
  enable(GL_STENCIL_TEST, s->st_on);
  if (s->st_on) { pStencilFunc(CMP[s->st_f], s->st_ref, s->st_rm); pStencilOp(STOP[s->st_op[0]], STOP[s->st_op[1]], STOP[s->st_op[2]]); pStencilMask(s->wsten ? s->st_wm : 0); }
  enable(GL_BLEND, s->blend);
  if (s->blend) {
    pBlendFuncSeparate(FAC[s->bf[0]], FAC[s->bf[1]], FAC[s->bf[2]], FAC[s->bf[3]]);
    pBlendEquationSeparate(EQ[s->beq[0]], EQ[s->beq[1]]);
    pBlendColor((float)(s->bconst & 255) / 255.0f, (float)(s->bconst >> 8 & 255) / 255.0f, (float)(s->bconst >> 16 & 255) / 255.0f, (float)(s->bconst >> 24) / 255.0f);
  }
  enable(GL_COLOR_LOGIC_OP, s->logic != 3);
  if (s->logic != 3) pLogicOp(LOGIC[s->logic]);
  uint32_t m = s->cmask;
  pColorMask((m & 0xFF) != 0, (m & 0xFF00) != 0, (m & 0xFF0000) != 0, (m >> 24) != 0 && !opaque(s->fb.cfmt));
  int S = H.S, w = s->cx1 - s->cx0 + 1, h = s->cy1 - s->cy0 + 1, y = s->fb.flip ? s->cy0 : (int)s->fb.h - 1 - s->cy1;
  pScissor(s->cx0 * S, y * S, w > 0 ? w * S : 0, h > 0 ? h * S : 0);
}

static void put_tri(const Tri *t, const RState *s, const FB *f, Vtx *o) {
  float yy[3], r[4], nudge[6];
  hires_nudge(s, nudge);
  for (int i = 0; i < 3; i++) yy[i] = f->flip ? t->fy[i] : (float)f->h - t->fy[i];
  if (t->persp) { r[0] = r[1] = 1; r[2] = r[3] = 0; } /* só nos desenhos 2D */
  else if (!hires_edges(t, s, yy, r)) { r[0] = r[1] = -1e6f; r[2] = r[3] = 1e6f; }
  bool snap = H.S == 1; /* em 1x as mesmas posições do motor, para comparar as duas imagens */
  for (int i = 0; i < 3; i++, o++) {
    float x = snap ? (float)t->x[i] / SUBPX : t->fx[i], y = snap ? (float)t->y[i] / SUBPX : t->fy[i], w = t->w[i] > 0 ? 1.0f / t->w[i] : 1.0f;
    if (!snap && !t->persp) { x = hires_reach(x, s->cx0, s->cx1); y = hires_reach(y, s->cy0, s->cy1); }
    float nx = x * 2.0f / (float)f->w - 1.0f, ny = y * 2.0f / (float)f->h - 1.0f;
    o->p[0] = nx * w; o->p[1] = (f->flip ? ny : -ny) * w; o->p[2] = (t->z[i] * 2.0f - 1.0f) * w; o->p[3] = w;
    o->z = t->z[i];
    float a[A_N];
    memcpy(a, t->a0, sizeof a);
    if (i) { const float *d = i == 1 ? t->d1 : t->d2; for (int k = 0; k < A_N; k++) a[k] += d[k]; }
    for (int k = 0; k < 6; k++) a[A_T0 + k] += nudge[k];
    memcpy(o->c, a + A_COL, 16); memcpy(o->t, a + A_T0, 24); o->tw = a[A_TW]; memcpy(o->q, a + A_Q, 16); memcpy(o->v, a + A_V, 12); memcpy(o->r, r, 16);
  }
}

/* A placa que não dá conta da resolução automática segura o jogo: ele só anda quando a imagem chega. */
void hires_paced(double frame) {
  if (!H.on) return;
  double ms = H.wait;
  H.wait = 0;
  if (frame < 0) return;
  H.wait_ms += (ms - H.wait_ms) * 0.05;
  /* uma cena nova traz dezenas de programas por compilar, e o geral na resolução cheia prenderia a placa por vários quadros: até eles ficarem prontos (menos de um segundo) desenha-se em pouca resolução.
   * O limitador não vê esse tempo, que não diz nada sobre a máquina */
  H.steady = H.pending ? 0 : H.steady + 1;
  const double period = 1000.0 * 4481136 / 268111856;
  GpuPx px = H.px.own + H.px.gen > 0 ? H.px : H.scene;
  if (H.pending) { /* a escala desta cena sai do que ela custa nesta placa */
    if (H.coarse || hires_behind(ms > LIMIT_MS, H.late) || gpuload_cost(&H.load, px, H.S) > GPULOAD_FIT) {
      int s = gpuload_fit(&H.load, px, 2, COARSE_S, GPULOAD_FIT);
      if (!H.coarse || s < H.rough) H.rough = s;
      H.coarse = true;
    }
  }
  H.pending = 0;
  if (H.coarse) {
    if (H.steady >= STEADY) { /* a volta é cara para a placa: a tolerância de cena nova continua. E a escala é a que a cena permite, agora com os programas dela */
      H.coarse = false; H.limit = (ResLimit){0}; H.steady = 0;
      if (H.automatic) H.cap = gpuload_fit(&H.load, (GpuPx){px.own + px.gen, 0}, 2, H.cap, GPULOAD_FIT);
    }
    return; /* a resolução de antes volta no próximo quadro */
  }
  if (!H.automatic) return;
  H.cap = reslimit_step(&H.limit, H.S, 2, H.want < MAX_S ? H.want : MAX_S, ms, frame, period, LIMIT_MS); /* vale no próximo hires_config */
  int hold = gpuload_hold(&H.load, H.S, 2, period);
  if (hold < H.S && hold < H.cap) { H.cap = hold; H.limit = (ResLimit){.hold = H.limit.up && H.limit.hold < RESLIMIT_HOLD_MAX ? H.limit.hold * 2 : H.limit.hold}; }
  else if (H.cap == H.S + 1 && !gpuload_room(&H.load, H.S, period)) { H.cap = H.S; H.limit.up = 0; }
}

static void set_scale(int s) {
  if (s == H.S) { H.in_rough = H.coarse; return; }
  enter();
  /* na pouca resolução de uma cena nova as imagens cheias ficam guardadas, e depois dela as pequenas */
  bool keep = s == H.rough ? H.coarse && !H.in_rough : H.in_rough;
  /* as imagens que valem passam para a escala nova: com o menu aberto o jogo não desenha outras */
  for (int i = 0; i < 2 * MAX_SURF; i++) {
    Surf *o = &H.sets[i / MAX_SURF][i % MAX_SURF];
    bool ready = o->alt && o->alt_s == s, good = o->ok && o->rich;
    if (!o->p || (!good && !ready)) { surf_free(o); continue; }
    const int w = (int)o->w, h = (int)o->h;
    pActiveTexture(GL_TEXTURE0 + 5);
    GLuint t = ready ? o->alt : image(w * s, h * s, is_depth(o), NULL), a = ready ? o->alt_alias : 0;
    if (ready) o->alt = o->alt_alias = 0;
    if (good) blit(o->tex, t, is_depth(o), (int[]){0, 0, w * H.S, h * H.S}, (int[]){0, 0, w * s, h * s}, GL_LINEAR); else o->ok = false;
    if (keep) { drop(&o->alt); drop(&o->alt_alias); o->alt = o->tex; o->alt_alias = o->alias; o->alt_s = H.S; } else { drop(&o->tex); drop(&o->alias); }
    o->tex = t; o->alias = a; o->alias_ok = o->sent = false;
  }
  H.S = s;
  H.in_rough = H.coarse;
}

/* os triângulos de um conjunto, em pedaços que as threads copiam para a placa ao mesmo tempo */
enum { VTX_PART = 1024 };
typedef struct { const RQueue *q; const TriSeg *seg; const uint32_t *at; uint32_t nseg, n; Vtx *v; } VtxCopy;
static void copy_part(void *p, int i) {
  const VtxCopy *c = p;
  uint32_t a = (uint32_t)i * VTX_PART, b = SDL_min(a + VTX_PART, c->n), s = 0, hi = c->nseg;
  while (hi - s > 1) { uint32_t m = (s + hi) / 2; if (c->at[m] <= a) s = m; else hi = m; } /* o trecho em que o pedaço começa */
  for (; a < b; s++) for (; a < b && a - c->at[s] < c->seg[s].n; a++) { const Tri *t = &c->seg[s].t[a - c->at[s]]; put_tri(t, &c->q->st[t->st], &c->q->st[0].fb, c->v + 3 * a); }
}

/* as filas que a placa já acabou */
static void timers_read(void) {
  for (; H.timer_a != H.timer_b; H.timer_a++) {
    Timer *t = &H.timer[H.timer_a % TIMERS];
    GLint ok = 0;
    GLuint64 ns = 0;
    pGetQueryObjectiv(t->id, GL_QUERY_RESULT_AVAILABLE, &ok);
    if (!ok) return;
    pGetQueryObjectui64v(t->id, GL_QUERY_RESULT, &ns);
    gpuload_add(&H.load, t->frame, t->s, t->px, (double)ns / 1e6);
  }
}
/* A cena nova que a placa não desenharia a tempo com o programa geral fica com a imagem do aparelho, que já existe: melhor que parar o jogo */
static bool too_heavy(GpuPx px) {
  uint64_t f = H.n ? H.n->frames : 0;
  if (f != H.px_frame) { if (H.px.own + H.px.gen > 0) H.scene = H.px; H.px = (GpuPx){0}; H.spent = 0; H.px_frame = f; }
  H.px.own += px.own; H.px.gen += px.gen;
  double c = gpuload_cost(&H.load, px, H.S);
  bool heavy = px.gen > 0 && H.spent + c > (H.in_rough ? GPULOAD_HEAVY : GPULOAD_FIRST);
  if (heavy) H.skipped++; else H.spent += c;
  return heavy;
}

static void draw_queue(const RQueue *q, const TriSeg *seg, uint32_t nseg, uint32_t ntri) {
  const FB *f = &q->st[0].fb;
  int df = -1 - f->dfmt;
  bool ok = supported(q) && (int)f->w * H.S <= H.max_tex && (int)f->h * H.S <= H.max_tex && !(f->w & 7) && !(f->h & 7);
  H.flushes++;
  enter();
  if (!ok) { H.natives++; draw_native(f, df); return; }
  bool z = false; /* os desenhos de tela cheia deixam a profundidade no lugar sem usá-la: contá-la refaria a imagem dela, que outro alvo ocupou, a cada quadro */
  for (uint32_t i = 0; i < q->nst; i++) z |= q->st[i].dt_on || q->st[i].st_on || q->st[i].wdepth || q->st[i].wsten;
  Surf *c = surf_get(f->color, f->w, f->h, f->cfmt, false), *d = f->depth && z ? surf_get(f->depth, f->w, f->h, df, false) : NULL;
  if (!surf_ok(c)) surf_load(c);
  if (d && !surf_ok(d)) surf_load(d);
  if (!ntri) goto done; /* nada aparece neste conjunto, mas a memória muda */
  uint32_t vo, uo, su = ((uint32_t)sizeof(StU) + (uint32_t)H.uba - 1) / (uint32_t)H.uba * (uint32_t)H.uba, lu = ((uint32_t)sizeof(LtU) + (uint32_t)H.uba - 1) / (uint32_t)H.uba * (uint32_t)H.uba;
  Vtx *v = ring_map(&H.v, ntri * 3 * (uint32_t)sizeof(Vtx), sizeof(Vtx), &vo);
  if (!v) return;
  uint32_t *at = malloc(nseg * sizeof *at), sum = 0;
  if (at) {
    for (uint32_t k = 0; k < nseg; k++) { at[k] = sum; sum += seg[k].n; }
    VtxCopy vc = {q, seg, at, nseg, ntri, v};
    int parts = (int)((ntri + VTX_PART - 1) / VTX_PART);
    if (parts > 1 && H.n && H.n->parallel_for && H.n->nthreads > 1) H.n->parallel_for(copy_part, &vc, parts); else for (int k = 0; k < parts; k++) copy_part(&vc, k);
  }
  pUnmapBuffer(GL_ARRAY_BUFFER);
  if (!at) return;
  free(at);
  /* as texturas primeiro: uma cópia do próprio alvo troca o framebuffer */
  typedef struct { GLuint t[3], s[3], lut, fog, prog; } Bind;
  Bind *bind = calloc(q->nst, sizeof *bind);
  double *area = calloc(q->nst, sizeof *area); /* de cada estado, em pixels do aparelho; 0 = nenhum triângulo */
  uint8_t *ub = bind && area ? ring_map(&H.u, su * q->nst + lu * (q->nlight ? q->nlight : 1), (uint32_t)H.uba, &uo) : NULL;
  if (!ub) { free(bind); free(area); return; }
  for (uint32_t k = 0; k < nseg; k++) for (uint32_t i = 0; i < seg[k].n; i++) { const Tri *t = &seg[k].t[i]; area[t->st] += t->x1 < t->x0 || t->y1 < t->y0 ? 1 : 0.5 * (t->x1 - t->x0 + 1) * (t->y1 - t->y0 + 1); }
  LtU *lt = calloc(q->nlight + 1, sizeof *lt); /* a memória da placa é só de escrita: a configuração é lida desta cópia */
  if (!lt) { pUnmapBuffer(GL_UNIFORM_BUFFER); free(bind); free(area); return; }
  for (uint32_t i = 0; i < q->nlight; i++) { light_block(q->light[i], &lt[i]); memcpy(ub + su * q->nst + lu * i, &lt[i], sizeof *lt); }
  pActiveTexture(GL_TEXTURE0 + 5); /* uma unidade só para criar imagens */
  bool copied = false;
  GpuPx px = {0};
  for (uint32_t i = 0; i < q->nst; i++) if (area[i]) {
    const RState *s = &q->st[i];
    uint32_t kind[3] = {0, 0, 0};
    for (int k = 0; k < 3; k++) if ((s->tex_used >> k) & 1) {
      const RTex *t = &s->tex[k];
      if (t->type == 5) continue;
      if (!t->pix[0]) { kind[k] = 3; continue; }
      kind[k] = t->type == 3 ? 2 : 1;
      GLuint id = tex_surface(t, c, &copied);
      if (!id && kind[k] == 1) kind[k] |= 4u | (H.S > 1 && hires_weighted(s, k) ? 8u : 0); /* a imagem de um alvo já está em alta resolução: a borda dela é detalhe, e não o desenho vizinho */
      bind[i].t[k] = id ? id : tex_native(t);
      bind[i].s[k] = sampler(t, id != 0);
    }
    if (s->light_on) bind[i].lut = tex_table(s->light->lut, 256, 24);
    if (s->fog) bind[i].fog = tex_table(s->fog, 128, 1);
    StU st;
    state_block(s, kind, &st);
    memcpy(ub + su * i, &st, sizeof st);
    uint32_t li = 0;
    if (s->light_on) while (li + 1 < q->nlight && q->light[li] != s->light) li++;
    bind[i].prog = spec_program(&st, &lt[li], s->wbuf, area[i]);
    if (bind[i].prog) px.own += area[i]; else { bind[i].prog = H.prog[s->wbuf]; H.generic++; px.gen += area[i]; }
  }
  free(lt);
  pBindBuffer(GL_UNIFORM_BUFFER, H.u.buf);
  pUnmapBuffer(GL_UNIFORM_BUFFER);
  timers_read();
  if (too_heavy(px)) { free(bind); free(area); draw_native(f, df); spec_ask(); return; }
  Timer *tm = timer_begin(px);
  attach(H.fbo, c, d);
  pViewport(0, 0, (int)f->w * H.S, (int)f->h * H.S);
  pBindVertexArray(H.vao);
  pEnable(GL_SCISSOR_TEST); pEnable(GL_DEPTH_CLAMP);
  Bind cur;
  memset(&cur, 0, sizeof cur);
  int light = -1;
  uint32_t last = ~0u;
  uint32_t first = 0;
  for (uint32_t k = 0; k < nseg; first += seg[k++].n) for (uint32_t i = 0, n = seg[k].n; i < n;) {
    const Tri *tri = seg[k].t;
    uint32_t st = tri[i].st, e = i + 1;
    while (e < n && tri[e].st == st) e++;
    const RState *s = &q->st[st];
    if (st != last) {
      last = st;
      const Bind *b = &bind[st];
      if (b->prog != cur.prog) pUseProgram(cur.prog = b->prog);
      for (int k = 0; k < 3; k++) {
        if (b->t[k] && b->t[k] != cur.t[k]) { pActiveTexture(GL_TEXTURE0 + (GLenum)k); pBindTexture(GL_TEXTURE_2D, cur.t[k] = b->t[k]); }
        if (b->s[k] && b->s[k] != cur.s[k]) pBindSampler((GLuint)k, cur.s[k] = b->s[k]);
      }
      if (b->lut && b->lut != cur.lut) { pActiveTexture(GL_TEXTURE3); pBindTexture(GL_TEXTURE_2D, cur.lut = b->lut); }
      if (b->fog && b->fog != cur.fog) { pActiveTexture(GL_TEXTURE4); pBindTexture(GL_TEXTURE_2D, cur.fog = b->fog); }
      pBindBufferRange(GL_UNIFORM_BUFFER, 0, H.u.buf, uo + su * st, sizeof(StU));
      int li = 0;
      if (s->light_on) for (uint32_t k = 0; k < q->nlight; k++) if (q->light[k] == s->light) li = (int)k;
      if (li != light) pBindBufferRange(GL_UNIFORM_BUFFER, 1, H.u.buf, uo + su * q->nst + lu * (uint32_t)li, sizeof(LtU)), light = li;
      fixed_state(s);
    }
    pDrawArrays(GL_TRIANGLES, (GLint)(vo / sizeof(Vtx) + 3 * (first + i)), (GLsizei)(3 * (e - i)));
    i = e;
  }
  for (GLuint k = 0; k < 3; k++) { pBindSampler(k, 0); pActiveTexture(GL_TEXTURE0 + k); pBindTexture(GL_TEXTURE_2D, H.dummy); } /* nenhuma imagem fica presa: ela pode ser o próximo alvo */
  timer_end(tm);
  uint64_t t0 = SDL_GetPerformanceCounter();
  pFlush(); /* a placa trabalha enquanto o motor rasteriza. Com a fila dela cheia é aqui que o driver segura o jogo */
  H.wait += (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
  spec_ask();
  free(bind); free(area);
done:
  clobber(c); if (d) clobber(d);
  c->ok = c->rich = c->touched = true; c->gen = H.gen; c->sent = false;
  if (d) {
    d->ok = d->rich = d->touched = true; d->gen = H.gen;
    for (uint32_t i = 0; i < q->nst; i++) {
      const RState *s = &q->st[i];
      if (s->wdepth || s->wsten) d->alias_ok = false; /* só com o teste ligado a imagem continua a mesma */
      if (s->wsten) d->st_bits |= s->st_op[0] > 2 || s->st_op[1] > 2 || s->st_op[2] > 2 ? s->st_wm : s->st_ref & s->st_wm;
    }
  }
}

static void flush(const RQueue *q) {
  H.memos = 0;
  if (H.live && q->extra) { H.surf = H.sets[1]; draw_queue(q, q->mid, q->nseg, q->nmid); }
  H.surf = H.sets[0];
  if (q->ntri || !q->nmid) draw_queue(q, &(TriSeg){q->tri, q->ntri}, 1, q->ntri);
}

static void fill_set(const uint8_t *p, uint32_t len, uint32_t value, int width) {
  for (int i = 0; i < MAX_SURF; i++) {
    Surf *s = &H.surf[i];
    if (!s->p || s->p < p || s->p + s->bytes > p + len || bpp_of(s->fmt) != width) continue;
    enter();
    uint8_t b[4] = {(uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16), (uint8_t)(value >> 24)};
    pDisable(GL_SCISSOR_TEST);
    pColorMask(1, 1, 1, 1); pDepthMask(1); pStencilMask(255);
    if (is_depth(s)) {
      uint32_t v = px_depth(width == 2 ? value & 0xFFFF : width == 3 ? value & 0xFFFFFF : value, s->fmt);
      attach(H.fbo, NULL, s);
      s->alias_ok = false; s->st_bits = (uint8_t)v;
      pClearBufferfi(GL_DEPTH_STENCIL, 0, (float)((double)(v >> 8) / 16777215.0), (GLint)(v & 255));
    } else {
      uint32_t c = px_rgba(b, s->fmt);
      const float v[4] = {(float)(c & 255) / 255.0f, (float)(c >> 8 & 255) / 255.0f, (float)(c >> 16 & 255) / 255.0f, (float)(c >> 24) / 255.0f};
      attach(H.fbo, s, NULL);
      pClearBufferfv(GL_COLOR, 0, v);
    }
    surf_seal(s);
  }
}

static void fill(const uint8_t *p, uint32_t len, uint32_t value, int width) { H.gen++; BOTH(fill_set(p, len, value, width)); }

static int fmt_gx(int f) { return f == 2 ? 3 : f == 3 ? 2 : f; } /* as transferências numeram os formatos de 16 bits em outra ordem */

/* Reduz a imagem ao tamanho em que ela aparece e manda trazê-la, sem esperar. O jogo termina uma tela antes de exibi-la: pedida aqui (transfer), ela já chegou quando a janela a quer. */
static void screen_pass(Surf *s) {
  const int w = s->sw, h = s->sh;
  const uint32_t row = s->row, cols = s->cols;
  if (H.out_w < w || H.out_h < h) {
    if (H.out_tex) pDeleteTextures(1, &H.out_tex);
    H.out_w = w > H.out_w ? w : H.out_w; H.out_h = h > H.out_h ? h : H.out_h;
    pActiveTexture(GL_TEXTURE0 + 5);
    H.out_tex = image(H.out_w, H.out_h, false, NULL);
  }
  attach(H.fbo, &(Surf){.tex = H.out_tex}, NULL);
  pViewport(0, 0, w, h);
  pDisable(GL_SCISSOR_TEST); pDisable(GL_DEPTH_TEST); pDisable(GL_STENCIL_TEST); pDisable(GL_BLEND); pDisable(GL_COLOR_LOGIC_OP);
  pColorMask(1, 1, 1, 1);
  pUseProgram(H.prog2);
  pActiveTexture(GL_TEXTURE0);
  pBindTexture(GL_TEXTURE_2D, s->tex);
  pBindVertexArray(H.vao0);
  double r = fmax((double)cols * H.S / w, 240.0 * H.S / h);
  int k = (int)ceil(r / 2.0 - 0.01); /* cada leitura linear já é a média de 2 x 2 */
  if (r > 1.001 && r < 2.0) k = 2;
  pUniform1i(H.u_k, k < 1 ? 1 : k > 6 ? 6 : k);
  pUniform4f(H.u_a, 1.0f / (float)w, 1.0f / (float)h, 0, 0);
  pUniform4f(H.u_b, 240.0f / (float)s->w, 1.0f - (float)row / (float)s->h, 240.0f / (float)s->w, (float)cols / (float)s->h);
  pDrawArrays(GL_TRIANGLES, 0, 3);
  pBindTexture(GL_TEXTURE_2D, H.dummy);
  if (!s->pbo) pGenBuffers(1, &s->pbo);
  pBindBuffer(GL_PIXEL_PACK_BUFFER, s->pbo);
  if (s->pbo_n != (uint32_t)w * (uint32_t)h * 4) { s->pbo_n = (uint32_t)w * (uint32_t)h * 4; pBufferData(GL_PIXEL_PACK_BUFFER, s->pbo_n, NULL, GL_STREAM_READ); }
  pPixelStorei(GL_PACK_ALIGNMENT, 4);
  pReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  pBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
  if (s->fence) pDeleteSync(s->fence);
  s->fence = pFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  s->sent = true;
  s->seq = ++H.seq;
}

static void transfer_set(const HrXfer *x) {
  Surf *s = NULL;
  uint32_t row = 0;
  int fi = fmt_gx(x->ifmt), fo = fmt_gx(x->ofmt);
  if ((int)x->ow * H.S > H.max_tex || (int)x->oh * H.S > H.max_tex) return;
  for (int i = 0; i < MAX_SURF && !s; i++) {
    Surf *c = &H.surf[i];
    if (!c->p || c->fmt != fi || c->w != x->iw || c->linear == x->in_tiled || x->in < c->p || x->in >= c->p + c->bytes) continue;
    uint32_t unit = x->in_tiled ? 8 : 1, line = c->w * unit * (uint32_t)bpp_of(fi), d = (uint32_t)(x->in - c->p);
    if (d % line || d / line * unit + x->oh * (uint32_t)x->sy > c->h || x->ow * (uint32_t)x->sx > c->w || !surf_ok(c) || !c->rich) continue;
    s = c; row = d / line * unit;
  }
  if (!s) return; /* a saída não corresponde mais à memória, e o resumo dela vai dizer isso */
  enter();
  Surf *o = surf_get(x->out, x->ow, x->oh, fo, !x->out_tiled);
  if (o == s) return;
  int S = H.S, rows = (int)x->oh * x->sy, y0 = ((int)s->h - (int)row - rows) * S, y1 = y0 + rows * S, w = (int)x->ow * S, h = (int)x->oh * S;
  blit(s->tex, o->tex, false, (int[]){0, y0, (int)x->ow * x->sx * S, y1}, (int[]){0, x->flip ? h : 0, w, x->flip ? 0 : h}, x->sx > 1 ? GL_LINEAR : GL_NEAREST);
  if (opaque(fo) && !opaque(fi)) {
    pColorMask(0, 0, 0, 1);
    pClearBufferfv(GL_COLOR, 0, (const float[4]){1, 1, 1, 1});
  }
  clobber(o);
  surf_seal(o);
  if (o->linear && o->sw) { screen_pass(o); pFlush(); }
  o->rich = true;
  o->made = H.made; o->cut = x->cut;
  s->used = H.gen;
}
static void transfer(const HrXfer *x) {
  H.gen++; H.made++;
  BOTH(transfer_set(x));
  if (x->oh == 400) H.age++;
}

/* O jogo guarda a cena pronta e a devolve a cada quadro para escurecê-la ou abrir um menu por cima (X, Y, Omega Ruby e Alpha Sapphire). Sem levar a imagem junto, a cena voltaria da memória na resolução do aparelho.
 * A cena guardada está parada: o quadro extra usa a mesma imagem, e não a do meio do caminho, que tremeria. */
static void copy(const uint8_t *in, const uint8_t *out, uint32_t len) {
  if (in < out + len && out < in + len) return;
  H.gen++; H.memos = 0; H.surf = H.sets[0];
  for (int i = 0; i < MAX_SURF; i++) {
    Surf *s = &H.sets[0][i];
    if (!s->p || s->p < in || s->p + s->bytes > in + len || !surf_ok(s) || !s->rich) continue;
    enter();
    s->used = H.gen;
    for (int k = H.live; k >= 0; k--) {
      H.surf = H.sets[k];
      Surf *o = surf_get(out + (s->p - in), s->w, s->h, s->fmt, s->linear);
      const int box[4] = {0, 0, (int)s->w * H.S, (int)s->h * H.S};
      blit(s->tex, o->tex, is_depth(s), box, box, GL_NEAREST);
      clobber(o);
      surf_seal(o);
      o->rich = true; o->alias_ok = false; o->st_bits = s->st_bits; o->made = s->made; o->cut = s->cut;
    }
  }
}

/* ------------------------------------------------------------------ a tela */
/* a imagem que o jogo manda uma tela mostrar, e a linha em que ela começa; NULL se ela não veio da GPU */
static Surf *screen_surf(N3DS *n, int screen, uint32_t *at) {
  uint32_t stride;
  int fmt;
  const uint8_t *p = gpu_screen_src(n, screen, &stride, &fmt);
  if (!p) return NULL;
  fmt = fmt_gx(fmt);
  const uint32_t cols = screen ? 320 : 400, b = (uint32_t)bpp_of(fmt);
  H.gen++; H.memos = 0;
  for (int i = 0; i < MAX_SURF; i++) {
    Surf *c = &H.sets[0][i];
    if (!c->p || !c->linear || c->fmt != fmt || c->w * b != stride || c->w < 240 || p < c->p || p >= c->p + c->bytes || (uint32_t)(p - c->p) % stride) continue;
    *at = (uint32_t)(p - c->p) / stride;
    if (*at + cols <= c->h && surf_ok(c) && c->rich) return c;
  }
  return NULL;
}
/* a mesma imagem no meio do caminho entre a cena anterior e esta, ou NULL */
static Surf *mid_of(const Surf *s) {
  if (!H.live || H.age < 3 || s->cut) return NULL; /* as primeiras depois de ligar foram feitas de imagens incompletas */
  for (int i = 0; i < MAX_SURF; i++) { Surf *o = &H.sets[1][i]; if (o->p == s->p && o->w == s->w && o->h == s->h && o->fmt == s->fmt && o->linear && o->made == s->made && o->ok && o->rich) return o; }
  return NULL;
}

void hires_extra(N3DS *n, bool on) {
  if (!H.on || !n->hr) { n->hr_extra = 0; return; }
  if (on != H.extra) {
    H.extra = on;
    memset(H.shown, 0, sizeof H.shown);
    if (!on) { enter(); for (int i = 0; i < MAX_SURF; i++) surf_free(&H.sets[1][i]); H.live = false; H.owed[0].s = H.owed[1].s = NULL; }
  }
  for (int k = 0; k < 2; k++) {
    H.use_mid[k] = false;
    if (!on) continue;
    uint32_t row;
    Surf *s = screen_surf(n, k, &row);
    if (H.shown[k].age < 60) H.shown[k].age++;
    if (!s) { H.shown[k].p = NULL; H.shown[k].gap[0] = H.shown[k].gap[1] = 0; continue; }
    if (s->p == H.shown[k].p && s->made == H.shown[k].made) continue;
    /* uma cena nova: primeiro o meio do caminho até ela, e ela no quadro seguinte. Com uma cena por quadro não há onde pôr outra imagem */
    H.shown[k].gap[1] = H.shown[k].gap[0]; H.shown[k].gap[0] = H.shown[k].p ? H.shown[k].age : 0;
    H.shown[k].p = s->p; H.shown[k].made = s->made; H.shown[k].age = 0;
    H.use_mid[k] = SDL_min(H.shown[k].gap[0], H.shown[k].gap[1]) > 1 && mid_of(s);
  }
}

int hires_screen(N3DS *n, int screen, int w, int h, uint32_t *out, bool must) {
  if (!H.on || w < 1 || h < 1 || w > H.max_tex || h > H.max_tex) return false;
  if (screen == 0) { /* um quadro novo na janela */
    H.frame++;
    if (H.tex_n > TEX_CAP / 2 || H.tex_bytes > (384u << 20)) { enter(); tex_trim(60); if (H.tex_n > TEX_CAP / 2) tex_trim(0); }
  }
  uint32_t cols = screen ? 320 : 400, row = 0;
  Surf *s = screen_surf(n, screen, &row), *mid = s && H.use_mid[screen] ? mid_of(s) : NULL;
  if (!s) { H.misses++; return false; }
  H.screens++;
  if (mid) { s->used = H.gen; s = mid; H.mids++; }
  s->used = H.gen;
  enter();
  if (!s->sent || s->sw != w || s->sh != h || s->row != row) {
    s->sw = w; s->sh = h; s->row = row; s->cols = cols;
    screen_pass(s);
  }
  /* uma cena nova ainda usa o programa geral, várias vezes mais pesado, e o primeiro uso dele prende a placa por até 200 ms: por até HR_LATE_NEW quadros a janela repete a imagem em vez de o jogo parar (e
   * o som falhar). Fora disso são HR_LATE_MAX: sempre atrasada, a placa é esperada, e aí é a resolução que tem de descer (hires_paced) */
  uint64_t t0 = SDL_GetPerformanceCounter();
  double left = fmin(LATE_MS, H.left) - H.wait;
  if (left < 0) left = 0;
  bool late = !must && hires_may_repeat(&H.late[screen], H.pending || H.steady < STEADY) && pClientWaitSync(s->fence, GL_SYNC_FLUSH_COMMANDS_BIT, (GLuint64)(left * 1e6)) == GL_TIMEOUT_EXPIRED;
  pBindBuffer(GL_PIXEL_PACK_BUFFER, s->pbo);
  const void *px = late ? NULL : pMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, s->pbo_n, GL_MAP_READ_BIT);
  H.wait += (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
  H.late[screen].n = late ? H.late[screen].n + 1 : 0;
  Surf *old = H.owed[screen].s;
  bool pays = late && old && old != s && old->seq == H.owed[screen].seq && old->sw == w && old->sh == h && pClientWaitSync(old->fence, 0, 0) != GL_TIMEOUT_EXPIRED;
  H.owed[screen].s = late ? s : NULL; H.owed[screen].seq = s->seq;
  if (pays) { /* a do quadro anterior, que ficou pronta depois: a janela anda um quadro atrás, sem pular nenhum */
    H.late[screen].n = 0;
    pBindBuffer(GL_PIXEL_PACK_BUFFER, old->pbo);
    px = pMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, old->pbo_n, GL_MAP_READ_BIT);
    s = old;
  } else if (late) { pBindBuffer(GL_PIXEL_PACK_BUFFER, 0); H.repeats++; return 2; }
  if (px) memcpy(out, px, s->pbo_n);
  pUnmapBuffer(GL_PIXEL_PACK_BUFFER);
  pBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
  return px != NULL;
}

/* ------------------------------------------------------------------ ligar e desligar */
static const HrOps OPS = {list_begin, flush, list_end, fill, transfer, copy};

void hires_config(int res, bool aa, double ratio) {
  if (!H.on) return;
  H.automatic = res <= 0;
  int s = res > 0 ? res : (int)ceil(ratio - 0.05);
  if (s < 1) s = 1;
  if (aa) s *= 2;
  if (s != H.want) { H.want = s; H.cap = MAX_S; H.limit = (ResLimit){0}; } /* outra janela: a placa tem outra chance */
  int lim = H.max_tex / 512;
  if (lim > MAX_S) lim = MAX_S;
  if (H.automatic && lim > H.cap) lim = H.cap;
  H.full = s > lim ? lim : s;
  if (H.coarse && lim > H.rough) lim = H.rough;
  set_scale(s > lim ? lim : s);
}

void hires_attach(N3DS *n) {
  if (!H.on) return;
  enter();
  for (int i = 0; i < MAX_SURF; i++) { surf_free(&H.sets[0][i]); surf_free(&H.sets[1][i]); } /* os endereços do motor antigo não valem mais */
  memset(H.shown, 0, sizeof H.shown); memset(H.owed, 0, sizeof H.owed);
  H.live = false;
  hires_done();
  n->hr = &OPS; H.n = n;
}

static bool has(const char *ext) {
  GLint n = 0;
  pGetIntegerv(GL_NUM_EXTENSIONS, &n);
  for (GLint i = 0; i < n; i++) { const char *e = (const char *)pGetStringi(GL_EXTENSIONS, (GLuint)i); if (e && !strcmp(e, ext)) return true; }
  return false;
}

static bool build(void) {
  for (int i = 0; i < 2; i++) {
    char head[1024];
    snprintf(head, sizeof head, "#version 330 core\n%s%s", i ? "#define WBUF\n" : "", GEN);
    H.prog[i] = program(VS, head, FS);
  }
  H.prog2 = program(VS2, FS2, "");
  H.prog3 = program(VS2, FS3, "");
  if (!H.prog[0] || !H.prog[1] || !H.prog2 || !H.prog3) return fail("o driver recusou os programas da placa de video");
  if (has("GL_ARB_stencil_texturing")) H.prog4 = program(VS2, FS4, "");
  if (H.prog4) { pUseProgram(H.prog4); pUniform1i(pGetUniformLocation(H.prog4, "t"), 0); }
  prepare(H.prog[0]); prepare(H.prog[1]);
  pUseProgram(H.prog3);
  pUniform1i(pGetUniformLocation(H.prog3, "t"), 0);
  H.u_a3 = pGetUniformLocation(H.prog3, "a");
  pUseProgram(H.prog2);
  pUniform1i(pGetUniformLocation(H.prog2, "t"), 0);
  H.u_a = pGetUniformLocation(H.prog2, "a"); H.u_b = pGetUniformLocation(H.prog2, "b"); H.u_k = pGetUniformLocation(H.prog2, "k");
  pGenVertexArrays(1, &H.vao0);
  pGenVertexArrays(1, &H.vao);
  pBindVertexArray(H.vao);
  H.v = (Ring){.target = GL_ARRAY_BUFFER, .size = RING_V}; H.u = (Ring){.target = GL_UNIFORM_BUFFER, .size = RING_U};
  pGenBuffers(1, &H.v.buf); pGenBuffers(1, &H.u.buf);
  pBindBuffer(GL_ARRAY_BUFFER, H.v.buf); pBufferData(GL_ARRAY_BUFFER, RING_V, NULL, GL_STREAM_DRAW);
  pBindBuffer(GL_UNIFORM_BUFFER, H.u.buf); pBufferData(GL_UNIFORM_BUFFER, RING_U, NULL, GL_STREAM_DRAW);
  static const struct { GLint n; size_t at; } A[8] = {{4, offsetof(Vtx, p)}, {1, offsetof(Vtx, z)}, {4, offsetof(Vtx, c)}, {4, offsetof(Vtx, t)}, {3, offsetof(Vtx, t) + 16}, {4, offsetof(Vtx, q)}, {3, offsetof(Vtx, v)}, {4, offsetof(Vtx, r)}};
  for (GLuint i = 0; i < 8; i++) { pEnableVertexAttribArray(i); pVertexAttribPointer(i, A[i].n, GL_FLOAT, GL_FALSE, sizeof(Vtx), (const void *)A[i].at); }
  pGenFramebuffers(1, &H.fbo); pGenFramebuffers(1, &H.fbo2);
  static const uint32_t ZERO = 0;
  H.dummy = image(1, 1, false, &ZERO);
  for (GLenum k = 0; k < 5; k++) { pActiveTexture(GL_TEXTURE0 + k); pBindTexture(GL_TEXTURE_2D, H.dummy); }
  /* um alvo de verdade, para saber agora se o driver o aceita */
  Surf c = {.tex = image(64, 64, false, NULL)}, d = {.tex = image(64, 64, true, NULL)};
  attach(H.fbo, &c, &d);
  bool ok = pCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  pDeleteTextures(1, &c.tex); pDeleteTextures(1, &d.tex);
  if (!ok || pGetError() != GL_NO_ERROR) return fail("a placa de video recusou o formato dos alvos");
  return true;
}

bool hires_start(N3DS *n) {
  if (H.on) return true;
  memset(&H, 0, sizeof H);
  H.surf = H.sets[0];
  SDL_Window *ow = SDL_GL_GetCurrentWindow();
  SDL_GLContext oc = SDL_GL_GetCurrentContext();
  SDL_GL_ResetAttributes();
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 0);
  H.win = SDL_CreateWindow("hires", 0, 0, 16, 16, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  H.ctx = H.win ? SDL_GL_CreateContext(H.win) : NULL;
  bool ok = H.ctx != NULL;
  if (!ok) snprintf(H.why, sizeof H.why, "sem OpenGL 3.3: %.150s", SDL_GetError());
  else {
#define X(t, nm) p##nm = (t)(void *)SDL_GL_GetProcAddress("gl" #nm); if (!p##nm) ok = fail("falta a funcao gl" #nm);
    GLF(X)
#undef X
    const char *r = ok ? (const char *)pGetString(GL_RENDERER) : NULL;
    /* o OpenGL por software seria mais lento que o motor */
    if (r && !getenv("PN_HIRES_SOFT") && (strstr(r, "llvmpipe") || strstr(r, "softpipe") || strstr(r, "SwiftShader") || strstr(r, "GDI Generic"))) ok = fail("sem placa de video (OpenGL por software)");
    if (ok) {
      pGetIntegerv(GL_MAX_TEXTURE_SIZE, &H.max_tex);
      pGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &H.uba);
      if (H.uba < 16) H.uba = 16;
      H.tex = calloc(TEX_CAP, sizeof *H.tex);
      H.S = 1; H.cap = MAX_S; H.rough = COARSE_S;
      ok = H.tex && build();
      if (ok) spec_start();
    }
  }
  SDL_GL_ResetAttributes();
  if (!ok) {
    char why[200];
    memcpy(why, H.why, sizeof why);
    if (H.ctx) SDL_GL_DeleteContext(H.ctx);
    if (H.win) SDL_DestroyWindow(H.win);
    free(H.tex);
    memset(&H, 0, sizeof H);
    memcpy(H.why, why, sizeof why);
  } else H.on = true;
  if (oc) SDL_GL_MakeCurrent(ow, oc);
  if (ok) { n->hr = &OPS; H.n = n; }
  return ok;
}

void hires_stop(N3DS *n) {
  if (n) { n->hr = NULL; n->hr_extra = 0; }
  if (!H.on) return;
  hires_done();
  spec_stop();
  SDL_GL_DeleteContext(H.ctx); /* leva junto tudo o que foi criado nele */
  SDL_DestroyWindow(H.win);
  free(H.tex);
  memset(&H, 0, sizeof H);
}

void hires_report(FILE *f) {
  if (!H.on) return;
  int ns = 0;
  for (int i = 0; i < MAX_SURF; i++) ns += (H.sets[0][i].p != NULL) + (H.sets[1][i].p != NULL);
  enter();
  fprintf(f, "[hires] %s, %dx, %.2f ms de espera pela placa de video por quadro; %llu filas (%llu so em 1x), %llu recargas da memoria, telas: %llu em alta e %llu do aparelho; %d imagens, %u texturas (%.0f MiB), %u programas (%llu usos do geral), %llu imagens repetidas, %llu quadros extras, placa: %.2f ns por pixel (%.2f no programa geral), %llu filas do aparelho em cena nova, erro GL %04X\n",
          (const char *)pGetString(GL_RENDERER), H.S, H.wait_ms, (unsigned long long)H.flushes, (unsigned long long)H.natives, (unsigned long long)H.uploads, (unsigned long long)H.screens,
          (unsigned long long)H.misses, ns, H.tex_n, (double)H.tex_bytes / 1048576.0, H.spec_n, (unsigned long long)H.generic, (unsigned long long)H.repeats, (unsigned long long)H.mids, H.load.own, H.load.gen, (unsigned long long)H.skipped, pGetError());
}
