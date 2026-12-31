/* forever360 (hw74): image 4's whole job (kfjob_00541900, a line against one mesh's triangles) as a kernel on guest memory.
 *
 * The SPU job: four matrices of four rows (the world into the line's own space, that back, the normals' way back, and the
 * mesh into the world), the line's two ends, the mesh's box (min, max) and its triangles, three vertices of 16 bytes each.
 * The box goes into the world and a line wholly to one side of it is done. Each triangle goes into the line's space, where
 * the line is the z axis: one that has the axis inside it (all three edge products at most 0) and is met between the two
 * ends goes into a ring of 16 records of 96 bytes, the nearest of them never written over:
 *   +0 the point, +16 the normal (length 1, w 0), +32 +48 +64 the three vertices in the world, +80 how far along (0 to 1),
 *   +84 the distance, +88 the triangle's first vertex's number, +92 a byte, 1.
 * The records, at most 16, go to the job's output; no hit writes nothing.
 *
 * hw73's console: ~45 of these a frame, one after another, each ~130 us (the local store set up, the copies, code compiled
 * without optimisation) and handed over and waited for by the main thread, ~10 ms of a crowded frame. The work itself is
 * ~17 triangles. Everything is big-endian guest memory. work/vmx/ray_test.c runs both forms. */
#ifndef F360_RAY_H
#define F360_RAY_H
#include <math.h>
#include <stdint.h>
#include <string.h>

#if defined(__ALTIVEC__) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ && !defined(F360_RAY_SCALAR)
#define F360_RAY_VMX 1
#include <altivec.h>
#include "f360_vmx.h"
#undef bool
#undef vector
#undef pixel
#else
#define F360_RAY_VMX 0
#endif

enum { F360_RAY_RING = 16, F360_RAY_REC = 96 };
typedef struct {
    const uint8_t* mats;   /* 4 x 64 bytes */
    const uint8_t* ends;   /* 2 x 16 */
    const uint8_t* box;    /* 2 x 16 */
    const uint8_t* v;      /* 16 a vertex; all of these on 16-byte boundaries */
    uint32_t n, first;     /* vertices; the first one's number */
} f360_ray_t;

static inline float f360_ray_f(const uint8_t* p)
{
#if F360_RAY_VMX
    return *(const float*)(const void*)p;
#else
    const uint32_t w = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    float f; memcpy(&f, &w, 4); return f;
#endif
}
static inline void f360_ray_put(uint8_t* p, uint32_t w)
{
#if F360_RAY_VMX
    *(uint32_t*)(void*)p = w;
#else
    p[0] = (uint8_t)(w >> 24); p[1] = (uint8_t)(w >> 16); p[2] = (uint8_t)(w >> 8); p[3] = (uint8_t)w;
#endif
}
static inline void f360_ray_putf(uint8_t* p, float f)
{
#if F360_RAY_VMX
    *(float*)(void*)p = f;
#else
    uint32_t w; memcpy(&w, &f, 4); f360_ray_put(p, w);
#endif
}
/* v through the four rows at m */
static inline void f360_ray_mul(float o[4], const uint8_t* m, const float v[4])
{
    for (uint32_t k = 0; k < 4u; k++)
        o[k] = (v[0] * f360_ray_f(m + 4u * k) + v[2] * f360_ray_f(m + 32u + 4u * k)) +
               (v[1] * f360_ray_f(m + 16u + 4u * k) + v[3] * f360_ray_f(m + 48u + 4u * k));
}
static inline void f360_ray_v(float o[4], const uint8_t* p) { for (uint32_t k = 0; k < 4u; k++) o[k] = f360_ray_f(p + 4u * k); }

typedef struct { float len; uint32_t hits, slot, best_slot; float best; } f360_ray_st;

/* a triangle the axis is inside of: whether it is met between the ends, and its record */
static __attribute__((noinline)) void f360_ray_hit(const f360_ray_t* r, const float M[4][4], f360_ray_st* s, uint32_t i, uint8_t* ring)
{
    float v[3][4], t[3][4];
    for (uint32_t c = 0; c < 3u; c++) {
        f360_ray_v(v[c], r->v + 16u * (i + c));
        for (uint32_t k = 0; k < 4u; k++)
            t[c][k] = (v[c][0] * M[0][k] + v[c][2] * M[2][k]) + (v[c][1] * M[1][k] + v[c][3] * M[3][k]);
    }
    const float ax = t[0][0] - t[2][0], ay = t[0][1] - t[2][1], az = t[0][2] - t[2][2];
    const float bx = t[1][0] - t[2][0], by = t[1][1] - t[2][1], bz = t[1][2] - t[2][2];
    const float N[4] = { ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx, 0.0f };
    if (!(fabsf(N[2]) > 1.1920929e-07f)) return;
    const float d = (N[0] * t[0][0] + N[1] * t[0][1] + N[2] * t[0][2]) / N[2];
    if (0.0f > d || d > s->len) return;
    uint8_t* const o = ring + s->slot * F360_RAY_REC;
    float q[4];
    const float pt[4] = { 0.0f, 0.0f, d, 1.0f };
    f360_ray_mul(q, r->mats + 64u, pt);
    for (uint32_t k = 0; k < 4u; k++) f360_ray_putf(o + 4u * k, q[k]);
    f360_ray_mul(q, r->mats + 128u, N);
    const float l2 = q[0] * q[0] + q[1] * q[1] + q[2] * q[2];
    const float g = l2 > 0.0f ? 1.0f / sqrtf(l2) : 0.0f;
    for (uint32_t k = 0; k < 3u; k++) f360_ray_putf(o + 16u + 4u * k, q[k] * g);
    f360_ray_put(o + 28u, 0u);
    for (uint32_t c = 0; c < 3u; c++) {
        f360_ray_mul(q, r->mats + 192u, v[c]);
        for (uint32_t k = 0; k < 4u; k++) f360_ray_putf(o + 32u + 16u * c + 4u * k, q[k]);
    }
    f360_ray_putf(o + 80u, d / s->len);
    f360_ray_putf(o + 84u, d);
    f360_ray_put(o + 88u, r->first + i);
    f360_ray_put(o + 92u, 0x01000000u);
    if (s->best > d) { s->best = d; s->best_slot = s->slot; }
    s->slot = (s->slot + 1u) & (F360_RAY_RING - 1u);
    if (s->slot == s->best_slot) s->slot = (s->slot + 1u) & (F360_RAY_RING - 1u);
    s->hits++;
}

/* ring: F360_RAY_RING records, on a 16-byte boundary. The hits; min(hits, 16) records are to go out. *tris: those looked at */
static uint32_t f360_ray_run(const f360_ray_t* r, uint8_t* ring, uint32_t* tris)
{
    const uint8_t* const A = r->mats + 192u;
    float a[4], b[4];
    f360_ray_v(a, r->ends); f360_ray_v(b, r->ends + 16u);
    *tris = 0;
    /* the box in the world, a little larger than it is, and the line wholly to one side of it */
    if (f360_ray_f(A + 12u) == 0.0f && f360_ray_f(A + 28u) == 0.0f && f360_ray_f(A + 44u) == 0.0f && f360_ray_f(A + 60u) == 1.0f) {
        for (uint32_t k = 0; k < 3u; k++) {
            float lo = f360_ray_f(A + 48u + 4u * k), hi = lo;
            for (uint32_t c = 0; c < 3u; c++) {
                const float m = f360_ray_f(A + 16u * c + 4u * k);
                const float x = m * f360_ray_f(r->box + 4u * c), y = m * f360_ray_f(r->box + 16u + 4u * c);
                if (x < y) { lo += x; hi += y; } else { lo += y; hi += x; }
            }
            const float e = (fabsf(lo) + fabsf(hi)) * 2e-6f;
            lo -= e; hi += e;
            if ((a[k] < lo && b[k] < lo) || (a[k] > hi && b[k] > hi)) return 0;
        }
    }
    f360_ray_st s;
    memset(&s, 0, sizeof s);
    { const float x = b[0] - a[0], y = b[1] - a[1], z = b[2] - a[2], w = b[3] - a[3];
      s.len = sqrtf(x * x + y * y + z * z + w * w); s.best = s.len; }
    float M[4][4] __attribute__((aligned(16)));
    for (uint32_t i = 0; i < 4u; i++) {
        float row[4];
        f360_ray_v(row, r->mats + 16u * i);
        f360_ray_mul(M[i], A, row);
    }
    uint32_t i = 0;
#if F360_RAY_VMX
    typedef __vector float vf;
    typedef __vector unsigned char vb;
    const vf nz = (vf)vec_sl(vec_splat_u32(-1), vec_splat_u32(-1)), zero = (vf)vec_splat_u32(0);
    const vb hh = { 0, 1, 2, 3, 4, 5, 6, 7, 16, 17, 18, 19, 20, 21, 22, 23 };       /* the first halves of two */
    const vb ll = { 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 26, 27, 28, 29, 30, 31 };   /* the second halves */
    const vf m0 = vec_ld(0, M[0]), m1 = vec_ld(0, M[1]), m2 = vec_ld(0, M[2]), m3 = vec_ld(0, M[3]);
    const float* p = (const float*)(const void*)r->v;
#define RAY_T(o, v) \
    vf o = vec_madd(F360_SPLATW(v, 0), m0, nz); \
    o = vec_madd(F360_SPLATW(v, 1), m1, o); \
    o = vec_madd(F360_SPLATW(v, 2), m2, o); \
    o = vec_madd(F360_SPLATW(v, 3), m3, o)
    for (; i < r->n; i += 3u, p += 12) {
        __builtin_prefetch(p + 96);
        const vf v0 = vec_ld(0, p), v1 = vec_ld(16, p), v2 = vec_ld(32, p);
        RAY_T(t0, v0); RAY_T(t1, v1); RAY_T(t2, v2);
        const vf m01 = vec_mergeh(t0, t1), m20 = vec_mergeh(t2, t0);   /* x x y y */
        const vf X = vec_perm(m01, m20, hh), Y = vec_perm(m01, m20, ll);   /* of the corners 0 1 2 0 */
        const vf X1 = vec_sld(X, X, 4), Y1 = vec_sld(Y, Y, 4);             /* of 1 2 0 0 */
        const vf e = vec_sub(vec_madd(X, Y1, nz), vec_madd(X1, Y, nz));
        if (__builtin_expect(vec_any_gt(e, zero), 1)) continue;
        f360_ray_hit(r, (const float(*)[4])M, &s, i, ring);
    }
#undef RAY_T
#else
    for (; i < r->n; i += 3u) {
        float x[3], y[3];
        for (uint32_t c = 0; c < 3u; c++) {
            const uint8_t* const q = r->v + 16u * (i + c);
            const float v0 = f360_ray_f(q), v1 = f360_ray_f(q + 4), v2 = f360_ray_f(q + 8), v3 = f360_ray_f(q + 12);
            x[c] = (v0 * M[0][0] + v2 * M[2][0]) + (v1 * M[1][0] + v3 * M[3][0]);
            y[c] = (v0 * M[0][1] + v2 * M[2][1]) + (v1 * M[1][1] + v3 * M[3][1]);
        }
        if (x[0] * y[1] - x[1] * y[0] > 0.0f || x[1] * y[2] - x[2] * y[1] > 0.0f || x[2] * y[0] - x[0] * y[2] > 0.0f) continue;
        f360_ray_hit(r, (const float(*)[4])M, &s, i, ring);
    }
#endif
    *tris = i / 3u;
    return s.hits;
}
#endif
