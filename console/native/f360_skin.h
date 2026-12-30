/* forever360 (hw70): image 1's whole job (kfjob_00538D80, the skinning of one mesh part) as a kernel on guest memory.
 *
 * The SPU job: the input list's pieces one after another, each from a 16-byte boundary, hold the vertices (six floats,
 * a position and a normal, every `stride` bytes), then a count a vertex, then the matrix indices and the weights of all
 * the vertices' influences one after another. Each influence of positive weight takes the position (w = 1) and the
 * normal (w = 0) through its 4x4 matrix (rows of 16 bytes) and adds the result by its weight; the six floats go to the
 * same place in the output. Here the matrices are added by weight first and the two vectors go through the sum: within a
 * rounding of the SPU code's arithmetic, not bit for bit. Everything is big-endian guest memory, read and written in
 * place. work/vmx/skin_test.c runs both forms. */
#ifndef F360_SKIN_H
#define F360_SKIN_H
#include <stdint.h>
#include <string.h>

#if defined(__ALTIVEC__) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ && !defined(F360_SKIN_SCALAR)
#define F360_SKIN_VMX 1
#include <altivec.h>
#include "f360_vmx.h"
#undef bool
#undef vector
#undef pixel
#else
#define F360_SKIN_VMX 0
#endif

typedef struct {
    const uint8_t* in;        /* the vertices */
    const uint8_t* cnt;       /* a u32 a vertex */
    const uint8_t* idx;       /* a u32 an influence */
    const uint8_t* wt;        /* a float an influence */
    const uint8_t* mats;      /* 64 bytes a matrix, on a 16-byte boundary */
    uint8_t* out;
    uint32_t n, stride, nmat, ninf;   /* ninf: the influences there is room for in the input */
} f360_skin_t;

static inline uint32_t f360_skin_rd(const uint8_t* p)
{
#if F360_SKIN_VMX
    return *(const uint32_t*)(const void*)p;
#else
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
#endif
}

/* 0: done; else what was wrong with the input (an influence past its end, a matrix past the table): those are left out */
static uint32_t f360_skin_run(const f360_skin_t* s)
{
    const uint8_t* in = s->in;
    const uint8_t* ip = s->idx;
    const uint8_t* wp = s->wt;
    uint8_t* out = s->out;
    uint32_t left = s->ninf, odd = 0;
#if F360_SKIN_VMX
    typedef __vector float vf;
    typedef __vector unsigned char vb;
    const vf zero = (vf)vec_splat_u32(0);
    for (uint32_t i = 0; i < s->n; i++, in += s->stride, out += s->stride) {
        __builtin_prefetch(in + 512);
        __builtin_prefetch(out + 512, 1);
        const float* const f = (const float*)(const void*)in;
        const vf a = vec_perm(vec_ld(0, f), vec_ld(15, f), vec_lvsl(0, f));    /* x y z nx */
        const vf b = vec_perm(vec_ld(8, f), vec_ld(23, f), vec_lvsl(8, f));    /* z nx ny nz */
        vf r0 = zero, r1 = zero, r2 = zero, r3 = zero;
        uint32_t c = f360_skin_rd(s->cnt + 4u * i);
        if (__builtin_expect(c > left, 0)) { c = left; odd |= 1u; }
        left -= c;
        for (; c; c--, ip += 4, wp += 4) {
            if (*(const int32_t*)(const void*)wp <= 0) continue;               /* a weight not above 0 */
            const uint32_t mi = f360_skin_rd(ip);
            if (__builtin_expect(mi >= s->nmat, 0)) { odd |= 2u; continue; }
            const float* const m = (const float*)(const void*)(s->mats + ((size_t)mi << 6));
            const float* const wf = (const float*)(const void*)wp;
            vf w = vec_lde(0, wf);
            w = F360_SPLATW(vec_perm(w, w, vec_lvsl(0, wf)), 0);
            r0 = vec_madd(vec_ld(0, m), w, r0);
            r1 = vec_madd(vec_ld(16, m), w, r1);
            r2 = vec_madd(vec_ld(32, m), w, r2);
            r3 = vec_madd(vec_ld(48, m), w, r3);
        }
        vf p = vec_madd(F360_SPLATW(a, 0), r0, r3), q = vec_madd(F360_SPLATW(b, 1), r0, zero);
        p = vec_madd(F360_SPLATW(a, 1), r1, p);
        q = vec_madd(F360_SPLATW(b, 2), r1, q);
        p = vec_madd(F360_SPLATW(a, 2), r2, p);
        q = vec_madd(F360_SPLATW(b, 3), r2, q);
        float* const o = (float*)(void*)out;
        p = vec_perm(p, p, vec_lvsr(0, o));
        q = vec_perm(q, q, vec_lvsr(12, o));
        vec_ste(p, 0, o); vec_ste(p, 4, o); vec_ste(p, 8, o);
        vec_ste(q, 12, o); vec_ste(q, 16, o); vec_ste(q, 20, o);
    }
#else
    for (uint32_t i = 0; i < s->n; i++, in += s->stride, out += s->stride) {
        float v[6], r[4][4];
        for (uint32_t k = 0; k < 6u; k++) { const uint32_t w = f360_skin_rd(in + 4u * k); memcpy(&v[k], &w, 4); }
        memset(r, 0, sizeof r);
        uint32_t c = f360_skin_rd(s->cnt + 4u * i);
        if (c > left) { c = left; odd |= 1u; }
        left -= c;
        for (; c; c--, ip += 4, wp += 4) {
            const uint32_t wb = f360_skin_rd(wp), mi = f360_skin_rd(ip);
            if ((int32_t)wb <= 0) continue;
            if (mi >= s->nmat) { odd |= 2u; continue; }
            float w; memcpy(&w, &wb, 4);
            const uint8_t* const m = s->mats + ((size_t)mi << 6);
            for (uint32_t k = 0; k < 16u; k++) {
                const uint32_t b = f360_skin_rd(m + 4u * k);
                float x; memcpy(&x, &b, 4);
                r[k >> 2][k & 3u] += x * w;
            }
        }
        for (uint32_t k = 0; k < 6u; k++) {
            const uint32_t l = k % 3u, g = k - l;
            const float x = (g ? 0.0f : r[3][l]) + v[g] * r[0][l] + v[g + 1u] * r[1][l] + v[g + 2u] * r[2][l];
            uint32_t b; memcpy(&b, &x, 4);
            out[4u * k] = (uint8_t)(b >> 24); out[4u * k + 1u] = (uint8_t)(b >> 16);
            out[4u * k + 2u] = (uint8_t)(b >> 8); out[4u * k + 3u] = (uint8_t)b;
        }
    }
#endif
    return odd;
}
#endif
