/* forever360 re-host core: loading the EBOOT and patching the code copy (rehost.h). */
#include "rehost.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

rh_image g_rh;

/* Each syscall site's trampoline (see rh_patch_sc). */
enum { SC_TRAMP_WORDS = 22, SC_TRAMP_BYTES = SC_TRAMP_WORDS * 4 };

static uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be64(const uint8_t* p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }
static uint16_t be16(const uint8_t* p) { return (uint16_t)(p[0] << 8 | p[1]); }
static void put32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
/* Guest memory is identity-mapped and big-endian like the host. */
static uint32_t g32(uint32_t a) { return be32((const uint8_t*)(uintptr_t)a); }
static void s32(uint32_t a, uint32_t v) { put32((uint8_t*)(uintptr_t)a, v); }

static uint8_t* read_file(const char* path, size_t* n)
{
    FILE* f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "[rehost] cannot open %s\n", path); return NULL; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t* b = (uint8_t*)malloc((size_t)sz);
    size_t got = b ? fread(b, 1, (size_t)sz, f) : 0;
    fclose(f);
    if (!b || got != (size_t)sz) { free(b); fprintf(stderr, "[rehost] short read of %s\n", path); return NULL; }
    *n = got;
    return b;
}

uint64_t rh_host_code(uint32_t a)
{
    if (a >= g_rh.code_va && a < g_rh.code_va + g_rh.code_size) return (uint64_t)((intptr_t)a + g_rh.delta);
    return a;
}

uint32_t rh_guest_code(uint64_t h)
{
    uint64_t lo = (uint64_t)(uintptr_t)g_rh.pool;
    if (h >= lo && h < lo + g_rh.code_size) return (uint32_t)(h - lo) + g_rh.code_va;
    return 0;
}

/* `b` from `from` to `to`, both host addresses in the pool (+-32 MB). */
static uint32_t branch(uint64_t from, uint64_t to) { return 0x48000000u | ((uint32_t)(to - from) & 0x03FFFFFCu); }
static uint32_t lis(int r, uint32_t v) { return 0x3C000000u | (uint32_t)r << 21 | (v >> 16); }
static uint32_t ori(int r, uint32_t v) { return 0x60000000u | (uint32_t)r << 21 | (uint32_t)r << 16 | (v & 0xFFFF); }

/* Import stub (8 words, called with bl): keep the TOC save the real stub did, r0 = NID, jump to the HLE thunk. */
static void rh_patch_stub(uint32_t stub, uint32_t nid)
{
    uint8_t* p = (uint8_t*)(uintptr_t)rh_host_code(stub);
    const uint32_t t = (uint32_t)(uintptr_t)rh_hle_thunk;
    const uint32_t w[8] = { 0xF8410028u /* std r2,40(r1) */, lis(0, nid), ori(0, nid), lis(12, t), ori(12, t),
                            0x7D8903A6u /* mtctr r12 */, 0x4E800420u /* bctr */, 0x60000000u /* nop */ };
    for (int i = 0; i < 8; i++) put32(p + i * 4, w[i]);
}

/* `sc` -> `b tramp`. The trampoline keeps every register but r3 as it was: it drops below the red zone, saves r0,
 * LR, r12 and CTR, calls rh_sc_common (which saves the rest and calls lv2), restores them and returns to site + 4.
 * Its frame (the site's sp - 512) holds the guest LR at +120 and the site's guest address at +144, for
 * rh_sc_entry's trail. */
static void rh_patch_sc(uint32_t site, uint8_t* tramp)
{
    uint8_t* s = (uint8_t*)(uintptr_t)rh_host_code(site);
    const uint32_t t = (uint32_t)(uintptr_t)rh_sc_common;
    const uint64_t tr = (uint64_t)(uintptr_t)tramp;
    uint32_t w[SC_TRAMP_WORDS] = {
        0xF821FE01u,   /* stdu r1,-512(r1) */
        0xF8010070u,   /* std r0,112(r1) */
        0x7C0802A6u,   /* mflr r0 */
        0xF8010078u,   /* std r0,120(r1) */
        0xF9810080u,   /* std r12,128(r1) */
        0x7D8902A6u,   /* mfctr r12 */
        0xF9810088u,   /* std r12,136(r1) */
        lis(0, site), ori(0, site),
        0xF8010090u,   /* std r0,144(r1) */
        lis(12, t), ori(12, t),
        0x7D8903A6u,   /* mtctr r12 */
        0x4E800421u,   /* bctrl */
        0xE9810088u,   /* ld r12,136(r1) */
        0x7D8903A6u,   /* mtctr r12 */
        0xE9810080u,   /* ld r12,128(r1) */
        0xE8010078u,   /* ld r0,120(r1) */
        0x7C0803A6u,   /* mtlr r0 */
        0xE8010070u,   /* ld r0,112(r1) */
        0x38210200u,   /* addi r1,r1,512 */
        0 };
    w[SC_TRAMP_WORDS - 1] = branch(tr + (SC_TRAMP_WORDS - 1) * 4, (uint64_t)(uintptr_t)s + 4);
    for (int i = 0; i < SC_TRAMP_WORDS; i++) put32(tramp + i * 4, w[i]);
    put32(s, branch((uint64_t)(uintptr_t)s, tr));
}

/* ---- the game's r13: guest TLS ---------------------------------------------------------------------------------
 * On the PS3, r13 is the PPU thread's TLS pointer (its block + 0x7000), and the game's C library reaches its
 * per-thread state through it: 26 `addis rX,r13,0` in .text, then rX-relative accesses (_Mbtowc's shift state at
 * 0x44F200, errno, ...). Re-hosted code runs with the host's r13: glibc's thread pointer on the test host, the
 * processor control region on the console. So those accesses read and wrote host memory: on the test host
 * sprintf("%d") came out as "%d" (the shader loader's "shvar_%d_VS.vpo", 2026-11-18) and the process later died
 * silently in host TLS the game had overwritten (hw05a). Each such addis now branches to a trampoline that looks up
 * the guest thread's TLS pointer by its stack pointer:
 *     rlwinm rX,r1,18,14,29    (r1 >> 16) * 4
 *     addis  rX,rX,T@ha
 *     lwz    rX,T@l(rX)        T[r1 >> 16]: the TLS pointer of the thread whose stack holds that 64 KB
 *     addis  rX,rX,imm         (only if the original immediate wasn't 0)
 *     b      site + 4
 * Like the addis, it changes rX alone: no CR, LR, CTR or stack. The table starts all the main thread's (stacks the
 * runtime didn't make, such as a host thread's callback stack, use it); each sys_ppu_thread_create'd thread gets a
 * block of its own and its stack's entries (rehost_glue.c rh_thread_entry). */
enum { R13_TRAMP_WORDS = 5, R13_TRAMP_BYTES = R13_TRAMP_WORDS * 4 };
static uint32_t s_tp_table[0x10000];   /* one entry per 64 KB of the 4 GB space */
static uint32_t s_main_tp;
static unsigned s_r13_sites, s_r13_other;

static int is_r13_addis(uint32_t w) { return (w & 0xFC1F0000u) == 0x3C0D0000u; }
/* Any other D-form instruction based on r13 (addi, loads and stores), counted and logged, not rewritten: objdump
 * finds none in this EBOOT. (X-form fields are shift counts and SPR numbers as often as registers.) */
static int names_r13(uint32_t w)
{
    const uint32_t op = w >> 26, ra = (w >> 16) & 31;
    return (op == 14 || (op >= 32 && op <= 55) || op == 58 || op == 62) && ra == 13;
}

static void rh_patch_r13(uint32_t site, uint32_t w, uint8_t* tramp)
{
    const uint32_t x = (w >> 21) & 31, imm = w & 0xFFFFu;
    if (x == 0) { fprintf(stderr, "[rehost] r13 site 0x%08X targets r0: not rewritten\n", site); return; }
    const uint32_t t = (uint32_t)(uintptr_t)s_tp_table;
    const uint32_t ha = ((t + 0x8000u) >> 16) & 0xFFFFu, lo = t & 0xFFFFu;
    uint8_t* s = (uint8_t*)(uintptr_t)rh_host_code(site);
    const uint64_t tr = (uint64_t)(uintptr_t)tramp;
    unsigned k = 0;
    put32(tramp + 4 * k++, 0x54000000u | 1u << 21 | x << 16 | 18u << 11 | 14u << 6 | 29u << 1);   /* rlwinm */
    put32(tramp + 4 * k++, 0x3C000000u | x << 21 | x << 16 | ha);                                /* addis */
    put32(tramp + 4 * k++, 0x80000000u | x << 21 | x << 16 | lo);                                /* lwz */
    if (imm) put32(tramp + 4 * k++, 0x3C000000u | x << 21 | x << 16 | imm);                      /* addis */
    put32(tramp + 4 * k, branch(tr + 4 * k, (uint64_t)(uintptr_t)s + 4));
    put32(s, branch((uint64_t)(uintptr_t)s, tr));
    s_r13_sites++;
}

void rh_tls_set_main(uint32_t tp)
{
    if (s_main_tp || !tp) return;
    for (size_t i = 0; i < sizeof s_tp_table / sizeof s_tp_table[0]; i++) s_tp_table[i] = tp;
    s_main_tp = tp;
    fprintf(stderr, "[rehost] guest TLS: main thread r13 0x%08X, %u r13 sites rewritten (%u other r13 uses)\n", tp,
            s_r13_sites, s_r13_other);
}

uint32_t rh_tls_main(void) { return s_main_tp; }

/* A stack [lo, hi): every 64 KB block it covers whole, and the one holding its top. A block shared with the stack
 * below (stacks go upward, back to back) stays that one's: it holds that thread's top, where it always runs, and
 * only this one's deepest frames. */
void rh_tls_thread(uint32_t lo, uint32_t hi, uint32_t tp)
{
    if (!tp || hi <= lo) return;
    uint32_t b0 = (lo + 0xFFFFu) >> 16;
    const uint32_t b1 = (hi - 1u) >> 16;
    if (b0 > b1) b0 = b1;
    for (uint32_t b = b0; b <= b1; b++) s_tp_table[b] = tp;
}

/* A starting thread's TLS block, fresh from the image as sys_initialize_tls makes the main thread's at 0x0E000000
 * (ppu_sysprx.cpp). One block per thread slot (thread id), from 0x0E080000 inside the console's committed MB there:
 * the game starts a thread per streamed sound (225 in 200 s), and a slot is reused only after its thread has gone. */
uint32_t rh_tls_block(uint64_t thread_id)
{
    if (!g_rh.tls_memsz || g_rh.tls_va < g_rh.window_lo) return s_main_tp;
    const uint32_t step = (g_rh.tls_memsz + 0xFFFu) & ~0xFFFu;
    const uint32_t base = 0x0E080000u + (uint32_t)thread_id * step;
    if (thread_id > 0xFFFFu || base + step > 0x0E100000u) {
        static int warned;
        if (!warned++) fprintf(stderr, "[rehost] guest TLS: no block for thread %llu; it shares the main thread's\n",
                               (unsigned long long)thread_id);
        return s_main_tp;
    }
    memcpy((void*)(uintptr_t)base, (const void*)(uintptr_t)g_rh.tls_va, g_rh.tls_filesz);
    if (g_rh.tls_memsz > g_rh.tls_filesz)
        memset((void*)(uintptr_t)(base + g_rh.tls_filesz), 0, g_rh.tls_memsz - g_rh.tls_filesz);
    return base + 0x7000u;
}

int rh_load(const char* elf_path, const char* patch_path, rh_image* img)
{
    size_t n = 0, pn = 0;
    uint8_t* e = read_file(elf_path, &n);
    uint8_t* pb = read_file(patch_path, &pn);
    if (!e || !pb) return -1;
    if (n < 64 || memcmp(e, "\177ELF", 4) || e[4] != 2 || e[5] != 2) { fprintf(stderr, "[rehost] not an ELF64 BE\n"); return -1; }
    if (pn < 16 || memcmp(pb, "F360RH01", 8)) { fprintf(stderr, "[rehost] %s is not a rehost.bin\n", patch_path); return -1; }

    img->entry_opd = (uint32_t)be64(e + 0x18);
    img->code_va = be32(pb + 8);
    img->code_size = be32(pb + 12);

    /* Segments into the data window, from window_lo up; the code segment's bytes also into the pool. */
    const uint64_t phoff = be64(e + 0x20);
    const unsigned phnum = be16(e + 0x38);
    const uint8_t* code_bytes = NULL;
    for (unsigned i = 0; i < phnum; i++) {
        const uint8_t* ph = e + phoff + i * 56u;
        const uint32_t type = be32(ph);
        const uint64_t off = be64(ph + 8), va = be64(ph + 16), fs = be64(ph + 32), ms = be64(ph + 40);
        if (type == 7) { img->tls_va = (uint32_t)va; img->tls_filesz = (uint32_t)fs; img->tls_memsz = (uint32_t)ms; }
        if (type != 1 || !ms) continue;
        if (va == img->code_va) code_bytes = e + off;
        const uint64_t skip = va < img->window_lo ? img->window_lo - va : 0;
        if (skip < fs) memcpy((void*)(uintptr_t)(va + skip), e + off + skip, (size_t)(fs - skip));
        if (ms > fs && va + fs >= img->window_lo) memset((void*)(uintptr_t)(va + fs), 0, (size_t)(ms - fs));
        fprintf(stderr, "[rehost] segment 0x%08X: 0x%X bytes (0x%X from the file), first 0x%X left out\n",
                (unsigned)va, (unsigned)ms, (unsigned)fs, (unsigned)skip);
    }
    if (!code_bytes) { fprintf(stderr, "[rehost] no code segment at 0x%08X\n", img->code_va); return -1; }

    const unsigned* pw = NULL;
    (void)pw;
    const uint8_t* q = pb + 16;
    const uint32_t ns = be32(q); q += 4;
    const uint8_t* stubs = q; q += ns * 8;
    const uint32_t nsc = be32(q); q += 4;
    const uint8_t* scs = q; q += nsc * 4;
    const uint32_t nopd = be32(q); q += 4;
    const uint8_t* opds = q; q += nopd * 4;
    const uint32_t njt = be32(q); q += 4;
    const uint8_t* jts = q;

    /* r13 sites in .text, which runs to the first import stub (rh_patch_r13). */
    const uint32_t text_end = ns ? be32(stubs) : img->code_va + img->code_size;
    uint32_t n13 = 0;
    for (uint32_t a = img->code_va; a < text_end; a += 4) {
        const uint32_t w = be32(code_bytes + (a - img->code_va));
        if (is_r13_addis(w)) n13++;
        else if (names_r13(w)) s_r13_other++;
    }
#if !defined(F360_XSDK)
    /* 64-bit mode sign-extends the trampolines' addis: the table must sit below 2 GB (the console runs in 32-bit
     * mode, where the address wraps). */
    if ((uint64_t)(uintptr_t)s_tp_table + sizeof s_tp_table > 0x80000000ull) {
        fprintf(stderr, "[rehost] the guest TLS table is above 2 GB (%p)\n", (void*)s_tp_table);
        return -1;
    }
#endif

    /* The pool: the code segment at the same offsets (relative branches stay valid), then the trampolines. */
    const size_t code_round = (img->code_size + 0xFFFu) & ~(size_t)0xFFFu;
    const size_t sc_bytes = ((size_t)nsc * SC_TRAMP_BYTES + 0xFFFu) & ~(size_t)0xFFFu;
    const size_t r13_bytes = ((size_t)n13 * R13_TRAMP_BYTES + 0xFFFu) & ~(size_t)0xFFFu;
    const size_t want = code_round + sc_bytes + r13_bytes + RH_PLATFORM_EXTRA;
    img->pool = (uint8_t*)rh_code_pool(want, &img->pool_size);
    if (!img->pool) { fprintf(stderr, "[rehost] no code pool of %zu bytes\n", want); return -1; }
    memcpy(img->pool, code_bytes, img->code_size);
    img->delta = (intptr_t)(uintptr_t)img->pool - (intptr_t)img->code_va;
    g_rh = *img;

    for (uint32_t i = 0; i < ns; i++) rh_patch_stub(be32(stubs + i * 8), be32(stubs + i * 8 + 4));
    for (uint32_t i = 0; i < nsc; i++) rh_patch_sc(be32(scs + i * 4), img->pool + code_round + (size_t)i * SC_TRAMP_BYTES);
    {   uint8_t* tramp = img->pool + code_round + sc_bytes;
        for (uint32_t a = img->code_va; a < text_end; a += 4) {
            const uint32_t w = be32(code_bytes + (a - img->code_va));
            if (is_r13_addis(w)) { rh_patch_r13(a, w, tramp); tramp += R13_TRAMP_BYTES; }
        } }
    unsigned opd_done = 0, jt_done = 0;
    for (uint32_t i = 0; i < nopd; i++) {
        const uint32_t a = be32(opds + i * 4);
        if (a < img->window_lo) continue;
        const uint32_t c = g32(a);
        if (c >= img->code_va && c < img->code_va + img->code_size) { s32(a, (uint32_t)rh_host_code(c)); opd_done++; }
    }
    for (uint32_t i = 0; i < njt; i++) {
        const uint32_t slot = be32(jts + i * 4);
        const uint32_t t = g32(slot);
        if (t >= img->code_va && t < img->code_va + img->code_size) { s32(slot, (uint32_t)rh_host_code(t)); jt_done++; }
    }
    /* .text only: the rest of the segment is data the game reads at its own address, never from the pool (the
     * whole-segment scan took 6,579 data words for record forms). */
    const size_t plat = rh_platform_patch(img->pool, img->code_va, text_end - img->code_va, img->delta,
                                          img->pool + code_round + sc_bytes + r13_bytes, RH_PLATFORM_EXTRA);
    if (plat) fprintf(stderr, "[rehost] platform rewrites: 0x%zX bytes of trampolines\n", plat);
    /* hw28 (2026-11-26): the GCM command-buffer-full callback. cellGcmSetupContext gave the game's context a callback
     * descriptor naming a sentinel address (VM_HLE_INJECT_BASE + 0x2F00) that the PC's lifted dispatcher routes to
     * hle_gcm_callback; here the game calls it natively, and on the console that page is data: the instruction fetch
     * faulted, the handler's commit "succeeded" on the page already there, and the fetch faulted again for ever
     * (hw24-hw26 stopped in play; hw27's loop report named it: iar = address = 0x1F802F00, r3 the context, r4 the words
     * wanted). A stub after the platform rewrites does what an import stub does -- r0 = the callback's NID
     * (ppu_sysprx.cpp), on to rh_hle_thunk -- without the TOC store: the game's indirect call saved its TOC itself and
     * then loaded the descriptor's. */
    {   const size_t at = (plat + 15u) & ~(size_t)15u;
        if (at + 32u <= RH_PLATFORM_EXTRA) {
            extern uint32_t ppu_gcm_fifo_callback_nid(void);
            extern uint32_t g_gcm_fifo_callback_entry;   /* cellGcmSys.c */
            uint8_t* p = img->pool + code_round + sc_bytes + r13_bytes + at;
            const uint32_t nid = ppu_gcm_fifo_callback_nid(), t = (uint32_t)(uintptr_t)rh_hle_thunk;
            const uint32_t w[8] = { lis(0, nid), ori(0, nid), lis(12, t), ori(12, t), 0x7D8903A6u /* mtctr r12 */,
                                    0x4E800420u /* bctr */, 0x60000000u, 0x60000000u };
            for (int i = 0; i < 8; i++) put32(p + i * 4, w[i]);
            g_gcm_fifo_callback_entry = (uint32_t)(uintptr_t)p;
            fprintf(stderr, "[rehost] the GCM buffer-full callback: a stub at %p (NID 0x%08X)\n", (void*)p,
                    (unsigned)nid);
        } else {
            fprintf(stderr, "[rehost] no room for the GCM buffer-full callback's stub\n");
        }
    }
    /* hw56: the reverb's impulse, shorter (F360_REVERB_MS; unset or 0: the game's 2.6 s). Game::SoundCtrl::Initialize
     * reads /IR/Impulse17.wav (stereo, 16-bit, 24 kHz) out of its archive and hands the sound engine its frame count
     * from the WAV header (0x1779E4: r0 = the data bytes; 0x1779EC: srwi r0,r0,2). The engine sizes its reverb
     * memory and its partitions from that count, and its SPU task convolves with all of them for every 1024-sample
     * block: in hw55 ~90% of a hardware thread and ~80 MB/s of DMA through the 2 MB of spectra, with its core's other
     * thread, a job runner, at half the speed of the others. li r0,N there keeps the first N frames (the impulse is
     * at -14 dB by 0.5 s and -20 dB by 1 s, where it stays to 2.2 s). */
    {   const char* e = getenv("F360_REVERB_MS");
        long ms = e ? strtol(e, NULL, 10) : 0;
        const uint32_t at = 0x001779ECu, want = 0x5400F0BEu;   /* rlwinm r0,r0,30,2,31 (srwi r0,r0,2) */
        if (ms > 0 && at >= img->code_va && at + 4u <= img->code_va + img->code_size) {
            uint8_t* p = img->pool + (at - img->code_va);
            const uint32_t w = be32(p);
            long n = ms * 24;
            if (n > 32767) { n = 32767; ms = n / 24; }
            if (w == want) {
                put32(p, 0x38000000u | (uint32_t)n);   /* li r0,n */
                fprintf(stderr, "[rehost] the reverb's impulse: the first %ld ms (%ld of its 62754 frames)\n", ms, n);
            } else {
                fprintf(stderr, "[rehost] the reverb's impulse: 0x%08X holds 0x%08X, not the frame count's shift; "
                                "left alone\n", (unsigned)at, (unsigned)w);
            }
        }
    }
    /* hw79: the draw distance's smallest scale, 0.7 (0xBABE0: lfs f11,-0x41D8(r2)), from a word of its own, so
     * cellGcmSys.c can lower it while it stretches the distance: two other functions read the shared constant. r2 + 0x1C
     * holds 0 and no instruction of either TOC's code names it. */
    {   const uint32_t at = 0x000BABE0u, own = 0x005CAD64u;
        if (at >= img->code_va && at + 4u <= img->code_va + img->code_size && be32(img->pool + (at - img->code_va)) == 0xC162BE28u &&
            g32(own) == 0u && g32(0x005CAD48u - 0x41D8u) == 0x3F333333u) {
            s32(own, 0x3F333333u);
            put32(img->pool + (at - img->code_va), 0xC162001Cu);   /* lfs f11,0x1C(r2) */
        } else fprintf(stderr, "[rehost] 0x%08X is not the draw distance's smallest scale; left alone\n", (unsigned)at);
    }
#if defined(F360_XSDK)
    /* hw70: the game's own box test, 0x36A668 (a box through a matrix, corner by corner) and 0x36A4A0 (that box against
     * the six planes), called on its frame thread for every object it may draw: vector kernels in their place
     * (console/native/f360_box.h). Leaf functions called with bl: a jump over keeps LR, and only r12 and CTR go. */
    {   extern void f360_guest_box_through(float*, const float*, const float*);
        extern unsigned int f360_guest_box_planes(const float*, const float*);
        const struct { uint32_t at, w0, w1, to; } k[2] = {
            { 0x0036A668u, 0x3921FF70u, 0xC1A40014u, (uint32_t)(uintptr_t)f360_guest_box_through },
            { 0x0036A4A0u, 0x38000006u, 0xC162946Cu, (uint32_t)(uintptr_t)f360_guest_box_planes } };
        const char* e = getenv("F360_BOX");
        int done = 0;
        for (int i = 0; i < 2 && !(e && *e == '0'); i++) {
            uint8_t* p = img->pool + (k[i].at - img->code_va);
            if (k[i].at < img->code_va || k[i].at + 16u > img->code_va + img->code_size || be32(p) != k[i].w0 ||
                be32(p + 4) != k[i].w1) { fprintf(stderr, "[rehost] 0x%08X is not the box test's\n", (unsigned)k[i].at); continue; }
            put32(p, lis(12, k[i].to)); put32(p + 4, ori(12, k[i].to));
            put32(p + 8, 0x7D8903A6u /* mtctr r12 */); put32(p + 12, 0x4E800420u /* bctr */);
            done++;
        }
        fprintf(stderr, "[rehost] the game's box test: %d of 2 functions by the vector kernels (hw70, F360_BOX)\n", done);
    }
#endif
    rh_code_flush(img->pool, img->pool_size);

    /* The entry descriptor (now patched) and the TOC it names. */
    img->toc = g32(img->entry_opd + 4);
    img->n_stubs = ns; img->n_sc = nsc; img->n_opd = opd_done; img->n_jt = jt_done;
    g_rh = *img;
    fprintf(stderr, "[rehost] pool %p (0x%zX bytes, delta 0x%llX): %u stubs, %u sc, %u/%u descriptors, %u/%u "
                    "jump tables; entry 0x%08X -> 0x%08X toc 0x%08X\n",
            (void*)img->pool, img->pool_size, (unsigned long long)img->delta, ns, nsc, opd_done, nopd, jt_done, njt,
            img->entry_opd, g32(img->entry_opd), img->toc);
    free(e);
    free(pb);
    return 0;
}
