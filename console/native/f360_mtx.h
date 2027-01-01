/* forever360 (hw75): two of the game's SPU jobs on matrices, straight on guest memory.
 *
 * Image 8 (0x0055FA00): nodes' placings. A node's 224-byte record starts with its position, three angles and a scale;
 * +0xC5 is the order its turns go in; the job makes a matrix of them (rows; the position the last). hw74's crowded level: 28 jobs a
 * frame, 0.2 to 0.3 ms each: 50 transfers a job by the channel's rules, and the matrices built one SPU instruction at a
 * time.
 * Image 7 (0x0055E480): a matrix out of each of a run of 224-byte records through the matrix of its number.
 *
 * Everything is big-endian memory, 16-byte aligned. The angles' sine and cosine are the job's own (the same polynomials),
 * the rest within a rounding. work/vmx/mtx_test.c runs the vector form against the scalar one; F360_MTX_CHECK=1 checks
 * both against the lifted jobs in the game. */
#ifndef F360_MTX_H
#define F360_MTX_H
#include <stdint.h>
#include <string.h>
#if defined(__ALTIVEC__) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ && !defined(F360_MTX_SCALAR)
#define F360_MTX_VMX 1
#include <altivec.h>
#include "f360_vmx.h"
#undef bool
#undef vector
#undef pixel
typedef __vector float mtx_vf;
typedef __vector unsigned int mtx_vu;
#else
#define F360_MTX_VMX 0
#endif

/* the three turns of each order, in the order they are applied to a row (0 x, 1 y, 2 z) */
#if !F360_MTX_VMX
static const uint8_t k_mtx_order[6][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 0, 2, 1 }, { 1, 0, 2 }, { 2, 1, 0 } };
static inline float mtx_rd(const uint8_t* p)
{
    const uint32_t v = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    float f; memcpy(&f, &v, 4); return f;
}
static inline void mtx_wr(uint8_t* p, float f)
{
    uint32_t v; memcpy(&v, &f, 4);
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}
static void mtx_sincos(float x, float* s, float* c)
{
    const float t = x * 0x1.45F306p-1f;
    if (!(t < 1e9f && t > -1e9f)) { *s = 0.0f; *c = 1.0f; return; }
    const int32_t q = (int32_t)(t + (t < 0.0f ? -0.5f : 0.5f));
    const float k = (float)q, a = (x - k * 0x1.921FB2p0f) - k * 0x1.4442D0p-24f, z = a * a;
    const float co = ((-0x1.649324p-10f * z + 0x1.55406Ap-5f) * z + -0x1.FFFFBEp-2f) * z + 1.0f;
    const float si = ((-0x1.9918DAp-13f * z + 0x1.110684p-7f) * z + -0x1.555542p-3f) * (z * a) + a;
    const float u = q & 1 ? co : si, w = q & 1 ? si : co;
    *s = q & 2 ? -u : u;
    *c = (q + 1) & 2 ? -w : w;
}
#endif

/* t, a node's record: position, angles, scale; +0xC4 what it is (past 2: no placing, the matrix is 1), +0xC5 the order. */
static void mtx_place(uint8_t* out, const uint8_t* t)
{
#if F360_MTX_VMX
    float* const o = (float*)(void*)out;
    const mtx_vu u0 = vec_splat_u32(0);
    const mtx_vf zero = (mtx_vf)u0, one = vec_ctf(vec_splat_u32(1), 0);
    static const float id[16] __attribute__((aligned(16))) = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    const mtx_vf e0 = vec_ld(0, id), e1 = vec_ld(16, id), ez = vec_ld(32, id), e3 = vec_ld(48, id);
    if (t[0xC4] > 2u) { vec_st(e0, 0, o); vec_st(e1, 16, o); vec_st(ez, 32, o); vec_st(e3, 48, o); return; }
    const float* const f = (const float*)(const void*)t;
    static const float k1[4] __attribute__((aligned(16))) = { 0x1.45F306p-1f, 0x1.921FB2p0f, 0x1.4442D0p-24f, 0.5f };
    static const float k2[4] __attribute__((aligned(16))) = { -0x1.649324p-10f, 0x1.55406Ap-5f, -0x1.FFFFBEp-2f, 1.0f };
    static const float k3[4] __attribute__((aligned(16))) = { -0x1.9918DAp-13f, 0x1.110684p-7f, -0x1.555542p-3f, 0.0f };
    const mtx_vf c1 = vec_ld(0, k1), c2 = vec_ld(0, k2), c3 = vec_ld(0, k3);
    const mtx_vf pos = vec_ld(0, f), x = vec_ld(16, f), sc = vec_ld(32, f);
    const mtx_vu sign = vec_sl(vec_splat_u32(-1), vec_splat_u32(-1));   /* 0x80000000 */
    const mtx_vf p = vec_madd(x, F360_SPLATW(c1, 0), zero);
    const __vector signed int q = vec_cts(vec_add(p, vec_or(F360_SPLATW(c1, 3), (mtx_vf)vec_and((mtx_vu)p, sign))), 0);
    const mtx_vf k = vec_ctf(q, 0);
    const mtx_vf a = vec_nmsub(k, F360_SPLATW(c1, 2), vec_nmsub(k, F360_SPLATW(c1, 1), x));
    const mtx_vf z = vec_madd(a, a, zero);
    const mtx_vf co = vec_madd(vec_madd(vec_madd(F360_SPLATW(c2, 0), z, F360_SPLATW(c2, 1)), z, F360_SPLATW(c2, 2)), z, one);
    const mtx_vf si = vec_madd(vec_madd(vec_madd(F360_SPLATW(c3, 0), z, F360_SPLATW(c3, 1)), z, F360_SPLATW(c3, 2)), vec_madd(z, a, zero), a);
    const mtx_vu n1 = vec_splat_u32(1), n2 = vec_splat_u32(2), qu = (mtx_vu)q, q1 = vec_add(qu, n1);
    const mtx_vu odd = (mtx_vu)vec_cmpeq(vec_and(qu, n1), n1);
    const mtx_vu t30 = vec_sub(vec_splat_u32(15), vec_splat_u32(-15));  /* 30: bit 1 to the sign */
    const mtx_vf S = (mtx_vf)vec_xor((mtx_vu)vec_sel(si, co, odd), vec_sl(vec_and(qu, n2), t30));
    const mtx_vf C = (mtx_vf)vec_xor((mtx_vu)vec_sel(co, si, odd), vec_sl(vec_and(q1, n2), t30));
    const mtx_vf sx = F360_SPLATW(S, 0), sy = F360_SPLATW(S, 1), sz = F360_SPLATW(S, 2);
    const mtx_vf cx = F360_SPLATW(C, 0), cy = F360_SPLATW(C, 1), cz = F360_SPLATW(C, 2);
    /* the matrix's columns, scaled by row; a turn about an axis mixes the other two */
    mtx_vf m0 = e0, m1 = e1, m2 = ez, w;
#define MTX_TURN(A, B, s, c) w = vec_nmsub(B, s, vec_madd(A, c, zero)); B = vec_madd(A, s, vec_madd(B, c, zero)); A = w;
#define MTX_X MTX_TURN(m1, m2, sx, cx)
#define MTX_Y MTX_TURN(m2, m0, sy, cy)
#define MTX_Z MTX_TURN(m0, m1, sz, cz)
    switch (t[0xC5]) {
    case 0: MTX_X MTX_Y MTX_Z break;
    case 1: MTX_Y MTX_Z MTX_X break;
    case 2: MTX_Z MTX_X MTX_Y break;
    case 3: MTX_X MTX_Z MTX_Y break;
    case 4: MTX_Y MTX_X MTX_Z break;
    default: MTX_Z MTX_Y MTX_X break;
    }
#undef MTX_TURN
#undef MTX_X
#undef MTX_Y
#undef MTX_Z
    m0 = vec_madd(m0, sc, zero); m1 = vec_madd(m1, sc, zero); m2 = vec_madd(m2, sc, zero);
    const mtx_vf h02 = vec_mergeh(m0, m2), l02 = vec_mergel(m0, m2), h1 = vec_mergeh(m1, zero), l1 = vec_mergel(m1, zero);
    vec_st(vec_mergeh(h02, h1), 0, o); vec_st(vec_mergel(h02, h1), 16, o); vec_st(vec_mergeh(l02, l1), 32, o);
    vec_st(pos, 48, o);
#else
    float m[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };   /* [column][row] */
    if (t[0xC4] > 2u) {
        for (uint32_t i = 0; i < 16u; i++) mtx_wr(out + 4u * i, i % 5u ? 0.0f : 1.0f);
        return;
    }
    for (uint32_t i = 0; i < 3u; i++) {
        const uint32_t ax = k_mtx_order[t[0xC5] < 6u ? t[0xC5] : 5u][i], a = (ax + 1u) % 3u, b = (ax + 2u) % 3u;
        float s, c;
        mtx_sincos(mtx_rd(t + 16u + 4u * ax), &s, &c);
        for (uint32_t r = 0; r < 3u; r++) {
            const float u = m[a][r], v = m[b][r];
            m[a][r] = u * c - v * s; m[b][r] = u * s + v * c;
        }
    }
    uint8_t pos[16];
    memcpy(pos, t, 16);
    for (uint32_t r = 0; r < 3u; r++) {
        const float sc = mtx_rd(t + 32u + 4u * r);
        for (uint32_t c = 0; c < 3u; c++) mtx_wr(out + 16u * r + 4u * c, m[c][r] * sc);
        mtx_wr(out + 16u * r + 12u, 0.0f);
    }
    memcpy(out + 48, pos, 16);
#endif
}

/* out = b * a, rows; turned: its columns instead, the first three, in 48 bytes */
static inline void mtx_mul(uint8_t* out, const uint8_t* b, const uint8_t* a, int turned)
{
#if F360_MTX_VMX
    const float* const p = (const float*)(const void*)a; const float* const q = (const float*)(const void*)b;
    float* const o = (float*)(void*)out;
    const mtx_vf zero = (mtx_vf)vec_splat_u32(0);
    const mtx_vf a0 = vec_ld(0, p), a1 = vec_ld(16, p), a2 = vec_ld(32, p), a3 = vec_ld(48, p);
    const mtx_vf b0 = vec_ld(0, q), b1 = vec_ld(16, q), b2 = vec_ld(32, q), b3 = vec_ld(48, q);
#define MTX_ROW(v) vec_madd(F360_SPLATW(v, 3), a3, vec_madd(F360_SPLATW(v, 2), a2, vec_madd(F360_SPLATW(v, 1), a1, \
                            vec_madd(F360_SPLATW(v, 0), a0, zero))))
    const mtx_vf r0 = MTX_ROW(b0), r1 = MTX_ROW(b1), r2 = MTX_ROW(b2), r3 = MTX_ROW(b3);
#undef MTX_ROW
    if (!turned) { vec_st(r0, 0, o); vec_st(r1, 16, o); vec_st(r2, 32, o); vec_st(r3, 48, o); return; }
    const mtx_vf h02 = vec_mergeh(r0, r2), l02 = vec_mergel(r0, r2), h13 = vec_mergeh(r1, r3), l13 = vec_mergel(r1, r3);
    vec_st(vec_mergeh(h02, h13), 0, o); vec_st(vec_mergel(h02, h13), 16, o); vec_st(vec_mergeh(l02, l13), 32, o);
#else
    float r[4][4];
    for (uint32_t i = 0; i < 4u; i++)
        for (uint32_t j = 0; j < 4u; j++) {
            float s = 0.0f;
            for (uint32_t k = 0; k < 4u; k++) s += mtx_rd(b + 16u * i + 4u * k) * mtx_rd(a + 16u * k + 4u * j);
            r[i][j] = s;
        }
    for (uint32_t i = 0; i < (turned ? 3u : 4u); i++)
        for (uint32_t j = 0; j < 4u; j++) mtx_wr(out + 16u * i + 4u * j, turned ? r[j][i] : r[i][j]);
#endif
}
#endif
