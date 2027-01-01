/* forever360 (hw56b): native versions of SPURS job code, in place of the lifted functions of the same name.
 *
 * Image 4 (job binary 0x00541900, ~3.6 s of every 10 s in hw55's levels) is a per-triangle test, most likely the
 * katamari against the level's mesh: for each triangle its three vertices go through a matrix (0x4470, 0x4760, in the
 * main loop 0x40B0) and 2D edge functions are tested against 0. Its helpers are a vector class compiled without
 * optimisation: every argument and temporary goes through the stack in local store, and every trivial constructor is
 * a call. The lifted versions do all of that (vec4 x mat4 at 0x3D38: ~120 local-store accesses, 441 PPU
 * instructions). These do the same arithmetic with the same SPU float helpers in the same order, so the results are
 * bit for bit the lifted ones; only the stack traffic and the frames go.
 *
 * tools/native_jobs.py renames each replaced lifted definition to <name>_lifted (idempotent; lift_spu_jobs.py runs it
 * after a relift), so every call site, the job's address table and the dispatcher reach these.
 *
 * F360_NATIVE_JOBS: 1 (default) native; 0 the lifted functions; 2 verify: the lifted function runs and its result
 * stays, the native result is compared with it ("[native] ... differ" lines, counts in the [spuprof] report).
 *
 * The SPU ABI lets a callee clobber r2-r79 and the stack below r1; callers compiled from C never read a volatile
 * register after a call without writing it, so these leave registers as they were except the return (ctx->pc). */
#include "spu_context.h"
#include "spu_helpers.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "f360_cull.h"
#include "f360_skin.h"
#include "f360_ray.h"
#include "f360_mtx.h"
#include "f360_bind.h"
#include "spu_dma.h"
#undef far    /* windows.h */
#undef near

static int s_native_mode = -1;
enum { NF_VECMAT, NF_MATMUL, NF_MATCOPY, NF_VECCOPY, NF_POINT, NF_NOP900, NF_NOP798, NF_DOT4, NF_DOTP, NF_DOTP2,
       NF_LENSQ, NF_LEN, NF_SUB, NF_SUB2, NF_SUB3, NF_FEQ, NF_FABS, NF_ROWS, NF_ROWS2, NF_CTOR0,
       NF_CTOR3, NF_CTOR4, NF_MAIN4, NF_PLANES5, NF_CORNERS5, NF_SKIN1, NF_LOOP5, NF_N };
static const char* const k_nf_name[NF_N] = {
    "vec4 x mat4 (0x3D38)", "mat4 x mat4 (0x3FD8)", "mat4 copy (0x3558)", "vec4 copy (0x3518)",
    "point w = 1 (0x0920)", "empty (0x0900)", "empty (0x0798)", "dot4 (0x1730)", "dot of two (0x1CA8)",
    "dot of two (0x1D28)", "length squared (0x1BB0)", "length (0x1C20)", "subtract (0x3A80)", "subtract (0x1D80)",
    "subtract (0x1DF0)", "floats close (0x0FD0)", "abs (0x0F90)", "rows w = 1 (0x0DA8)",
    "rows w = 1 (0x0E10)", "vec w = 0 (0x07B8)", "vec x y z, w = 0 (0x0810)", "vec x y z w (0x0978)",
    "image 4 main (0x40A0)", "image 5 box against 6 planes (0x0A40)", "image 5 box corners (0x0B68)",
    "image 1 skinning (0x07B0)", "image 5 object loop (0x14D8)" };
static unsigned long long s_nf_calls[NF_N], s_nf_checked[NF_N], s_nf_differ[NF_N];
static unsigned s_nf_logged;
static unsigned long long s_nf_unaligned;   /* constructors on a p not 16-byte aligned */
static unsigned long long s_m4_tris, s_m4_hits;
static unsigned long long s_l5_objects, s_l5_slow, s_l5_lifted;   /* hw59: image 5's object loop */
static unsigned long long s_l5_par_jobs, s_l5_par_objects, s_l5_par_alone, s_l5_par_redo;   /* hw62: in parts */
static unsigned char s_nf_off[NF_N];   /* F360_NATIVE_OFF: these stay lifted */

/* F360_NATIVE_OFF=<hex address>[,...]: those functions run lifted whatever F360_NATIVE_JOBS says (by the address in
 * their name, e.g. 40A0,3D38), to find a bad one on the console without a rebuild. */
static void nf_off_parse(void)
{
    const char* e = getenv("F360_NATIVE_OFF");
    if (!e || !*e) return;
    for (int f = 0; f < NF_N; f++) {
        const char* a = strstr(k_nf_name[f], "(0x");
        if (!a) continue;
        const unsigned long addr = strtoul(a + 3, NULL, 16);
        for (const char* q = e; *q; ) {
            char* end;
            const unsigned long v = strtoul(q, &end, 16);
            if (end == q) { q++; continue; }
            if (v == addr) { s_nf_off[f] = 1; fprintf(stderr, "[native] %s stays lifted (F360_NATIVE_OFF)\n", k_nf_name[f]); }
            q = end;
        }
    }
}

void f360_native_report(void (*out)(const char*));
static int native_mode(void)
{
    if (__builtin_expect(s_native_mode >= 0, 1)) return s_native_mode;
    const char* e = getenv("F360_NATIVE_JOBS");
    int m = 1;
    if (e && *e >= '0' && *e <= '2') m = *e - '0';
    { extern void (*g_f360_native_report)(void (*out)(const char*)); g_f360_native_report = f360_native_report; }
    fprintf(stderr, "[native] job code: %s (F360_NATIVE_JOBS=%d): image 4's helpers and main function, image 5's box loops and object loop, image 1's skinning\n",
            m == 0 ? "the lifted functions" : m == 2 ? "verified against the lifted functions" : "native", m);
    nf_off_parse();
    s_native_mode = m;
    return m;
}
static inline int nf_m(int f) { const int m = native_mode(); return s_nf_off[f] ? 0 : m; }

/* verify mode where no [spuprof] report runs (the PC): a summary at each power of two, then every 2^20 */
static void nf_checked(int f)
{
    const unsigned long long c = ++s_nf_checked[f];
    if ((c & 0xFFFFFu) && (c & (c - 1u) || c < 1024u)) return;   /* 1024, 2048, ... 2^20, then every 2^20 */
    fprintf(stderr, "[native] %s: %llu checked, %llu differ\n", k_nf_name[f], s_nf_checked[f], s_nf_differ[f]);
}

static void nf_differ(int f, uint32_t at, const u128* want, const u128* got, unsigned n)
{
    s_nf_differ[f]++;
    if (s_nf_logged >= 12u) return;
    s_nf_logged++;
    for (unsigned k = 0; k < n; k++) {
        if (!memcmp(&want[k], &got[k], 16)) continue;
        const uint32_t* w = (const uint32_t*)&want[k];
        const uint32_t* g = (const uint32_t*)&got[k];
        fprintf(stderr, "[native] %s differs at LS 0x%05X row %u: lifted %08X %08X %08X %08X, native %08X %08X %08X %08X\n",
                k_nf_name[f], at, k, w[0], w[1], w[2], w[3], g[0], g[1], g[2], g[3]);
        break;
    }
}

static unsigned long long s_l5_vf_n[2], s_l5_vf_bad[2];   /* hw64: sampled verifies by way (parts, one at a time) */
static unsigned long long s_l5_tk_touch, s_l5_tk_loop[2], s_l5_tm_jobs[2], s_l5_tm_objs[2];   /* hw65 */
static unsigned long long s_cull_jobs, s_cull_objects, s_cull_late, s_cull_fixed, s_cull_refused;   /* hw70 */
static unsigned long long s_cull_chk, s_cull_chk_bad, s_cull_chk_far;
static int cull_mode(void);
void f360_native_report(void (*out)(const char*))
{
    { extern void f360_sound_report(void (*out)(const char*)); f360_sound_report(out); }   /* hw75 */
    /* lines under 400 characters: the console's xsdk_log_write cuts a line at 510 */
    char b[512];
    int n = snprintf(b, sizeof b, "[spuprof] native job code (mode %d), calls a 10 s:", s_native_mode);
    for (int f = 0; f < NF_N; f++) {
        if (!s_nf_calls[f]) continue;
        char e[128];
        int k = snprintf(e, sizeof e, " %s %llu", k_nf_name[f], s_nf_calls[f]);
        if (s_nf_checked[f]) k += snprintf(e + k, sizeof e - k, " (%llu checked, %llu differ)", s_nf_checked[f], s_nf_differ[f]);
        snprintf(e + k, sizeof e - k, ";");
        if (n + (int)strlen(e) > 400) { out(b); n = snprintf(b, sizeof b, "[spuprof] native job code, more:"); }
        n += snprintf(b + n, sizeof b - n, "%s", e);
        s_nf_calls[f] = 0;
    }
    if (s_nf_unaligned) n += snprintf(b + n, sizeof b - n, " unaligned constructions %llu;", s_nf_unaligned);
    if (s_m4_tris && n < 440)
        n += snprintf(b + n, sizeof b - n, " image 4 triangles %llu, hits %llu;", s_m4_tris, s_m4_hits);
    s_m4_tris = s_m4_hits = 0;
    if (s_l5_objects || s_l5_lifted) {   /* hw59 */
        if (n > 300) { out(b); n = snprintf(b, sizeof b, "[spuprof] native job code, more:"); }
        n += snprintf(b + n, sizeof b - n, " image 5 objects %llu (GETs through the channel %llu, jobs left "
                      "lifted %llu);", s_l5_objects, s_l5_slow, s_l5_lifted);
    }
    s_l5_objects = s_l5_slow = s_l5_lifted = 0;
    out(b);
    {   /* hw62: image 5's loop in parts (spurs_parallel_for) */
        extern void spurs_parallel_for_counts(unsigned long long out[4]);
        unsigned long long c[4];
        spurs_parallel_for_counts(c);
        snprintf(b, sizeof b, "[spuprof] image 5's object loop in parts (hw62): %llu jobs, %llu objects; %llu parts "
                 "shared out in %llu calls, %llu of them taken by other workers, %llu calls refused (another's parts "
                 "out); %llu jobs run alone (none shared), %llu run again by their own runner", s_l5_par_jobs,
                 s_l5_par_objects, c[1], c[0], c[2], c[3], s_l5_par_alone, s_l5_par_redo);
        out(b);
        s_l5_par_jobs = s_l5_par_objects = s_l5_par_alone = s_l5_par_redo = 0;
    }
    {   /* hw65: the object loop's time, with the touch-ahead (as built) and without (the A/B's mode 2) */
        const double us = 49.875;
        snprintf(b, sizeof b, "[spuprof] image 5's object loop timed (hw65), these 10 s: with the touch-ahead %llu jobs, "
                 "%.1f objects a job, %.1f us a job (the touch %.1f us of it), %.2f us an object; without it %llu jobs, "
                 "%.1f objects a job, %.1f us a job, %.2f us an object", s_l5_tm_jobs[0],
                 s_l5_tm_jobs[0] ? (double)s_l5_tm_objs[0] / s_l5_tm_jobs[0] : 0.0,
                 s_l5_tm_jobs[0] ? s_l5_tk_loop[0] / us / s_l5_tm_jobs[0] : 0.0,
                 s_l5_tm_jobs[0] ? s_l5_tk_touch / us / s_l5_tm_jobs[0] : 0.0,
                 s_l5_tm_objs[0] ? s_l5_tk_loop[0] / us / s_l5_tm_objs[0] : 0.0, s_l5_tm_jobs[1],
                 s_l5_tm_jobs[1] ? (double)s_l5_tm_objs[1] / s_l5_tm_jobs[1] : 0.0,
                 s_l5_tm_jobs[1] ? s_l5_tk_loop[1] / us / s_l5_tm_jobs[1] : 0.0,
                 s_l5_tm_objs[1] ? s_l5_tk_loop[1] / us / s_l5_tm_objs[1] : 0.0);
        out(b);
        s_l5_tk_touch = 0;
        s_l5_tk_loop[0] = s_l5_tk_loop[1] = s_l5_tm_jobs[0] = s_l5_tm_jobs[1] = s_l5_tm_objs[0] = s_l5_tm_objs[1] = 0;
    }
    {   /* hw64: the sampled verify (F360_L5_VERIFY, 1 job in 64): each way against the lifted loop, since the start */
        snprintf(b, sizeof b, "[spuprof] image 5's object loop checked against the lifted loop (hw64, 1 job in "
                 "F360_L5_VERIFY), since the start: in parts %llu jobs, %llu differ; one at a time %llu jobs, %llu differ",
                 s_l5_vf_n[0], s_l5_vf_bad[0], s_l5_vf_n[1], s_l5_vf_bad[1]);
        out(b);
    }
}

#define NF_RET(ctx) SPU_RET_V((ctx), spu_pref_ld(&(ctx)->gpr[0]))

/* ---- image 4 (kfjob_00541900) ---------------------------------------------------------------------------------- */
#define J4(a) kfjob_00541900_spu_func_##a
void J4(00003D38_lifted)(spu_context* ctx);
void J4(00003FD8_lifted)(spu_context* ctx);
void J4(00003558_lifted)(spu_context* ctx);
void J4(00003518_lifted)(spu_context* ctx);
void J4(00000920_lifted)(spu_context* ctx);
void J4(00000900_lifted)(spu_context* ctx);
void J4(00000798_lifted)(spu_context* ctx);

/* 0x3D38 (out r3, mat r4, vec r5): out = (mat[0] * v.x + mat[2] * v.z) + (mat[1] * v.y + mat[3] * v.w), each
 * component splatted by shufb with the masks the code builds (00010203, 04050607, 08090A0B, 0C0D0E0F) */
static inline u128 img4_vecmat(spu_context* ctx, uint32_t mat, uint32_t vec)
{
    const u128 v = spu_ls_read128(ctx, vec);
    const u128 mx = spu_ila(0x10203);
    const u128 my = spu_iohl(spu_ilhu(0x405), 0x607);
    const u128 mz = spu_iohl(spu_ilhu(0x809), 0xA0B);
    const u128 mw = spu_iohl(spu_ilhu(0xC0D), 0xE0F);
    u128 a = spu_fm(spu_ls_read128(ctx, mat), spu_shufb(v, v, mx));
    u128 b = spu_fm(spu_ls_read128(ctx, mat + 16u), spu_shufb(v, v, my));
    a = spu_fma(spu_ls_read128(ctx, mat + 32u), spu_shufb(v, v, mz), a);
    b = spu_fma(spu_ls_read128(ctx, mat + 48u), spu_shufb(v, v, mw), b);
    return spu_fa(a, b);
}

void J4(00003D38)(spu_context* ctx)
{
    const int m = nf_m(NF_VECMAT);
    s_nf_calls[NF_VECMAT]++;
    if (m == 0) { J4(00003D38_lifted)(ctx); return; }
    SPU_PC_HINT(ctx, 0x33D38);
    const uint32_t out = spu_pref_ld(&ctx->gpr[3]), mat = spu_pref_ld(&ctx->gpr[4]), vec = spu_pref_ld(&ctx->gpr[5]);
    const u128 r = img4_vecmat(ctx, mat, vec);
    if (m == 2) {
        J4(00003D38_lifted)(ctx);
        const u128 l = spu_ls_read128(ctx, out);
        nf_checked(NF_VECMAT);
        if (memcmp(&l, &r, 16)) nf_differ(NF_VECMAT, out, &l, &r, 1);
        return;
    }
    spu_ls_write128(ctx, out, r);
    NF_RET(ctx);
}

/* 0x3FD8 (out r3, a r4, b r5): out[i] = b[i] x a (0x3D38) for i = 0..3, all four made before any is stored (the code
 * builds them on its stack and copies them out with 0x3558) */
void J4(00003FD8)(spu_context* ctx)
{
    const int m = nf_m(NF_MATMUL);
    s_nf_calls[NF_MATMUL]++;
    if (m == 0) { J4(00003FD8_lifted)(ctx); return; }
    SPU_PC_HINT(ctx, 0x33FD8);
    const uint32_t out = spu_pref_ld(&ctx->gpr[3]), a = spu_pref_ld(&ctx->gpr[4]), b = spu_pref_ld(&ctx->gpr[5]);
    u128 r[4];
    for (uint32_t i = 0; i < 4u; i++) r[i] = img4_vecmat(ctx, a, b + 16u * i);
    if (m == 2) {
        J4(00003FD8_lifted)(ctx);
        u128 l[4];
        for (uint32_t i = 0; i < 4u; i++) l[i] = spu_ls_read128(ctx, out + 16u * i);
        nf_checked(NF_MATMUL);
        if (memcmp(l, r, sizeof r)) nf_differ(NF_MATMUL, out, l, r, 4);
        return;
    }
    for (uint32_t i = 0; i < 4u; i++) spu_ls_write128(ctx, out + 16u * i, r[i]);
    NF_RET(ctx);
}

/* 0x3558 (dst r3, src r4): four quadwords, each read and then written in turn (0x3518 each) */
void J4(00003558)(spu_context* ctx)
{
    const int m = nf_m(NF_MATCOPY);
    s_nf_calls[NF_MATCOPY]++;
    if (m == 0) { J4(00003558_lifted)(ctx); return; }
    SPU_PC_HINT(ctx, 0x33558);
    const uint32_t dst = spu_pref_ld(&ctx->gpr[3]), src = spu_pref_ld(&ctx->gpr[4]);
    if (m == 2) {
        const int apart = ((dst - src + 63u) & SPU_LS_MASK) > 126u;   /* overlapping copies: not checked */
        u128 r[4];
        for (uint32_t i = 0; i < 4u; i++) r[i] = spu_ls_read128(ctx, src + 16u * i);
        J4(00003558_lifted)(ctx);
        if (apart) {
            u128 l[4];
            for (uint32_t i = 0; i < 4u; i++) l[i] = spu_ls_read128(ctx, dst + 16u * i);
            nf_checked(NF_MATCOPY);
            if (memcmp(l, r, sizeof r)) nf_differ(NF_MATCOPY, dst, l, r, 4);
        }
        return;
    }
    for (uint32_t i = 0; i < 4u; i++) spu_ls_write128(ctx, dst + 16u * i, spu_ls_read128(ctx, src + 16u * i));
    NF_RET(ctx);
}

/* 0x3518 (dst r3, src r4): one quadword */
void J4(00003518)(spu_context* ctx)
{
    const int m = nf_m(NF_VECCOPY);
    s_nf_calls[NF_VECCOPY]++;
    if (m == 0) { J4(00003518_lifted)(ctx); return; }
    SPU_PC_HINT(ctx, 0x33518);
    const uint32_t dst = spu_pref_ld(&ctx->gpr[3]), src = spu_pref_ld(&ctx->gpr[4]);
    const u128 r = spu_ls_read128(ctx, src);
    if (m == 2) {
        J4(00003518_lifted)(ctx);
        const u128 l = spu_ls_read128(ctx, dst);
        nf_checked(NF_VECCOPY);
        if (memcmp(&l, &r, 16)) nf_differ(NF_VECCOPY, dst, &l, &r, 1);
        return;
    }
    spu_ls_write128(ctx, dst, r);
    NF_RET(ctx);
}

/* 0x0920 (p r3): the empty 0x0900 on p, then the word at p + 12 (w) = 1.0f, put in by cwd/shufb as the code does */
void J4(00000920)(spu_context* ctx)
{
    const int m = nf_m(NF_POINT);
    s_nf_calls[NF_POINT]++;
    if (m == 0) { J4(00000920_lifted)(ctx); return; }
    SPU_PC_HINT(ctx, 0x30920);
    const uint32_t p = spu_pref_ld(&ctx->gpr[3]);
    const u128 r = spu_shufb(spu_ilhu(0x3F80), spu_ls_read128(ctx, p + 12u), spu_cwd(ctx->gpr[3], 12));
    if (m == 2) {
        J4(00000920_lifted)(ctx);
        const u128 l = spu_ls_read128(ctx, p + 12u);
        nf_checked(NF_POINT);
        if (memcmp(&l, &r, 16)) nf_differ(NF_POINT, p, &l, &r, 1);
        return;
    }
    spu_ls_write128(ctx, p + 12u, r);
    NF_RET(ctx);
}

/* 0x0900, 0x0798 (p r3): store the argument in their own frame and return: nothing a caller can see */
void J4(00000900)(spu_context* ctx)
{
    const int m = nf_m(NF_NOP900);
    s_nf_calls[NF_NOP900]++;
    if (m != 1) { J4(00000900_lifted)(ctx); return; }
    NF_RET(ctx);
}
void J4(00000798)(spu_context* ctx)
{
    const int m = nf_m(NF_NOP798);
    s_nf_calls[NF_NOP798]++;
    if (m != 1) { J4(00000798_lifted)(ctx); return; }
    NF_RET(ctx);
}

/* ---- image 4, the main loop's scalar helpers (value in r3) ------------------------------------------------------- */
void J4(00001730_lifted)(spu_context* ctx);
void J4(00001CA8_lifted)(spu_context* ctx);
void J4(00001D28_lifted)(spu_context* ctx);
void J4(00001BB0_lifted)(spu_context* ctx);
void J4(00001C20_lifted)(spu_context* ctx);
void J4(00003A80_lifted)(spu_context* ctx);
void J4(00001D80_lifted)(spu_context* ctx);
void J4(00001DF0_lifted)(spu_context* ctx);
void J4(00000FD0_lifted)(spu_context* ctx);
void J4(00000F90_lifted)(spu_context* ctx);

/* 0x1730 (a r3, b r4 by value): s = rot4(a) * rot4(b) + a * b, then rot8(s) + s: the dot of all four in word 0 */
static inline u128 img4_dot4(u128 a, u128 b)
{
    const u128 s = spu_fma(spu_rotqby(a, spu_il(4)), spu_rotqby(b, spu_il(4)), spu_fm(a, b));
    return spu_fa(spu_rotqby(s, spu_il(8)), s);
}
/* 0x4BB0 (x r3), the library's square root, as it is (optimised code, called by 0x1C20) */
static inline u128 img4_sqrt(u128 x)
{
    const u128 e = spu_fi(x, spu_frsqest(x));
    const u128 r2 = spu_fm(e, x);
    const u128 r4 = spu_fnms(e, r2, spu_ori(spu_ilhu(0x3F80), 1));
    return spu_fma(r4, spu_fm(r2, spu_ilhu(0x3F00)), r2);
}

/* one value-returning native: run it, or the lifted one (mode 0), or both and compare r3 (mode 2). All of these
 * return a scalar, and only its preferred word is compared: the -O0 code builds some on its stack (0x0F90 stores
 * its argument with cwd/shufb, so the other words are whatever the frame held) and callers read only that word. */
#define NF_VALUE(F, addr, lifted, expr)                                                         \
    do {                                                                                        \
        const int m_ = nf_m(F);                                                           \
        s_nf_calls[F]++;                                                                        \
        if (m_ == 0) { lifted(ctx); return; }                                                   \
        SPU_PC_HINT(ctx, 0x30000u | (addr));                                                    \
        const u128 r_ = (expr);                                                                 \
        if (m_ == 2) {                                                                          \
            lifted(ctx);                                                                        \
            const u128 l_ = ctx->gpr[3];                                                        \
            nf_checked(F);                                                                      \
            if (spu_pref_ld(&l_) != spu_pref_ld(&r_)) nf_differ(F, (addr), &l_, &r_, 1);         \
            return;                                                                             \
        }                                                                                       \
        ctx->gpr[3] = r_;                                                                       \
        NF_RET(ctx);                                                                            \
    } while (0)

void J4(00001730)(spu_context* ctx) { NF_VALUE(NF_DOT4, 0x1730, J4(00001730_lifted), img4_dot4(ctx->gpr[3], ctx->gpr[4])); }
/* 0x1CA8 (a r3, b r4 pointers): dot4(*a, *b), then element 0 by rotqby 0 (the same quadword) */
void J4(00001CA8)(spu_context* ctx)
{
    NF_VALUE(NF_DOTP, 0x1CA8, J4(00001CA8_lifted),
             img4_dot4(spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[3])), spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[4]))));
}
/* 0x1D28 (a r3, b r4): 0x1CA8 */
void J4(00001D28)(spu_context* ctx)
{
    NF_VALUE(NF_DOTP2, 0x1D28, J4(00001D28_lifted),
             img4_dot4(spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[3])), spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[4]))));
}
/* 0x1BB0 (a r3): dot4(*a, *a) */
void J4(00001BB0)(spu_context* ctx)
{
    NF_VALUE(NF_LENSQ, 0x1BB0, J4(00001BB0_lifted),
             img4_dot4(spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[3])), spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[3]))));
}
/* 0x1C20 (a r3): 0x4BB0(0x1BB0(a)) */
void J4(00001C20)(spu_context* ctx)
{
    NF_VALUE(NF_LEN, 0x1C20, J4(00001C20_lifted),
             img4_sqrt(img4_dot4(spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[3])),
                                 spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[3])))));
}
/* 0x0F90 (x r3): 0x4B70, the sign bit cleared in every word */
void J4(00000F90)(spu_context* ctx)
{
    NF_VALUE(NF_FABS, 0x0F90, J4(00000F90_lifted), spu_andc(ctx->gpr[3], spu_ilhu(0x8000)));
}
/* 0x0FD0 (a r3, b r4 pointers to floats): |*a - *b| > the constant at LS 0x5460 ? 0 : 1, as the code makes it
 * (each float brought to word 0 by rotqby with its address; fcgt, nor, 0 - x, & 255) */
static inline u128 img4_feq(spu_context* ctx)
{
    const u128 a = spu_rotqby(spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[3])), ctx->gpr[3]);
    const u128 b = spu_rotqby(spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[4])), ctx->gpr[4]);
    const u128 d = spu_andc(spu_fs(a, b), spu_ilhu(0x8000));
    const u128 gt = spu_fcgt(d, spu_ls_read128(ctx, 0x5460u));
    return spu_andi(spu_sfi(spu_nor(gt, gt), 0), 255);
}
void J4(00000FD0)(spu_context* ctx) { NF_VALUE(NF_FEQ, 0x0FD0, J4(00000FD0_lifted), img4_feq(ctx)); }

/* 0x3A80, 0x1D80 (out r3, a r4, b r5): *out = *a - *b, also left in r3; 0x1DF0 (the same arguments) calls 0x1D80 */
#define NF_SUB(F, addr, lifted)                                                                 \
    do {                                                                                        \
        const int m_ = nf_m(F);                                                           \
        s_nf_calls[F]++;                                                                        \
        if (m_ == 0) { lifted(ctx); return; }                                                   \
        SPU_PC_HINT(ctx, 0x30000u | (addr));                                                    \
        const uint32_t out_ = spu_pref_ld(&ctx->gpr[3]);                                        \
        const u128 r_ = spu_fs(spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[4])),                  \
                               spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[5])));                 \
        if (m_ == 2) {                                                                          \
            lifted(ctx);                                                                        \
            const u128 l_ = spu_ls_read128(ctx, out_), g_ = ctx->gpr[3];                        \
            nf_checked(F);                                                                      \
            if (memcmp(&l_, &r_, 16)) nf_differ(F, out_, &l_, &r_, 1);                          \
            else if (memcmp(&g_, &r_, 16)) nf_differ(F, out_, &g_, &r_, 1);                     \
            return;                                                                             \
        }                                                                                       \
        spu_ls_write128(ctx, out_, r_);                                                         \
        ctx->gpr[3] = r_;                                                                       \
        NF_RET(ctx);                                                                            \
    } while (0)
void J4(00003A80)(spu_context* ctx) { NF_SUB(NF_SUB, 0x3A80, J4(00003A80_lifted)); }
void J4(00001D80)(spu_context* ctx) { NF_SUB(NF_SUB2, 0x1D80, J4(00001D80_lifted)); }
void J4(00001DF0)(spu_context* ctx) { NF_SUB(NF_SUB3, 0x1DF0, J4(00001DF0_lifted)); }

/* 0x0DA8 (m r3): 0x0920 on each of the four rows (w = 1.0f at m + 16k + 12); 0x0E10 (m r3) calls 0x0DA8 */
void J4(00000DA8_lifted)(spu_context* ctx);
void J4(00000E10_lifted)(spu_context* ctx);
static void img4_rows_w1(spu_context* ctx, int f, uint32_t addr, void (*lifted)(spu_context*))
{
    const int m = nf_m(f);
    s_nf_calls[f]++;
    if (m == 0) { lifted(ctx); return; }
    SPU_PC_HINT(ctx, 0x30000u | addr);
    const uint32_t p = spu_pref_ld(&ctx->gpr[3]);
    const u128 mask = spu_cwd(ctx->gpr[3], 12), one = spu_ilhu(0x3F80);
    u128 r[4];
    for (uint32_t k = 0; k < 4u; k++) r[k] = spu_shufb(one, spu_ls_read128(ctx, p + 16u * k + 12u), mask);
    if (m == 2) {
        lifted(ctx);
        u128 l[4];
        for (uint32_t k = 0; k < 4u; k++) l[k] = spu_ls_read128(ctx, p + 16u * k + 12u);
        nf_checked(f);
        if (memcmp(l, r, sizeof r)) nf_differ(f, p, l, r, 4);
        return;
    }
    for (uint32_t k = 0; k < 4u; k++) spu_ls_write128(ctx, p + 16u * k + 12u, r[k]);
    NF_RET(ctx);
}
void J4(00000DA8)(spu_context* ctx) { img4_rows_w1(ctx, NF_ROWS, 0x0DA8, J4(00000DA8_lifted)); }
void J4(00000E10)(spu_context* ctx) { img4_rows_w1(ctx, NF_ROWS2, 0x0E10, J4(00000E10_lifted)); }

/* ---- image 4, the vector constructors (hw55's 20% "0x0900" and 3.6% "0x0790" samples are their bodies after the
 * empty calls). Each word goes in by a load, cwd/shufb with the argument's preferred word, and a store, in the
 * code's order; for a 16-byte-aligned p (all of them so far) that is one quadword built in a register. */
void J4(000007B8_lifted)(spu_context* ctx);
void J4(00000810_lifted)(spu_context* ctx);
void J4(00000978_lifted)(spu_context* ctx);
/* the words of vals[] (their preferred words) into p + 4 * idx[], in order */
static void img4_ctor(spu_context* ctx, int f, uint32_t addr, void (*lifted)(spu_context*),
                      const u128* vals, const uint32_t* idx, unsigned n)
{
    const int m = nf_m(f);
    s_nf_calls[f]++;
    if (m == 0) { lifted(ctx); return; }
    SPU_PC_HINT(ctx, 0x30000u | addr);
    const u128 pr = ctx->gpr[3];
    const uint32_t p = spu_pref_ld(&ctx->gpr[3]);
    if (p & 15u) {   /* not seen yet: the code's own word-by-word stores */
        s_nf_unaligned++;
        if (m == 2) { lifted(ctx); return; }
        for (unsigned k = 0; k < n; k++)
            spu_ls_write128(ctx, p + idx[k], spu_shufb(vals[k], spu_ls_read128(ctx, p + idx[k]), spu_cwd(pr, (int32_t)idx[k])));
        NF_RET(ctx);
        return;
    }
    u128 q = spu_ls_read128(ctx, p);
    for (unsigned k = 0; k < n; k++) q = spu_shufb(vals[k], q, spu_cwd(pr, (int32_t)idx[k]));
    if (m == 2) {
        lifted(ctx);
        const u128 l = spu_ls_read128(ctx, p);
        nf_checked(f);
        if (memcmp(&l, &q, 16)) nf_differ(f, p, &l, &q, 1);
        return;
    }
    spu_ls_write128(ctx, p, q);
    NF_RET(ctx);
}
/* 0x07B8 (p): 0x0798, then w = 0 */
void J4(000007B8)(spu_context* ctx)
{
    const u128 v[1] = { spu_il(0) };
    static const uint32_t i[1] = { 12 };
    img4_ctor(ctx, NF_CTOR0, 0x07B8, J4(000007B8_lifted), v, i, 1);
}
/* 0x0810 (p, x, y, z): 0x0798, then w = 0, x, y, z */
void J4(00000810)(spu_context* ctx)
{
    const u128 v[4] = { spu_il(0), ctx->gpr[4], ctx->gpr[5], ctx->gpr[6] };
    static const uint32_t i[4] = { 12, 0, 4, 8 };
    img4_ctor(ctx, NF_CTOR3, 0x0810, J4(00000810_lifted), v, i, 4);
}
/* 0x0978 (p, x, y, z, w): 0x0900, then x, y, z, w */
void J4(00000978)(spu_context* ctx)
{
    const u128 v[4] = { ctx->gpr[4], ctx->gpr[5], ctx->gpr[6], ctx->gpr[7] };
    static const uint32_t i[4] = { 0, 4, 8, 12 };
    img4_ctor(ctx, NF_CTOR4, 0x0978, J4(00000978_lifted), v, i, 4);
}

/* ---- whole functions (hw57) ----------------------------------------------------------------------------------------
 * A native whole function calls lifted ones for its rare parts (set-up, DMA, the per-hit helpers) exactly as lifted code
 * does (nf_call), and does its loops itself. Its verify mode (F360_NATIVE_JOBS=2) runs the native function on a copy of
 * the registers and local store, then the lifted one on the original state (whose results stay), and compares every
 * quadword of local store but the frames below the entry stack pointer (scratch to the caller), the link, stack pointer
 * and callee-saved registers (r80-r127), and the return pc. Both runs make the lifted callees' DMA: on the PC only. */
static inline void nf_call(spu_context* ctx, void (*fn)(spu_context*), uint32_t ret)
{
    ctx->gpr[0] = spu_link(ret);
    const int32_t si = (int32_t)ctx->image_id;
    ctx->host_depth++;
    fn(ctx);
    spu_drain_call(ctx, ret);
    ctx->host_depth--;
    spu_img_restore(ctx, si);
}
/* a quadword whose preferred word is x (the others as iohl/ilhu leave them) */
static inline u128 nf_u32q(uint32_t x) { return spu_iohl(spu_ilhu((uint16_t)(x >> 16)), (uint16_t)(x & 0xFFFFu)); }

typedef struct { u128 gpr[128]; uint8_t ls[SPU_LS_SIZE]; } nf_state;
enum { NF_VW_SLOTS = 8, NF_VW_STACK = 0x4000 };
static struct { spu_context* volatile ctx; nf_state* s[2]; } s_vw[NF_VW_SLOTS];
static volatile int s_vw_lock;
static nf_state** nf_vw_states(spu_context* ctx)
{
    for (int i = 0; i < NF_VW_SLOTS; i++)
        if (__atomic_load_n(&s_vw[i].ctx, __ATOMIC_ACQUIRE) == ctx) return s_vw[i].s;
    while (__atomic_exchange_n(&s_vw_lock, 1, __ATOMIC_ACQUIRE)) { }
    nf_state** r = NULL;
    for (int i = 0; i < NF_VW_SLOTS && !r; i++)
        if (!s_vw[i].ctx) {
            s_vw[i].s[0] = (nf_state*)malloc(sizeof(nf_state));
            s_vw[i].s[1] = (nf_state*)malloc(sizeof(nf_state));
            if (s_vw[i].s[0] && s_vw[i].s[1]) { __atomic_store_n(&s_vw[i].ctx, ctx, __ATOMIC_RELEASE); r = s_vw[i].s; }
            else break;
        }
    __atomic_store_n(&s_vw_lock, 0, __ATOMIC_RELEASE);
    return r;
}
static void nf_save(const spu_context* ctx, nf_state* s)
{
    memcpy(s->gpr, ctx->gpr, sizeof s->gpr);
    memcpy(s->ls, ctx->ls, SPU_LS_SIZE);
}
static void nf_load(spu_context* ctx, const nf_state* s)
{
    memcpy(ctx->gpr, s->gpr, sizeof s->gpr);
    memcpy(ctx->ls, s->ls, SPU_LS_SIZE);
}
/* ret_at: 0 for a function entered by a call (its return pc in r0); for a native entered at a label inside a function
 * (image 5's 0x14D8 in 0x0D18), the frame offset of the word holding the enclosing function's return pc, so the drain
 * stops at the job's return rather than running on into the job kernel (hw59). */
static void nf_verify_whole_at(spu_context* ctx, int f, void (*native)(spu_context*), void (*lifted)(spu_context*),
                               uint32_t ret_at)
{
    nf_state** st = nf_vw_states(ctx);
    if (!st) { lifted(ctx); return; }
    const uint32_t sp0 = spu_pref_ld(&ctx->gpr[1]) & SPU_LS_MASK;
    uint32_t ret = spu_pref_ld(&ctx->gpr[0]);
    if (ret_at) ret = spu_ls_read32(ctx, (sp0 + ret_at) & SPU_LS_MASK & ~3u);
    nf_save(ctx, st[0]);
    native(ctx);
    spu_drain_call(ctx, ret);   /* a native block's transfer to lifted code, run to the return */
    const uint32_t pc_n = ctx->pc;
    nf_save(ctx, st[1]);
    nf_load(ctx, st[0]);
    lifted(ctx);
    spu_drain_call(ctx, ret);   /* a transfer the lifted one left to the trampoline runs to its return */
    nf_checked(f);
    const uint32_t lo = sp0 > NF_VW_STACK ? sp0 - NF_VW_STACK : 0;
    unsigned nq = 0;
    uint32_t first = 0;
    for (uint32_t a = 0; a < SPU_LS_SIZE; a += 16) {
        if (a >= lo && a < sp0) continue;
        if (memcmp(ctx->ls + a, st[1]->ls + a, 16)) { if (!nq) first = a; nq++; }
    }
    int rbad = -1;
    if (memcmp(&ctx->gpr[0], &st[1]->gpr[0], 16)) rbad = 0;
    else if (memcmp(&ctx->gpr[1], &st[1]->gpr[1], 16)) rbad = 1;
    else for (int r = 80; r < 128 && rbad < 0; r++) if (memcmp(&ctx->gpr[r], &st[1]->gpr[r], 16)) rbad = r;
    if (rbad < 0 && ((ctx->pc ^ pc_n) & SPU_LS_MASK)) rbad = 128;
    if (!nq && rbad < 0) return;
    s_nf_differ[f]++;
    if (s_nf_logged >= 12u) return;
    s_nf_logged++;
    if (nq) {
        const uint32_t* w = (const uint32_t*)(ctx->ls + first);
        const uint32_t* g = (const uint32_t*)(st[1]->ls + first);
        fprintf(stderr, "[native] %s differs: %u quadwords of local store (sp 0x%05X), first at 0x%05X: lifted %08X %08X "
                "%08X %08X, native %08X %08X %08X %08X\n", k_nf_name[f], nq, sp0, first, w[0], w[1], w[2], w[3],
                g[0], g[1], g[2], g[3]);
    }
    if (rbad >= 0)
        fprintf(stderr, "[native] %s differs: %s %d (lifted pc 0x%05X, native 0x%05X)\n", k_nf_name[f],
                rbad == 128 ? "the return pc" : "register", rbad, ctx->pc, pc_n);
}
static void nf_verify_whole(spu_context* ctx, int f, void (*native)(spu_context*), void (*lifted)(spu_context*))
{
    nf_verify_whole_at(ctx, f, native, lifted, 0);
}

/* ---- image 4's main function (0x40A0; its body 0x40B0, 0x4434-0x4B5C) ----------------------------------------------
 * For each triangle of the job's vertex buffer: its three vertices through M (the frame's matrix, 0x0E10 then 0x3FD8 of
 * two of the job's matrices); 2D edge functions e0 = t0.x t1.y - t1.x t0.y, e1, e2 (t1-t2, t2-t0); a triangle with any
 * of them > 0 is passed over. Then its normal N (0x1390 of t0 - t2, t1 - t2), passed over when |N.z| is within the
 * constant at LS 0x5460 of 0 (0x0FD0); the depth d = dot(N, t0) / N.z (the code's frest/fi/Newton division), passed
 * over below 0 or above L (the length of 0x1DF0's difference of two job vectors, 0x1C68). A hit fills one of 16 96-byte
 * records in a ring at io[0]'s buffer: the point (0, 0, d, 1) through one matrix, the normal through another and
 * 0x18C0's result of it, the three vertices through a third, then d / L, d, the triangle's index and a 1 byte. The
 * ring index skips the nearest hit's record. At the end up to 16 records go out by 0x3AF0 (a DMA put).
 * The set-up (0x2B18 reads the job's buffers into io[7]; 0x1C68, 0x35F0, 0x2570, 0x3670) and the per-hit 0x1390 and
 * 0x18C0 stay lifted, called as the code calls them; everything per triangle is here. Values the lifted calls read go
 * to the frame where the code puts them; the rest stays in registers. */
void J4(000040A0_lifted)(spu_context* ctx);
void J4(00002B18)(spu_context* ctx);
void J4(00000E10)(spu_context* ctx);
void J4(00003FD8)(spu_context* ctx);
void J4(00000920)(spu_context* ctx);
void J4(00001DF0)(spu_context* ctx);
void J4(00001C68)(spu_context* ctx);
void J4(000035F0)(spu_context* ctx);
void J4(00002570)(spu_context* ctx);
void J4(00003670)(spu_context* ctx);
void J4(00001390)(spu_context* ctx);
void J4(000018C0)(spu_context* ctx);
void J4(00003AF0)(spu_context* ctx);

/* 0x3D38's arithmetic on a vector already in a register */
static inline u128 img4_vecmat_v(spu_context* ctx, uint32_t mat, u128 v)
{
    const u128 mx = spu_ila(0x10203);
    const u128 my = spu_iohl(spu_ilhu(0x405), 0x607);
    const u128 mz = spu_iohl(spu_ilhu(0x809), 0xA0B);
    const u128 mw = spu_iohl(spu_ilhu(0xC0D), 0xE0F);
    u128 a = spu_fm(spu_ls_read128(ctx, mat), spu_shufb(v, v, mx));
    u128 b = spu_fm(spu_ls_read128(ctx, mat + 16u), spu_shufb(v, v, my));
    a = spu_fma(spu_ls_read128(ctx, mat + 32u), spu_shufb(v, v, mz), a);
    b = spu_fma(spu_ls_read128(ctx, mat + 48u), spu_shufb(v, v, mw), b);
    return spu_fa(a, b);
}
/* the same with the matrix's rows in registers */
typedef struct { u128 r[4], mx, my, mz, mw; } img4_mat;
static inline u128 img4_vecmat_m(const img4_mat* m, u128 v)
{
    u128 a = spu_fm(m->r[0], spu_shufb(v, v, m->mx));
    u128 b = spu_fm(m->r[1], spu_shufb(v, v, m->my));
    a = spu_fma(m->r[2], spu_shufb(v, v, m->mz), a);
    b = spu_fma(m->r[3], spu_shufb(v, v, m->mw), b);
    return spu_fa(a, b);
}
/* the code's division x / y (frest, fi, one Newton step), in word 0 */
static inline u128 img4_div(u128 x, u128 y)
{
    const u128 e = spu_fi(y, spu_frest(y));
    const u128 q = spu_fm(x, e);
    return spu_fma(spu_fnms(q, y, x), e, q);
}
/* the frame-slot store the -O0 code makes: v's preferred word into word 0 of the quadword at sp + off */
#define I4_FS0(off, v) spu_ls_write128(ctx, sp + (off), spu_shufb((v), spu_ls_read128(ctx, sp + (off)), spu_cwd(R1, 0)))
#define I4_FL(off) spu_ls_read128(ctx, sp + (off))
static inline uint32_t i4_pref(u128 q) { return spu_pref_ld(&q); }
#define I4_P(q) i4_pref(q)

static void img4_main_native(spu_context* ctx)
{
    /* 0x40A0: the link and r126 saved, r126 the code's PIC base (0) */
    const uint32_t sp0 = spu_pref_ld(&ctx->gpr[1]);
    spu_ls_write128(ctx, sp0 + 0x10u, ctx->gpr[0]);
    spu_ls_write128(ctx, sp0 - 0x10u, ctx->gpr[126]);
    ctx->gpr[2] = spu_ila(0x40B0);
    ctx->gpr[126] = spu_sf(ctx->gpr[2], spu_link(0x40B0));
    /* 0x40B0: an 864-byte frame */
    spu_ls_write128(ctx, sp0 - 0x360u, ctx->gpr[1]);
    ctx->gpr[1] = spu_a(ctx->gpr[1], spu_il(-864));
    const u128 R1 = ctx->gpr[1];
    const uint32_t sp = spu_pref_ld(&ctx->gpr[1]);
    SPU_PC_HINT(ctx, 0x340B0);
    I4_FS0(0x310, ctx->gpr[3]);
    I4_FS0(0x320, ctx->gpr[4]);
    for (uint32_t o = 0x2A0; o <= 0x300; o += 16) spu_ls_write128(ctx, sp + o, spu_il(0));   /* io[7] */
    I4_FS0(0x2A0, spu_il(1));
    I4_FS0(0x2C0, spu_il(3));
    I4_FS0(0x2D0, spu_il(3));
    I4_FS0(0x2E0, spu_il(3));
    I4_FS0(0x2F0, spu_il(5));
    I4_FS0(0x300, spu_il(5));
    ctx->gpr[3] = spu_a(spu_ai(R1, 32), spu_il(640));
    ctx->gpr[4] = spu_il(7);
    ctx->gpr[5] = I4_FL(0x320);
    ctx->gpr[6] = ctx->gpr[2] = I4_FL(0x310);
    nf_call(ctx, J4(00002B18), 0x41B8);   /* io[i]: word 1 a buffer, word 2 a count */
    I4_FS0(0x180, spu_rotqbyi(I4_FL(0x2A0), 4));                   /* the records' ring */
    I4_FS0(0x170, spu_rotqbyi(I4_FL(0x2B0), 4));                   /* the vertices */
    I4_FS0(0x160, spu_rotqbyi(I4_FL(0x2C0), 4));                   /* four matrices */
    I4_FS0(0x150, spu_ai(spu_rotqbyi(I4_FL(0x2C0), 4), 64));
    I4_FS0(0x140, spu_ai(spu_rotqbyi(I4_FL(0x2C0), 4), 128));
    I4_FS0(0x130, spu_ai(spu_rotqbyi(I4_FL(0x2C0), 4), 192));
    I4_FS0(0x120, spu_rotqbyi(I4_FL(0x2D0), 4));                   /* two vectors */
    I4_FS0(0x110, spu_ai(spu_rotqbyi(I4_FL(0x2D0), 4), 16));
    I4_FS0(0x100, spu_rotqbyi(I4_FL(0x2E0), 4));
    I4_FS0(0x0F0, spu_rotqbyi(I4_FL(0x2F0), 8));                   /* the first triangle's index */
    I4_FS0(0x0E0, spu_rotqbyi(I4_FL(0x300), 8));                   /* the vertex count */
    ctx->gpr[3] = ctx->gpr[2] = spu_a(spu_ai(R1, 32), spu_il(576));
    nf_call(ctx, J4(00000E10), 0x4300);                            /* M: rows' w = 1 */
    ctx->gpr[3] = spu_a(spu_ai(R1, 32), spu_il(576));
    ctx->gpr[4] = I4_FL(0x130);
    ctx->gpr[5] = ctx->gpr[2] = I4_FL(0x160);
    nf_call(ctx, J4(00003FD8), 0x4320);                            /* M = the two matrices' product */
    ctx->gpr[3] = ctx->gpr[2] = spu_ai(R1, 416);
    nf_call(ctx, J4(00000920), 0x432C);
    ctx->gpr[3] = spu_ai(R1, 416);
    ctx->gpr[4] = I4_FL(0x110);
    ctx->gpr[5] = ctx->gpr[2] = I4_FL(0x120);
    nf_call(ctx, J4(00001DF0), 0x4348);
    ctx->gpr[3] = ctx->gpr[2] = spu_ai(R1, 416);
    nf_call(ctx, J4(00001C68), 0x4354);                            /* L */
    ctx->gpr[4] = ctx->gpr[3];
    I4_FS0(0x0D0, ctx->gpr[3]);
    I4_FS0(0x0C0, spu_il(0));
    I4_FS0(0x0B0, spu_il(0));
    I4_FS0(0x0A0, I4_FL(0x0D0));
    I4_FS0(0x090, spu_il(0));
    ctx->gpr[6] = spu_il(528);
    ctx->gpr[3] = ctx->gpr[2] = spu_a(R1, ctx->gpr[6]);
    nf_call(ctx, J4(000035F0), 0x43CC);
    ctx->gpr[3] = spu_a(R1, spu_il(528));
    ctx->gpr[4] = I4_FL(0x100);
    ctx->gpr[5] = ctx->gpr[2] = I4_FL(0x130);
    nf_call(ctx, J4(00002570), 0x43EC);
    ctx->gpr[3] = spu_a(R1, spu_il(528));
    ctx->gpr[4] = I4_FL(0x120);
    ctx->gpr[5] = ctx->gpr[2] = I4_FL(0x110);
    nf_call(ctx, J4(00003670), 0x440C);
    SPU_PC_HINT(ctx, 0x340B0);
    uint32_t hits = 0;
    {   const u128 z = spu_xsbh(spu_ceqbi(ctx->gpr[3], 0));
        ctx->gpr[2] = z;
        if ((uint16_t)I4_P(z) != 0) goto done; }

    {   /* the triangles */
        img4_mat m;
        m.mx = spu_ila(0x10203);
        m.my = spu_iohl(spu_ilhu(0x405), 0x607);
        m.mz = spu_iohl(spu_ilhu(0x809), 0xA0B);
        m.mw = spu_iohl(spu_ilhu(0xC0D), 0xE0F);
        for (uint32_t k = 0; k < 4u; k++) m.r[k] = spu_ls_read128(ctx, sp + 0x260u + 16u * k);
        uint32_t vp = I4_P(I4_FL(0x170)), i = 0;
        const uint32_t lim = I4_P(I4_FL(0x0E0)), first_idx = I4_P(I4_FL(0x0F0)), ring = I4_P(I4_FL(0x180));
        const uint32_t m150 = I4_P(I4_FL(0x150)), m140 = I4_P(I4_FL(0x140)), m130 = I4_P(I4_FL(0x130));
        const u128 Lq = I4_FL(0x0D0), zero = spu_il(0), one = spu_ilhu(0x3F80);
        const u128 eps = spu_ls_read128(ctx, 0x5460u), sign = spu_ilhu(0x8000);
        u128 best = Lq;
        uint32_t slot = 0, best_slot = 0;
        for (; lim > i; vp += 48u, i += 3u) {
            const u128 t0 = img4_vecmat_m(&m, spu_ls_read128(ctx, vp));
            const u128 t1 = img4_vecmat_m(&m, spu_ls_read128(ctx, vp + 16u));
            const u128 t2 = img4_vecmat_m(&m, spu_ls_read128(ctx, vp + 32u));
            const u128 e0 = spu_fs(spu_fm(t0, spu_rotqbyi(t1, 4)), spu_fm(t1, spu_rotqbyi(t0, 4)));
            if (I4_P(spu_fcgt(e0, zero))) continue;
            const u128 e1 = spu_fs(spu_fm(t1, spu_rotqbyi(t2, 4)), spu_fm(t2, spu_rotqbyi(t1, 4)));
            if (I4_P(spu_fcgt(e1, zero))) continue;
            const u128 e2 = spu_fs(spu_fm(t2, spu_rotqbyi(t0, 4)), spu_fm(t0, spu_rotqbyi(t2, 4)));
            if (I4_P(spu_fcgt(e2, zero))) continue;
            /* 0x4628: N's w = 1 (0x0920), the edges t0 - t2 and t1 - t2 (0x3A80) where 0x1390 reads them */
            spu_ls_write128(ctx, sp + 0x1DCu,
                            spu_shufb(one, spu_ls_read128(ctx, sp + 0x1DCu), spu_cwd(spu_ai(R1, 464), 12)));
            spu_ls_write128(ctx, sp + 0x1B0u, spu_fs(t0, t2));
            spu_ls_write128(ctx, sp + 0x1C0u, spu_fs(t1, t2));
            ctx->gpr[3] = ctx->gpr[2] = spu_ai(R1, 464);
            ctx->gpr[4] = spu_ai(R1, 432);
            ctx->gpr[5] = spu_ai(R1, 448);
            nf_call(ctx, J4(00001390), 0x46B4);                     /* N */
            SPU_PC_HINT(ctx, 0x34628);
            const u128 N = spu_ls_read128(ctx, sp + 0x1D0u);
            {   /* 0x0FD0 (&N.z, &0): |N.z - 0| > eps ? 0 : 1 */
                const u128 pz = spu_ai(spu_ai(R1, 464), 8);
                const u128 a = spu_rotqby(spu_ls_read128(ctx, I4_P(pz)), pz);
                const u128 d = spu_andc(spu_fs(a, zero), sign);
                const u128 gt = spu_fcgt(d, eps);
                if (I4_P(spu_andi(spu_sfi(spu_nor(gt, gt), 0), 255)) & 0xFFu) continue;
            }
            const u128 dq = img4_div(img4_dot4(N, t0), spu_rotqbyi(N, 8));
            if (I4_P(spu_fcgt(zero, dq))) continue;
            if (I4_P(spu_fcgt(dq, Lq))) continue;
            /* 0x4760: a hit, into the ring's record `slot` */
            SPU_PC_HINT(ctx, 0x34760);
            const uint32_t out = (slot + slot + slot) * 32u + ring;
            const u128 outq = nf_u32q(out);
            u128 pt = spu_shufb(zero, zero, spu_cwd(R1, 0));     /* the frame slot 0x1E0, as the code fills it */
            pt = spu_shufb(zero, pt, spu_cwd(R1, 4));
            pt = spu_shufb(dq, pt, spu_cwd(R1, 8));
            pt = spu_shufb(one, pt, spu_cwd(R1, 12));                                   /* (0, 0, d, 1) */
            spu_ls_write128(ctx, out, img4_vecmat_v(ctx, m150, pt));
            const u128 n4 = spu_shufb(zero, N, spu_cwd(R1, 12));                        /* (N.x, N.y, N.z, 0) */
            spu_ls_write128(ctx, sp + 0x200u, spu_shufb(zero, img4_vecmat_v(ctx, m140, n4), spu_cwd(R1, 12)));
            ctx->gpr[3] = ctx->gpr[2] = spu_ai(outq, 16);
            ctx->gpr[5] = spu_il(512);
            ctx->gpr[4] = spu_a(R1, ctx->gpr[5]);
            nf_call(ctx, J4(000018C0), 0x48D0);                     /* record + 16 */
            SPU_PC_HINT(ctx, 0x34760);
            spu_ls_write128(ctx, out + 32u, img4_vecmat_v(ctx, m130, spu_ls_read128(ctx, vp)));
            spu_ls_write128(ctx, out + 48u, img4_vecmat_v(ctx, m130, spu_ls_read128(ctx, vp + 16u)));
            spu_ls_write128(ctx, out + 64u, img4_vecmat_v(ctx, m130, spu_ls_read128(ctx, vp + 32u)));
            spu_ls_write128(ctx, out + 80u, spu_shufb(img4_div(dq, Lq), spu_ls_read128(ctx, out + 80u), spu_cwd(outq, 0)));
            spu_ls_write128(ctx, out + 84u, spu_shufb(dq, spu_ls_read128(ctx, out + 84u), spu_cwd(outq, 4)));
            spu_ls_write128(ctx, out + 88u, spu_shufb(nf_u32q(first_idx + i), spu_ls_read128(ctx, out + 88u), spu_cwd(outq, 8)));
            spu_ls_write128(ctx, out + 92u, spu_shufb(spu_il(1), spu_ls_read128(ctx, out + 92u), spu_cbd(outq, 12)));
            if (I4_P(spu_fcgt(best, dq))) { best = dq; best_slot = slot; }
            slot = (slot + 1u) & 15u;
            if (slot == best_slot) slot = (slot + 1u) & 15u;
            hits++;
        }
        I4_FS0(0x090, nf_u32q(hits));
        s_m4_tris += i / 3u;
        s_m4_hits += hits;
    }

done:
    /* 0x4AD4: up to 16 records out (0x3AF0: the ring, io[0]'s word 3 as a 64-bit address, the size, the tag) */
    SPU_PC_HINT(ctx, 0x34AD4);
    if (hits) {
        const u128 c = I4_FL(0x090);
        const u128 n = spu_selb(c, spu_il(16), spu_clgti(c, 16));
        I4_FS0(0x020, n);
        const u128 s20 = I4_FL(0x020);
        const u128 size = spu_shli(spu_a(spu_a(s20, s20), s20), 5);
        const u128 ea = spu_rotqmbyi(spu_rotqbyi(I4_FL(0x2A0), 12), -4);
        const u128 a36 = spu_a(I4_FL(0x310), spu_il(36));
        ctx->gpr[6] = spu_rotqby(spu_ls_read128(ctx, I4_P(I4_FL(0x310)) + 36u), a36);
        ctx->gpr[7] = size;
        ctx->gpr[3] = ctx->gpr[2] = I4_FL(0x180);
        ctx->gpr[4] = ea;
        ctx->gpr[5] = size;
        nf_call(ctx, J4(00003AF0), 0x4B5C);
    }
    /* 0x4B5C: the frame off, the link and r126 back */
    ctx->gpr[0] = spu_ls_read128(ctx, sp + 0x370u);
    ctx->gpr[2] = spu_il(864);
    ctx->gpr[1] = spu_a(ctx->gpr[1], ctx->gpr[2]);
    ctx->gpr[126] = spu_ls_read128(ctx, spu_pref_ld(&ctx->gpr[1]) - 0x10u);
    NF_RET(ctx);
}

void J4(000040A0)(spu_context* ctx)
{
    const int m = nf_m(NF_MAIN4);
    s_nf_calls[NF_MAIN4]++;
    if (m == 0) { J4(000040A0_lifted)(ctx); return; }
    if (m == 2) { nf_verify_whole(ctx, NF_MAIN4, img4_main_native, J4(000040A0_lifted)); return; }
    img4_main_native(ctx);
}

/* ---- image 5 (kfjob_00547200): the culling job's two box loops (hw57) ---------------------------------------------
 * hw55's sampler: 0x0C80 16.5% (0x0B78's corner loop), 0x0AC0 9.3% and 0x0A40/0x0A50 5% (0x0A50's plane loop), 0x0B50
 * 3.8%, 0x0B70 3.4%. Both are entered by their callers (0x0D18, 0x13A8) at 0x0A40 and 0x0B68, which make a PIC base of
 * 0 and fall into the loops; these replace the entry, its loop and return. Same SPU helpers in the same order; the
 * loops' stores to their own frames (below the caller's stack pointer) are left out. */
#define J5(a) kfjob_00547200_spu_func_##a
void J5(00000A40_lifted)(spu_context* ctx);
void J5(00000B68_lifted)(spu_context* ctx);

/* 0x0A40 (planes r3: 6 planes, then at +0xE0 a byte a plane choosing a corner mask; box r4: min, max): for each plane
 * the corner the byte's mask picks (the table at LS 0x1A20, 16 bytes an entry) and the opposite one, each as
 * (x, y, z, 1), dotted with the plane: below 0 for the first, 0 (outside, at once); below 0 for the second, 1
 * (crossing); else 2 (inside). r3 the result. */
/* hw59: the arithmetic as functions of their inputs, for 0x0A40/0x0B68's own entries and for the object loop below.
 * The box (min, max) as two (x, y, z, 1) corners; c0/c4/c8 are the word inserts cwd makes off a 16-byte aligned r1. */
typedef struct { u128 c0, c4, c8, one; } img5_k;
static inline img5_k img5_consts(u128 R1)
{
    img5_k k;
    const u128 f1 = spu_ai(R1, -64);
    k.c0 = spu_cwd(f1, 0); k.c4 = spu_cwd(f1, 4); k.c8 = spu_cwd(f1, 8);
    k.one = spu_ilhu(0x3F80);
    return k;
}
static inline u128 img5_w1(const img5_k* k, u128 v)
{
    return spu_shufb(spu_rotqbyi(v, 8), spu_shufb(spu_rotqbyi(v, 4), spu_shufb(v, k->one, k->c0), k->c4), k->c8);
}
/* one set of 6 planes, read once: the plane, its words rotated by 4, the corner mask its byte picks */
typedef struct { u128 p[6], p8[6], m[6]; } img5_planes_t;
static inline void img5_planes_load(spu_context* ctx, uint32_t pl, img5_planes_t* s)
{
    for (uint32_t i = 0; i < 6u; i++) {
        s->p[i] = spu_ls_read128(ctx, pl + 16u * i);
        const uint32_t ib = pl + i;
        const u128 byq = spu_rotqby(spu_ls_read128(ctx, ib + 0xE0u), spu_ai(nf_u32q(ib), 13));
        const uint32_t idx = spu_pref_ld(&byq) & 255u;
        s->m[i] = spu_ls_read128(ctx, (idx << 4) + 0x1A20u);
        s->p8[i] = spu_rotqbyi(s->p[i], 4);
    }
}
static inline u128 img5_planes_test(const img5_planes_t* s, u128 hi, u128 lo)
{
    const u128 zero = spu_il(0);
    u128 res = spu_il(2);
    for (uint32_t i = 0; i < 6u; i++) {
        const u128 pv = spu_selb(hi, lo, s->m[i]);
        const u128 s1 = spu_fma(s->p8[i], spu_rotqbyi(pv, 4), spu_fm(s->p[i], pv));
        if (i4_pref(spu_fcgt(zero, spu_fa(s1, spu_rotqbyi(s1, 8))))) return spu_il(0);
        const u128 nv = spu_selb(lo, hi, s->m[i]);
        const u128 s2 = spu_fma(s->p8[i], spu_rotqbyi(nv, 4), spu_fm(s->p[i], nv));
        res = spu_selb(res, spu_il(1), spu_fcgt(zero, spu_fa(s2, spu_rotqbyi(s2, 8))));
    }
    return res;
}
static void img5_planes_native(spu_context* ctx)
{
    const uint32_t pl = spu_pref_ld(&ctx->gpr[3]), box = spu_pref_ld(&ctx->gpr[4]);
    const img5_k k = img5_consts(ctx->gpr[1]);
    img5_planes_t s;
    img5_planes_load(ctx, pl, &s);
    const u128 hi = img5_w1(&k, spu_ls_read128(ctx, box + 16u)), lo = img5_w1(&k, spu_ls_read128(ctx, box));
    ctx->gpr[3] = img5_planes_test(&s, hi, lo);
    NF_RET(ctx);
}

/* 0x0B68 (out r3, box r4: min, max; matrix r5: four rows): the box's 8 corners as (x, y, z, 1) through the matrix
 * (0x3D38's order), each divided by its w (frest, fi, a Newton step, as the code does); out = the lane-wise minimum,
 * out + 16 the maximum. The max corner first, then the 7 masks at LS 0x1A30. */
static inline img4_mat img5_mat_shuffles(void)
{
    img4_mat m;
    m.mx = spu_ila(0x10203);
    m.my = spu_iohl(spu_ilhu(0x405), 0x607);
    m.mz = spu_iohl(spu_ilhu(0x809), 0xA0B);
    m.mw = spu_iohl(spu_ilhu(0xC0D), 0xE0F);
    return m;
}
/* m's rows set; masks the 7 quadwords at LS 0x1A30; the result's min and max */
static inline void img5_corners_calc(const img4_mat* m, const u128* masks, u128 hi, u128 lo, u128 one, u128* omin,
                                     u128* omax)
{
    u128 t = img4_vecmat_m(m, hi);
    u128 r = img4_div(one, spu_rotqbyi(t, 12));
    u128 p = spu_fm(t, spu_shufb(r, r, m->mx));
    u128 vmax = p, vmin = p;
    for (uint32_t j = 0; j < 7u; j++) {
        const u128 c = spu_selb(hi, lo, masks[j]);
        t = img4_vecmat_m(m, c);
        r = img4_div(one, spu_rotqbyi(t, 12));
        p = spu_fm(t, spu_shufb(r, r, m->mx));
        const u128 gmin = spu_fcgt(p, vmin), gmax = spu_fcgt(vmax, p);
        vmin = spu_selb(p, vmin, gmin);
        vmax = spu_selb(p, vmax, gmax);
    }
    *omin = vmin;
    *omax = vmax;
}
static void img5_corners_native(spu_context* ctx)
{
    const uint32_t out = spu_pref_ld(&ctx->gpr[3]), box = spu_pref_ld(&ctx->gpr[4]), mat = spu_pref_ld(&ctx->gpr[5]);
    const img5_k k = img5_consts(ctx->gpr[1]);
    img4_mat m = img5_mat_shuffles();
    for (uint32_t r = 0; r < 4u; r++) m.r[r] = spu_ls_read128(ctx, mat + 16u * r);
    u128 masks[7];
    for (uint32_t j = 0; j < 7u; j++) masks[j] = spu_ls_read128(ctx, 0x1A30u + 16u * j);
    const u128 hi = img5_w1(&k, spu_ls_read128(ctx, box + 16u)), lo = img5_w1(&k, spu_ls_read128(ctx, box));
    u128 vmin, vmax;
    img5_corners_calc(&m, masks, hi, lo, k.one, &vmin, &vmax);
    spu_ls_write128(ctx, out + 16u, vmax);
    spu_ls_write128(ctx, out, vmin);
    NF_RET(ctx);
}

void J5(00000A40)(spu_context* ctx)
{
    const int m = nf_m(NF_PLANES5);
    s_nf_calls[NF_PLANES5]++;
    if (m == 0) { J5(00000A40_lifted)(ctx); return; }
    SPU_PC_HINT(ctx, 0x30A40);
    if (m == 2) {   /* the result r3 (its preferred word) */
        const u128 r0 = ctx->gpr[0], r3 = ctx->gpr[3];
        img5_planes_native(ctx);
        const u128 got = ctx->gpr[3];
        ctx->gpr[3] = r3;
        J5(00000A40_lifted)(ctx);
        spu_drain_call(ctx, spu_pref_ld(&r0));
        nf_checked(NF_PLANES5);
        if (spu_pref_ld(&ctx->gpr[3]) != spu_pref_ld(&got)) nf_differ(NF_PLANES5, 0xA40, &ctx->gpr[3], &got, 1);
        return;
    }
    img5_planes_native(ctx);
}
void J5(00000B68)(spu_context* ctx)
{
    const int m = nf_m(NF_CORNERS5);
    s_nf_calls[NF_CORNERS5]++;
    if (m == 0) { J5(00000B68_lifted)(ctx); return; }
    SPU_PC_HINT(ctx, 0x30B68);
    if (m == 2) {   /* out and out + 16 */
        const u128 r0 = ctx->gpr[0];
        const uint32_t out = spu_pref_ld(&ctx->gpr[3]);
        const u128 old0 = spu_ls_read128(ctx, out), old1 = spu_ls_read128(ctx, out + 16u);
        img5_corners_native(ctx);
        const u128 got[2] = { spu_ls_read128(ctx, out), spu_ls_read128(ctx, out + 16u) };
        spu_ls_write128(ctx, out, old0);
        spu_ls_write128(ctx, out + 16u, old1);
        J5(00000B68_lifted)(ctx);
        spu_drain_call(ctx, spu_pref_ld(&r0));
        const u128 want[2] = { spu_ls_read128(ctx, out), spu_ls_read128(ctx, out + 16u) };
        nf_checked(NF_CORNERS5);
        if (memcmp(want, got, sizeof got)) nf_differ(NF_CORNERS5, out, want, got, 2);
        return;
    }
    img5_corners_native(ctx);
}

/* ---- image 5's object loop (0x0D18's 0x14D8/0x13A8, hw59) -----------------------------------------------------------
 * hw58's console: image 5 4.1-6.9 s of worker time a 10 s (1.26 ms a job, ~110 objects a job), its samples 3E150 29.5%
 * (the DMA command), 014D0 24.3% and 013A0 9.1% (this loop), the box natives 30%; 985,000 DMA commands a 10 s at
 * 1.15 us each. The game sends image 5 as one-job lists the main thread waits on, so its time is the frame's.
 * The loop, per object k (the job's count at r87; two lists of addresses, r92's 32-byte boxes and r91's 64-byte
 * matrices, a word an object): at 0x14D8 a wait for the job's tag (the word at r84 + 36), then the GETs of object k + 1
 * into the other half of two double buffers (r96 + 32b, r94 + 64b); at 0x13A8 object k from half b: the distance from
 * the point at r99 to the matrix's row 3 (frsqest, fi, one Newton step) into the word at r83 + 16k, the box's corners
 * through the matrix (0x0B68, into r88: min, max) and that box against two sets of 6 planes (0x0A40; r98's into byte 4
 * of the record, r97's into byte 5). The setup's GETs of object 0 and the PUTs after the loop (0x16B0) stay lifted.
 * Here: the tag wait once (the channel's, so the setup's GETs are done), then each object's two GETs as the lean
 * channel path makes them (a copy from guest memory into the same half of the same buffer, spu_channels.c
 * spu_lean_wrch) without the command's bookkeeping, the next object's lines prefetched, the plane sets and the corner
 * masks read once a job (nothing in the loop writes them: checked), and the arithmetic of 0x0A40/0x0B68 in line. A GET
 * whose page the committed bitmap doesn't have goes through the channel, as before, with a tag wait after it. Every
 * local-store write the lifted loop makes that stays visible is made (the halves, r101's slot, r88's box, the records);
 * the stores to sp + 0x30/0x40 that 0x0B68 overwrites are left out. Registers after the loop: 0x16B0 on reads r1, r84
 * and r90 (untouched); r80-r101 come back from the frame at the return. */
void J5(000014D8_lifted)(spu_context* ctx);
void J5(000016B0_lifted)(spu_context* ctx);
void J5(000016B0)(spu_context* ctx);
void spu_wrch_u32(spu_context* ctx, uint32_t channel, uint32_t v);
uint32_t spu_rdch_u32(spu_context* ctx, uint32_t channel);
extern uint8_t* vm_base;
extern uint32_t ppu_vm_size;
extern unsigned char g_vm_page_bitmap[65536 / 8];

static inline int l5_pages_ok(uint32_t ea, uint32_t size)
{
    const uint32_t p0 = ea >> 16, p1 = (ea + size - 1u) >> 16;
    return ((g_vm_page_bitmap[p0 >> 3] >> (p0 & 7u)) & (g_vm_page_bitmap[p1 >> 3] >> (p1 & 7u))) & 1u;
}
static inline uint32_t l5_word(spu_context* ctx, uint32_t a)   /* the word at LS a, as rotqby then the preferred word */
{
    const u128 q = spu_rotqby(spu_ls_read128(ctx, a), nf_u32q(a));
    return spu_pref_ld(&q);
}
static inline int l5_overlap(uint32_t a, uint32_t an, uint32_t b, uint32_t bn)
{
    return a < b + bn && b < a + an;
}
/* a plane set's corner masks (the table at 0x1A20, by the set's bytes) clear of the frame and the records */
static int l5_masks_clear(spu_context* ctx, uint32_t pl, uint32_t rec, uint32_t recn, uint32_t sp)
{
    for (uint32_t i = 0; i < 6u; i++) {
        const uint32_t ib = pl + i;
        const u128 byq = spu_rotqby(spu_ls_read128(ctx, ib + 0xE0u), spu_ai(nf_u32q(ib), 13));
        const uint32_t a = ((spu_pref_ld(&byq) & 255u) << 4) + 0x1A20u;
        if (l5_overlap(a, 16u, rec, recn) || l5_overlap(a, 16u, sp, 0x300u)) return 0;
    }
    return 1;
}
/* one GET of the loop: 0 if the lifted code would halt there */
static inline int l5_get(spu_context* ctx, uint32_t lsa, uint32_t ea, uint32_t size, uint32_t tag, uint32_t halt_pc)
{
    if (tag > 31u || (ea & 15u)) {
        extern void spu_halt(spu_context*);
        fprintf(stderr, "[spu] HALT-ASSERT heqi pc=0x%05X img=%d\n", halt_pc, ctx->image_id);
        ctx->status = SPU_STATUS_STOPPED_BY_HALT;
        spu_halt(ctx);
        return 0;
    }
    ctx->mfc_lsa = lsa; ctx->mfc_eah = 0; ctx->mfc_eal = ea; ctx->mfc_size = size; ctx->mfc_tag = tag & 0x1Fu;
    if (__builtin_expect(l5_pages_ok(ea, size) && lsa + size <= SPU_LS_SIZE, 1)) {
        memcpy(&ctx->ls[lsa], vm_base + ea, size);
        return 1;
    }
    s_l5_slow++;
    spu_wrch_u32(ctx, MFC_Cmd, 0x40u);
    spu_wrch_u32(ctx, MFC_WrTagUpdate, 2u);   /* the mask stands from the loop's wait */
    (void)spu_rdch_u32(ctx, MFC_RdTagStat);
    return 1;
}
/* hw62: the loop's objects in parts of L5_PART, shared with the pool's idle workers (cellSpurs.c spurs_parallel_for):
 * the game sends image 5 one job at a time and the main thread waits for each (hw61: ~30 a frame at ~0.4-0.8 ms, the
 * other workers asleep). Each object is the same arithmetic on its own inputs (its box and matrix, read from guest
 * memory where the loop would have copied them into a half of its double buffers; object 0's from the half the setup
 * filled) and writes only its own record (the distance word, bytes 4 and 5). The local-store writes that outlast the
 * loop are made once at the end, as the loop leaves them: the halves (the last two objects' box and matrix), r101's
 * slot (the last d), r88's box (the last min and max), and the MFC's registers as the last GET set them. Taken only
 * when every object's GET would take the lean path (16-byte aligned, its pages committed) and the records (16-byte
 * aligned) lie clear of the lists, the halves, the point at r99, r101's slot and r88's box, and the point of those. */
enum { L5_PART = 16 };
typedef struct {
    spu_context* ctx;
    img5_planes_t pa, pb;
    u128 masks[7];
    img5_k k;
    img4_mat m0;
    u128 half, c1, pt;
    uint32_t r83, r82, r86, r91, r92, r94, r96, b0, n;
    volatile int failed;
    u128 last_d, last_min, last_max;
} l5_par;
static SPU_THREAD_LOCAL spu_context* t_l5_scr;   /* each thread's own: a box and matrix read as the local store is */
static spu_context* l5_scratch(void)
{
    if (t_l5_scr) return t_l5_scr;
    spu_context* c = (spu_context*)calloc(1, sizeof(spu_context));
    uint8_t* raw = (uint8_t*)calloc(1, 256u);
    if (!c || !raw) { free(c); free(raw); return NULL; }
    c->ls = (uint8_t*)(((uintptr_t)raw + 127u) & ~(uintptr_t)127u);
    t_l5_scr = c;
    return c;
}
static void l5_object(l5_par* p, spu_context* scr, uint32_t j)
{
    spu_context* const ctx = p->ctx;
    img4_mat m = p->m0;
    u128 blo, bhi;
    if (j == 0) {
        const uint32_t mat = p->r94 + (p->b0 << 6), box = p->r96 + (p->b0 << 5);
        for (uint32_t r = 0; r < 4u; r++) m.r[r] = spu_ls_read128(ctx, mat + 16u * r);
        blo = spu_ls_read128(ctx, box);
        bhi = spu_ls_read128(ctx, box + 16u);
    } else {
        const uint32_t ea1 = l5_word(ctx, p->r86 + 4u * j + p->r92), ea2 = l5_word(ctx, p->r86 + 4u * j + p->r91);
        memcpy(scr->ls, vm_base + ea2, 64u);
        memcpy(scr->ls + 64u, vm_base + ea1, 32u);
        for (uint32_t r = 0; r < 4u; r++) m.r[r] = spu_ls_read128(scr, 16u * r);
        blo = spu_ls_read128(scr, 64u);
        bhi = spu_ls_read128(scr, 80u);
    }
    const u128 d = spu_fs(p->pt, m.r[3]);
    const u128 x2 = spu_fm(d, d), y = spu_rotqbyi(d, 4), z = spu_rotqbyi(d, 8);
    const u128 s2 = spu_fma(z, z, spu_fma(y, y, x2));
    const u128 e = spu_fi(s2, spu_frsqest(s2));
    const u128 t = spu_fm(e, s2);
    const u128 dist = spu_fma(spu_fnms(e, t, p->c1), spu_fm(t, p->half), t);
    const uint32_t r82 = p->r82 + 16u * j, a = r82 + p->r83;
    const u128 qa = nf_u32q(a);
    spu_ls_write128(ctx, a, spu_shufb(dist, spu_ls_read128(ctx, a), spu_cwx(nf_u32q(r82), nf_u32q(p->r83))));
    const u128 hi = img5_w1(&p->k, bhi), lo = img5_w1(&p->k, blo);
    u128 vmin, vmax;
    img5_corners_calc(&m, p->masks, hi, lo, p->k.one, &vmin, &vmax);
    const u128 xhi = img5_w1(&p->k, vmax), xlo = img5_w1(&p->k, vmin);
    const u128 res1 = img5_planes_test(&p->pa, xhi, xlo);
    spu_ls_write128(ctx, a + 4u, spu_shufb(res1, spu_ls_read128(ctx, a + 4u), spu_cbd(qa, 4)));
    const u128 res2 = img5_planes_test(&p->pb, xhi, xlo);
    spu_ls_write128(ctx, a + 5u, spu_shufb(res2, spu_ls_read128(ctx, a + 5u), spu_cbd(qa, 5)));
    if (j == p->n - 1u) { p->last_d = d; p->last_min = vmin; p->last_max = vmax; }
}
static void l5_part(void* arg, unsigned c)
{
    l5_par* const p = (l5_par*)arg;
    spu_context* const scr = l5_scratch();
    if (!scr) { p->failed = 1; return; }
    const uint32_t j0 = (uint32_t)c * L5_PART, j1 = j0 + L5_PART < p->n ? j0 + L5_PART : p->n;
    for (uint32_t j = j0; j < j1; j++) {
        if (j + 1u < j1) {   /* the next object's lines on the way */
            __builtin_prefetch(vm_base + l5_word(p->ctx, p->r86 + 4u * (j + 1u) + p->r92));
            const uint8_t* const pm = vm_base + l5_word(p->ctx, p->r86 + 4u * (j + 1u) + p->r91);
            __builtin_prefetch(pm);
            __builtin_prefetch(pm + 63u);
        }
        l5_object(p, scr, j);
    }
}
static int l5_par_env = -1;   /* F360_L5_PARTS=1: in parts (hw63); else one object after another, as hw59-62 */
static SPU_THREAD_LOCAL int t_l5_force;   /* hw64, the sampled verify: 1 in parts, 2 one at a time, 0 as set */
static int s_l5_par_said;
/* The objects in parts, when the shapes allow (above); 0 when not taken (nothing written) */
static int img5_loop_parts(spu_context* ctx, const img5_k* k, const img4_mat* m0, const img5_planes_t* pa,
                           const img5_planes_t* pb, const u128* masks, u128 half, u128 c1, uint32_t tag)
{
#define L5P(n) spu_pref_ld(&ctx->gpr[n])
    /* hw64: off unless F360_L5_PARTS=1 (hw63's console: ~4,800 draws a frame against hw62's ~960 once it ran);
     * the sampled verify takes it in turn all the same (t_l5_force) */
    if (l5_par_env < 0) { const char* e = getenv("F360_L5_PARTS"); l5_par_env = e && *e == '1'; }
    if (t_l5_force == 1) {} else if (t_l5_force == 2 || !l5_par_env) return 0;
    if (tag > 31u) return 0;   /* hw63: no vm_base test (the console maps guest memory 1:1, vm_base 0) */
    const uint32_t sp = spu_pref_ld(&ctx->gpr[1]);
    const uint32_t r82 = L5P(82), r83 = L5P(83), r85 = L5P(85), r86 = L5P(86), r87 = L5P(87), r88 = L5P(88);
    const uint32_t r91 = L5P(91), r92 = L5P(92), r94 = L5P(94), r96 = L5P(96), r99 = L5P(99), r101 = L5P(101);
    const uint32_t b0 = L5P(9) & 1u, n = r87 - r85;
    if (n < 2u * L5_PART) return 0;
    const uint32_t rec = r83 + r82, recn = 16u * n;
    if ((rec & 15u) || rec + recn > SPU_LS_SIZE) return 0;
    if (l5_overlap(rec, recn, r92 + r86, 4u * n) || l5_overlap(rec, recn, r91 + r86, 4u * n) ||
        l5_overlap(rec, recn, r96, 64u) || l5_overlap(rec, recn, r94, 128u) || l5_overlap(rec, recn, r99, 16u) ||
        l5_overlap(rec, recn, r101, 16u) || l5_overlap(rec, recn, r88, 32u) || l5_overlap(r99, 16u, r101, 16u) ||
        l5_overlap(r99, 16u, r88, 32u) || l5_overlap(r99, 16u, r96, 64u) || l5_overlap(r99, 16u, r94, 128u) ||
        l5_overlap(r92 + r86, 4u * n, r96, 64u) || l5_overlap(r92 + r86, 4u * n, r94, 128u) ||
        l5_overlap(r91 + r86, 4u * n, r96, 64u) || l5_overlap(r91 + r86, 4u * n, r94, 128u) ||
        l5_overlap(r92 + r86, 4u * n, r101, 16u) || l5_overlap(r91 + r86, 4u * n, r101, 16u) ||
        l5_overlap(r92 + r86, 4u * n, r88, 32u) || l5_overlap(r91 + r86, 4u * n, r88, 32u) ||
        r92 + r86 + 4u * n > SPU_LS_SIZE || r91 + r86 + 4u * n > SPU_LS_SIZE)
        return 0;
    (void)sp;
    for (uint32_t j = 1; j < n; j++) {   /* every GET the lean one */
        const uint32_t ea1 = l5_word(ctx, r86 + 4u * j + r92), ea2 = l5_word(ctx, r86 + 4u * j + r91);
        if ((ea1 & 15u) || (ea2 & 15u) || !l5_pages_ok(ea1, 32u) || !l5_pages_ok(ea2, 64u)) return 0;
    }
    l5_par p;
    memset(&p, 0, sizeof p);
    p.ctx = ctx; p.pa = *pa; p.pb = *pb;
    memcpy(p.masks, masks, sizeof p.masks);
    p.k = *k; p.m0 = *m0; p.half = half; p.c1 = c1; p.pt = spu_ls_read128(ctx, r99);
    p.r83 = r83; p.r82 = r82; p.r86 = r86; p.r91 = r91; p.r92 = r92; p.r94 = r94; p.r96 = r96; p.b0 = b0; p.n = n;
    const unsigned parts = (n + L5_PART - 1u) / L5_PART;
    extern int spurs_parallel_for(void (*fn)(void*, unsigned), void* arg, unsigned count);
    if (!spurs_parallel_for(l5_part, &p, parts)) {
        s_l5_par_alone++;
        for (unsigned c = 0; c < parts; c++) l5_part(&p, c);
    }
    if (p.failed) {   /* a worker had no scratch: every part again here (each object's writes are its own, the same) */
        s_l5_par_redo++;
        p.failed = 0;
        for (unsigned c = 0; c < parts; c++) l5_part(&p, c);
        if (p.failed) return -1;
    }
    /* what the loop leaves: the last two objects' GETs in their halves, the MFC's registers as the last GET set them */
    const uint32_t h1 = b0 ^ ((n - 1u) & 1u), h2 = h1 ^ 1u;
    const uint32_t e1a = l5_word(ctx, r86 + 4u * (n - 1u) + r92), e1b = l5_word(ctx, r86 + 4u * (n - 1u) + r91);
    if (n >= 3u) {
        const uint32_t e2a = l5_word(ctx, r86 + 4u * (n - 2u) + r92), e2b = l5_word(ctx, r86 + 4u * (n - 2u) + r91);
        memcpy(&ctx->ls[r96 + (h2 << 5)], vm_base + e2a, 32u);
        memcpy(&ctx->ls[r94 + (h2 << 6)], vm_base + e2b, 64u);
    }
    memcpy(&ctx->ls[r96 + (h1 << 5)], vm_base + e1a, 32u);
    memcpy(&ctx->ls[r94 + (h1 << 6)], vm_base + e1b, 64u);
    ctx->mfc_lsa = r94 + (h1 << 6); ctx->mfc_eah = 0; ctx->mfc_eal = e1b; ctx->mfc_size = 64u; ctx->mfc_tag = tag & 0x1Fu;
    spu_ls_write128(ctx, r101, p.last_d);
    spu_ls_write128(ctx, r88 + 16u, p.last_max);
    spu_ls_write128(ctx, r88, p.last_min);
    if (!s_l5_par_jobs && !s_l5_par_said) {   /* once a run: the first job taken this way */
        s_l5_par_said = 1;
        fprintf(stderr, "[native] image 5's object loop in parts (hw62): the first job, %u objects in %u parts\n", n, parts);
    }
    s_l5_par_jobs++;
    s_l5_par_objects += n;
    s_l5_objects += n;
    return 1;
#undef L5P
}
/* forever360 (hw70): the whole loop by the kernel in f360_cull.h, where the shapes allow (as the parts above need them);
 * 0 when not taken, nothing written. What the loop leaves in its own frame and double buffers is not: dead after 0x16B0
 * (which reads r1, r84 and r90), and the next job loads its own. An object the kernel leaves (its matrix not affine: one
 * not filled in yet reads as zeros, hw64) is read again after the others and taken the SPU code's way.
 * F360_CULL=0 off; F360_CULL_CHECK=1: the loop run after it, and each record's answers and distance compared. */
static int cull_mode(void)   /* 0 off, 1 on, 2 checked */
{
    static int m = -1;
    if (m < 0) {
        const char* e = getenv("F360_CULL");
        const char* c = getenv("F360_CULL_CHECK");
        m = e && *e == '0' ? 0 : c && *c == '1' ? 2 : 1;
    }
    return m;
}
static int img5_loop_kernel(spu_context* ctx, const img5_k* k, const img4_mat* m0, const img5_planes_t* pa,
                            const img5_planes_t* pb, const u128* masks, u128 half, u128 c1, uint32_t tag)
{
#define L5P(n) spu_pref_ld(&ctx->gpr[n])
    enum { CULL_MAX = 4096 };
    const uint32_t r82 = L5P(82), r83 = L5P(83), r85 = L5P(85), r86 = L5P(86), r87 = L5P(87), r88 = L5P(88);
    const uint32_t r91 = L5P(91), r92 = L5P(92), r94 = L5P(94), r96 = L5P(96), r97 = L5P(97), r98 = L5P(98);
    const uint32_t r99 = L5P(99), r101 = L5P(101), b0 = L5P(9) & 1u, n = r87 - r85;
    const uint32_t rec = r83 + r82, recn = 16u * n, la = r92 + r86, lb = r91 + r86;
    const uint32_t mh = r94 + (b0 << 6), bh = r96 + (b0 << 5);
    __atomic_add_fetch(&s_cull_refused, 1u, __ATOMIC_RELAXED);   /* taken back below: several workers at once */
    if (tag > 31u || !n || n > CULL_MAX || (rec & 15u) || rec + recn > SPU_LS_SIZE || (la & 3u) || (lb & 3u) ||
        la + 4u * n > SPU_LS_SIZE || lb + 4u * n > SPU_LS_SIZE || (mh & 15u) || (bh & 15u) || (r99 & 15u) ||
        r97 + 0xF0u > SPU_LS_SIZE || r98 + 0xF0u > SPU_LS_SIZE || (r97 & 15u) || (r98 & 15u)) return 0;
    if (l5_overlap(rec, recn, la, 4u * n) || l5_overlap(rec, recn, lb, 4u * n) || l5_overlap(rec, recn, r96, 64u) ||
        l5_overlap(rec, recn, r94, 128u) || l5_overlap(rec, recn, r99, 16u) || l5_overlap(rec, recn, r101, 16u) ||
        l5_overlap(rec, recn, r88, 32u)) return 0;
    uint32_t okp = ~0u;
    for (uint32_t j = 1; j < n; j++) {   /* every GET a plain copy: aligned, in committed pages */
        const uint32_t ea1 = f360_cull_rd(ctx->ls + la + 4u * j), ea2 = f360_cull_rd(ctx->ls + lb + 4u * j);
        if ((ea1 | ea2) & 15u) return 0;
        if ((ea1 >> 16) != okp || (ea1 & 0xFFFFu) > 0xFFE0u) { if (!l5_pages_ok(ea1, 32u)) return 0; }
        if ((ea2 >> 16) != okp || (ea2 & 0xFFFFu) > 0xFFC0u) { if (!l5_pages_ok(ea2, 64u)) return 0; okp = ea2 >> 16; }
    }
    f360_cull_k ck;
    if (!f360_cull_setup(&ck, ctx->ls, r98, r97, r99)) return 0;
    uint16_t late[CULL_MAX];
    const uint32_t nl = f360_cull_run(&ck, ctx->ls + rec, ctx->ls + mh, ctx->ls + bh, ctx->ls + lb, ctx->ls + la, vm_base, n, late);
    if (nl) {
        l5_par p;
        memset(&p, 0, sizeof p);
        spu_context* const scr = l5_scratch();
        if (!scr) return 0;
        p.ctx = ctx; p.pa = *pa; p.pb = *pb;
        memcpy(p.masks, masks, sizeof p.masks);
        p.k = *k; p.m0 = *m0; p.half = half; p.c1 = c1; p.pt = spu_ls_read128(ctx, r99);
        p.r83 = r83; p.r82 = r82; p.r86 = r86; p.r91 = r91; p.r92 = r92; p.r94 = r94; p.r96 = r96; p.b0 = b0; p.n = n;
        for (uint32_t i = 0; i < nl; i++) {
            const uint32_t j = late[i];
            if (j) {
                const uint8_t* const m = vm_base + f360_cull_rd(ctx->ls + lb + 4u * j);
                if (f360_cull_rd(m + 60) == 0x3F800000u && !(f360_cull_rd(m + 12) << 1)) s_cull_fixed++;
            }
            l5_object(&p, scr, j);
        }
        s_cull_late += nl;
    }
    {   /* the MFC's registers as the loop's last GET set them */
        const uint32_t h1 = b0 ^ ((n - 1u) & 1u);
        if (n > 1u) {
            ctx->mfc_lsa = r94 + (h1 << 6); ctx->mfc_eah = 0; ctx->mfc_eal = f360_cull_rd(ctx->ls + lb + 4u * (n - 1u));
            ctx->mfc_size = 64u; ctx->mfc_tag = tag & 0x1Fu;
        }
    }
    __atomic_sub_fetch(&s_cull_refused, 1u, __ATOMIC_RELAXED);
    s_cull_jobs++;
    s_cull_objects += n;
    return 1;
#undef L5P
}
/* F360_CULL_CHECK=1: the records the kernel wrote (kept) against the loop's own (now in the local store) */
static void cull_check(spu_context* ctx, uint32_t rec, uint32_t n, const uint8_t* kept)
{
    const uint8_t* const q = ctx->ls + rec;
    for (uint32_t j = 0; j < n; j++) {
        const float a = f360_cull_rf(kept + 16u * j), b = f360_cull_rf(q + 16u * j);
        s_cull_chk++;
        const int far = fabsf(a - b) > 1e-4f * (fabsf(b) + 1e-3f), dif = memcmp(kept + 16u * j + 4u, q + 16u * j + 4u, 12u) != 0;
        if (far) s_cull_chk_far++;
        if (dif) s_cull_chk_bad++;
        if ((far || dif) && s_cull_chk_bad + s_cull_chk_far < 20u)
            fprintf(stderr, "[cull] object %u of %u: distance %g, loop %g; answers %u %u, loop %u %u\n", j, n, a, b,
                    kept[16u * j + 4u], kept[16u * j + 5u], q[16u * j + 4u], q[16u * j + 5u]);
    }
}
/* hw65: the timebase (49.875 a us on the console; the PC's a stand-in) */
static inline uint32_t l5_tb(void)
{
#if defined(__powerpc__) || defined(__PPC__) || defined(__ppc__)
    uint32_t tb;
    __asm__ volatile("mftb %0" : "=r"(tb));
    return tb;
#else
    return 0u;
#endif
}
static int l5_touch_on(void)   /* hw66: off unless F360_L5_TOUCH=1 (hw65's console: 4.6 us an object with it, 4.2 without; paired -0.03 fps) */
{
    static int on = -1;
    if (on < 0) { const char* e = getenv("F360_L5_TOUCH"); on = e && *e == '1'; }
    return on;
}
/* the word at local-store address a (4-aligned), read as bytes: no vector to integer move */
static inline uint32_t l5_ls_word(const spu_context* ctx, uint32_t a)
{
    const uint8_t* p = ctx->ls + (a & SPU_LS_MASK & ~3u);
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
/* hw65: image 5's objects, the remaining ones (r85 + 1 .. r87 - 1, their list entries at r86 + 4i), their box and
 * matrix lines loaded before the loop, two objects at a time: eight loads issued before any is used, so their misses
 * (~316 ns each on the console, more with a TLB miss, which drops a prefetch) overlap instead of one after another.
 * Only touched: the loop still reads each object's bytes when it comes to it, so what it reads is unchanged. Pages
 * not committed are skipped (a touch there would fault). */
static volatile uint32_t s_l5_sink;
static void l5_touch(const spu_context* ctx, uint32_t r85, uint32_t r86, uint32_t r87, uint32_t r91, uint32_t r92)
{
    if (r87 <= r85 + 1u) return;
    const uint32_t cnt = r87 - r85 - 1u;
    const uint8_t* const dummy = ctx->ls;
    uint32_t acc = 0;
    for (uint32_t i = 1; i <= cnt; i += 2u) {
        const uint8_t* p[8];
        for (uint32_t q = 0; q < 8u; q++) p[q] = dummy;
        for (uint32_t k = 0; k < 2u && i + k <= cnt; k++) {
            const uint32_t la = r86 + 4u * (i + k);
            if (((la + r92) | (la + r91)) & 3u) continue;
            const uint32_t e1 = l5_ls_word(ctx, la + r92), e2 = l5_ls_word(ctx, la + r91);
            if (l5_pages_ok(e1, 32u)) { p[4u * k] = vm_base + e1; p[4u * k + 1u] = vm_base + e1 + 31u; }
            if (l5_pages_ok(e2, 64u)) { p[4u * k + 2u] = vm_base + e2; p[4u * k + 3u] = vm_base + e2 + 63u; }
        }
        const uint32_t a0 = *(const volatile uint8_t*)p[0], a1 = *(const volatile uint8_t*)p[1];
        const uint32_t a2 = *(const volatile uint8_t*)p[2], a3 = *(const volatile uint8_t*)p[3];
        const uint32_t a4 = *(const volatile uint8_t*)p[4], a5 = *(const volatile uint8_t*)p[5];
        const uint32_t a6 = *(const volatile uint8_t*)p[6], a7 = *(const volatile uint8_t*)p[7];
        acc += a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7;
    }
    s_l5_sink = acc;
}
static void img5_loop_native(spu_context* ctx)
{
#define L5P(n) spu_pref_ld(&ctx->gpr[n])
    const u128 R1 = ctx->gpr[1];
    const uint32_t sp = spu_pref_ld(&R1);
    const uint32_t r83 = L5P(83), r84 = L5P(84), r87 = L5P(87), r88 = L5P(88), r91 = L5P(91), r92 = L5P(92);
    const uint32_t r94 = L5P(94), r96 = L5P(96), r97 = L5P(97), r98 = L5P(98), r99 = L5P(99), r101 = L5P(101);
    uint32_t r85 = L5P(85), r86 = L5P(86), r82 = L5P(82), b = L5P(9) & 1u;
    /* the shapes this was written for (the setup's constants), else the lifted loop */
    const uint32_t rec = r83 + r82, recn = 16u * (r87 - r85) + 16u;   /* the records the loop writes */
    const int ok = L5P(95) == 0x40u && L5P(100) == 1u && (L5P(9) == 0u || L5P(9) == 1u) && r85 < r87 &&
                   r87 - r85 < 0x4000u && (vm_base || ppu_vm_size) && r101 == sp + 0x20u && r88 == sp + 0x30u &&
                   !l5_overlap(r98, 0xF0u, sp, 0x300u) && !l5_overlap(r97, 0xF0u, sp, 0x300u) &&
                   !l5_overlap(r98, 0xF0u, rec, recn) && !l5_overlap(r97, 0xF0u, rec, recn) &&
                   !l5_overlap(0x1A20u, 0x90u, rec, recn) && !l5_overlap(0x1A20u, 0x90u, sp, 0x300u) &&
                   l5_masks_clear(ctx, r98, rec, recn, sp) && l5_masks_clear(ctx, r97, rec, recn, sp);
    if (!ok) { s_l5_lifted++; SPU_DIRECT(ctx, 0x14D8, J5(000014D8_lifted)); }
    SPU_PC_HINT(ctx, 0x314D8);
    const uint32_t tag = l5_word(ctx, r84 + 36u);
    const u128 tagmask = spu_shl(ctx->gpr[100], nf_u32q(tag));
    /* 0x14D8's wait, once: the setup's GETs of object 0 (whichever way they went) are done after it */
    ctx->mfc_tag_mask = spu_pref_ld(&tagmask);
    spu_wrch_u32(ctx, MFC_WrTagUpdate, 2u);
    (void)spu_rdch_u32(ctx, MFC_RdTagStat);
    const img5_k k = img5_consts(R1);
    img4_mat m = img5_mat_shuffles();
    img5_planes_t pa, pb;
    img5_planes_load(ctx, r98, &pa);
    img5_planes_load(ctx, r97, &pb);
    u128 masks[7];
    for (uint32_t j = 0; j < 7u; j++) masks[j] = spu_ls_read128(ctx, 0x1A30u + 16u * j);
    const u128 half = spu_ilhu(0x3F00), c1 = ctx->gpr[93];
    const uint32_t n0 = r85;
    const uint32_t l5_t0 = l5_tb();   /* hw65 */
    {   /* hw65: every remaining object's lines touched first, two objects (eight loads) in flight at a time */
        extern volatile int g_f360_ab_mode;
        if (l5_touch_on()) {
            l5_touch(ctx, r85, r86, r87, r91, r92);
            s_l5_tk_touch += l5_tb() - l5_t0;
        }
    }
    {   /* hw62: in parts across the pool's idle workers, when the shapes allow */
        /* -1 (no scratch anywhere): the loop below makes every write again, the same ones */
        const int pr = img5_loop_parts(ctx, &k, &m, &pa, &pb, masks, half, c1, tag);
        if (pr > 0) { SPU_DIRECT(ctx, 0x16B0, J5(000016B0)); }
    }
    uint8_t* chk = NULL;
    const uint32_t chk_rec = r83 + r82, chk_n = r87 - r85;
    if (cull_mode() && native_mode() == 1 && !t_l5_force &&
        img5_loop_kernel(ctx, &k, &m, &pa, &pb, masks, half, c1, tag)) {   /* hw70 */
        if (cull_mode() == 1) {
            s_l5_objects += chk_n;
            s_l5_tk_loop[1] += l5_tb() - l5_t0;
            s_l5_tm_jobs[1]++;
            s_l5_tm_objs[1] += chk_n;
            SPU_DIRECT(ctx, 0x16B0, J5(000016B0));
        }
        chk = (uint8_t*)malloc(16u * chk_n);
        if (chk) memcpy(chk, ctx->ls + chk_rec, 16u * chk_n);
    }
    for (;;) {
        /* 0x14D8 */
        r85++;
        r86 += 4u;
        const uint32_t nb = b ^ 1u;
        if (r87 > r85) {
            const uint32_t ea1 = l5_word(ctx, r86 + r92), ea2 = l5_word(ctx, r86 + r91);
            if (!l5_get(ctx, r96 + (nb << 5), ea1, 32u, tag, 0x155Cu)) return;
            if (!l5_get(ctx, r94 + (nb << 6), ea2, 64u, tag, 0x15C4u)) return;
            if (r87 > r85 + 1u) {   /* the object after: its lines on the way while this one is worked */
                const uint32_t pa1 = l5_word(ctx, r86 + 4u + r92), pa2 = l5_word(ctx, r86 + 4u + r91);
                __builtin_prefetch(vm_base + pa1);
                __builtin_prefetch(vm_base + pa2);
                __builtin_prefetch(vm_base + pa2 + 63u);
            }
        }
        /* 0x13A8: object r85 - 1 from half b */
        const uint32_t mat = r94 + (b << 6), box = r96 + (b << 5);
        for (uint32_t r = 0; r < 4u; r++) m.r[r] = spu_ls_read128(ctx, mat + 16u * r);
        const u128 d = spu_fs(spu_ls_read128(ctx, r99), m.r[3]);
        spu_ls_write128(ctx, r101, d);
        const u128 x2 = spu_fm(d, d), y = spu_rotqbyi(d, 4), z = spu_rotqbyi(d, 8);
        const u128 s2 = spu_fma(z, z, spu_fma(y, y, x2));
        const u128 e = spu_fi(s2, spu_frsqest(s2));
        const u128 t = spu_fm(e, s2);
        const u128 dist = spu_fma(spu_fnms(e, t, c1), spu_fm(t, half), t);
        const uint32_t a = r82 + r83;
        const u128 qa = nf_u32q(a);
        spu_ls_write128(ctx, a, spu_shufb(dist, spu_ls_read128(ctx, a), spu_cwx(nf_u32q(r82), nf_u32q(r83))));
        r82 += 16u;
        const u128 hi = img5_w1(&k, spu_ls_read128(ctx, box + 16u)), lo = img5_w1(&k, spu_ls_read128(ctx, box));
        u128 vmin, vmax;
        img5_corners_calc(&m, masks, hi, lo, k.one, &vmin, &vmax);
        spu_ls_write128(ctx, r88 + 16u, vmax);
        spu_ls_write128(ctx, r88, vmin);
        const u128 bhi = img5_w1(&k, vmax), blo = img5_w1(&k, vmin);
        const u128 res1 = img5_planes_test(&pa, bhi, blo);
        spu_ls_write128(ctx, a + 4u, spu_shufb(res1, spu_ls_read128(ctx, a + 4u), spu_cbd(qa, 4)));
        const u128 res2 = img5_planes_test(&pb, bhi, blo);
        spu_ls_write128(ctx, a + 5u, spu_shufb(res2, spu_ls_read128(ctx, a + 5u), spu_cbd(qa, 5)));
        if (r87 == r85) break;
        b = nb;
    }
    if (chk) { cull_check(ctx, chk_rec, chk_n, chk); free(chk); }
    s_l5_objects += r85 - n0;   /* racy across the runners: a count for the report only */
    {   /* hw65: the loop's time, by the A/B's mode (racy counts: the report's only) */
        extern volatile int g_f360_ab_mode;
        const int w = !l5_touch_on(); (void)g_f360_ab_mode;
        s_l5_tk_loop[w] += l5_tb() - l5_t0;
        s_l5_tm_jobs[w]++;
        s_l5_tm_objs[w] += r85 - n0;
    }
    SPU_DIRECT(ctx, 0x16B0, J5(000016B0));
#undef L5P
}

/* Verify (F360_NATIVE_JOBS=2), hw59: the lifted loop comes back to 0x14D8 after each object (0x13A8's end branches
 * there), so a whole-function check nested one level an object and compared little. Here each batch on its own: the
 * native loop, then the lifted one from the same state (its returns to 0x14D8 pass straight on to the lifted code), both
 * stopped at 0x16B0 (the loop's only exit); then the local store (but the 16 KB below sp) and the registers 0x16B0 on
 * reads (r1, r84, r90; r80-r101 come back from the frame at 0x0D18's return) compared, and the job goes on from the
 * lifted run's state. Thread-local marks, read only in verify mode. */
static SPU_THREAD_LOCAL spu_context* t_l5_stop;   /* 0x16B0 returns instead of running on */
static SPU_THREAD_LOCAL spu_context* t_l5_ref;    /* 0x14D8 runs the lifted loop */
static void l5_run_pending(spu_context* ctx)
{
    void (**const tr)(spu_context*) = ctx->tramp_slot ? ctx->tramp_slot : &g_spu_trampoline_fn;
    while (*tr) { void (*fn)(spu_context*) = *tr; *tr = 0; fn(ctx); }
}
static void img5_loop_verify(spu_context* ctx)
{
    nf_state** st = nf_vw_states(ctx);
    if (!st) { SPU_DIRECT(ctx, 0x14D8, J5(000014D8_lifted)); }
    const uint32_t sp0 = spu_pref_ld(&ctx->gpr[1]) & SPU_LS_MASK;
    nf_save(ctx, st[0]);
    t_l5_stop = ctx;
    t_l5_ref = ctx;   /* the native's fallback (an object handed to the lifted loop) comes back lifted too */
    img5_loop_native(ctx);
    l5_run_pending(ctx);
    const uint32_t pc_n = ctx->pc;
    nf_save(ctx, st[1]);
    nf_load(ctx, st[0]);
    t_l5_ref = ctx;
    J5(000014D8_lifted)(ctx);
    l5_run_pending(ctx);
    t_l5_ref = NULL;
    t_l5_stop = NULL;
    nf_checked(NF_LOOP5);
    const uint32_t lo = sp0 > NF_VW_STACK ? sp0 - NF_VW_STACK : 0;
    unsigned nq = 0;
    uint32_t first = 0;
    for (uint32_t a = 0; a < SPU_LS_SIZE; a += 16) {
        if (a >= lo && a < sp0) continue;
        if (memcmp(ctx->ls + a, st[1]->ls + a, 16)) { if (!nq) first = a; nq++; }
    }
    static const int k_live[3] = { 1, 84, 90 };
    int rbad = -1;
    for (int i = 0; i < 3 && rbad < 0; i++)
        if (memcmp(&ctx->gpr[k_live[i]], &st[1]->gpr[k_live[i]], 16)) rbad = k_live[i];
    if (rbad < 0 && (((ctx->pc ^ pc_n) & SPU_LS_MASK) || (ctx->pc & SPU_LS_MASK) != 0x16B0u)) rbad = 128;
    if (nq || rbad >= 0) {
        s_nf_differ[NF_LOOP5]++;
        if (s_nf_logged < 12u) {
            s_nf_logged++;
            if (nq) {
                const uint32_t* w = (const uint32_t*)(ctx->ls + first);
                const uint32_t* g = (const uint32_t*)(st[1]->ls + first);
                fprintf(stderr, "[native] %s differs: %u quadwords of local store (sp 0x%05X), first at 0x%05X: lifted "
                        "%08X %08X %08X %08X, native %08X %08X %08X %08X\n", k_nf_name[NF_LOOP5], nq, sp0, first,
                        w[0], w[1], w[2], w[3], g[0], g[1], g[2], g[3]);
            }
            if (rbad >= 0)
                fprintf(stderr, "[native] %s differs: %s %d (lifted pc 0x%05X, native 0x%05X)\n", k_nf_name[NF_LOOP5],
                        rbad == 128 ? "the exit pc" : "register", rbad, ctx->pc, pc_n);
        }
    }
    if ((ctx->pc & SPU_LS_MASK) != 0x16B0u) return;   /* not seen: the lifted loop left elsewhere (a halt) */
    SPU_DIRECT(ctx, 0x16B0, J5(000016B0_lifted));
}

void J5(000014D8)(spu_context* ctx)
{
    const int m = nf_m(NF_LOOP5);
    if (t_l5_ref == ctx) { SPU_DIRECT(ctx, 0x14D8, J5(000014D8_lifted)); }   /* a verify's reference run's next object */
    s_nf_calls[NF_LOOP5]++;
    /* hw64's A/B (the loop lifted as hw58 ran it) answered: native 0.70 ms a job, lifted 1.68; native +1 to +2
     * frames a second paired. hw65's mode 2 is the fetch plans' (rsx_draw_engine.c dc_plan_get). */
    if (m == 0 || s_nf_off[NF_PLANES5] || s_nf_off[NF_CORNERS5]) { SPU_DIRECT(ctx, 0x14D8, J5(000014D8_lifted)); }
    if (m == 2) { img5_loop_verify(ctx); return; }
    {   /* hw64: one job in F360_L5_VERIFY (64; 0 none) verified on the console too, parts and one at a time in turn */
        static int every = -1;
        static volatile unsigned n;
        /* hw65: off unless asked. hw64 answered it (in parts 186 of 186 differ, one at a time 0 of 186), and its
         * run ended with an image 5 job spinning at 0x0A40: the verify restores the registers and the local store
         * between its runs, not the MFC's queue and channels */
        if (every < 0) { const char* e = getenv("F360_L5_VERIFY"); every = e ? atoi(e) : 0; }
        if (every > 0) {
            const unsigned k = __atomic_add_fetch(&n, 1u, __ATOMIC_RELAXED);
            if (k % (unsigned)every == 0u) {
                const int way = (int)((k / (unsigned)every) & 1u);   /* 0 parts, 1 one at a time */
                const unsigned long long bad0 = s_nf_differ[NF_LOOP5];
                t_l5_force = way ? 2 : 1;
                img5_loop_verify(ctx);
                t_l5_force = 0;
                s_l5_vf_n[way]++;
                if (s_nf_differ[NF_LOOP5] != bad0) s_l5_vf_bad[way]++;
                return;
            }
        }
    }
    img5_loop_native(ctx);
}
/* 0x16B0 (the PUTs after the loop) stays lifted; here only verify mode's stop */
void J5(000016B0)(spu_context* ctx)
{
    if (__builtin_expect(t_l5_stop == ctx, 0)) { ctx->pc = 0x16B0; return; }   /* hw64: the sampled verify's too */
    SPU_DIRECT(ctx, 0x16B0, J5(000016B0_lifted));
}

/* ---- image 4: a test of the main function's hit path (PC, F360_NATIVE_HITTEST=1 with F360_NATIVE_JOBS=2) ----------
 * The PC's routes give image 4 no hits (hw57: 262808 triangles, 0 hits in the tutorial), so verify mode never ran the
 * per-hit code. With the test on, 0x2B18 (the set-up's read of the job's buffers, called once by both the native and the
 * lifted main) is followed by a rewrite of the first two triangles: a large triangle across the middle of the job's
 * segment (io[3]'s two vectors), perpendicular to it, in both windings, so one of them passes the edge tests. Both runs
 * see the same buffers and the comparison covers the records, the ring and 0x3AF0's put. Off: 0x2B18 as it was. */
void J4(00002B18_lifted)(spu_context* ctx);
static int s_hittest = -1;
void J4(00002B18)(spu_context* ctx)
{
    if (__builtin_expect(s_hittest == 0, 1)) { J4(00002B18_lifted)(ctx); return; }
    if (s_hittest < 0) {
        const char* e = getenv("F360_NATIVE_HITTEST");
        s_hittest = (e && *e == '1') ? 1 : 0;
        if (s_hittest) fprintf(stderr, "[native] image 4 hit test: up to 20 pairs of triangles cross each job's segment\n");
        if (!s_hittest) { J4(00002B18_lifted)(ctx); return; }
    }
    const uint32_t io = spu_pref_ld(&ctx->gpr[3]) & SPU_LS_MASK, ret = spu_pref_ld(&ctx->gpr[0]);
    J4(00002B18_lifted)(ctx);
    spu_drain_call(ctx, ret);
    const u128 q1 = spu_ls_read128(ctx, io + 0x10u), q3 = spu_ls_read128(ctx, io + 0x30u), q6 = spu_ls_read128(ctx, io + 0x60u);
    const uint32_t verts = q1._u32[1] & SPU_LS_MASK, vec = q3._u32[1] & SPU_LS_MASK, lim = q6._u32[2];
    uint32_t pairs = lim / 6u;
    if (pairs > 20u) pairs = 20u;   /* more than the ring's 16 records, at mixed depths: the nearest, the ring, the cap */
    if (!pairs || verts + 96u * pairs > SPU_LS_SIZE || vec + 32u > SPU_LS_SIZE) return;
    const u128 a = spu_ls_read128(ctx, vec), b = spu_ls_read128(ctx, vec + 16u);
    double d[3], m[3], u[3], v[3];
    for (int k = 0; k < 3; k++) d[k] = (double)b._f32[k] - a._f32[k];
    const double len = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(len > 1e-6)) return;
    /* u: perpendicular to d (crossed with the axis d is least along), v = d x u */
    const double ax = fabs(d[0]), ay = fabs(d[1]), az = fabs(d[2]);
    const double e[3] = { ax <= ay && ax <= az ? 1.0 : 0.0, ay < ax && ay <= az ? 1.0 : 0.0, az < ax && az < ay ? 1.0 : 0.0 };
    u[0] = d[1] * e[2] - d[2] * e[1]; u[1] = d[2] * e[0] - d[0] * e[2]; u[2] = d[0] * e[1] - d[1] * e[0];
    const double ul = sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    for (int k = 0; k < 3; k++) u[k] /= ul;
    v[0] = (d[1] * u[2] - d[2] * u[1]) / len; v[1] = (d[2] * u[0] - d[0] * u[2]) / len; v[2] = (d[0] * u[1] - d[1] * u[0]) / len;
    const double r = 4.0 * len;
    const float w = spu_ls_read128(ctx, verts)._f32[3];
    static const double c[3][2] = { { 1.0, 0.0 }, { -0.5, 0.8660254 }, { -0.5, -0.8660254 } };
    for (uint32_t pr = 0; pr < pairs; pr++) {
        const double f = (double)((pr * 7u) % 19u + 1u) / 20.0;   /* along the segment, out of order */
        for (int k = 0; k < 3; k++) m[k] = (double)a._f32[k] + f * d[k];
        for (uint32_t t = 0; t < 2u; t++)
            for (int k = 0; k < 3; k++) {
                const int j = t ? 2 - k : k;   /* the second triangle in the other winding */
                u128 p;
                for (int i = 0; i < 3; i++) p._f32[i] = (float)(m[i] + r * (c[j][0] * u[i] + c[j][1] * v[i]));
                p._f32[3] = w;
                spu_ls_write128(ctx, verts + 96u * pr + 48u * t + 16u * (uint32_t)k, p);
            }
    }
}

/* ---- image 1 (kfjob_00538D80): the skinning loop (hw57) -------------------------------------------------------------
 * 0x06B0's vertex loop, 0x07B0-0x0A48: each vertex (stride r38) is a position and a normal, six floats at any 4-byte
 * address; each has a count of (matrix index, weight) pairs (three 4-byte arrays). The position (x, y, z, 1) and the
 * normal (x, y, z, 0) go through each matrix of positive weight (0x3D38's order) and are summed by weight, from the
 * vector at LS 0x0F20; the six floats go back in place at r24 (stride r38) by quadword inserts. hw55: blocks 0x07D0,
 * 0x08D0, 0x09B0 had 29% of image 1's samples (2.5 million jobs in hw55's 1062 s; the rest is its put at 0x0A48).
 * tools/native_jobs.py sends 0x06B0's inline copy (label 0x07B0) here; the loop's end goes on to the lifted 0x0A48 as
 * the code does. The frame slots the loop writes (r1 + 0x20 to 0x50) get their last values. Registers: 0x0A48 reads
 * r0, r1, r40, r42, r45, r46, which the loop leaves alone, and r2-r79 are the caller's scratch past the return. */
#define J1(a) kfjob_00538D80_spu_func_##a
void J1(000007B0_lifted)(spu_context* ctx);
void J1(00000A48)(spu_context* ctx);

static void img1_skin_native(spu_context* ctx)
{
    SPU_PC_HINT(ctx, 0x307B0);
    if (spu_pref_ld(&ctx->gpr[14]) == 0) { SPU_DIRECT(ctx, 0xA48, J1(00000A48)); }
    const u128 R1 = ctx->gpr[1];
    const uint32_t sp = spu_pref_ld(&R1), base = spu_pref_ld(&ctx->gpr[13]);
    uint32_t in = base, out = spu_pref_ld(&ctx->gpr[24]);
    const uint32_t stride = spu_pref_ld(&ctx->gpr[38]), n = spu_pref_ld(&ctx->gpr[41]);
    uint32_t cnt_p = spu_pref_ld(&ctx->gpr[10]) + base;
    uint32_t idx_p = spu_pref_ld(&ctx->gpr[15]) + base;
    uint32_t wt_p = spu_pref_ld(&ctx->gpr[6]) + base;
    const uint32_t mats = spu_pref_ld(&ctx->gpr[31]);
    const u128 one = spu_ilhu(0x3F80), zero = spu_fsmbi(0x0), izero = spu_il(0);
    const u128 c0 = spu_cwd(R1, 0), c4 = spu_cwd(R1, 4), c8 = spu_cwd(R1, 8), c12 = spu_cwd(R1, 12);
    img4_mat m;
    m.mx = spu_ila(0x10203);
    m.my = spu_iohl(spu_ilhu(0x405), 0x607);
    m.mz = spu_iohl(spu_ilhu(0x809), 0xA0B);
    m.mw = spu_iohl(spu_ilhu(0xC0D), 0xE0F);
    u128 pos4 = spu_ls_read128(ctx, sp + 0x20u), nrm4 = spu_ls_read128(ctx, sp + 0x30u), last_p = pos4, last_n = nrm4;
    int any_w = 0;
    for (uint32_t i = 0;;) {
        /* 0x07D8 */
        const u128 qin = nf_u32q(in);
        pos4 = spu_shufb(spu_rotqby(spu_ls_read128(ctx, in), qin), pos4, c0);
        pos4 = spu_shufb(spu_rotqby(spu_ls_read128(ctx, in + 4u), spu_ai(qin, 4)), pos4, c4);
        pos4 = spu_shufb(spu_rotqby(spu_ls_read128(ctx, in + 8u), spu_ai(qin, 8)), pos4, c8);
        pos4 = spu_shufb(one, pos4, c12);
        nrm4 = spu_shufb(spu_rotqby(spu_ls_read128(ctx, in + 12u), spu_ai(qin, 12)), nrm4, c0);
        nrm4 = spu_shufb(spu_rotqby(spu_ls_read128(ctx, in + 16u), qin), nrm4, c4);
        nrm4 = spu_shufb(spu_rotqby(spu_ls_read128(ctx, in + 20u), spu_ai(qin, 20)), nrm4, c8);
        nrm4 = spu_shufb(zero, nrm4, c12);
        u128 accp = spu_ls_read128(ctx, 0xF20u), accn = accp;
        const u128 cq = spu_rotqby(spu_ls_read128(ctx, cnt_p), nf_u32q(cnt_p));
        const uint32_t cnt = spu_pref_ld(&cq);
        if (cnt) {
            for (uint32_t j = 0; j != cnt; j++) {   /* 0x08D0 */
                const u128 iq = spu_rotqby(spu_ls_read128(ctx, idx_p), nf_u32q(idx_p));
                const u128 w = spu_rotqby(spu_ls_read128(ctx, wt_p), nf_u32q(wt_p));
                idx_p += 4u;
                wt_p += 4u;
                if (!i4_pref(spu_fcgt(w, izero))) continue;
                const uint32_t mat = mats + (spu_pref_ld(&iq) << 6);
                for (uint32_t k = 0; k < 4u; k++) m.r[k] = spu_ls_read128(ctx, mat + 16u * k);
                const u128 ws = spu_shufb(w, w, m.mx);
                last_p = img4_vecmat_m(&m, pos4);
                accp = spu_fma(last_p, ws, accp);
                last_n = img4_vecmat_m(&m, nrm4);
                accn = spu_fma(last_n, ws, accn);
                any_w = 1;
            }
        }
        /* 0x09B0 */
        const u128 qo = nf_u32q(out);
        const u128 o0 = spu_cwd(qo, 0), o4 = spu_cwd(qo, 4), o8 = spu_cwd(qo, 8), o12 = spu_cwd(qo, 12);
        spu_ls_write128(ctx, out, spu_shufb(accp, spu_ls_read128(ctx, out), o0));
        spu_ls_write128(ctx, out + 4u, spu_shufb(spu_rotqbyi(accp, 4), spu_ls_read128(ctx, out + 4u), o4));
        spu_ls_write128(ctx, out + 8u, spu_shufb(spu_rotqbyi(accp, 8), spu_ls_read128(ctx, out + 8u), o8));
        spu_ls_write128(ctx, out + 12u, spu_shufb(accn, spu_ls_read128(ctx, out + 12u), o12));
        spu_ls_write128(ctx, out + 16u, spu_shufb(spu_rotqbyi(accn, 4), spu_ls_read128(ctx, out + 16u), o0));
        spu_ls_write128(ctx, out + 20u, spu_shufb(spu_rotqbyi(accn, 8), spu_ls_read128(ctx, out + 20u), o4));
        i++;
        cnt_p += 4u;
        if (i == n) break;
        in += stride;
        out += stride;
    }
    spu_ls_write128(ctx, sp + 0x20u, pos4);
    spu_ls_write128(ctx, sp + 0x30u, nrm4);
    if (any_w) {
        spu_ls_write128(ctx, sp + 0x40u, last_p);
        spu_ls_write128(ctx, sp + 0x50u, last_n);
    }
    SPU_DIRECT(ctx, 0xA48, J1(00000A48));
}

void J1(000007B0)(spu_context* ctx)
{
    const int m = nf_m(NF_SKIN1);
    s_nf_calls[NF_SKIN1]++;
    if (m == 0) { J1(000007B0_lifted)(ctx); return; }
    if (m == 2) { nf_verify_whole(ctx, NF_SKIN1, img1_skin_native, J1(000007B0_lifted)); return; }
    img1_skin_native(ctx);
}

/* ---- image 1, the whole job (hw70) ------------------------------------------------------------------------------------
 * Its main (0x06B0), past the descriptor's header (48 bytes), input list and cache list: the output's address, the
 * vertices' stride, their count, and the counts', matrix indices' and weights' places in the input. The cache list's
 * one entry is the matrices. The result is one PUT of stride * count bytes. Run on guest memory itself (f360_skin.h) by
 * the thread that walks the chain (cellSpurs.c jc_run_list). F360_SKIN=0: the lifted job. F360_SKIN_CHECK=1: both, the
 * lifted job's result kept, the two compared. */
extern int (*g_spurs_job_natives[6])(uint32_t job_ea, const uint8_t* desc, uint32_t size_desc);
extern void (*g_spurs_job_native_report)(void);
extern uint32_t g_spurs_job_native_bins[6];
extern void (*g_spu_put_pre_hook)(uint32_t ea, uint32_t size);
extern int spu_workload_dispatch_job(const uint8_t* image, uint32_t image_size, uint32_t job_ea, uint32_t desc_size);
enum { SKIN_IN_MAX = 49152, SKIN_LISTS = 16 };
static unsigned long long s_sk_jobs, s_sk_verts, s_sk_ticks, s_sk_timed, s_sk_gather, s_sk_odd, s_sk_no[8];
static unsigned long long s_sk_chk, s_sk_bad, s_sk_gap;
static float s_sk_worst;
static int s_sk_check;
static inline uint32_t sk_w(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static inline unsigned long long sk_ticks(void)
{
#if defined(__powerpc64__) || defined(__powerpc__)
    return __builtin_ppc_get_timebase();
#else
    return 0;
#endif
}
static int sk_no(int why) { s_sk_no[why]++; return 0; }
static int sk_apart(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) { return a + an <= b || b + bn <= a; }

/* the input's pieces side by side, as the SPU has them, where they are not so in memory */
static __attribute__((noinline)) void sk_gathered(f360_skin_t* s, const uint8_t* d, uint32_t nl, const uint32_t* off,
                                                  uint32_t* odd)
{
    uint8_t buf[SKIN_IN_MAX + 16] __attribute__((aligned(16)));
    uint32_t at = 0;
    for (uint32_t i = 0; i < nl; i++) {
        const uint32_t sz = sk_w(d + 0x30u + 8u * i) & 0x7FFFu;
        memcpy(buf + at, vm_base + sk_w(d + 0x34u + 8u * i), sz);
        at += (sz + 15u) & ~15u;
    }
    s->in = buf; s->cnt = buf + off[0]; s->idx = buf + off[1]; s->wt = buf + off[2];
    *odd = f360_skin_run(s);
}
/* where the input's bytes from o on lie in memory, and how many of them there: the piece o falls in */
static inline const uint8_t* sk_at(const uint8_t* d, uint32_t nl, uint32_t o, uint32_t* room)
{
    uint32_t at = 0;
    for (uint32_t i = 0; i < nl; i++) {
        const uint32_t sz = sk_w(d + 0x30u + 8u * i) & 0x7FFFu;
        if (o - at < sz) { *room = sz - (o - at); return vm_base + sk_w(d + 0x34u + 8u * i) + (o - at); }
        at += (sz + 15u) & ~15u;
    }
    *room = 0;
    return NULL;
}
/* out: where the result goes (NULL: its own place). 1: done; 0: left to the lifted job */
static int sk_job(const uint8_t* d, uint32_t dsz, uint8_t* out, uint32_t* oea, uint32_t* obytes, uint32_t* ostride)
{
    const uint32_t dl = (uint32_t)d[10] << 8 | d[11], cdl = sk_w(d + 36), nl = dl / 8u;
    const uint32_t at = 0x30u + dl + cdl;
    if ((dl & 7u) || !nl || nl > SKIN_LISTS || cdl < 8u || cdl > 32u || at + 24u > dsz) return sk_no(0);
    const uint32_t ea = sk_w(d + at), stride = sk_w(d + at + 4u), n = sk_w(d + at + 8u);
    const uint32_t off[3] = { sk_w(d + at + 12u), sk_w(d + at + 16u), sk_w(d + at + 20u) };
    *oea = ea; *obytes = n * stride; *ostride = stride;
    if (!n) return 1;
    if (stride < 24u || (stride & 3u) || n > 16384u / stride || (ea & 15u)) return sk_no(1);
    const uint32_t mats = sk_w(d + 0x30u + dl + 4u), msz = sk_w(d + 0x30u + dl);
    if ((mats & 15u) || msz < 64u || msz > 65536u || !mfc_ea_range_committed(mats, msz)) return sk_no(2);
    uint32_t total = 0;
    for (uint32_t i = 0; i < nl; i++) {
        const uint32_t sz = sk_w(d + 0x30u + 8u * i) & 0x7FFFu, p = sk_w(d + 0x34u + 8u * i);
        if (!sz || !p || !mfc_ea_range_committed(p, sz)) return sk_no(3);
        if (!out && !sk_apart(p, sz, ea, n * stride)) return sk_no(4);
        total += (sz + 15u) & ~15u;
    }
    if (total > SKIN_IN_MAX || n * stride > total || ((off[0] | off[1] | off[2]) & 3u) || off[0] > total ||
        4u * n > total - off[0] || off[1] >= total || off[2] >= total) return sk_no(5);
    if (!out && (!sk_apart(mats, msz, ea, n * stride) || !mfc_ea_range_committed(ea, n * stride))) return sk_no(6);
    f360_skin_t s;
    s.mats = vm_base + mats; s.nmat = msz / 64u; s.n = n; s.stride = stride;
    s.out = out ? out : vm_base + ea;
    /* hw56: tracked pages opened first, and the frame noted for who keeps copies of this memory */
    if (!out && g_spu_put_pre_hook) g_spu_put_pre_hook(ea, (n * stride + 15u) & ~15u);
    /* the game gives the four as pieces of their own, read where they lie; an influence past its piece: all gathered */
    uint32_t odd = 0, rv, rc, ri, rw;
    s.in = sk_at(d, nl, 0, &rv); s.cnt = sk_at(d, nl, off[0], &rc);
    s.idx = sk_at(d, nl, off[1], &ri); s.wt = sk_at(d, nl, off[2], &rw);
    int whole = s.in && s.cnt && s.idx && s.wt && rv >= n * stride - (stride - 24u) && rc >= 4u * n;
    if (whole) {
        s.ninf = (ri < rw ? ri : rw) / 4u;
        __builtin_prefetch(s.in); __builtin_prefetch(s.cnt); __builtin_prefetch(s.idx); __builtin_prefetch(s.wt);
        __builtin_prefetch(s.mats); __builtin_prefetch(s.out, 1); __builtin_prefetch(s.in + 128); __builtin_prefetch(s.mats + 128);
        odd = f360_skin_run(&s);
        if (odd & 1u) whole = 0;
    }
    if (!whole) {
        ri = (total - off[1]) / 4u; rw = (total - off[2]) / 4u;
        s.ninf = ri < rw ? ri : rw;
        s_sk_gather++;
        sk_gathered(&s, d, nl, off, &odd);
    }
    if (odd) s_sk_odd++;
    s_sk_jobs++; s_sk_verts += n;
    return 1;
}
static __attribute__((noinline)) int sk_check(uint32_t job_ea, const uint8_t* d, uint32_t dsz)
{
    uint8_t mine[16384 + 16] __attribute__((aligned(16)));
    uint32_t ea, bytes, stride;
    memset(mine, 0, sizeof mine);
    if (!sk_job(d, dsz, mine, &ea, &bytes, &stride)) return 0;
    spu_workload_dispatch_job(vm_base + (sk_w(d + 4) & ~7u), ((uint32_t)d[8] << 8 | d[9]) << 4, job_ea, dsz);
    float big = 1e-6f, far = 0.0f;
    uint32_t worst = 0;
    for (uint32_t o = 0; o < bytes; o += 4u) {
        const uint32_t a = sk_w(mine + o), b = sk_w(vm_base + ea + o);
        if (o % stride >= 24u) { if (b) s_sk_gap++; continue; }
        float x, y;
        memcpy(&x, &a, 4); memcpy(&y, &b, 4);
        if (fabsf(y) > big) big = fabsf(y);
        const float e = fabsf(x - y);
        if (!(e <= far)) { far = e; worst = o; }
    }
    s_sk_chk++;
    if (!(far <= s_sk_worst * big)) s_sk_worst = far / big;
    if (!(far <= 1e-4f * big)) {
        if (s_sk_bad++ < 12u)
            fprintf(stderr, "[skin] job %08X: %u bytes at %08X, stride %u: float %u of vertex %u: mine %08X, the job's "
                    "%08X; the largest %g\n", job_ea, bytes, ea, stride, worst % stride / 4u, worst / stride,
                    sk_w(mine + worst), sk_w(vm_base + ea + worst), big);
    }
    return 1;
}
/* F360_SKIN_DUMP=<file>: one job in 7, 400 of them, its descriptor, input, matrices and result, for skin_test.c */
static void sk_dump(const uint8_t* d, uint32_t dsz)
{
    static FILE* f; static int st; static unsigned seen, kept;
    if (!st) { const char* e = getenv("F360_SKIN_DUMP"); st = 1; if (e && *e) f = fopen(e, "wb"); }
    if (!f || seen++ % 7u || kept >= 400u) return;
    const uint32_t dl = (uint32_t)d[10] << 8 | d[11], at = 0x30u + dl + sk_w(d + 36), cb = 0x30u + dl;
    if (at + 24u > dsz) return;
    const uint32_t ea = sk_w(d + at), bytes = sk_w(d + at + 4u) * sk_w(d + at + 8u), dn = dsz;
    if (!bytes || bytes > 16384u) return;
    fwrite(&dn, 4, 1, f); fwrite(d, 1, dn, f);
    for (uint32_t i = 0; i < dl / 8u; i++) fwrite(vm_base + sk_w(d + 0x34u + 8u * i), 1, sk_w(d + 0x30u + 8u * i) & 0x7FFFu, f);
    fwrite(vm_base + sk_w(d + cb + 4u), 1, sk_w(d + cb), f);
    fwrite(vm_base + ea, 1, bytes, f);
    if (++kept == 400u) { fclose(f); f = NULL; fprintf(stderr, "[skin] 400 jobs written\n"); }
}
static int f360_skin_job(uint32_t job_ea, const uint8_t* desc, uint32_t size_desc)
{
    static int on = -1;
    if (__builtin_expect(on < 0, 0)) {   /* here, once */
        const char* e = getenv("F360_SKIN");
        const char* c = getenv("F360_SKIN_CHECK");
        s_sk_check = c && *c == '1';
        on = !(e && *e == '0');
    }
    if (!on || size_desc < 0x30u) return 0;
    if (__builtin_expect(s_sk_check, 0)) {
        static __thread int in_check;   /* the check's own run of the lifted job does not come back here */
        if (in_check) return 0;
        uint8_t d[512] __attribute__((aligned(16)));
        const uint32_t dsz = size_desc < sizeof d ? size_desc : (uint32_t)sizeof d;
        memcpy(d, desc, dsz);
        in_check = 1;
        const int r = sk_check(job_ea, d, size_desc);
        in_check = 0;
        if (r) sk_dump(d, dsz);
        return r;
    }
    uint32_t a, b, c;
    const int timed = !(s_sk_jobs & 15u);
    const unsigned long long t0 = timed ? sk_ticks() : 0;
    const int r = sk_job(desc, size_desc, NULL, &a, &b, &c);
    if (timed && r) { s_sk_ticks += sk_ticks() - t0; s_sk_timed++; }
    return r;
}
/* ---- image 4, its whole job (hw74): f360_ray.h -------------------------------------------------------------------
 * The descriptor past its header: the input list (the triangles), the cache list (the matrices, the line's ends, the box),
 * then the first vertex's number, the vertices, and the output's address and size. Run at once by whoever walks the chain
 * (cellSpurs.c jc_quick): less than handing it over takes. F360_RAY=0: the lifted job; F360_RAY_CHECK=1: both, the lifted
 * job's result kept, the two compared. */
extern int (*g_spurs_job_quick)(uint32_t job_ea, const uint8_t* desc, uint32_t size_desc);
extern uint32_t g_spurs_job_quick_bin;
static unsigned long long s_ry_jobs, s_ry_tris, s_ry_hits, s_ry_ticks, s_ry_timed, s_ry_no[4], s_ry_chk, s_ry_chk_hits, s_ry_bad;
static float s_ry_worst;
static int ry_no(int why) { s_ry_no[why]++; return -1; }
static int ry_job(const uint8_t* d, uint32_t dsz, uint8_t* ring, uint32_t* oea)   /* the hits, or -1: left to the lifted job */
{
    const uint32_t dl = (uint32_t)d[10] << 8 | d[11], cdl = sk_w(d + 36), nl = dl / 8u, cl = 0x30u + dl, at = cl + cdl;
    if ((dl & 7u) || !nl || cdl != 24u || at + 16u > dsz) return ry_no(0);
    f360_ray_t r;
    const uint32_t v = sk_w(d + 0x34u), m = sk_w(d + cl + 4u), e = sk_w(d + cl + 12u), b = sk_w(d + cl + 20u);
    uint32_t bytes = 0;
    for (uint32_t i = 0; i < nl; i++) {   /* a long list's pieces: only one after another in memory */
        if (sk_w(d + 0x34u + 8u * i) != v + bytes) return ry_no(1);
        bytes += sk_w(d + 0x30u + 8u * i) & 0x7FFFu;
    }
    r.first = sk_w(d + at); r.n = sk_w(d + at + 4u); *oea = sk_w(d + at + 8u);
    if (((v | m | e | b | *oea) & 15u) || sk_w(d + cl) < 256u || sk_w(d + cl + 8u) < 32u || sk_w(d + cl + 16u) < 32u ||
        r.n % 3u || r.n > bytes / 16u || sk_w(d + at + 12u) < F360_RAY_RING * F360_RAY_REC) return ry_no(2);
    if (!mfc_ea_range_committed(m, 256u) || !mfc_ea_range_committed(e, 32u) || !mfc_ea_range_committed(b, 32u) ||
        (bytes && !mfc_ea_range_committed(v, bytes))) return ry_no(3);
    r.mats = vm_base + m; r.ends = vm_base + e; r.box = vm_base + b; r.v = vm_base + v;
    __builtin_prefetch(r.v); __builtin_prefetch(r.v + 128); __builtin_prefetch(r.box);
    uint32_t tris;
    const uint32_t hits = f360_ray_run(&r, ring, &tris);
    s_ry_jobs++; s_ry_tris += tris; s_ry_hits += hits;
    return (int)hits;
}
static __attribute__((noinline)) int ry_check(uint32_t job_ea, const uint8_t* d, uint32_t dsz)
{
    enum { ALL = F360_RAY_RING * F360_RAY_REC };
    uint8_t mine[ALL] __attribute__((aligned(16))), was[ALL];
    uint32_t ea = 0;
    memset(mine, 0, sizeof mine);
    const int h = ry_job(d, dsz, mine, &ea);
    if (h < 0) return 0;
    const int seen = mfc_ea_range_committed(ea, ALL);
    if (seen) { memcpy(was, vm_base + ea, ALL); for (uint32_t k = 0; k < F360_RAY_RING; k++) vm_base[ea + k * F360_RAY_REC + 92u] = 0; }
    spu_workload_dispatch_job(vm_base + (sk_w(d + 4) & ~7u), ((uint32_t)d[8] << 8 | d[9]) << 4, job_ea, dsz);
    if (!seen) return 1;
    uint32_t theirs = 0, bad = 0, wf = 0;
    float far = 0.0f;
    for (uint32_t k = 0; k < F360_RAY_RING; k++) {
        uint8_t* const o = vm_base + ea + k * F360_RAY_REC;
        const uint8_t* const p = mine + k * F360_RAY_REC;
        if (o[92] != 1u) { o[92] = was[k * F360_RAY_REC + 92u]; continue; }
        theirs++;
        if (sk_w(o + 88) != sk_w(p + 88)) { bad |= 2u; continue; }
        for (uint32_t w = 0; w < 22u; w++) {
            float x, y;
            const uint32_t a = sk_w(p + 4u * w), b = sk_w(o + 4u * w);
            memcpy(&x, &a, 4); memcpy(&y, &b, 4);
            const float g = fabsf(x - y) / (1.0f + fabsf(y));
            if (!(g <= far)) { far = g; wf = k * 100u + w; }
        }
    }
    if (theirs != (uint32_t)(h < 16 ? h : 16)) bad |= 1u;
    if (!(far <= 1e-3f)) bad |= 4u;
    s_ry_chk++; s_ry_chk_hits += theirs;
    if (!(far <= s_ry_worst)) s_ry_worst = far;
    if (bad && s_ry_bad++ < 12u)
        fprintf(stderr, "[ray] job %08X: %d hits here, %u there; %s; the furthest float %g (record and word %u)\n", job_ea, h,
                theirs, bad & 2u ? "other triangles" : "the same triangles", (double)far, wf);
    return 1;
}
static int f360_ray_job(uint32_t job_ea, const uint8_t* desc, uint32_t size_desc)
{
    static int on = -1;
    if (__builtin_expect(on < 0, 0)) {
        const char* e = getenv("F360_RAY");
        const char* c = getenv("F360_RAY_CHECK");
        on = e && *e == '0' ? 0 : c && *c == '1' ? 2 : 1;
    }
    if (!on || size_desc < 0x30u) return 0;
    if (on == 2) return ry_check(job_ea, desc, size_desc);
    uint8_t ring[F360_RAY_RING * F360_RAY_REC] __attribute__((aligned(16)));
    uint32_t ea = 0;
    const int timed = !(s_ry_jobs & 15u);
    const unsigned long long t0 = timed ? sk_ticks() : 0;
    const int h = ry_job(desc, size_desc, ring, &ea);
    if (h < 0) return 0;
    if (h) {
        const uint32_t n = (uint32_t)(h < F360_RAY_RING ? h : F360_RAY_RING) * F360_RAY_REC;
        if (g_spu_put_pre_hook) g_spu_put_pre_hook(ea, n);
        memcpy(vm_base + ea, ring, n);
    }
    if (timed) { s_ry_ticks += sk_ticks() - t0; s_ry_timed++; }
    return 1;
}
static void f360_ray_brief(void)
{
    static unsigned long long j0, t0, h0;
    const unsigned long long j = s_ry_jobs - j0;
    fprintf(stderr, "[jobprof] image 4 by the kernel (hw74, F360_RAY): %llu jobs since the last, %.1f triangles a job, %llu hits, "
            "%.2f us a job by one in 16; since the start left to the lifted job: %llu %llu %llu %llu\n", j,
            j ? (double)(s_ry_tris - t0) / (double)j : 0.0, s_ry_hits - h0,
            s_ry_timed ? (double)s_ry_ticks / 49.875 / (double)s_ry_timed : 0.0, s_ry_no[0], s_ry_no[1], s_ry_no[2], s_ry_no[3]);
    j0 = s_ry_jobs; t0 = s_ry_tris; h0 = s_ry_hits; s_ry_ticks = s_ry_timed = 0;
    if (s_ry_chk)
        fprintf(stderr, "[jobprof] image 4 checked against the lifted job: %llu jobs, %llu records, %llu jobs differ, the furthest "
                "float %.2g\n", s_ry_chk, s_ry_chk_hits, s_ry_bad, (double)s_ry_worst);
}
/* ---- images 8 and 7, their whole jobs (hw75): f360_mtx.h --------------------------------------------------------------
 * Past the header, the input list and the cache list. Image 8 (0x0055FA00), the placings: how many, the matrices' address
 * and bytes; its input the objects' addresses. An object's first two words: its placing's address, or how far past the
 * object it lies. Image 7 (0x0055E480), records through matrices: the output's address, the records', how many, whether the
 * results are turned (48 bytes instead of 64), and where in the input the records' numbers stand (0: 0, 1, 2...); its input
 * starts with the matrices, by the same numbers. F360_MTX=0: the lifted jobs; F360_MTX_CHECK=1: both, the lifted one's
 * result kept, the two compared. */
typedef struct { unsigned long long jobs, n, ticks, timed, no[5], chk, bad, j0, n0; float worst; } mx_t;
static mx_t s_mx[3];   /* images 8, 7 and 2; counted by whoever runs the job: roughly */
static const int k_mx_image[3] = { 8, 7, 2 };
static unsigned long long s_mx_odd[6];   /* image 2's nodes by what else they need: type 3, type 4, the three bindings; nodes */
enum { MX_MAX = 256 };
/* a transfer starts at 16 bytes, a list at any 4: the job's last argument word has a byte for each input piece, from the
 * lowest, whose low four bits are where in its first 16 bytes the piece starts */
static inline uint32_t mx_first(const uint8_t* word, uint32_t piece) { return sk_w(word) >> (8u * piece) & 12u; }
static int mx_no(mx_t* x, int why) { x->no[why]++; return 0; }
static int mx_place(const uint8_t* d, uint32_t dsz, uint8_t* out, uint32_t* oea, uint32_t* obytes)
{
    mx_t* const x = &s_mx[0];
    const uint32_t dl = (uint32_t)d[10] << 8 | d[11], at = 0x30u + dl + sk_w(d + 36), nl = dl / 8u;
    if ((dl & 7u) || !nl || nl > SKIN_LISTS || at + 12u > dsz) return mx_no(x, 0);
    const uint32_t n = sk_w(d + at), ea = sk_w(d + at + 4u);
    uint32_t room;
    *oea = ea; *obytes = 64u * n;
    if (!n || n > MX_MAX || (ea & 15u) || sk_w(d + at + 8u) != 64u * n || !mfc_ea_range_committed(ea, 64u * n)) return mx_no(x, 1);
    const uint8_t* const list = at + 20u > dsz ? NULL : sk_at(d, nl, mx_first(d + at + 16u, 0), &room);
    if (!list || room < 4u * n || !mfc_ea_range_committed((uint32_t)(list - vm_base), 4u * n)) return mx_no(x, 2);
    uint8_t* const to = out ? out : vm_base + ea;
    if (!out && g_spu_put_pre_hook) g_spu_put_pre_hook(ea, 64u * n);
    for (uint32_t i = 0; i < n; i += 8u) {   /* eight at a time: the objects fetched, the placings fetched, the matrices made */
        const uint32_t e = i + 8u < n ? i + 8u : n;
        const uint8_t* t[8];
        for (uint32_t k = i; k < e; k++) { __builtin_prefetch(vm_base + sk_w(list + 4u * k)); __builtin_prefetch(to + 64u * k, 1); }
        for (uint32_t k = i; k < e; k++) {
            const uint32_t o = sk_w(list + 4u * k);
            if (!o || (o & 15u) || !mfc_ea_range_committed(o, 16u)) return mx_no(x, 3);
            const uint32_t w1 = sk_w(vm_base + o + 4u), s = w1 ? o + w1 : sk_w(vm_base + o);
            if (!s || (s & 15u) || !mfc_ea_range_committed(s, 224u) || (!out && !sk_apart(s, 224u, ea, 64u * n))) return mx_no(x, 4);
            t[k - i] = vm_base + s;
            __builtin_prefetch(t[k - i]); __builtin_prefetch(t[k - i] + 0xC4);
        }
        for (uint32_t k = i; k < e; k++) mtx_place(to + 64u * k, t[k - i]);
    }
    x->jobs++; x->n += n;
    return 1;
}
static int mx_through(const uint8_t* d, uint32_t dsz, uint8_t* out, uint32_t* oea, uint32_t* obytes)
{
    mx_t* const x = &s_mx[1];
    const uint32_t dl = (uint32_t)d[10] << 8 | d[11], at = 0x30u + dl + sk_w(d + 36), nl = dl / 8u;
    if ((dl & 7u) || !nl || nl > SKIN_LISTS || at + 20u > dsz) return mx_no(x, 0);
    const uint32_t ea = sk_w(d + at), rec = sk_w(d + at + 4u), n = sk_w(d + at + 8u), turned = sk_w(d + at + 12u) == 1u;
    const uint32_t li = sk_w(d + at + 16u), sz = turned ? 48u : 64u;
    uint32_t rl, rm;
    *oea = ea; *obytes = sz * n;
    if (!n || n > MX_MAX || ((ea | rec) & 15u) || !mfc_ea_range_committed(ea, sz * n)) return mx_no(x, 1);
    const uint8_t* const list = li ? sk_at(d, nl, li, &rl) : NULL;
    const uint8_t* const mats = sk_at(d, nl, 0, &rm);
    if (!mats || ((uintptr_t)mats & 15u) || (li && (!list || rl < 4u * n))) return mx_no(x, 2);
    if (!out && !sk_apart((uint32_t)(mats - vm_base), rm, ea, sz * n)) return mx_no(x, 3);
    uint8_t* const to = out ? out : vm_base + ea;
    if (!out && g_spu_put_pre_hook) g_spu_put_pre_hook(ea, sz * n);
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t k = list ? sk_w(list + 4u * i) : i, r = rec + 128u + 224u * k;
        if (i + 2u < n) {
            const uint32_t k2 = list ? sk_w(list + 4u * i + 8u) : i + 2u;
            __builtin_prefetch(vm_base + rec + 128u + 224u * k2);
            __builtin_prefetch(mats + 64u * k2);
            __builtin_prefetch(to + sz * (i + 2u), 1);
        }
        if (64u * k + 64u > rm || !mfc_ea_range_committed(r, 64u) || (!out && !sk_apart(r, 64u, ea, sz * n))) return mx_no(x, 4);
        mtx_mul(to + sz * i, vm_base + r, mats + 64u * k, (int)turned);
    }
    x->jobs++; x->n += n;
    return 1;
}
/* Image 2 (0x00539E80), a skeleton's nodes: each one's matrix through its parent's. Input pieces: the nodes' own matrices,
 * the results (in and out: a parent may be an earlier job's), the nodes' addresses, the bindings' addresses. Past them: how
 * many, a number, the results' address, a size, where the first, third and fourth piece start (mx_first). A node's first two words name its 224-byte record as an object's above; in it
 * +0xC4 the type (past 2: an IK chain's or an effector's), +0xC6 the parent (-1: none), +0xD2, +0xD4, +0xD8 what binds its
 * place, its turn and its aim (-1: nothing; f360_bind.h). A job with a node of type 3 or 4 is left to the lifted one. */
typedef struct { uint32_t a, w, p; uint8_t n, kind; uint16_t node; } mx_bind;   /* one binding: its lists, its aim's numbers */
enum { MX_BINDS = 192 };
/* the binding numbered k (its 16-byte head names its 32-byte record as a node's does): read and checked. 0: not one of ours */
static int mx_bind_of(mx_bind* b, uint32_t list, uint32_t lsz, uint32_t k, uint32_t sz, int kind, uint32_t node)
{
    if (4u * k + 4u > lsz) return 0;
    const uint32_t o = sk_w(vm_base + list + 4u * k);
    if (!o || (o & 15u) || !mfc_ea_range_committed(o, 16u)) return 0;
    const uint32_t w1 = sk_w(vm_base + o + 4u), h = w1 ? o + w1 : sk_w(vm_base + o);
    if (!h || (h & 15u) || !mfc_ea_range_committed(h, 32u)) return 0;
    const uint8_t* const r = vm_base + h;
    b->n = r[6]; b->kind = (uint8_t)kind; b->node = (uint16_t)node;
    b->a = h + sk_w(r + 12); b->w = h + sk_w(r + 16); b->p = kind == 2 ? h + sk_w(r + 20) : 0u;
    if (!b->n || ((b->a | b->w | b->p) & 3u) || !mfc_ea_range_committed(b->a, 4u * b->n) || !mfc_ea_range_committed(b->w, 4u * b->n)) return 0;
    for (uint32_t i = 0; i < b->n; i++) if (sk_w(vm_base + b->a + 4u * i) >= sz / 64u) return 0;
    if (kind == 2) {
        if (!mfc_ea_range_committed(b->p, 80u)) return 0;
        const uint32_t how = sk_w(vm_base + b->p + 0x40u);
        if (how > 3u || (how >= 2u && sk_w(vm_base + b->p + 0x44u) >= sz / 64u)) return 0;
    }
    return 1;
}
static int mx_nodes(const uint8_t* d, uint32_t dsz, uint8_t* out, uint32_t* oea, uint32_t* obytes)
{
    mx_t* const x = &s_mx[2];
    const uint32_t dl = (uint32_t)d[10] << 8 | d[11], at = 0x30u + dl + sk_w(d + 36);
    if (dl != 32u || at + 20u > dsz) return mx_no(x, 0);
    const uint32_t n = sk_w(d + at), ea = sk_w(d + at + 8u), sz = sk_w(d + 0x38u) & 0x7FFFu;
    const uint32_t lo = mx_first(d + at + 16u, 1), bo = mx_first(d + at + 16u, 2);
    const uint32_t own = sk_w(d + 0x34u), in = sk_w(d + 0x3Cu), list = sk_w(d + 0x44u) + lo;
    *oea = ea; *obytes = sz;
    if (!n || n > MX_MAX || ea != in || ((ea | own) & 15u) || (list & 3u) || sz < 64u * n || (sk_w(d + 0x30u) & 0x7FFFu) < 64u * n ||
        mx_first(d + at + 16u, 0) || (sk_w(d + 0x40u) & 0x7FFFu) < lo + 4u * n || !mfc_ea_range_committed(ea, sz) || !mfc_ea_range_committed(own, 64u * n) ||
        !mfc_ea_range_committed(list, 4u * n) || !sk_apart(own, 64u * n, ea, sz)) return mx_no(x, 1);
    const uint32_t bl = sk_w(d + 0x4Cu) + bo, bsz = (sk_w(d + 0x48u) & 0x7FFFu) - ((sk_w(d + 0x48u) & 0x7FFFu) ? bo : 0u);
    int16_t par[MX_MAX];
    mx_bind bind[MX_BINDS];
    uint32_t nb = 0;
    int odd = 0;
    for (uint32_t i = 0; i < n; i += 8u) {
        const uint32_t e = i + 8u < n ? i + 8u : n;
        uint32_t t[8];
        for (uint32_t k = i; k < e; k++) __builtin_prefetch(vm_base + sk_w(vm_base + list + 4u * k));
        for (uint32_t k = i; k < e; k++) {
            const uint32_t o = sk_w(vm_base + list + 4u * k);
            if (!o || (o & 15u) || !mfc_ea_range_committed(o, 16u)) return mx_no(x, 2);
            const uint32_t w1 = sk_w(vm_base + o + 4u), s = w1 ? o + w1 : sk_w(vm_base + o);
            if (!s || (s & 15u) || !mfc_ea_range_committed(s, 224u)) return mx_no(x, 2);
            t[k - i] = s;
            __builtin_prefetch(vm_base + s + 0xC4u);
        }
        for (uint32_t k = i; k < e; k++) {
            const uint8_t* const r = vm_base + t[k - i];
            par[k] = (int16_t)(r[0xC6] << 8 | r[0xC7]);
            if (par[k] >= 0 && 64u * (uint32_t)par[k] + 64u > sz) return mx_no(x, 3);
            if (r[0xC4] > 2u) { odd |= 1; s_mx_odd[r[0xC4] == 3u ? 0 : 1]++; }
            else {
                for (int b = 0; b < 3; b++) {
                    static const uint8_t k_at[3] = { 0xD2, 0xD4, 0xD8 };
                    const uint8_t* const q = r + k_at[b];
                    if ((q[0] & q[1]) == 255u) continue;
                    s_mx_odd[2 + b]++;
                    if (nb == MX_BINDS || (bl & 3u) || !mfc_ea_range_committed(bl, bsz) ||
                        !mx_bind_of(&bind[nb], bl, bsz, (uint32_t)q[0] << 8 | q[1], sz, b, k)) odd |= 2;
                    else nb++;
                }
            }
        }
    }
    s_mx_odd[5] += n;
    if (odd) return mx_no(x, 4);
    uint8_t* const to = out ? out : vm_base + ea;
    if (out) memcpy(out, vm_base + ea, sz);
    else if (g_spu_put_pre_hook) g_spu_put_pre_hook(ea, sz);
    uint32_t at_b = 0;
    for (uint32_t i = 0; i < n; i++) {
        __builtin_prefetch(vm_base + own + 64u * i + 256u); __builtin_prefetch(to + 64u * i + 256u, 1);
        if (par[i] >= 0) mtx_mul(to + 64u * i, vm_base + own + 64u * i, to + 64u * (uint32_t)par[i], 0);
        else memcpy(to + 64u * i, vm_base + own + 64u * i, 64u);
        for (; at_b < nb && bind[at_b].node == i; at_b++) {
            const mx_bind* const b = &bind[at_b];
            const uint8_t *const ta = vm_base + b->a, *const tw = vm_base + b->w;
            if (b->kind == 0) bn_place(to + 64u * i, to, ta, tw, b->n);
            else if (b->kind == 1) bn_turn(to + 64u * i, to, ta, tw, b->n);
            else bn_aim(to + 64u * i, to, ta, tw, b->n, vm_base + b->p);
        }
    }
    x->jobs++; x->n += n;
    return 1;
}
typedef int (*mx_fn)(const uint8_t* d, uint32_t dsz, uint8_t* out, uint32_t* oea, uint32_t* obytes);
static __attribute__((noinline)) int mx_check(mx_t* x, mx_fn f, uint32_t job_ea, const uint8_t* d, uint32_t dsz)
{
    uint8_t mine[32768] __attribute__((aligned(16)));
    uint32_t ea = 0, bytes = 0, at = 0;
    if (!f(d, dsz, mine, &ea, &bytes)) return 0;
    spu_workload_dispatch_job(vm_base + (sk_w(d + 4) & ~7u), ((uint32_t)d[8] << 8 | d[9]) << 4, job_ea, dsz);
    float big = 1e-6f, far = 0.0f;
    for (uint32_t o = 0; o < bytes; o += 4u) {
        const uint32_t a = sk_w(mine + o), b = sk_w(vm_base + ea + o);
        float p, q;
        memcpy(&p, &a, 4); memcpy(&q, &b, 4);
        if (fabsf(q) > big) big = fabsf(q);
        const float e = fabsf(p - q);
        if (!(e <= far)) { far = e; at = o; }
    }
    x->chk++;
    if (!(far <= x->worst * big)) x->worst = far / big;
    if (!(far <= 1e-4f * big) && x->bad++ < 8u)
        fprintf(stderr, "[mtx] image %d, job %08X: %u bytes at %08X: byte %u: mine %08X, the job's %08X; the largest %g\n",
                k_mx_image[x - s_mx], job_ea, bytes, ea, at, sk_w(mine + at), sk_w(vm_base + ea + at), (double)big);
    return 1;
}
static int mx_run(mx_t* x, mx_fn f, uint32_t job_ea, const uint8_t* desc, uint32_t size_desc)
{
    static int on = -1;
    if (__builtin_expect(on < 0, 0)) {
        const char* e = getenv("F360_MTX");
        const char* c = getenv("F360_MTX_CHECK");
        on = e && *e == '0' ? 0 : c && *c == '1' ? 2 : 1;
    }
    if (!on || size_desc < 0x30u) return 0;
    if (on == 2) return mx_check(x, f, job_ea, desc, size_desc);
    uint32_t a, b;
    const int timed = !(x->jobs & 15u);
    const unsigned long long t0 = timed ? sk_ticks() : 0;
    const int r = f(desc, size_desc, NULL, &a, &b);
    if (timed && r) { x->ticks += sk_ticks() - t0; x->timed++; }
    return r;
}
static int f360_place_job(uint32_t job_ea, const uint8_t* d, uint32_t dsz) { return mx_run(&s_mx[0], mx_place, job_ea, d, dsz); }
static int f360_through_job(uint32_t job_ea, const uint8_t* d, uint32_t dsz) { return mx_run(&s_mx[1], mx_through, job_ea, d, dsz); }
static int f360_nodes_job(uint32_t job_ea, const uint8_t* d, uint32_t dsz) { return mx_run(&s_mx[2], mx_nodes, job_ea, d, dsz); }
static void f360_mtx_brief(void)
{
    fprintf(stderr, "[jobprof] image 2's nodes (hw75): %llu, of them type 3: %llu, type 4 or past it: %llu, a place bound: %llu, a turn: "
            "%llu, an aim: %llu\n", s_mx_odd[5], s_mx_odd[0], s_mx_odd[1], s_mx_odd[2], s_mx_odd[3], s_mx_odd[4]);
    for (int i = 0; i < 3; i++) {
        mx_t* const x = &s_mx[i];
        const unsigned long long j = x->jobs - x->j0;
        fprintf(stderr, "[jobprof] image %d by the kernel (hw75, F360_MTX): %llu jobs since the last, %.1f matrices a job, %.2f us a "
                "job by one in 16; since the start left to the lifted job: %llu %llu %llu %llu %llu\n", k_mx_image[i], j,
                j ? (double)(x->n - x->n0) / (double)j : 0.0, x->timed ? (double)x->ticks / 49.875 / (double)x->timed : 0.0,
                x->no[0], x->no[1], x->no[2], x->no[3], x->no[4]);
        x->j0 = x->jobs; x->n0 = x->n; x->ticks = x->timed = 0;
        if (x->chk) fprintf(stderr, "[jobprof] image %d checked against the lifted job: %llu jobs, %llu differ, the worst %.2g of the "
                            "job's largest\n", k_mx_image[i], x->chk, x->bad, (double)x->worst);
    }
}
static void f360_jobs_brief(void)
{
    f360_ray_brief();
    f360_mtx_brief();
    static unsigned long long j0, v0;
    fprintf(stderr, "[jobprof] image 1 by the kernel (hw70, F360_SKIN): %llu jobs since the last, %.1f vertices a job, %.2f us "
            "a job by one in 16; since the start: %llu with their input gathered, %llu with an odd influence, left to the "
            "lifted job %llu %llu %llu %llu %llu %llu %llu\n", s_sk_jobs - j0,
            s_sk_jobs > j0 ? (double)(s_sk_verts - v0) / (double)(s_sk_jobs - j0) : 0.0,
            s_sk_timed ? (double)s_sk_ticks / 49.875 / (double)s_sk_timed : 0.0, s_sk_gather, s_sk_odd, s_sk_no[0],
            s_sk_no[1], s_sk_no[2], s_sk_no[3], s_sk_no[4], s_sk_no[5], s_sk_no[6]);
    j0 = s_sk_jobs; v0 = s_sk_verts; s_sk_ticks = s_sk_timed = 0;
    if (s_sk_check)
        fprintf(stderr, "[jobprof] image 1 checked against the lifted job: %llu jobs, %llu differ, the worst %.2g of the "
                "job's largest; words past a vertex's six floats the job left not zero: %llu\n", s_sk_chk, s_sk_bad,
                (double)s_sk_worst, s_sk_gap);
#if defined(F360_XSDK)
    {   extern unsigned int g_f360_box_through_n, g_f360_box_planes_n;
        static unsigned int t0, p0;
        fprintf(stderr, "[jobprof] the game's own box test (hw70, F360_BOX): %u boxes through a matrix, %u against the planes "
                "since the last\n", g_f360_box_through_n - t0, g_f360_box_planes_n - p0);
        t0 = g_f360_box_through_n; p0 = g_f360_box_planes_n; }
#endif
    fprintf(stderr, "[jobprof] image 5's objects by the kernel (hw70, F360_CULL %d), since the start: %llu jobs, %llu objects, "
            "%llu left to the old way (%llu of them written by then), %llu jobs not taken; checked %llu, answers differ "
            "%llu, distances %llu\n", cull_mode(), s_cull_jobs, s_cull_objects, s_cull_late, s_cull_fixed, s_cull_refused,
            s_cull_chk, s_cull_chk_bad, s_cull_chk_far);
}
void f360_spurs_native_init(void)   /* cellSpurs.c, before the first list */
{
    g_spurs_job_native_report = f360_jobs_brief;
    g_spurs_job_natives[0] = f360_skin_job;    g_spurs_job_native_bins[0] = 0x00538D80u;
    g_spurs_job_natives[1] = f360_place_job;   g_spurs_job_native_bins[1] = 0x0055FA00u;
    g_spurs_job_natives[2] = f360_through_job; g_spurs_job_native_bins[2] = 0x0055E480u;
    g_spurs_job_natives[3] = f360_nodes_job;   g_spurs_job_native_bins[3] = 0x00539E80u;
    g_spurs_job_quick_bin = 0x00541900u;
    g_spurs_job_quick = f360_ray_job;
}
