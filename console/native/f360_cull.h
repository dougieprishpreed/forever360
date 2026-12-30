/* forever360 (hw70): image 5's object loop (the culling job, f360_native_jobs.c) as a kernel of its own.
 *
 * For each object the job wants the distance from a point to the object's origin, and its box (min, max) taken through
 * its matrix and tested against two sets of 6 planes: 0 outside, 1 crossing, 2 inside. The SPU code takes the box's 8
 * corners through the matrix one at a time and divides each by its w (hw69's console: 4.0 us an object, ~127 objects a
 * job, ~25 jobs a frame, and the main thread waits for them). The game's matrices are affine (the last column 0 0 0 1),
 * so the box of the 8 corners is the sum of each axis's smaller and larger products, and the 12 planes are three
 * vectors of four, tested without a branch. An object whose matrix is not affine, or whose box is not a plain finite
 * one, is left to the caller (its index in late[]).
 *
 * Records as the SPU code writes them: the distance in word 0, the two sets' answers in bytes 4 and 5, the rest kept.
 * Within a rounding of the SPU code's arithmetic, not bit for bit. work/vmx/cull_test.c runs both forms here. */
#ifndef F360_CULL_H
#define F360_CULL_H
#include <stdint.h>
#include <string.h>
#include <math.h>

#if defined(__ALTIVEC__) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ && !defined(F360_CULL_SCALAR)
#define F360_CULL_VMX 1
#include <altivec.h>
#include "f360_vmx.h"
#undef bool
#undef vector
#undef pixel
#else
#define F360_CULL_VMX 0
#endif

/* The planes: vector 0 the first set's planes 0-3, vector 1 its 4 and 5 then the second set's 4 and 5, vector 2 the
 * second set's 0-3. Masks all ones where the corner tested first takes the box's min. Host order. */
typedef struct {
    float p[4][3][4];         /* x y z w, the vector, the lane */
    uint32_t m[3][3][4];      /* x y z, the vector, the lane */
    float pt[4];
} __attribute__((aligned(16))) f360_cull_k;

static inline uint32_t f360_cull_rd(const uint8_t* p)
{
#if F360_CULL_VMX
    return *(const uint32_t*)(const void*)p;
#else
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
#endif
}
static inline float f360_cull_rf(const uint8_t* p) { const uint32_t w = f360_cull_rd(p); float f; memcpy(&f, &w, 4); return f; }

/* From the local store: the sets at pla and plb (6 planes, then at +0xE0 a byte a plane choosing its mask in the table
 * at 0x1A20), the corners' 7 masks at 0x1A30, the point at pt. 0: not the shapes this takes. */
static int f360_cull_setup(f360_cull_k* k, const uint8_t* ls, uint32_t pla, uint32_t plb, uint32_t pt)
{
    uint32_t seen = 1u;   /* the max corner */
    for (uint32_t j = 0; j < 7u; j++) {
        uint32_t c = 0;
        for (uint32_t a = 0; a < 3u; a++) {
            const uint32_t w = f360_cull_rd(ls + 0x1A30u + 16u * j + 4u * a);
            if (w == 0xFFFFFFFFu) c |= 1u << a; else if (w) return 0;
        }
        seen |= 1u << c;
    }
    if (seen != 0xFFu) return 0;
    for (uint32_t s = 0; s < 2u; s++) {
        const uint32_t pl = s ? plb : pla;
        for (uint32_t i = 0; i < 6u; i++) {
            const uint32_t v = i < 4u ? s * 2u : 1u, l = i < 4u ? i : i - 4u + s * 2u;
            const uint8_t* const mk = ls + ((uint32_t)ls[pl + 0xE0u + i] << 4) + 0x1A20u;
            for (uint32_t a = 0; a < 4u; a++) k->p[a][v][l] = f360_cull_rf(ls + pl + 16u * i + 4u * a);
            for (uint32_t a = 0; a < 3u; a++) {
                const uint32_t w = f360_cull_rd(mk + 4u * a);
                if (w && w != 0xFFFFFFFFu) return 0;
                k->m[a][v][l] = w;
            }
        }
    }
    for (uint32_t a = 0; a < 4u; a++) k->pt[a] = f360_cull_rf(ls + pt + 4u * a);
    return 1;
}

/* n objects: the matrices' and boxes' guest addresses at ml and bl (a big-endian word each, 16-byte aligned addresses),
 * but the first's from m0 and b0; the records at rec (16-byte aligned). How many are left in late[]. */
static uint32_t f360_cull_run(const f360_cull_k* k, uint8_t* rec, const uint8_t* m0, const uint8_t* b0, const uint8_t* ml,
                              const uint8_t* bl, const uint8_t* base, uint32_t n, uint16_t* late)
{
    uint32_t nlate = 0;
#if F360_CULL_VMX
    typedef __vector float vf;
    typedef __vector unsigned int vu;
    enum { AHEAD = 5 };
    const vf zero = (vf)vec_splat_u32(0), one = vec_ctf(vec_splat_u32(1), 0), half = vec_ctf(vec_splat_u32(1), 1);
    const vf w1 = { 0.0f, 0.0f, 0.0f, 1.0f }, big = { 1e18f, 1e18f, 1e18f, 1e18f }, tiny = { 1e-30f, 1e-30f, 1e-30f, 1e-30f };
    const vu ones = (vu)vec_splat_s32(-1), i1 = vec_splat_u32(1), i2 = vec_splat_u32(2);
    /* distance (word 0 of the first), the answers (byte 3 of words 0 and 1 of the second) */
    const __vector unsigned char pk = { 0, 1, 2, 3, 19, 23, 19, 23, 19, 23, 19, 23, 19, 23, 19, 23 };
    const vu keep = { 0xFFFFFFFFu, 0xFFFF0000u, 0u, 0u };
    const vf pt = vec_ld(0, k->pt);
    const vf X0 = vec_ld(0, &k->p[0][0][0]), X1 = vec_ld(16, &k->p[0][0][0]), X2 = vec_ld(32, &k->p[0][0][0]);
    const vf Y0 = vec_ld(0, &k->p[1][0][0]), Y1 = vec_ld(16, &k->p[1][0][0]), Y2 = vec_ld(32, &k->p[1][0][0]);
    const vf Z0 = vec_ld(0, &k->p[2][0][0]), Z1 = vec_ld(16, &k->p[2][0][0]), Z2 = vec_ld(32, &k->p[2][0][0]);
    const vf W0 = vec_ld(0, &k->p[3][0][0]), W1 = vec_ld(16, &k->p[3][0][0]), W2 = vec_ld(32, &k->p[3][0][0]);
    const vu mx0 = vec_ld(0, &k->m[0][0][0]), mx1 = vec_ld(16, &k->m[0][0][0]), mx2 = vec_ld(32, &k->m[0][0][0]);
    const vu my0 = vec_ld(0, &k->m[1][0][0]), my1 = vec_ld(16, &k->m[1][0][0]), my2 = vec_ld(32, &k->m[1][0][0]);
    const vu mz0 = vec_ld(0, &k->m[2][0][0]), mz1 = vec_ld(16, &k->m[2][0][0]), mz2 = vec_ld(32, &k->m[2][0][0]);
    for (uint32_t j = 0; j < n; j++) {
        if (j + AHEAD < n) {
            const uint8_t* const pm = base + f360_cull_rd(ml + 4u * (j + AHEAD));
            __builtin_prefetch(pm);
            __builtin_prefetch(pm + 48);
            __builtin_prefetch(base + f360_cull_rd(bl + 4u * (j + AHEAD)));
        }
        const float* const m = (const float*)(const void*)(j ? base + f360_cull_rd(ml + 4u * j) : m0);
        const float* const b = (const float*)(const void*)(j ? base + f360_cull_rd(bl + 4u * j) : b0);
        const vf r0 = vec_ld(0, m), r1 = vec_ld(16, m), r2 = vec_ld(32, m), r3 = vec_ld(48, m);
        const vf lo = vec_ld(0, b), hi = vec_ld(16, b);
        const vf ax = vec_madd(r0, F360_SPLATW(lo, 0), zero), bx = vec_madd(r0, F360_SPLATW(hi, 0), zero);
        const vf ay = vec_madd(r1, F360_SPLATW(lo, 1), zero), by = vec_madd(r1, F360_SPLATW(hi, 1), zero);
        const vf az = vec_madd(r2, F360_SPLATW(lo, 2), zero), bz = vec_madd(r2, F360_SPLATW(hi, 2), zero);
        const vf mn = vec_add(vec_add(vec_min(ax, bx), vec_min(ay, by)), vec_add(vec_min(az, bz), r3));
        const vf mxv = vec_add(vec_add(vec_max(ax, bx), vec_max(ay, by)), vec_add(vec_max(az, bz), r3));
        const vf dv = vec_sub(pt, r3), sq = vec_madd(dv, dv, zero);
        const vf col = vec_mergel(vec_mergel(r0, r2), vec_mergel(r1, r3));   /* the rows' last words */
        const vu fine = vec_and((vu)vec_cmpeq(col, w1), (vu)vec_cmpgt(big, vec_max(vec_abs(mn), vec_abs(mxv))));
        const vf s2 = vec_max(vec_add(vec_add(F360_SPLATW(sq, 0), F360_SPLATW(sq, 1)), F360_SPLATW(sq, 2)), tiny);
        const vf Hx = F360_SPLATW(mxv, 0), Hy = F360_SPLATW(mxv, 1), Hz = F360_SPLATW(mxv, 2);
        const vf Lx = F360_SPLATW(mn, 0), Ly = F360_SPLATW(mn, 1), Lz = F360_SPLATW(mn, 2);
        const vf e = vec_rsqrte(s2), t = vec_madd(e, s2, zero);
#define F360_CULL_D(i, Ax, Bx, Ay, By, Az, Bz) \
        vec_madd(Z##i, vec_sel(Az, Bz, mz##i), vec_madd(Y##i, vec_sel(Ay, By, my##i), vec_madd(X##i, vec_sel(Ax, Bx, mx##i), W##i)))
        const vu o0 = (vu)vec_cmpgt(zero, F360_CULL_D(0, Hx, Lx, Hy, Ly, Hz, Lz)), c0 = (vu)vec_cmpgt(zero, F360_CULL_D(0, Lx, Hx, Ly, Hy, Lz, Hz));
        const vu o1 = (vu)vec_cmpgt(zero, F360_CULL_D(1, Hx, Lx, Hy, Ly, Hz, Lz)), c1 = (vu)vec_cmpgt(zero, F360_CULL_D(1, Lx, Hx, Ly, Hy, Lz, Hz));
        const vu o2 = (vu)vec_cmpgt(zero, F360_CULL_D(2, Hx, Lx, Hy, Ly, Hz, Lz)), c2 = (vu)vec_cmpgt(zero, F360_CULL_D(2, Lx, Hx, Ly, Hy, Lz, Hz));
#undef F360_CULL_D
        const vf dist = vec_madd(vec_nmsub(e, t, one), vec_madd(t, half, zero), t);
        if (__builtin_expect(!vec_all_eq(fine, ones), 0)) { late[nlate++] = (uint16_t)j; continue; }
        /* any of a set's six, for the four questions (outside A, outside B, crossing A, crossing B) at once */
        const vu oA = vec_or(o0, vec_mergeh(o1, o1)), oB = vec_or(o2, vec_mergel(o1, o1));
        const vu cA = vec_or(c0, vec_mergeh(c1, c1)), cB = vec_or(c2, vec_mergel(c1, c1));
        const vu qa = vec_or(vec_mergeh(oA, cA), vec_mergel(oA, cA)), qb = vec_or(vec_mergeh(oB, cB), vec_mergel(oB, cB));
        const vu q = vec_or(vec_mergeh(qa, qb), vec_mergel(qa, qb));
        const vu ans = vec_andc(vec_sel(i2, i1, vec_sld(q, q, 8)), q);
        uint32_t* const r = (uint32_t*)(void*)(rec + 16u * j);
        vec_st(vec_sel(vec_ld(0, r), (vu)vec_perm((__vector unsigned char)dist, (__vector unsigned char)ans, pk), keep), 0, r);
    }
#else
    for (uint32_t j = 0; j < n; j++) {
        const uint8_t* const m = j ? base + f360_cull_rd(ml + 4u * j) : m0;
        const uint8_t* const b = j ? base + f360_cull_rd(bl + 4u * j) : b0;
        float r[4][4], lo[3], hi[3], mn[3], mx[3];
        for (uint32_t i = 0; i < 16u; i++) r[i >> 2][i & 3u] = f360_cull_rf(m + 4u * i);
        for (uint32_t a = 0; a < 3u; a++) { lo[a] = f360_cull_rf(b + 4u * a); hi[a] = f360_cull_rf(b + 16u + 4u * a); }
        int fine = r[0][3] == 0.0f && r[1][3] == 0.0f && r[2][3] == 0.0f && r[3][3] == 1.0f;
        for (uint32_t a = 0; a < 3u; a++) {
            const float ax = r[0][a] * lo[0], bx = r[0][a] * hi[0], ay = r[1][a] * lo[1], by = r[1][a] * hi[1];
            const float az = r[2][a] * lo[2], bz = r[2][a] * hi[2];
            mn[a] = ((ax < bx ? ax : bx) + (ay < by ? ay : by)) + ((az < bz ? az : bz) + r[3][a]);
            mx[a] = ((ax > bx ? ax : bx) + (ay > by ? ay : by)) + ((az > bz ? az : bz) + r[3][a]);
            fine = fine && fabsf(mn[a]) < 1e18f && fabsf(mx[a]) < 1e18f;
        }
        if (!fine) { late[nlate++] = (uint16_t)j; continue; }
        uint32_t out[2] = { 0, 0 }, cross[2] = { 0, 0 };
        for (uint32_t v = 0; v < 3u; v++) for (uint32_t l = 0; l < 4u; l++) {
            const uint32_t s = v == 1u ? l >> 1 : v >> 1;
            float d1 = k->p[3][v][l], d2 = d1;
            for (uint32_t a = 0; a < 3u; a++) {
                d1 += k->p[a][v][l] * (k->m[a][v][l] ? mn[a] : mx[a]);
                d2 += k->p[a][v][l] * (k->m[a][v][l] ? mx[a] : mn[a]);
            }
            out[s] |= d1 < 0.0f; cross[s] |= d2 < 0.0f;
        }
        const float dx = k->pt[0] - r[3][0], dy = k->pt[1] - r[3][1], dz = k->pt[2] - r[3][2];
        const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        uint32_t w;
        memcpy(&w, &dist, 4);
        uint8_t* const q = rec + 16u * j;
        q[0] = (uint8_t)(w >> 24); q[1] = (uint8_t)(w >> 16); q[2] = (uint8_t)(w >> 8); q[3] = (uint8_t)w;
        q[4] = out[0] ? 0u : cross[0] ? 1u : 2u;
        q[5] = out[1] ? 0u : cross[1] ? 1u : 2u;
    }
#endif
    return nlate;
}
#endif
