/* forever360 (hw70): the game's own box test, two leaf functions its frame thread calls for every object it may draw, as
 * kernels the re-host puts in their place (console/rehost/rehost.c, F360_BOX).
 *
 *   0x36A668 (out, box, m): the box (min at +0, max at +16, three floats each) taken corner by corner through the 4x4
 *     matrix, each corner divided by its w; the smallest and the largest x, y, z to out +0 and +16, w 0.
 *   0x36A4A0 (planes, box): the box against six planes (16 bytes each; a byte a plane at +0xE0: bit 0/1/2, take the
 *     box's smaller x/y/z for the corner tested first). 0: a plane has it all behind; 1: cut by one; 2: inside all.
 *
 * The originals carry every corner from the float registers to the vector ones and back through memory. The Xenon has no
 * store forwarding: each such pass is a stall of 40 cycles and more, about five a corner in the first and four a plane
 * in the second. Here all of it stays in vector registers. Same arithmetic but for the order of the sums and the
 * reciprocal (an estimate with one Newton step, exactly 1 for w = 1, which every affine matrix gives).
 * work/vmx/box_test.c runs them against the game's own code.
 *
 * Entered from game code by a jump: r2 and r13 are the game's there, so nothing in them may go through either
 * (work/vmx/box_abi.sh reads the console's object for it); the stack is the game's too, and has the room. */
#ifndef F360_BOX_H
#define F360_BOX_H
#include <altivec.h>
#include "f360_vmx.h"
#undef bool
#undef vector
#undef pixel
#include <stdint.h>
typedef __vector float f360_vf;
typedef __vector unsigned int f360_vu;
typedef __vector __bool int f360_vm;

static inline __attribute__((always_inline)) f360_vf f360_box_ld(const float* p)
{
    return vec_perm(vec_ld(0, p), vec_ld(15, p), vec_lvsl(0, p));
}
static inline __attribute__((always_inline)) f360_vf f360_box_rcp(f360_vf w, f360_vf one)
{
    const f360_vf e = vec_re(w);
    const f360_vf r = vec_madd(e, vec_nmsub(e, w, one), e);
    /* w 0 or infinite: the estimate as it is, the step gives no number there */
    return vec_sel(vec_sel(e, r, vec_cmpeq(r, r)), one, vec_cmpeq(w, one));
}
static inline __attribute__((always_inline)) f360_vf f360_box_least(f360_vf x, f360_vf y, f360_vf z, f360_vf zero, int most)
{
#define F360_MM(a, b) (most ? vec_max((a), (b)) : vec_min((a), (b)))
    const f360_vf a = F360_MM(vec_mergeh(x, z), vec_mergel(x, z)), b = F360_MM(vec_mergeh(y, zero), vec_mergel(y, zero));
    return F360_MM(vec_mergeh(a, b), vec_mergel(a, b));
#undef F360_MM
}

static inline __attribute__((always_inline)) void f360_box_through(float* out, const float* box, const float* m)
{
    const f360_vf zero = (f360_vf)vec_splat_u32(0), one = vec_ctf(vec_splat_u32(1), 0);
    const f360_vf lo = f360_box_ld(box), hi = f360_box_ld(box + 4);
    const f360_vf m0 = vec_ld(0, m), m1 = vec_ld(16, m), m2 = vec_ld(32, m), m3 = vec_ld(48, m);
    /* four corners a register: x larger, smaller, larger, smaller; y larger twice, smaller twice; z larger in the
     * first four, smaller in the others */
    const f360_vf cx = vec_mergeh(F360_SPLATW(hi, 0), F360_SPLATW(lo, 0));
    const f360_vf cy = vec_sld(F360_SPLATW(hi, 1), F360_SPLATW(lo, 1), 8);
    const f360_vf z0 = F360_SPLATW(hi, 2), z1 = F360_SPLATW(lo, 2);
#define F360_ROW(k) vec_madd(F360_SPLATW(m1, k), cy, vec_madd(F360_SPLATW(m0, k), cx, F360_SPLATW(m3, k)))
    const f360_vf ax = F360_ROW(0), ay = F360_ROW(1), az = F360_ROW(2), aw = F360_ROW(3);
#undef F360_ROW
    const f360_vf mx = F360_SPLATW(m2, 0), my = F360_SPLATW(m2, 1), mz = F360_SPLATW(m2, 2), mw = F360_SPLATW(m2, 3);
    const f360_vf r0 = f360_box_rcp(vec_madd(mw, z0, aw), one), r1 = f360_box_rcp(vec_madd(mw, z1, aw), one);
    const f360_vf x0 = vec_madd(vec_madd(mx, z0, ax), r0, zero), x1 = vec_madd(vec_madd(mx, z1, ax), r1, zero);
    const f360_vf y0 = vec_madd(vec_madd(my, z0, ay), r0, zero), y1 = vec_madd(vec_madd(my, z1, ay), r1, zero);
    const f360_vf v0 = vec_madd(vec_madd(mz, z0, az), r0, zero), v1 = vec_madd(vec_madd(mz, z1, az), r1, zero);
    vec_st(f360_box_least(vec_min(x0, x1), vec_min(y0, y1), vec_min(v0, v1), zero, 0), 0, out);
    vec_st(f360_box_least(vec_max(x0, x1), vec_max(y0, y1), vec_max(v0, v1), zero, 1), 16, out);
}

static inline __attribute__((always_inline)) uint32_t f360_box_planes(const float* pl, const float* box)
{
    const f360_vf zero = (f360_vf)vec_splat_u32(0);
    const f360_vu none = vec_splat_u32(0), b1 = vec_splat_u32(1), b2 = vec_splat_u32(2), b4 = vec_splat_u32(4);
    const f360_vf lo = f360_box_ld(box), hi = f360_box_ld(box + 4);
    const f360_vf p0 = vec_ld(0, pl), p1 = vec_ld(16, pl), p2 = vec_ld(32, pl), p3 = vec_ld(48, pl);
    const f360_vf p4 = vec_ld(64, pl), p5 = vec_ld(80, pl);
    /* a byte a plane, each in a word of its own */
    const __vector unsigned char by = vec_ld(0xE0, (const unsigned char*)pl);
    const __vector unsigned short h = (__vector unsigned short)vec_mergeh((__vector unsigned char)none, by);
    const f360_vu ba = (f360_vu)vec_mergeh((__vector unsigned short)none, h);
    const f360_vu bt = (f360_vu)vec_mergel((__vector unsigned short)none, h);
    const f360_vu bb = vec_mergeh(F360_SPLATW(bt, 0), F360_SPLATW(bt, 1));
    const f360_vf lx = F360_SPLATW(lo, 0), ly = F360_SPLATW(lo, 1), lz = F360_SPLATW(lo, 2);
    const f360_vf hx = F360_SPLATW(hi, 0), hy = F360_SPLATW(hi, 1), hz = F360_SPLATW(hi, 2);
    /* planes 0 to 3, then 4, 5, 4, 5: their x, y, z and w in a register each */
    const f360_vf s0 = vec_mergeh(p0, p2), s1 = vec_mergel(p0, p2), s2 = vec_mergeh(p1, p3), s3 = vec_mergel(p1, p3);
    const f360_vf ax = vec_mergeh(s0, s2), ay = vec_mergel(s0, s2), az = vec_mergeh(s1, s3), aw = vec_mergel(s1, s3);
    const f360_vf t0 = vec_mergeh(p4, p4), t1 = vec_mergel(p4, p4), t2 = vec_mergeh(p5, p5), t3 = vec_mergel(p5, p5);
    const f360_vf bx = vec_mergeh(t0, t2), byy = vec_mergel(t0, t2), bz = vec_mergeh(t1, t3), bw = vec_mergel(t1, t3);
    const f360_vm ax1 = vec_cmpeq(vec_and(ba, b1), b1), ay1 = vec_cmpeq(vec_and(ba, b2), b2), az1 = vec_cmpeq(vec_and(ba, b4), b4);
    const f360_vm bx1 = vec_cmpeq(vec_and(bb, b1), b1), by1 = vec_cmpeq(vec_and(bb, b2), b2), bz1 = vec_cmpeq(vec_and(bb, b4), b4);
#define F360_DOT(X, Y, Z, W, cx, cy, cz) vec_madd(X, cx, vec_madd(Y, cy, vec_madd(Z, cz, W)))
    const f360_vf a0 = F360_DOT(ax, ay, az, aw, vec_sel(hx, lx, ax1), vec_sel(hy, ly, ay1), vec_sel(hz, lz, az1));
    const f360_vf b0 = F360_DOT(bx, byy, bz, bw, vec_sel(hx, lx, bx1), vec_sel(hy, ly, by1), vec_sel(hz, lz, bz1));
    const f360_vf a9 = F360_DOT(ax, ay, az, aw, vec_sel(lx, hx, ax1), vec_sel(ly, hy, ay1), vec_sel(lz, hz, az1));
    const f360_vf b9 = F360_DOT(bx, byy, bz, bw, vec_sel(lx, hx, bx1), vec_sel(ly, hy, by1), vec_sel(lz, hz, bz1));
#undef F360_DOT
    if (vec_any_ne((f360_vu)vec_or(vec_cmpgt(zero, a0), vec_cmpgt(zero, b0)), none)) return 0;
    return vec_any_ne((f360_vu)vec_or(vec_cmpgt(zero, a9), vec_cmpgt(zero, b9)), none) ? 1u : 2u;
}
#endif
