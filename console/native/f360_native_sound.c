/* forever360 (hw75): the sound engine's inner loops in native code (f360_sound.h), in place of the lifted functions of
 * the same name in the nuSound2 SPU image. tools/native_jobs.py renames each replaced definition to <name>_lifted and
 * sends the places inside other functions that run into one of these blocks here.
 *
 * F360_NATIVE_SOUND: 1 (default) native; 0 the lifted functions; 2 verify: one call in 23 of each runs on a copy of the
 * local store as well, the lifted result stays and the two are compared ("[sound] ..." lines).
 * F360_NATIVE_SOUND_OFF=<hex address>[,...]: those stay lifted. */
#include "spu_context.h"
#include "spu_helpers.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "f360_sound.h"

#define SE(a) spu_8b9c69a04641ce1b99867f5c51a48ce5800415a63482433f5f70f9fd7a748cef_spu_func_##a
#define SE_RET(ctx) SPU_RET_V((ctx), spu_pref_ld(&(ctx)->gpr[0]))
extern uint8_t* vm_base;

enum { SF_PTCH, SF_MIX, SF_VOLP, SF_PAN, SF_CLIP, SF_VAG, SF_CLEAR, SF_N };
static const struct { const char* name; uint32_t at; } k_sf[SF_N] = {
    { "resampler", 0x8FF0 }, { "mix", 0x8E98 }, { "volume", 0x91F8 }, { "pan", 0x13280 }, { "clip", 0x123EC },
    { "ADPCM", 0x5760 }, { "clears", 0x122D4 } };
static int s_mode = -1;
static unsigned char s_off[SF_N];
static unsigned s_calls[SF_N], s_left[SF_N], s_chk[SF_N], s_bad[SF_N], s_said;

static int snd_setup(void)
{
    const char* e = getenv("F360_NATIVE_SOUND");
    int m = e && *e >= '0' && *e <= '2' ? *e - '0' : 1;
    e = getenv("F360_NATIVE_SOUND_OFF");
    while (e && *e) {
        char* end;
        const unsigned long v = strtoul(e, &end, 16);
        if (end == e) { e++; continue; }
        for (int f = 0; f < SF_N; f++) if (k_sf[f].at == v) s_off[f] = 1;
        e = end;
    }
    snd_vag_init();
    fprintf(stderr, "[sound] the engine's inner loops: %s (F360_NATIVE_SOUND=%d)\n",
            m == 0 ? "lifted" : m == 2 ? "native, checked against the lifted ones" : "native", m);
    s_mode = m;
    return m;
}
static inline int sf_mode(int f)
{
    const int m = __builtin_expect(s_mode >= 0, 1) ? s_mode : snd_setup();
    s_calls[f]++;
    return s_off[f] ? 0 : m;
}
/* for the [spuprof] report: a line of the calls since the last, native and left to the lifted code */
void f360_sound_report(void (*out)(const char*))
{
    char b[400];
    int n = snprintf(b, sizeof b, "[spuprof] the sound engine's native loops (mode %d), calls (left lifted):", s_mode);
    unsigned any = 0;
    for (int f = 0; f < SF_N; f++) {
        any += s_calls[f];
        n += snprintf(b + n, sizeof b - (size_t)n, " %s %u (%u)", k_sf[f].name, s_calls[f], s_left[f]);
        if (s_chk[f]) n += snprintf(b + n, sizeof b - (size_t)n, " [%u checked, %u differ]", s_chk[f], s_bad[f]);
        s_calls[f] = s_left[f] = 0;
    }
    if (any) out(b);
}

/* ---- the check ---- */
static uint8_t* s_shadow;
static int chk_now(int f) { return s_mode == 2 && !s_off[f] && s_calls[f] % 23u == 1u; }
static uint8_t* chk_shadow(spu_context* ctx)
{
    if (!s_shadow) s_shadow = (uint8_t*)malloc(0x40000u + 128u);
    if (!s_shadow) return NULL;
    uint8_t* const p = (uint8_t*)(((uintptr_t)s_shadow + 127u) & ~(uintptr_t)127u);
    memcpy(p, ctx->ls, 0x40000u);
    return p;
}
static void chk_compare(int f, const uint8_t* want, const uint8_t* got, uint32_t a, uint32_t bytes)
{
    a = SND_LS(a);
    if (a + bytes > 0x40000u) return;
    s_chk[f]++;
    float far_ = 0.0f, big = 1e-3f;
    uint32_t at = 0;
    for (uint32_t i = 0; i < bytes; i += 4) {
        const float x = snd_rdf(want + a + i), y = snd_rdf(got + a + i);
        if (fabsf(x) > big) big = fabsf(x);
        const float d = fabsf(x - y);
        if (!(d <= far_)) { far_ = d; at = i; }
    }
    if (!(far_ <= big * 2e-4f)) {
        s_bad[f]++;
        if (s_said++ < 24u)
            fprintf(stderr, "[sound] %s differs at LS 0x%05X + 0x%X: lifted %g, native %g (largest %g)\n", k_sf[f].name, a,
                    at, snd_rdf(want + a + at), snd_rdf(got + a + at), big);
    }
    if ((s_chk[f] & (s_chk[f] - 1u)) == 0 && s_chk[f] >= 64u)
        fprintf(stderr, "[sound] %s: %u checked, %u differ\n", k_sf[f].name, s_chk[f], s_bad[f]);
}

#define P(r) spu_pref_ld(&ctx->gpr[r])
static inline u128 snd_w(uint32_t v) { return spu_il((int32_t)v); }   /* a word in all four places */

/* ---- the kernels' functions: dst r3, src r4, frames r5, parameters r6; the frames come back in r3 ---- */
void SE(00008FF0_lifted)(spu_context* ctx);
static int ptch_run(uint8_t* ls, uint32_t d, uint32_t s, uint32_t n, uint32_t par)
{
    const uint8_t* const q = ls + SND_LS(par);
    if (par & 15u) return 0;
    if (snd_rd32(q) == n) {       /* as many in as out: a copy of 8 KB */
        if ((d | s) & 15u || !snd_fits(d, 8192) || !snd_fits(s, 8192)) return 0;
        memmove(ls + SND_LS(d), ls + SND_LS(s), 8192);
        return 1;
    }
    return snd_resample(ls, d, s, n, snd_rdf(q + 4), snd_rdf(q + 8));
}
void SE(00008FF0)(spu_context* ctx)
{
    const int m = sf_mode(SF_PTCH);
    const uint32_t d = P(3), s = P(4), n = P(5), par = P(6);
    if (m == 2) {
        uint8_t* const sh = chk_now(SF_PTCH) ? chk_shadow(ctx) : NULL;
        const int ok = sh && ptch_run(sh, d, s, n, par);
        SE(00008FF0_lifted)(ctx);
        if (ok) chk_compare(SF_PTCH, ctx->ls, sh, d, n * 32u);
        return;
    }
    if (m == 0 || !ptch_run(ctx->ls, d, s, n, par)) { s_left[SF_PTCH]++; SE(00008FF0_lifted)(ctx); return; }
    ctx->gpr[3] = ctx->gpr[5];
    SE_RET(ctx);
}

void SE(00008E98_lifted)(spu_context* ctx);
void SE(00008E98)(spu_context* ctx)
{
    const int m = sf_mode(SF_MIX);
    const uint32_t d = P(3), s = P(4), n = P(5);
    const int fit = (int32_t)n > 0 && n <= 1024u && snd_fits(d, n * 32u) && snd_fits(s, n * 32u);
    if (m == 2) {
        uint8_t* const sh = fit && chk_now(SF_MIX) ? chk_shadow(ctx) : NULL;
        if (sh) snd_mix(sh, d, s, n);
        SE(00008E98_lifted)(ctx);
        if (sh) chk_compare(SF_MIX, ctx->ls, sh, d, n * 32u);
        return;
    }
    if (m == 0 || !fit) { s_left[SF_MIX]++; SE(00008E98_lifted)(ctx); return; }
    snd_mix(ctx->ls, d, s, n);
    ctx->gpr[3] = ctx->gpr[5];
    SE_RET(ctx);
}

void SE(000091F8_lifted)(spu_context* ctx);
void SE(000091F8)(spu_context* ctx)
{
    const int m = sf_mode(SF_VOLP);
    const uint32_t d = P(3), s = P(4), n = P(5), par = P(6);
    const int fit = (int32_t)n > 0 && n <= 1024u && !(par & 15u) && snd_fits(par, 64) && snd_fits(d, n * 32u) && snd_fits(s, n * 32u);
    if (m == 2) {
        uint8_t* const sh = fit && chk_now(SF_VOLP) ? chk_shadow(ctx) : NULL;
        if (sh) snd_volume(sh, d, s, n, par);
        SE(000091F8_lifted)(ctx);
        if (sh) { chk_compare(SF_VOLP, ctx->ls, sh, d, n * 32u); chk_compare(SF_VOLP, ctx->ls, sh, par, 64); }
        return;
    }
    if (m == 0 || !fit) { s_left[SF_VOLP]++; SE(000091F8_lifted)(ctx); return; }
    snd_volume(ctx->ls, d, s, n, par);
    ctx->gpr[3] = ctx->gpr[5];
    SE_RET(ctx);
}

/* 0x13280: parameters: the channels in, the gain over all, where the 8 gains a channel are to go and where they are */
void SE(00013280_lifted)(spu_context* ctx);
static void pan_run(uint8_t* ls, uint32_t d, uint32_t s, uint32_t n, uint32_t par)
{
    const uint8_t* const q = ls + (par & 0x3FFFCu);
    const uint32_t ch = snd_rd32(q), tgt = snd_rd32(q + 8), cur = snd_rd32(q + 12);
    const float gain = snd_rdf(q + 4);
    snd_pan(ls, d, s, n, tgt, cur, gain, 0);
    for (uint32_t c = 1; c < ch; c++) snd_pan(ls, d, s + 4u * c, n, tgt + 32u * c, cur + 32u * c, gain, 1);
}
void SE(00013280)(spu_context* ctx)
{
    const int m = sf_mode(SF_PAN);
    const uint32_t d = P(3), s = P(4), n = P(5), par = P(6);
    const uint8_t* const q = ctx->ls + (par & 0x3FFFCu);
    const uint32_t ch = snd_rd32(q), tgt = snd_rd32(q + 8), cur = snd_rd32(q + 12);
    const int fit = (int32_t)n > 0 && n <= 1024u && !(par & 3u) && (par & 0x3FFFFu) <= 0x3FFF0u && ch <= 8u && !((tgt | cur | d) & 15u) && !(s & 3u) &&
                    snd_fits(d, n * 32u) && snd_fits(s, n * 32u + 32u) && snd_fits(tgt, 256) && snd_fits(cur, 256);
    if (m == 2) {
        uint8_t* const sh = fit && chk_now(SF_PAN) ? chk_shadow(ctx) : NULL;
        if (sh) pan_run(sh, d, s, n, par);
        SE(00013280_lifted)(ctx);
        if (sh) { chk_compare(SF_PAN, ctx->ls, sh, d, n * 32u); chk_compare(SF_PAN, ctx->ls, sh, cur, 32u * (ch ? ch : 1u)); }
        return;
    }
    if (m == 0 || !fit) { s_left[SF_PAN]++; SE(00013280_lifted)(ctx); return; }
    pan_run(ctx->ls, d, s, n, par);
    ctx->gpr[3] = ctx->gpr[5];
    SE_RET(ctx);
}

/* ---- blocks: no return, the code goes on at the next block ---- */
/* 0x123EC: the finished round between -1 and 1: base r4, offset r80, end r10 (8192); on at 0x12430 with r80 at the end */
void SE(000123EC_lifted)(spu_context* ctx);
void SE(00012430)(spu_context* ctx);
void SE(000123EC)(spu_context* ctx)
{
    const int m = sf_mode(SF_CLIP);
    const uint32_t a = P(4), from = P(80), end = P(10);
    if (m == 0 || from || end != 8192u || a & 15u || !snd_fits(a, 8192)) {
        s_left[SF_CLIP]++;
        SPU_DIRECT(ctx, 0x123EC, SE(000123EC_lifted));
    }
    snd_clip(ctx->ls, a, 8192);
    ctx->gpr[80] = ctx->gpr[10];
    SPU_DIRECT(ctx, 0x12430, SE(00012430));
}

/* The clears, 16 bytes of r6 (0) at a time: 0x122D4 (8 KB at r4, the offset in r3), 0x11F14 (8 KB at r5), 0x5720 (r2
 * bytes at r3) */
void SE(000122E4)(spu_context* ctx);
void SE(000122D4)(spu_context* ctx)
{
    (void)sf_mode(SF_CLEAR);
    const uint32_t i = P(3), a = P(4), end = P(5);
    const u128 v = ctx->gpr[6];
    if (!(v._u32[0] | v._u32[1] | v._u32[2] | v._u32[3]) && i < end && end - i <= 0x10000u && snd_fits(a + i, end - i))
        memset(ctx->ls + SND_LS(a + i), 0, end - i);
    else for (uint32_t k = i; k != end; k += 16u) spu_ls_write128(ctx, a + k, v);
    ctx->gpr[3] = ctx->gpr[5];
    SPU_DIRECT(ctx, 0x122E4, SE(000122E4));
}
void SE(00011F24)(spu_context* ctx);
void SE(00011F14)(spu_context* ctx)
{
    (void)sf_mode(SF_CLEAR);
    const uint32_t i = P(3), a = P(5), end = P(4);
    const u128 v = ctx->gpr[6];
    if (!(v._u32[0] | v._u32[1] | v._u32[2] | v._u32[3]) && i < end && end - i <= 0x10000u && snd_fits(a + i, end - i))
        memset(ctx->ls + SND_LS(a + i), 0, end - i);
    else for (uint32_t k = i; k != end; k += 16u) spu_ls_write128(ctx, a + k, v);
    ctx->gpr[3] = ctx->gpr[4];
    SPU_DIRECT(ctx, 0x11F24, SE(00011F24));
}
void SE(00005730)(spu_context* ctx);
void SE(00005720)(spu_context* ctx)
{
    (void)sf_mode(SF_CLEAR);
    const uint32_t n = P(2), a = P(3);
    const u128 v = ctx->gpr[6];
    if (!(v._u32[0] | v._u32[1] | v._u32[2] | v._u32[3]) && n && n <= 0x10000u && !(n & 15u) && snd_fits(a, n))
        memset(ctx->ls + SND_LS(a), 0, n);
    else for (uint32_t k = 0; k != n; k += 16u) spu_ls_write128(ctx, a + k, v);
    ctx->gpr[3] = spu_ai(ctx->gpr[3], (int32_t)n);
    ctx->gpr[2] = spu_il(0);
    SPU_DIRECT(ctx, 0x5730, SE(00005730));
}

/* 0x5760: the ADPCM decoder's loop: state r80, frames out r81, frames wanted r83, done r86, the filters r87 */
void SE(00005760_lifted)(spu_context* ctx);
void SE(00005AC8)(spu_context* ctx);
void SE(00005BC0)(spu_context* ctx);
static struct { spu_context* ctx; uint8_t* sh; uint32_t st, out0; snd_vag_t w; } s_vc;   /* the check: one pass ahead */
static inline void vag_regs(spu_context* ctx, const snd_vag_t* w)
{
    ctx->gpr[81] = snd_w(w->out); ctx->gpr[83] = snd_w(w->want); ctx->gpr[86] = snd_w(w->done);
}
void SE(00005760)(spu_context* ctx)
{
    const int m = sf_mode(SF_VAG);
    const uint32_t st = P(80), coefs = P(87);
    snd_vag_t w = { P(81), P(83), P(86) };
    uint32_t o[3];
    if (m != 1 || (st & 15u) || !snd_fits(st, 192) || w.want > 0x10000u) {
        if (m == 2) {
            if (s_vc.ctx == ctx && s_vc.st == st && s_vc.w.want == w.want && s_vc.w.out == w.out && s_vc.w.done == w.done) {
                chk_compare(SF_VAG, ctx->ls, s_vc.sh, st + 32u, 112);   /* the 28 samples */
                chk_compare(SF_VAG, ctx->ls, s_vc.sh, s_vc.out0, w.out - s_vc.out0);
                if (memcmp(ctx->ls + st, s_vc.sh + st, 20) || memcmp(ctx->ls + st + 28, s_vc.sh + st + 28, 4)) {
                    s_bad[SF_VAG]++;
                    if (s_said++ < 24u) fprintf(stderr, "[sound] ADPCM: the state differs\n");
                }
            } else if (s_vc.ctx == ctx && s_vc.st == st && s_vc.w.want && s_said++ < 24u)   /* none wanted: the loop's end */
                fprintf(stderr, "[sound] ADPCM: counts: lifted out 0x%X want %u done %u, native 0x%X %u %u\n", w.out, w.want,
                        w.done, s_vc.w.out, s_vc.w.want, s_vc.w.done);
            s_vc.ctx = NULL;
            if (!(st & 15u) && snd_fits(st, 192) && chk_now(SF_VAG) && (s_vc.sh = chk_shadow(ctx)) != NULL) {
                s_vc.st = st; s_vc.out0 = w.out; s_vc.w = w;
                if (snd_vag_pass(s_vc.sh, st, coefs, &s_vc.w, vm_base, o) == 1) s_vc.ctx = ctx;
            }
        } else s_left[SF_VAG]++;
        SPU_DIRECT(ctx, 0x5760, SE(00005760_lifted));
    }
    for (;;) {
        const int r = snd_vag_pass(ctx->ls, st, coefs, &w, vm_base, o);
        if (r == 1) {
            if (w.want) continue;
            vag_regs(ctx, &w);
            SPU_DIRECT(ctx, 0x5BC0, SE(00005BC0));
        }
        vag_regs(ctx, &w);
        if (r == 2) {       /* the stream's end: what 0x5AC8 takes */
            ctx->gpr[9] = snd_w(o[0]); ctx->gpr[13] = snd_w(o[1]); ctx->gpr[10] = snd_w(o[2]);
            ctx->gpr[5] = snd_w(snd_rd32(ctx->ls + st + 160));
            SPU_DIRECT(ctx, 0x5AC8, SE(00005AC8));
        }
        s_left[SF_VAG]++;
        SPU_DIRECT(ctx, 0x5760, SE(00005760_lifted));
    }
}
