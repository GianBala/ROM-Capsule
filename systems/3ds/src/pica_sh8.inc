/* O shader de vértices em grupos de 8 vértices (incluído por pica_rast.inc, uma vez por conjunto de instruções). Cada componente de cada registrador é um vetor com um valor por vértice, e
 * cada instrução faz as mesmas contas do interpretador de um vértice (pica_sh.c), na mesma ordem: o resultado é igual bit a bit. Quando um IF, uma chamada ou a saída de um laço depende do
 * vértice e separa os oito, os dois caminhos são percorridos, cada um escrevendo só nos vértices que o tomam (`live`): é o caso dos modelos com um, dois ou mais ossos por vértice. Só um salto
 * (JMPC) que separa o grupo, e o que mais não couber nisso (`fail`), faz sh8 desistir (devolver false), e quem chamou refaz o grupo um por um. */

typedef struct {
  const ShProg *p;
  const ShUni *c;
  const F (*in)[4];
  F (*out)[4], tmp[16][4];
  I a0[2], cx, cy;
  bool a0u[2];                    /* o registrador de endereço vale o mesmo nos oito */
  int al;
  uint32_t steps;
  I live, gone, out_loop;         /* os vértices que executam agora, os que já terminaram e os que saíram do laço atual (-1 = sim) */
  bool all;                       /* os oito executam */
  bool split;                     /* já se separaram alguma vez */
  bool al_bad, fail;              /* o contador do laço deixou de ser um só para os oito; e alguém o leu assim */
} S8;

enum { S8_SPLIT = -1 };

AI F mulz8(F a, F b) { /* 0 x infinito vale 0 na GPU (em C seria NaN) */
  F p = a * b;
  I ok = p == p;
  if (__builtin_expect(mm(ok) != 255, 0)) p = (F)((I)p & (ok | (a != a) | (b != b)));
  return p;
}

/* os componentes pedidos (bits de `need`) de um operando */
AI void src8(S8 *s, const ShSrc *c, unsigned need, F o[4]) {
  if (c->reg < 0x20) {
    const F *r = c->reg < 0x10 ? s->in[c->reg] : s->tmp[c->reg - 0x10];
    for (int k = 0; k < 4; k++) if ((need >> k) & 1) o[k] = r[c->sw[k]];
  } else {
    int ci = c->reg - 0x20;
    if ((c->idx == 1 || c->idx == 2) && !s->a0u[c->idx - 1]) {
      I off = s->a0[c->idx - 1];
      I i = (ci + (off & ~((off < -128) | (off > 127)))) & 0x7F, one = i > 95;
      i = (i & ~one) * 4;
      for (int k = 0; k < 4; k++) if ((need >> k) & 1) o[k] = sel(one, FI(1.0f), (F)gather((const uint32_t *)&s->c->fconst[0][c->sw[k]], i));
    } else {
      if (c->idx) {
        int off = c->idx == 3 ? s->al : s->a0[c->idx - 1][0];
        if (c->idx == 3 && s->al_bad) s->fail = true;
        if (off < -128 || off > 127) off = 0;
        ci = (ci + off) & 0x7F;
      }
      for (int k = 0; k < 4; k++) if ((need >> k) & 1) o[k] = splatf(ci > 95 ? 1.0f : s->c->fconst[ci][c->sw[k]]);
    }
  }
  if (c->neg) for (int k = 0; k < 4; k++) if ((need >> k) & 1) o[k] = (F)((I)o[k] ^ (int32_t)0x80000000u);
}

AI bool any8(I m) { return mm(m) != 0; }
AI void live8(S8 *s, I m) { s->live = m; s->all = mm(m) == 255; }
/* depois de um trecho que só parte do grupo executou: voltam os que o tinham começado (`was`), menos os que terminaram ou saíram do laço nele. O resultado é o do grupo que resta */
AI int join8(S8 *s, I was) {
  live8(s, was & ~s->gone & ~s->out_loop);
  return any8(s->live) ? SH_DONE : any8(was & s->out_loop) ? SH_BREAK : SH_END;
}
#define ENDED do { s->gone |= s->live; return SH_END; } while (0)

/* 1 e 0: a condição vale em todos os que executam ou em nenhum; S8_SPLIT: só em alguns (os de `*yes`) */
AI int cond8(S8 *s, uint32_t ins, I *yes) {
  int op = (ins >> 22) & 3;
  I x = (ins >> 25) & 1 ? s->cx : ~s->cx, y = (ins >> 24) & 1 ? s->cy : ~s->cy;
  *yes = (op == 0 ? (x | y) : op == 1 ? (x & y) : op == 2 ? x : y) & s->live;
  int m = mm(*yes);
  if (m == 0 || m == mm(s->live)) return m != 0;
  s->split = true;
  return S8_SPLIT;
}
AI I cmp_op8(uint32_t op, F a, F b) {
  switch (op) { case 0: return a == b; case 1: return a != b; case 2: return a < b; case 3: return a <= b; case 4: return a > b; case 5: return a >= b; default: return II(-1); }
}

static int run8(S8 *s, uint32_t pc, uint32_t end, int depth) {
  if (depth > SH_MAX_DEPTH) ENDED;
  const ShProg *p = s->p;
  if (end > p->top) end = p->top;
  while (pc < end) {
    if (++s->steps > SH_MAX_STEPS) { s->fail |= s->split; ENDED; } /* separados, os dois caminhos contam: quem decide é a conta de um por um */
    const ShOp *o = &p->ops[pc++];
    const unsigned wm = o->wm;
    F a[4], b[4], c[4], r[4];
#define EACH(e) for (int k = 0; k < 4; k++) if ((wm >> k) & 1) r[k] = (e)
#define SAME(e) do { F v_ = (e); EACH(v_); } while (0)
#define LANES(e) do { F v_; for (int i = 0; i < 8; i++) v_[i] = (e); EACH(v_); } while (0)
    switch (o->op) {
    case O_ADD: src8(s, &o->s[0], wm, a); src8(s, &o->s[1], wm, b); EACH(a[k] + b[k]); break;
    case O_MUL: src8(s, &o->s[0], wm, a); src8(s, &o->s[1], wm, b); EACH(mulz8(a[k], b[k])); break;
    case O_MAD: src8(s, &o->s[0], wm, a); src8(s, &o->s[1], wm, b); src8(s, &o->s[2], wm, c); EACH(mulz8(a[k], b[k]) + c[k]); break;
    case O_MOV: src8(s, &o->s[0], wm, r); break;
    case O_DP3: src8(s, &o->s[0], 7, a); src8(s, &o->s[1], 7, b); SAME(mulz8(a[0], b[0]) + mulz8(a[1], b[1]) + mulz8(a[2], b[2])); break;
    case O_DP4: src8(s, &o->s[0], 15, a); src8(s, &o->s[1], 15, b); SAME(mulz8(a[0], b[0]) + mulz8(a[1], b[1]) + mulz8(a[2], b[2]) + mulz8(a[3], b[3])); break;
    case O_DPH: src8(s, &o->s[0], 7, a); src8(s, &o->s[1], 15, b); SAME(mulz8(a[0], b[0]) + mulz8(a[1], b[1]) + mulz8(a[2], b[2]) + b[3]); break;
    case O_DST: src8(s, &o->s[0], 6, a); src8(s, &o->s[1], 10, b); r[0] = FI(1.0f); r[1] = mulz8(a[1], b[1]); r[2] = a[2]; r[3] = b[3]; break;
    case O_EX2: src8(s, &o->s[0], 1, a); LANES(exp2f(a[0][i])); break;
    case O_LG2: src8(s, &o->s[0], 1, a); LANES(log2f(a[0][i])); break;
    case O_LITP:
      src8(s, &o->s[0], 11, a);
      s->cx = seli(s->live, a[0] >= 0.0f, s->cx); s->cy = seli(s->live, a[3] >= 0.0f, s->cy);
      r[0] = r[3] = FI(1.0f);
      r[1] = sel(a[0] < 0.0f, FI(0), a[0]);
      for (int i = 0; i < 8; i++) {
        float x = r[1][i], y = a[1][i] < -127.9961f ? -127.9961f : a[1][i] > 127.9961f ? 127.9961f : a[1][i];
        r[2][i] = (a[3][i] > 0 || a[3][i] < 0) ? powf(x > 0 ? x : 0, y) : 0;
      }
      break;
    case O_SGE: src8(s, &o->s[0], wm, a); src8(s, &o->s[1], wm, b); EACH((F)((a[k] >= b[k]) & (I)FI(1.0f))); break;
    case O_SLT: src8(s, &o->s[0], wm, a); src8(s, &o->s[1], wm, b); EACH((F)((a[k] < b[k]) & (I)FI(1.0f))); break;
    case O_FLR: src8(s, &o->s[0], wm, a); for (int k = 0; k < 4; k++) if ((wm >> k) & 1) for (int i = 0; i < 8; i++) r[k][i] = floorf(a[k][i]); break;
    case O_MAX: src8(s, &o->s[0], wm, a); src8(s, &o->s[1], wm, b); EACH(sel(a[k] > b[k], a[k], b[k])); break;
    case O_MIN: src8(s, &o->s[0], wm, a); src8(s, &o->s[1], wm, b); EACH(sel(a[k] < b[k], a[k], b[k])); break;
    case O_RCP: src8(s, &o->s[0], 1, a); SAME(sel(a[0] == 0.0f, FI(INFINITY), 1.0f / a[0])); break;
    case O_RSQ: src8(s, &o->s[0], 1, a); SAME(sel(a[0] == 0.0f, FI(INFINITY), 1.0f / sqrt8(a[0]))); break;
    case O_MOVA:
      src8(s, &o->s[0], wm & 3, a);
      for (int k = 0; k < 2; k++) if ((wm >> k) & 1) {
        I v = toi(clamp8(a[k], -1000.0f, 1000.0f)); /* NaN vira -1000: fora da faixa, o deslocamento é 0, como no de um vértice */
        s->a0[k] = v = seli(s->live, v, s->a0[k]); s->a0u[k] = mm(v == v[0]) == 255;
      }
      continue;
    case O_CMP: src8(s, &o->s[0], 3, a); src8(s, &o->s[1], 3, b); s->cx = seli(s->live, cmp_op8((o->ins >> 24) & 7, a[0], b[0]), s->cx); s->cy = seli(s->live, cmp_op8((o->ins >> 21) & 7, a[1], b[1]), s->cy); continue;
    case O_BREAK: s->out_loop |= s->live; return SH_BREAK;
    case O_END: ENDED;
    case O_BREAKC: { I y; if (cond8(s, o->ins, &y)) { s->out_loop |= y; live8(s, s->live & ~y); if (!any8(s->live)) return SH_BREAK; } continue; }
    case O_CALL: {
      I y = s->live, was = s->live;
      int go = o->kind == 0 ? 1 : o->kind == 1 ? cond8(s, o->ins, &y) : (int)((s->c->bools >> ((o->ins >> 22) & 15)) & 1);
      if (go && depth < 8) {
        I out = s->out_loop;
        live8(s, y);
        if (run8(s, o->to, (uint32_t)o->to + o->num, depth + 1) == S8_SPLIT) return S8_SPLIT;
        s->out_loop = out; /* um BREAK dentro da função só a encerra */
        if (join8(s, was) != SH_DONE) return SH_END;
      }
      continue;
    }
    case O_IFU: case O_IFC: {
      I y, was = s->live;
      int go = o->op == O_IFU ? (int)((s->c->bools >> ((o->ins >> 22) & 15)) & 1) : cond8(s, o->ins, &y), k;
      if (go < 0) {
        live8(s, y);
        if (run8(s, pc, o->to, depth + 1) == S8_SPLIT) return S8_SPLIT;
        live8(s, was & ~y);
        if (run8(s, o->to, (uint32_t)o->to + o->num, depth + 1) == S8_SPLIT) return S8_SPLIT;
        k = join8(s, was);
      } else k = go ? run8(s, pc, o->to, depth + 1) : run8(s, o->to, (uint32_t)o->to + o->num, depth + 1);
      if (k != SH_DONE) return k;
      pc = (uint32_t)o->to + o->num;
      continue;
    }
    case O_LOOP: {
      uint32_t iv = s->c->ints[(o->ins >> 22) & 3];
      int count = (int)(iv & 0xFF), step = (int)((iv >> 16) & 0xFF);
      I was = s->live, out = s->out_loop;
      bool part = false;
      s->al = (int)((iv >> 8) & 0xFF); s->al_bad = false; s->out_loop = II(0);
      for (int i = 0; i <= count; i++) {
        int k = run8(s, pc, (uint32_t)o->to + 1, depth + 1);
        if (k < 0) return k;
        if (k != SH_DONE) break;
        part |= any8(s->out_loop); /* uns saíram e outros seguem: o contador deles já não é o mesmo */
        s->al += step;
      }
      s->out_loop = out;
      if (part || mm(was | s->gone) != 255) s->al_bad = true;
      live8(s, was & ~s->gone);
      if (!any8(s->live)) return SH_END;
      pc = (uint32_t)o->to + 1;
      continue;
    }
    case O_JMPC: { I y; int go = cond8(s, o->ins, &y); if (go < 0) return go; if (go) pc = o->to; continue; }
    case O_JMPU: if (((s->c->bools >> ((o->ins >> 22) & 15)) & 1) ^ (o->ins & 1)) pc = o->to; continue;
    default: continue; /* EMIT e SETEMIT só existem no shader de geometria */
    }
#undef EACH
#undef SAME
#undef LANES
    F *d = o->dst < 0x10 ? s->out[o->dst] : s->tmp[o->dst - 0x10];
    if (s->all) { for (int k = 0; k < 4; k++) if ((wm >> k) & 1) d[k] = r[k]; }
    else for (int k = 0; k < 4; k++) if ((wm >> k) & 1) d[k] = sel(s->live, r[k], d[k]);
  }
  return SH_DONE;
}

static bool sh8(const ShProg *p, const ShUni *c, const float in[16][4][8], float out[16][4][8]) {
  S8 s;
  memset(out, 0, sizeof(float[16][4][8]));
  memset(s.tmp, 0, sizeof s.tmp);
  s.p = p; s.c = c; s.in = (const F (*)[4])in; s.out = (F (*)[4])out;
  s.a0[0] = s.a0[1] = s.cx = s.cy = II(0);
  s.a0u[0] = s.a0u[1] = true;
  s.al = 0; s.steps = 0;
  s.live = II(-1); s.gone = s.out_loop = II(0);
  s.all = true; s.split = s.al_bad = s.fail = false;
  return run8(&s, c->entry, 4096, 0) != S8_SPLIT && !s.fail;
}

AI void turn8(F v[8]) { /* transposta 8x8: a linha i passa a ser a coluna i */
  F t[8], x[8];
  for (int i = 0; i < 4; i++) { t[2 * i] = __builtin_shuffle(v[2 * i], v[2 * i + 1], (I){0, 8, 2, 10, 4, 12, 6, 14}); t[2 * i + 1] = __builtin_shuffle(v[2 * i], v[2 * i + 1], (I){1, 9, 3, 11, 5, 13, 7, 15}); }
  for (int i = 0; i < 8; i += 4) for (int j = 0; j < 2; j++) {
    x[i + j] = __builtin_shuffle(t[i + j], t[i + j + 2], (I){0, 1, 8, 9, 4, 5, 12, 13}); x[i + j + 2] = __builtin_shuffle(t[i + j], t[i + j + 2], (I){2, 3, 10, 11, 6, 7, 14, 15});
  }
  for (int i = 0; i < 4; i++) { v[i] = __builtin_shuffle(x[i], x[i + 4], (I){0, 1, 2, 3, 8, 9, 10, 11}); v[i + 4] = __builtin_shuffle(x[i], x[i + 4], (I){4, 5, 6, 7, 12, 13, 14, 15}); }
}

/* o que vtx_to_cv e project (pica.c) fazem com um vértice, nos `n` primeiros de um grupo */
static void cv8(const CvMap *m, const Asm *a, const float out[16][4][8], CV *cv, int n) {
  F v[24], p[4];
  for (int i = 0; i < 24; i++) { uint8_t s = m->src[i]; v[i] = s == CV_ONE ? FI(1.0f) : s == CV_ZERO ? FI(0) : ((const F *)out)[s]; }
  for (int i = 4 + A_COL; i < 4 + A_COL + 4; i++) { F c = abs8(v[i]); v[i] = sel(c < 1.0f, c, FI(1.0f)); }
  for (int i = 0; i < 4; i++) p[i] = v[i];
  I o = II(0);
#define PL(k, e) do { F d_ = (e); o |= ~(d_ >= 0.0f) & (1 << (k)); } while (0)
  PL(PL_W, p[3] - 1e-5f); PL(PL_NEAR, p[2] + p[3] + 1e-8f); PL(PL_FAR, 1e-8f - p[2]);
  if (a->uclip) PL(PL_USER, a->user[0] * p[0] + a->user[1] * p[1] + a->user[2] * p[2] + a->user[3] * p[3]);
  PL(PL_X0, p[0] + p[3]); PL(PL_X1, p[3] - p[0]); PL(PL_Y0, p[1] + p[3]); PL(PL_Y1, p[3] - p[1]);
#undef PL
  F iw = 1.0f / p[3], x = (p[0] * iw + 1.0f) * a->hw + a->vx, y = (p[1] * iw + 1.0f) * a->hh + a->vy;
  o |= ~((abs8(x) < 8192.0f) & (abs8(y) < 8192.0f)) & (1 << PL_N);
  turn8(v); turn8(v + 8); turn8(v + 16);
  for (int i = 0; i < n; i++) {
    CV *c = &cv[i];
    memcpy(c->p, &v[i], 32); memcpy(c->p + 8, &v[8 + i], 32); memcpy(c->p + 16, &v[16 + i], 32);
    c->x = x[i]; c->y = y[i]; c->out = (uint32_t)o[i];
  }
}
