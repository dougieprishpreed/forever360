/* forever360 (hw75): what binds a skeleton's node to others (image 2's job, 0x00539E80: a weighted place, a weighted turn
 * and an aim), in place on the node's matrix. Matrices are the guest's: four rows of four big-endian floats, row vectors.
 * From the job's own code: the place at 0x3F50, the turn at 0x43B0 and 0x5DE8 with its helpers at 0xAA0 and 0x8D0, the aim
 * at 0x4B10. `res` holds the job's matrices, `a` the targets' numbers in it and `w` their weights, n of them. */
#ifndef F360_BIND_H
#define F360_BIND_H
#include <math.h>
#include <stdint.h>
#include <string.h>

static inline uint32_t bn_w(const uint8_t* p)
{
    uint32_t v;
    memcpy(&v, p, 4);
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    v = __builtin_bswap32(v);
#endif
    return v;
}
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
static inline float bn_f(const uint8_t* p) { const uint32_t v = bn_w(p); float f; memcpy(&f, &v, 4); return f; }
static inline void bn_s(uint8_t* p, float f) { uint32_t v; memcpy(&v, &f, 4); v = __builtin_bswap32(v); memcpy(p, &v, 4); }
#else   /* straight between memory and the float registers */
typedef float bn_fl __attribute__((may_alias));
static inline float bn_f(const uint8_t* p) { return *(const bn_fl*)p; }
static inline void bn_s(uint8_t* p, float f) { *(bn_fl*)p = f; }
#endif
typedef struct { float x, y, z; } bn_v3;
typedef struct { float x, y, z, w; } bn_q;
static inline bn_v3 bn_row(const uint8_t* p) { const bn_v3 v = { bn_f(p), bn_f(p + 4), bn_f(p + 8) }; return v; }
static inline bn_v3 bn_cross(bn_v3 a, bn_v3 b)
{
    const bn_v3 v = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
    return v;
}
static inline bn_v3 bn_unit(bn_v3 v)   /* a vector of nothing stays nothing */
{
    if (fabsf(v.x) < 1e-15f && fabsf(v.y) < 1e-15f && fabsf(v.z) < 1e-15f) { const bn_v3 o = { 0.0f, 0.0f, 0.0f }; return o; }
    const float k = 1.0f / sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    const bn_v3 o = { v.x * k, v.y * k, v.z * k };
    return o;
}
/* the targets' places by weight */
static bn_v3 bn_mean(const uint8_t* res, const uint8_t* a, const uint8_t* w, uint32_t n)
{
    float x = 0.0f, y = 0.0f, z = 0.0f, sum = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t* const t = res + 64u * bn_w(a + 4u * i) + 48u;
        const float k = bn_f(w + 4u * i);
        x += bn_f(t) * k; y += bn_f(t + 4) * k; z += bn_f(t + 8) * k;
        sum += k;
    }
    if (n > 1u) { const float k = 1.0f / sum; x *= k; y *= k; z *= k; }
    const bn_v3 v = { x, y, z };
    return v;
}
static void bn_place(uint8_t* m, const uint8_t* res, const uint8_t* a, const uint8_t* w, uint32_t n)
{
    const bn_v3 v = bn_mean(res, a, w, n);
    bn_s(m + 48, v.x); bn_s(m + 52, v.y); bn_s(m + 56, v.z);
}
/* a turn's quaternion, its largest part positive (the trace's, if that is over 0, else the largest on the diagonal) */
static bn_q bn_quat(const uint8_t* m)
{
    const float a = bn_f(m), b = bn_f(m + 4), c = bn_f(m + 8), d = bn_f(m + 16), e = bn_f(m + 20), f = bn_f(m + 24),
                g = bn_f(m + 32), h = bn_f(m + 36), i = bn_f(m + 40), tr = a + e + i;
    bn_q q;
    float k;
    if (tr > 0.0f)                { k = tr + 1.0f;       q.x = f - h; q.y = g - c; q.z = b - d; q.w = k; }
    else if (i > e && i > a)      { k = i - a - e + 1.0f; q.x = g + c; q.y = f + h; q.z = k; q.w = b - d; }
    else if (e > a)               { k = e - i - a + 1.0f; q.x = b + d; q.y = k; q.z = f + h; q.w = g - c; }
    else                          { k = a - e - i + 1.0f; q.x = k; q.y = b + d; q.z = g + c; q.w = f - h; }
    k = 0.5f / sqrtf(k);
    q.x *= k; q.y *= k; q.z *= k; q.w *= k;
    return q;
}
static inline float bn_acos(float x)   /* 0 to 1 */
{
    const float p = ((((((-0.0012624911f * x + 0.0066700901f) * x - 0.0170881256f) * x + 0.0308918810f) * x - 0.0501743046f) * x +
                      0.0889789874f) * x - 0.2145988016f) * x + 1.5707963050f;
    return sqrtf(1.0f - x) * p;
}
static inline float bn_sin(float x)    /* 0 to a quarter turn */
{
    const float s = x * x;
    return x + x * s * (-1.6666667e-1f + s * (8.3333333e-3f + s * (-1.9841270e-4f + s * 2.7557319e-6f)));
}
/* the targets' turns by weight: each one's share of the way from no turn, added up as quaternions. One target: its own. */
static void bn_turn(uint8_t* m, const uint8_t* res, const uint8_t* a, const uint8_t* w, uint32_t n)
{
    if (n <= 1u) {
        const uint8_t* const t = res + 64u * bn_w(a);
        if (t != m) memcpy(m, t, 48);
        return;
    }
    float sum = 0.0f;
    for (uint32_t i = 0; i < n; i++) sum += bn_f(w + 4u * i);
    const float inv = 1.0f / sum;
    bn_q s = { 0.0f, 0.0f, 0.0f, 0.0f };
    for (uint32_t i = 0; i < n; i++) {
        const bn_q q = bn_quat(res + 64u * bn_w(a + 4u * i));
        const float t = bn_f(w + 4u * i) * inv, c = fabsf(q.w);
        float k0 = 1.0f - t, k1 = t;
        if (c < 0.999f) {
            const float ang = bn_acos(c), r = 1.0f / bn_sin(ang);
            k0 = bn_sin(k0 * ang) * r;
            k1 = bn_sin(k1 * ang) * r;
        }
        s.x += q.x * k1; s.y += q.y * k1; s.z += q.z * k1;
        s.w += q.w * k1 + (q.w < 0.0f ? -k0 : k0);
    }
    const float k = 1.0f / sqrtf(s.x * s.x + s.y * s.y + s.z * s.z + s.w * s.w);
    const float x = s.x * k, y = s.y * k, z = s.z * k, v = s.w * k, x2 = x + x, y2 = y + y, z2 = z + z;
    bn_s(m, 1.0f - (y * y2 + z * z2)); bn_s(m + 4, x * y2 + v * z2);           bn_s(m + 8, x * z2 - v * y2);            bn_s(m + 12, 0.0f);
    bn_s(m + 16, x * y2 - v * z2);          bn_s(m + 20, 1.0f - (x * x2 + z * z2)); bn_s(m + 24, y * z2 + v * x2);       bn_s(m + 28, 0.0f);
    bn_s(m + 32, x * z2 + v * y2);          bn_s(m + 36, y * z2 - v * x2);          bn_s(m + 40, 1.0f - (x * x2 + y * y2)); bn_s(m + 44, 0.0f);
}
/* turned so that its own direction p[+0x10] points at the targets and p[+0x20] leans up. Up (p[+0x40]): 0 p[+0x30] as it
 * is, 1 the world's y, 2 the place of matrix p[+0x44] (not the way to it: so the game has it), 3 p[+0x30] turned by it. */
static void bn_aim(uint8_t* m, const uint8_t* res, const uint8_t* a, const uint8_t* w, uint32_t n, const uint8_t* p)
{
    const bn_v3 to = bn_mean(res, a, w, n), at = bn_row(m + 48);
    const bn_v3 way = { to.x - at.x, to.y - at.y, to.z - at.z }, d = bn_unit(way);
    bn_v3 u = { 0.0f, 1.0f, 0.0f };
    const uint32_t how = bn_w(p + 0x40);
    if (how == 0u) u = bn_row(p + 0x30);
    else if (how == 2u) u = bn_row(res + 64u * bn_w(p + 0x44) + 48u);
    else if (how == 3u) {
        const uint8_t* const o = res + 64u * bn_w(p + 0x44);
        const bn_v3 l = bn_row(p + 0x30), x = bn_row(o), y = bn_row(o + 16), z = bn_row(o + 32);
        u.x = l.x * x.x + l.y * y.x + l.z * z.x;
        u.y = l.x * x.y + l.y * y.y + l.z * z.y;
        u.z = l.x * x.z + l.y * y.z + l.z * z.z;
    }
    u = bn_unit(u);
    const bn_v3 s = bn_unit(bn_cross(d, u));
    u = bn_unit(bn_cross(s, d));
    const bn_v3 la = bn_unit(bn_row(p + 0x10)), lb = bn_unit(bn_row(p + 0x20)), ln = bn_unit(bn_cross(la, lb)),
                lu = bn_unit(bn_cross(ln, la));
    /* the first row's last term is the job's own: its 3x3 product runs as a 4x4, whose fourth row is the other matrix's
     * first and whose fourth number there is left over from a shuffle (0x5930) */
    const float q = lu.y;
    bn_s(m, la.x * d.x + lu.x * u.x + ln.x * s.x + q * la.x);     bn_s(m + 4, la.x * d.y + lu.x * u.y + ln.x * s.y + q * lu.x);
    bn_s(m + 8, la.x * d.z + lu.x * u.z + ln.x * s.z + q * ln.x); bn_s(m + 12, 0.0f);
    bn_s(m + 16, la.y * d.x + lu.y * u.x + ln.y * s.x); bn_s(m + 20, la.y * d.y + lu.y * u.y + ln.y * s.y);
    bn_s(m + 24, la.y * d.z + lu.y * u.z + ln.y * s.z); bn_s(m + 28, 0.0f);
    bn_s(m + 32, la.z * d.x + lu.z * u.x + ln.z * s.x); bn_s(m + 36, la.z * d.y + lu.z * u.y + ln.z * s.y);
    bn_s(m + 40, la.z * d.z + lu.z * u.z + ln.z * s.z); bn_s(m + 44, 0.0f);
}
#endif
