/* forever360 (hw75): the sound engine's inner loops (the nuSound2 SPU task) as kernels on its local store.
 *
 * hw74's crowded level: the engine's rounds (256 samples of everything that sounds) took 4.6 to 5.3 ms of the 5.33 a
 * round has, on a hardware thread of its own, and fell behind whenever the rest of the console was busy (the crackle).
 * Half of it was these few loops, lifted one SPU instruction at a time: the resampler (0x8FF0, a fifth of it), the
 * ADPCM decoder (0x5760-0x5BBC), the clears, the clip, the pan and the mix. Here they work on the local store straight,
 * four floats at a time. Within a rounding of the SPU code, not bit for bit.
 *
 * Everything is big-endian memory. ls: the 256 KB; addresses are local store addresses. work/vmx/sound_test.c runs both
 * forms against each other; F360_NATIVE_SOUND=2 checks them against the lifted code in the game. */
#ifndef F360_SOUND_H
#define F360_SOUND_H
#include <stdint.h>
#include <string.h>

#if defined(__ALTIVEC__) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__ && !defined(F360_SND_SCALAR)
#define F360_SND_VMX 1
#include <altivec.h>
#include "f360_vmx.h"
#undef bool
#undef vector
#undef pixel
typedef __vector float snd_vf;
typedef __vector unsigned char snd_vb;
#else
#define F360_SND_VMX 0
#endif

#define SND_LS(a) ((a) & 0x3FFF0u)
#define SND_TMP 256u            /* the most frames a call */

static inline uint32_t snd_rd32(const uint8_t* p)
{
#if F360_SND_VMX
    return *(const uint32_t*)(const void*)p;
#else
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
#endif
}
static inline void snd_wr32(uint8_t* p, uint32_t v)
{
#if F360_SND_VMX
    *(uint32_t*)(void*)p = v;
#else
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
#endif
}
static inline float snd_rdf(const uint8_t* p)
{
#if F360_SND_VMX
    return *(const float*)(const void*)p;      /* not through an integer: that is a store and a load */
#else
    const uint32_t v = snd_rd32(p); float f; memcpy(&f, &v, 4); return f;
#endif
}
static inline void snd_wrf(uint8_t* p, float f)
{
#if F360_SND_VMX
    *(float*)(void*)p = f;
#else
    uint32_t v; memcpy(&v, &f, 4); snd_wr32(p, v);
#endif
}
static inline int snd_fits(uint32_t a, uint32_t bytes) { return SND_LS(a) + bytes <= 0x40000u; }

/* dst[i] = src at the place `phase + i * step` between two frames (8 floats each). Returns 0 with nothing done when
 * the places leave the local store (or are no sensible numbers): the lifted code's then. */
static int snd_resample(uint8_t* ls, uint32_t dst, uint32_t src, uint32_t n, float step, float phase)
{
    if (!(phase >= 0.0f && step >= 0.0f && n && n <= SND_TMP)) return 0;
    const float end = phase + step * (float)n;
    if (!(end < 8190.0f) || !snd_fits(src, ((uint32_t)end + 3u) * 32u) || !snd_fits(dst, n * 32u)) return 0;
    if (SND_LS(dst) < SND_LS(src) + ((uint32_t)end + 3u) * 32u && SND_LS(src) < SND_LS(dst) + n * 32u) return 0;   /* over itself */
    uint8_t* d = ls + SND_LS(dst);
    const uint8_t* const s = ls + SND_LS(src);
#if F360_SND_VMX
    float ph[SND_TMP + 4] __attribute__((aligned(16)));
    uint32_t ix[SND_TMP + 4] __attribute__((aligned(16)));
    float fr[SND_TMP + 4] __attribute__((aligned(16)));
    float x = phase;
    for (uint32_t i = 0; i < n; i++) { ph[i] = x; x += step; }
    for (uint32_t i = n; i & 3u; i++) ph[i] = 0.0f;
    const __vector unsigned int five = vec_splat_u32(5);
    for (uint32_t i = 0; i < n; i += 4) {
        const snd_vf v = vec_ld(0, ph + i);
        const __vector signed int t = vec_cts(v, 0);
        vec_st(vec_sub(v, vec_ctf(t, 0)), 0, fr + i);
        vec_st(vec_sl((__vector unsigned int)t, five), 0, ix + i);
    }
#define SND_ONE(k) { const float* const p = (const float*)(const void*)(s + ix[i + (k)]); \
        const snd_vf a0 = vec_ld(0, p), a1 = vec_ld(16, p), b0 = vec_ld(32, p), b1 = vec_ld(48, p); \
        const snd_vf w = F360_SPLATW(f, (k)); \
        vec_st(vec_madd(vec_sub(b0, a0), w, a0), 32 * (k), (float*)(void*)d); \
        vec_st(vec_madd(vec_sub(b1, a1), w, a1), 32 * (k) + 16, (float*)(void*)d); }
    uint32_t i = 0;
    for (; i + 4u <= n; i += 4, d += 128) {
        const snd_vf f = vec_ld(0, fr + i);
        __builtin_prefetch(d + 384, 1);
        __builtin_prefetch(s + ix[i] + 384);
        SND_ONE(0) SND_ONE(1) SND_ONE(2) SND_ONE(3)
    }
#undef SND_ONE
    for (; i < n; i++, d += 32) {
        const uint8_t* const p = s + ix[i];
        for (uint32_t c = 0; c < 32u; c += 4) {
            const float a = snd_rdf(p + c);
            snd_wrf(d + c, a + (snd_rdf(p + 32u + c) - a) * fr[i]);
        }
    }
#else
    float x = phase;
    for (uint32_t i = 0; i < n; i++, d += 32, x += step) {
        const uint32_t ix = (uint32_t)x;
        const float f = x - (float)ix;
        const uint8_t* const p = s + ix * 32u;
        for (uint32_t c = 0; c < 32u; c += 4) {
            const float a = snd_rdf(p + c);
            snd_wrf(d + c, a + (snd_rdf(p + 32u + c) - a) * f);
        }
    }
#endif
    return 1;
}

/* dst += src, n frames of 8 floats */
static void snd_mix(uint8_t* ls, uint32_t dst, uint32_t src, uint32_t n)
{
    uint8_t* d = ls + SND_LS(dst);
    const uint8_t* s = ls + SND_LS(src);
#if F360_SND_VMX
    uint32_t i = 0;
    for (; i + 4u <= n; i += 4, d += 128, s += 128) {
        float* const o = (float*)(void*)d;
        const float* const p = (const float*)(const void*)s;
        __builtin_prefetch(d + 512, 1);
        __builtin_prefetch(s + 512);
        const snd_vf a = vec_add(vec_ld(0, o), vec_ld(0, p)), b = vec_add(vec_ld(16, o), vec_ld(16, p));
        const snd_vf c = vec_add(vec_ld(32, o), vec_ld(32, p)), e = vec_add(vec_ld(48, o), vec_ld(48, p));
        const snd_vf f = vec_add(vec_ld(64, o), vec_ld(64, p)), g = vec_add(vec_ld(80, o), vec_ld(80, p));
        const snd_vf h = vec_add(vec_ld(96, o), vec_ld(96, p)), j = vec_add(vec_ld(112, o), vec_ld(112, p));
        vec_st(a, 0, o); vec_st(b, 16, o); vec_st(c, 32, o); vec_st(e, 48, o);
        vec_st(f, 64, o); vec_st(g, 80, o); vec_st(h, 96, o); vec_st(j, 112, o);
    }
    for (i *= 2; i < 2u * n; i++, d += 16, s += 16)
        vec_st(vec_add(vec_ld(0, (float*)(void*)d), vec_ld(0, (const float*)(const void*)s)), 0, (float*)(void*)d);
#else
    for (uint32_t i = 0; i < n * 8u; i++) snd_wrf(d + 4u * i, snd_rdf(d + 4u * i) + snd_rdf(s + 4u * i));
#endif
}

/* dst = src * gains, n frames of 8 floats; the gains (par) go to those at par + 32 over the frames, and are them after */
static void snd_volume(uint8_t* ls, uint32_t dst, uint32_t src, uint32_t n, uint32_t par)
{
    uint8_t* d = ls + SND_LS(dst);
    const uint8_t* s = ls + SND_LS(src);
    uint8_t* const g = ls + SND_LS(par);
    const float inv = n ? 1.0f / (float)(int32_t)n : 0.0f;
#if F360_SND_VMX
    float tmp[4] __attribute__((aligned(16)));
    tmp[0] = inv;
    float* const gf = (float*)(void*)g;
    snd_vf c0 = vec_ld(0, gf), c1 = vec_ld(16, gf);
    const snd_vf t0 = vec_ld(32, gf), t1 = vec_ld(48, gf);
    const snd_vf zero = (snd_vf)vec_splat_u32(0);
    snd_vf k = vec_lde(0, tmp);
    k = F360_SPLATW(k, 0);
    const snd_vf s0 = vec_madd(vec_sub(t0, c0), k, zero), s1 = vec_madd(vec_sub(t1, c1), k, zero);
    for (uint32_t i = 0; i < n; i++, d += 32, s += 32) {
        __builtin_prefetch(d + 384, 1);
        __builtin_prefetch(s + 384);
        c0 = vec_add(c0, s0); c1 = vec_add(c1, s1);
        vec_st(vec_madd(vec_ld(0, (const float*)(const void*)s), c0, zero), 0, (float*)(void*)d);
        vec_st(vec_madd(vec_ld(16, (const float*)(const void*)s), c1, zero), 16, (float*)(void*)d);
    }
    vec_st(t0, 0, gf); vec_st(t1, 16, gf);
#else
    float c[8], st[8];
    for (uint32_t k = 0; k < 8u; k++) { c[k] = snd_rdf(g + 4u * k); st[k] = (snd_rdf(g + 32u + 4u * k) - c[k]) * inv; }
    for (uint32_t i = 0; i < n; i++, d += 32, s += 32)
        for (uint32_t k = 0; k < 8u; k++) { c[k] += st[k]; snd_wrf(d + 4u * k, snd_rdf(s + 4u * k) * c[k]); }
    memmove(g, g + 32, 32);
#endif
}

/* One channel onto 8: dst (= or +=) src[i * 32] * gains; the gains at cur go to gain * those at tgt, and are them after */
static void snd_pan(uint8_t* ls, uint32_t dst, uint32_t src, uint32_t n, uint32_t tgt, uint32_t cur, float gain, int add)
{
    uint8_t* d = ls + SND_LS(dst);
    const uint8_t* s = ls + (src & 0x3FFFCu);
    const uint8_t* const t = ls + SND_LS(tgt);
    uint8_t* const c = ls + SND_LS(cur);
    const float inv = n ? 1.0f / (float)(int32_t)n : 0.0f;
#if F360_SND_VMX
    float tmp[8] __attribute__((aligned(16)));
    tmp[0] = inv; tmp[4] = gain;
    const snd_vf zero = (snd_vf)vec_splat_u32(0);
    snd_vf k = vec_lde(0, tmp), g = vec_lde(0, tmp + 4);
    k = F360_SPLATW(k, 0); g = F360_SPLATW(g, 0);
    snd_vf c0 = vec_ld(0, (float*)(void*)c), c1 = vec_ld(16, (float*)(void*)c);
    const snd_vf t0 = vec_madd(vec_ld(0, (const float*)(const void*)t), g, zero);
    const snd_vf t1 = vec_madd(vec_ld(16, (const float*)(const void*)t), g, zero);
    const snd_vf s0 = vec_madd(vec_sub(t0, c0), k, zero), s1 = vec_madd(vec_sub(t1, c1), k, zero);
    /* the sample is the word at the same place of every frame's first 16 bytes */
    const snd_vb lane = (snd_vb)F360_SPLATW((__vector unsigned int)vec_lvsl(0, (const float*)(const void*)s), 0);
    for (uint32_t i = 0; i < n; i++, d += 32, s += 32) {
        __builtin_prefetch(d + 384, 1);
        __builtin_prefetch(s + 384);
        snd_vf v = vec_ld(0, (const float*)(const void*)s);
        v = vec_perm(v, v, lane);
        c0 = vec_add(c0, s0); c1 = vec_add(c1, s1);
        const snd_vf o0 = add ? vec_ld(0, (float*)(void*)d) : zero, o1 = add ? vec_ld(16, (float*)(void*)d) : zero;
        vec_st(vec_madd(v, c0, o0), 0, (float*)(void*)d);
        vec_st(vec_madd(v, c1, o1), 16, (float*)(void*)d);
    }
    vec_st(t0, 0, (float*)(void*)c); vec_st(t1, 16, (float*)(void*)c);
#else
    float cv[8], st[8], tv[8];
    for (uint32_t k = 0; k < 8u; k++) {
        cv[k] = snd_rdf(c + 4u * k); tv[k] = snd_rdf(t + 4u * k) * gain; st[k] = (tv[k] - cv[k]) * inv;
    }
    for (uint32_t i = 0; i < n; i++, d += 32, s += 32) {
        const float v = snd_rdf(s);
        for (uint32_t k = 0; k < 8u; k++) {
            cv[k] += st[k];
            snd_wrf(d + 4u * k, (add ? snd_rdf(d + 4u * k) : 0.0f) + v * cv[k]);
        }
    }
    for (uint32_t k = 0; k < 8u; k++) snd_wrf(c + 4u * k, tv[k]);
#endif
}

/* bytes of floats from a kept between -1 and 1 */
static void snd_clip(uint8_t* ls, uint32_t a, uint32_t bytes)
{
    uint8_t* p = ls + SND_LS(a);
#if F360_SND_VMX
    const snd_vf one = vec_ctf(vec_splat_s32(1), 0), mone = vec_ctf(vec_splat_s32(-1), 0);
    for (uint32_t i = 0; i < bytes; i += 64, p += 64) {
        float* const o = (float*)(void*)p;
        __builtin_prefetch(p + 512, 1);
        const snd_vf x = vec_ld(0, o), y = vec_ld(16, o), z = vec_ld(32, o), w = vec_ld(48, o);
        vec_st(vec_max(vec_min(x, one), mone), 0, o);
        vec_st(vec_max(vec_min(y, one), mone), 16, o);
        vec_st(vec_max(vec_min(z, one), mone), 32, o);
        vec_st(vec_max(vec_min(w, one), mone), 48, o);
    }
#else
    for (uint32_t i = 0; i < bytes; i += 4, p += 4) {
        const float x = snd_rdf(p);
        if (x > 1.0f) snd_wrf(p, 1.0f); else if (x < -1.0f) snd_wrf(p, -1.0f);
    }
#endif
}

/* ---- ADPCM (the PS3's VAG blocks: 16 bytes, 28 samples) ---------------------------------------------------------- */
/* The stream's state in the local store: +0 the next block's place, +4 and +8 a base taken off and added, +12 and +180
 * (loops done, of how many), +16 the next sample, +20 and +24 the last two samples, +28 samples left of the 28 decoded
 * at +32, +144 the data's address in main memory, +148 the ring's size, +160 the last sample, +165 a ring (else one
 * piece), +166 play on past +168 */
typedef struct { uint32_t out, want, done; } snd_vag_t;     /* r81, r83, r86 */
static float s_snd_nib[16][16];      /* [shift][nibble], so no integer goes to a float through memory */
static int s_snd_nib_ok;
static void snd_vag_init(void)
{
    for (int sh = 0; sh < 16; sh++)
        for (int v = 0; v < 16; v++) s_snd_nib[sh][v] = (float)((int32_t)(int16_t)(v << 12) >> sh);
    s_snd_nib_ok = 1;
}
/* The block at p decoded into st + 32, after the last two samples */
static void snd_vag_block(uint8_t* st, const uint8_t* p, float f0, float f1)
{
    const float* const t = s_snd_nib[p[0] & 15u];
    float h1 = snd_rdf(st + 20), h2 = snd_rdf(st + 24);
    uint8_t* o = st + 32;
    for (uint32_t i = 2; i < 16u; i++, o += 8) {
        const uint32_t b = p[i];
        const float a = t[b & 15u] + (f0 * h1 + f1 * h2);
        const float c = t[b >> 4] + (f0 * a + f1 * h1);
        snd_wrf(o, a); snd_wrf(o + 4, c);
        h2 = a; h1 = c;
    }
    snd_wrf(st + 20, h1); snd_wrf(st + 24, h2);
}
/* samples [from, to) of the 28 at st + 32, scaled, each to all 8 floats of a frame at d */
static void snd_vag_out(uint8_t* d, const uint8_t* st, uint32_t from, uint32_t to)
{
#if F360_SND_VMX
    /* 2^-15: 1.0 as a fixed point number with 15 places */
    const snd_vf zero = (snd_vf)vec_splat_u32(0), k = vec_ctf(vec_splat_s32(1), 15);
    const float* const v = (const float*)(const void*)(st + 32);
    for (uint32_t i = from; i < to; ) {
        const snd_vf q = vec_madd(vec_ld(0, v + (i & ~3u)), k, zero);
#define SND_OUT(j) { const snd_vf x = F360_SPLATW(q, (j)); \
            vec_st(x, 0, (float*)(void*)d); vec_st(x, 16, (float*)(void*)d); d += 32; if (++i >= to) return; }
        switch (i & 3u) {
        case 0: SND_OUT(0) /* fall through */
        case 1: SND_OUT(1) /* fall through */
        case 2: SND_OUT(2) /* fall through */
        default: SND_OUT(3)
        }
#undef SND_OUT
    }
#else
    for (uint32_t i = from; i < to; i++, d += 32) {
        const float x = snd_rdf(st + 32u + 4u * i) * (1.0f / 32768.0f);
        for (uint32_t k = 0; k < 32u; k += 4) snd_wrf(d + k, x);
    }
#endif
}
/* One pass of the decoder's loop (0x5760): a block decoded when none is left, then samples put out up to the block's
 * end, the stream's or the call's. 1: done and the loop goes on (or w->want is 0); 0: nothing done, a case for the
 * lifted code (a block that says stop, a missing ring); 2: the samples are out (*take of them from *avail, the sample
 * before them *at) and the stream ends there: the lifted code takes it from 0x5AC8. */
static int snd_vag_pass(uint8_t* ls, uint32_t state, uint32_t coefs, snd_vag_t* w, const uint8_t* mem, uint32_t out3[3])
{
    uint8_t* const st = ls + SND_LS(state);
    uint32_t avail = snd_rd32(st + 28);
    if (!avail) {
        const uint32_t pos = snd_rd32(st);
        uint32_t ea = snd_rd32(st + 144);
        if (!st[165]) ea += pos;
        else {
            const uint32_t ring = snd_rd32(st + 148);
            if (!ring) return 0;
            if (snd_rd32(st + 12) == snd_rd32(st + 180) && !st[166] && pos + 16u > snd_rd32(st + 168)) return 0;
            ea += (snd_rd32(st + 8) + pos - snd_rd32(st + 4)) % ring;
        }
        if (ea < 0x10000u || ea >= 0x40000000u) return 0;
        const uint8_t* const p = mem + ea;
        if (p[1] == 7u) return 0;
        __builtin_prefetch(p + 128);
        const uint8_t* const c = ls + ((coefs + (uint32_t)(p[0] >> 4) * 8u) & 0x3FFFCu);
        snd_vag_block(st, p, snd_rdf(c), snd_rdf(c + 4));
        snd_wr32(st, pos + 16u);
        avail = 28u;
    }
    if (avail > 28u) return 0;
    const uint32_t from = 28u - avail, at = snd_rd32(st + 16), end = snd_rd32(st + 160);
    uint32_t n = end - at;
    if (avail < n) n = avail;
    if (w->want < n) n = w->want;
    if (!snd_fits(w->out, n * 32u)) { snd_wr32(st + 28, avail); return 0; }
    snd_vag_out(ls + SND_LS(w->out), st, from, from + n);
    w->out += n * 32u;
    if (end <= at + n) { out3[0] = at; out3[1] = n; out3[2] = avail; return 2; }
    snd_wr32(st + 16, at + n);
    snd_wr32(st + 28, avail - n);
    w->done += n;
    w->want -= n;
    return 1;
}
#endif
