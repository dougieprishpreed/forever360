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

static int s_native_mode = -1;
enum { NF_VECMAT, NF_MATMUL, NF_MATCOPY, NF_VECCOPY, NF_POINT, NF_NOP900, NF_NOP798, NF_DOT4, NF_DOTP, NF_DOTP2,
       NF_LENSQ, NF_LEN, NF_SUB, NF_SUB2, NF_SUB3, NF_FEQ, NF_FABS, NF_ROWS, NF_ROWS2, NF_CTOR0,
       NF_CTOR3, NF_CTOR4, NF_N };
static const char* const k_nf_name[NF_N] = {
    "vec4 x mat4 (0x3D38)", "mat4 x mat4 (0x3FD8)", "mat4 copy (0x3558)", "vec4 copy (0x3518)",
    "point w = 1 (0x0920)", "empty (0x0900)", "empty (0x0798)", "dot4 (0x1730)", "dot of two (0x1CA8)",
    "dot of two (0x1D28)", "length squared (0x1BB0)", "length (0x1C20)", "subtract (0x3A80)", "subtract (0x1D80)",
    "subtract (0x1DF0)", "floats close (0x0FD0)", "abs (0x0F90)", "rows w = 1 (0x0DA8)",
    "rows w = 1 (0x0E10)", "vec w = 0 (0x07B8)", "vec x y z, w = 0 (0x0810)", "vec x y z w (0x0978)" };
static unsigned long long s_nf_calls[NF_N], s_nf_checked[NF_N], s_nf_differ[NF_N];
static unsigned s_nf_logged;
static unsigned long long s_nf_unaligned;   /* constructors on a p not 16-byte aligned */

void f360_native_report(void (*out)(const char*));
static int native_mode(void)
{
    if (__builtin_expect(s_native_mode >= 0, 1)) return s_native_mode;
    const char* e = getenv("F360_NATIVE_JOBS");
    int m = 1;
    if (e && *e >= '0' && *e <= '2') m = *e - '0';
    { extern void (*g_f360_native_report)(void (*out)(const char*)); g_f360_native_report = f360_native_report; }
    fprintf(stderr, "[native] job code: %s (F360_NATIVE_JOBS=%d): image 4's vector helpers\n",
            m == 0 ? "the lifted functions" : m == 2 ? "verified against the lifted functions" : "native", m);
    s_native_mode = m;
    return m;
}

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

void f360_native_report(void (*out)(const char*))
{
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
    if (s_nf_unaligned) snprintf(b + n, sizeof b - n, " unaligned constructions %llu;", s_nf_unaligned);
    out(b);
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
    const int m = native_mode();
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
    const int m = native_mode();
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
    const int m = native_mode();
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
    const int m = native_mode();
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
    const int m = native_mode();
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
    const int m = native_mode();
    s_nf_calls[NF_NOP900]++;
    if (m != 1) { J4(00000900_lifted)(ctx); return; }
    NF_RET(ctx);
}
void J4(00000798)(spu_context* ctx)
{
    const int m = native_mode();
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
        const int m_ = native_mode();                                                           \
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
        const int m_ = native_mode();                                                           \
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
    const int m = native_mode();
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
    const int m = native_mode();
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
