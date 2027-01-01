/* forever360: every vertex and fragment program the game ships (Cg binaries lying uncompressed in kdp_ps3_os.DAT),
 * decompiled and rewritten for the Xenos exactly as the renderer does at run time (rsx_draw_engine.c, rsx_vulkan_backend.c),
 * so the console's shader pack holds them all instead of those a PC run happened to draw. The text is the pack's key.
 *
 *   shader_library <kdp_ps3_os.DAT> <out dir>
 *
 * Writes each distinct program once as <out>/<hash>.<x|y>.hlsl (tools/misses_split.py's form, for tools/hlsl_cache), and
 * index.txt: hash, stage, variant, archive offset, parameters, and for a fragment the id the draw lists give it
 * (rsx_fp_structural_hash's low word as the console works it out, its counts big-endian: "fp 2F4890A8"). Fragment variants: as is, and with each alpha test the
 * game could ask for (GREATER, GEQUAL, NOTEQUAL; the function comes from each model's material). Vertex variants: as is, and
 * passing the clip w. Game data: never committed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rsx_fp_decompiler.h"
#include "rsx_vp_decompiler.h"
#include "rsx_hlsl_xenos.h"

static u32 rd(const u8* p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static u8 b[0x40000];
static char vs[1u << 18], ps[1u << 18];
static unsigned long long seen[8192];
static unsigned nseen, nfail, nprog[2];
static FILE* idx;
static const char* dir;

static unsigned long long be4(u32 v, unsigned long long h)
{
    for (int i = 24; i >= 0; i -= 8) h = (h ^ (u8)(v >> i)) * 1099511628211ull;
    return h;
}
/* rsx_fp_structural_hash (rsx_fp_decompiler.c) on the big-endian console: the draw lists' fp */
static unsigned console_id(const u8* uc, u32 bytes)
{
    unsigned long long h = be4(0x31535046u, 1469598103934665603ull);
    u32 ni = 0, nc = 0;
    for (u32 o = 0; o + 16 <= bytes; o += 16) {
        u32 w[4];
        for (int k = 0; k < 4; k++) { w[k] = rsx_fp_read_word(uc + o + k * 4); h = (h ^ w[k]) * 1099511628211ull; }
        ni++;
        if ((w[1] & 3) == 2 || (w[2] & 3) == 2 || (w[3] & 3) == 2) { nc++; o += 16; }
        if (w[0] & 1) break;
    }
    return (unsigned)be4(nc, be4(ni, h));
}

static void put(const char* hlsl, int stage, int pass_w, const char* variant, unsigned long long at, const char* params)
{
    u16 map[256]; u32 nmap = 0; char why[128] = { 0 };
    char* x = rsx_hlsl_xenos(hlsl, stage ? RSX_SHADER_STAGE_FRAGMENT : RSX_SHADER_STAGE_VERTEX, pass_w, stage ? NULL : map,
                             stage ? 0 : 256, stage ? NULL : &nmap, why, sizeof why);
    if (!x) { nfail++; fprintf(idx, "REFUSED %c %s %llX: %s | %s\n", stage ? 'y' : 'x', variant, at, why, params); return; }
    unsigned long long h = 0xCBF29CE484222325ull;
    h = (h ^ (unsigned)(stage ? 'y' : 'x')) * 0x100000001B3ull;
    for (const char* c = x; *c; c++) h = (h ^ (u8)*c) * 0x100000001B3ull;
    fprintf(idx, "%016llX %c %s %llX | %s\n", h, stage ? 'y' : 'x', variant, at, params);
    for (unsigned i = 0; i < nseen; i++) if (seen[i] == h) { free(x); return; }
    if (nseen < 8192) seen[nseen++] = h;
    char p[1024];
    snprintf(p, sizeof p, "%s/%016llX.%c.hlsl", dir, h, stage ? 'y' : 'x');
    FILE* f = fopen(p, "wb");
    if (f) { fputs(x, f); fclose(f); }
    free(x);
}

int main(int argc, char** argv)
{
    if (argc < 3) { fprintf(stderr, "usage: shader_library <kdp_ps3_os.DAT> <out dir>\n"); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "can't open %s\n", argv[1]); return 2; }
    dir = argv[2];
    char p[1024];
    snprintf(p, sizeof p, "%s/index.txt", dir);
    if (!(idx = fopen(p, "w"))) { fprintf(stderr, "can't write %s\n", p); return 2; }
    /* the archive's files start on 2 KB: a Cg binary's first words are its profile (7003 vertex, 7004 fragment) and
     * revision 6 */
    static u8 chunk[1u << 22];
    unsigned long long base = 0;
    size_t n;
    static unsigned long long at[8192];
    unsigned nat = 0;
    while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) {
        for (size_t o = 0; o + 12 <= n; o += 16)
            if ((rd(chunk + o) == 7003u || rd(chunk + o) == 7004u) && rd(chunk + o + 4) == 6u && nat < 8192)
                at[nat++] = base + o;
        base += n;
    }
    for (unsigned i = 0; i < nat; i++) {
#ifdef _WIN32
        _fseeki64(f, (long long)at[i], SEEK_SET);
#else
        fseeko(f, (off_t)at[i], SEEK_SET);
#endif
        const size_t got = fread(b, 1, sizeof b, f);
        const u32 total = rd(b + 8), npar = rd(b + 12), par = rd(b + 16), prog = rd(b + 20), usz = rd(b + 24), uc = rd(b + 28);
        if (total > got || uc + usz > total || prog + 32 > total || !usz) continue;
        const int stage = rd(b) == 7004u;
        char params[1500]; size_t np = 0; params[0] = 0;
        for (u32 k = 0; k < npar && par + (k + 1) * 48 <= total; k++) {   /* CgBinaryParameter: 12 words, name at 4 */
            const u32 nm = rd(b + par + k * 48 + 16);
            if (nm && nm < total && np + 60 < sizeof params)
                np += (size_t)snprintf(params + np, sizeof params - np, "%.48s ", (const char*)b + nm);
        }
        nprog[stage]++;
        if (stage) {
            const u8* q = b + prog;   /* instructions, input mask, partial, texcoord masks x3, registers, H0, depth, kill */
            const u32 ctrl = 0x400u | (q[19] ? 0u : 0x40u) | (q[20] ? 0xEu : 0u) | (q[21] ? 0x80u : 0u) | (u32)q[18] << 24;
            static const struct { u32 f; const char* n; } al[] = { { 0, "plain" }, { 0x204, "alpha>" }, { 0x206, "alpha>=" }, { 0x205, "alpha!=" } };
            const u8 none[16] = { 0 };
            if (np + 16 < sizeof params)
                snprintf(params + np, sizeof params - np, "fp %08X",
                         console_id(b + uc, usz));
            for (int a = 0; a < 4; a++) {
                u32 nc = 0;
                int r = rsx_fp_decompile_buffered_shadow_color_expand_vol_ex(b + uc, usz, ctrl, 0, 0, NULL, none, NULL, ps,
                                                                              sizeof ps, &nc);
                if (r > 0 && al[a].f && rsx_fp_apply_alpha_test_buffered(ps, sizeof ps, al[a].f) < 0) r = -1;
                if (r <= 0) { nfail++; fprintf(idx, "FAILED y %s %llX | %s\n", al[a].n, at[i], params); break; }
                put(ps, 1, 0, al[a].n, at[i], params);
            }
        } else {
            /* the engine keeps the program as registers, words in the PC's order */
            for (u32 k = 0; k < usz; k += 4) { const u32 w = rd(b + uc + k); memcpy(b + uc + k, &w, 4); }
            rsx_vp_input_analysis an;
            const int ok = rsx_vp_analyze_inputs(b + uc, usz, &an) >= 0 && an.exact;
            rsx_vp_set_branch_bits(0);
            const int r = rsx_vp_decompile_compact_ex(b + uc, usz, 0, ok ? an.input_mask : 0xFFFFu, vs, sizeof vs);
            if (r <= 0) { nfail++; fprintf(idx, "FAILED x plain %llX | %s\n", at[i], params); continue; }
            put(vs, 0, 0, "plain", at[i], params);
            put(vs, 0, 1, "with-w", at[i], params);   /* for a fragment program that reads 1/w (rsx_hlsl_xenos.h) */
        }
    }
    printf("%u vertex and %u fragment programs in the archive; %u distinct texts written; %u refused\n", nprog[0], nprog[1],
           nseen, nfail);
    fclose(idx);
    return 0;
}
