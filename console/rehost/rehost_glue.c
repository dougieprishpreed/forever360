/* forever360 re-host glue: what ps3recomp's runtime expects from the PPU scaffold (runtime/ppu/ppu_loader.cpp in a
 * lifted build), for natively running guest code with identity-mapped guest memory (rehost.h). */
#include "ppu_recomp.h"   /* ppu_context, PPU_THREAD_LOCAL (work/rehost, tools/rehost_header.py) */
#include "rehost.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- guest memory: identity-mapped, big-endian like the host --------------------------------------------- */
uint8_t* vm_base = NULL;
uint32_t ppu_vm_size = 0xFFFFFFFFu;   /* nonzero: VM_READY (vm.h); nothing is out of range */
uint32_t g_barrier_sync_watch = 0;
int g_resv_store_active = 0;
uint32_t g_ww_lo = 0, g_ww_hi = 0;
int vm_inline_ok = 1;        /* the lifted header's inline accessors may touch guest memory directly */
int vm_inline_st_ok = 1;
uint32_t g_null_sweep_hi = 0;

#define GP(a) ((uint8_t*)(uintptr_t)(uint32_t)(a))
uint8_t  (vm_read8)(uint64_t a)  { return *GP(a); }
uint16_t (vm_read16)(uint64_t a) { uint16_t v; memcpy(&v, GP(a), 2); return v; }
uint32_t (vm_read32)(uint64_t a) { uint32_t v; memcpy(&v, GP(a), 4); return v; }
uint64_t (vm_read64)(uint64_t a) { uint64_t v; memcpy(&v, GP(a), 8); return v; }
void (vm_write8)(uint64_t a, uint8_t v)   { *GP(a) = v; }
void (vm_write16)(uint64_t a, uint16_t v) { memcpy(GP(a), &v, 2); }
void (vm_write32)(uint64_t a, uint32_t v) { memcpy(GP(a), &v, 4); }
void (vm_write64)(uint64_t a, uint64_t v) { memcpy(GP(a), &v, 8); }

/* Native lwarx/stwcx. in the guest code see host stores to the same line on real hardware and under qemu, so the
 * lifted build's software reservations have nothing to do here. */
void ppu_resv_break_store(uint64_t ea) { (void)ea; }
void ppu_resv_register(ppu_context* c) { (void)c; }
void ps3_ww_report_inline(uint32_t addr, uint64_t val, int width) { (void)addr; (void)val; (void)width; }

/* ---- diagnostics the lifted build provides; nothing to report here yet ------------------------------------ */
void ppu_dump_guest_stack(ppu_context* c, const char* tag) { (void)c; fprintf(stderr, "[rehost] guest stack (%s)\n", tag); }
void ppu_guest_caller(char* out, size_t n) { if (n) out[0] = 0; }
void ppu_log_host_chain(const char* tag) { (void)tag; }
uint32_t ppu_prof_resolve_host(void* ra) { return rh_guest_code((uint64_t)(uintptr_t)ra); }
void ppu_guest_callstack(const char* tag) { (void)tag; }
void ppu_dump_bctrl_ring(uint32_t tid, const char* tag) { (void)tid; (void)tag; }
void ppu_guard_page(uint32_t ea) { (void)ea; }
void lbp_breadcrumb_dump(const char* tag) { (void)tag; }
void ydkj_host_bt(const char* tag) { (void)tag; }
void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*)) { (void)addr; (void)fn; }
const func_entry function_table[1] = { { 0, 0, 0 } };
const uint64_t function_table_count = 0;

/* ---- the current guest thread's context -------------------------------------------------------------------- */
PPU_THREAD_LOCAL ppu_context* g_active_ctx;
static PPU_THREAD_LOCAL ppu_context t_host_ctx;   /* host threads that call into the guest without one */

static ppu_context* cur_ctx(void) { return g_active_ctx ? g_active_ctx : &t_host_ctx; }

/* A guest stack below 4 GB for host threads whose own stack is above it (the guest keeps pointers in 32 bits).
 * On the console every stack is below 4 GB and this returns 0 (stay on the current stack). */
static uint64_t guest_stack_for_this_thread(void)
{
    const uint64_t here = (uint64_t)(uintptr_t)__builtin_frame_address(0);
    if (here < 0x100000000ull) return 0;
    static PPU_THREAD_LOCAL uint64_t top;
    if (!top) {
        static volatile uint32_t next = 0;
        const uint32_t slot = __sync_fetch_and_add(&next, 1) % 64u;
        top = 0xDF000000u + (slot + 1) * 0x00040000u - 0x100;   /* VM_CB_STACK region, 256 KB slots (vm.h) */
    }
    return top;
}

/* ---- guest -> host ------------------------------------------------------------------------------------------ */
extern void ps3_hle_call(uint32_t nid, ppu_context* ctx);
extern int lv2_try_syscall(ppu_context* ctx);

/* save (every platform's rh_hle_thunk): r3-r10 at [0..7], f1-f13 at [8..20], the caller's stack pointer at [21]
 * and its LR at [22]. */
rh_trail g_rh_trail[RH_TRAIL_SLOTS];
rh_prof g_rh_prof[RH_TRAIL_SLOTS];
rh_task_ran g_rh_task_ran[RH_TASK_SLOTS];

/* A SPURS task's work between two WAIT_SIGNALs (spu_workload.c), by taskset; a slot is claimed once. */
void f360_task_ran(uint32_t taskset, uint32_t ms)
{
    for (unsigned i = 0; i < RH_TASK_SLOTS; i++) {
        rh_task_ran* t = &g_rh_task_ran[i];
        uint32_t cur = t->taskset;
        if (!cur) {
            cur = __sync_val_compare_and_swap(&t->taskset, 0u, taskset);   /* the old value: 0 = ours now */
            if (!cur) cur = taskset;
        }
        if (cur != taskset) continue;
        __atomic_fetch_add(&t->ms, ms, __ATOMIC_RELAXED);
        __atomic_fetch_add(&t->rounds, 1u, __ATOMIC_RELAXED);
        return;
    }
}

/* key's slot in a thread's table (claimed on first use; only the owning thread writes keys) */
static void rh_prof_add(rh_prof_slot* s, unsigned n, uint32_t key, uint32_t dt)
{
    for (unsigned i = 0; i < n; i++) {
        if (s[i].key != key) {
            if (s[i].key) continue;
            s[i].key = key;
        }
        s[i].ticks += dt;
        s[i].calls++;
        return;
    }
}

void rh_hle_entry(uint64_t nid, uint64_t* save)
{
    ppu_context* c = cur_ctx();
    {   rh_trail* t = &g_rh_trail[c->thread_id % RH_TRAIL_SLOTS];
        t->nid = (uint32_t)nid;
        t->nid_lr = rh_guest_code(save[22]);
        t->hle_calls++; }
    const uint64_t caller_sp = save[21];
    for (int i = 0; i < 8; i++) c->gpr[3 + i] = save[i];
    for (int i = 0; i < 13; i++) memcpy(&c->fpr[1 + i], &save[8 + i], 8);
    c->gpr[1] = caller_sp;
    c->gpr[2] = vm_read64(caller_sp + 40);   /* the stub saved the guest TOC there */
    c->lr = save[22];
    rh_prof* p = &g_rh_prof[c->thread_id % RH_TRAIL_SLOTS];
    const int outer = p->depth++ == 0;
    const uint32_t t0 = rh_tb();
    ps3_hle_call((uint32_t)nid, c);
    p->depth--;
    if (outer) {
        const uint32_t dt = rh_tb() - t0;
        p->hle_ticks += dt;
        rh_prof_add(p->nid, RH_PROF_NIDS, (uint32_t)nid, dt);
    }
    if (c->gpr[13] && !rh_tls_main()) rh_tls_set_main((uint32_t)c->gpr[13]);   /* sys_initialize_tls (rehost.c) */
    save[0] = c->gpr[3];
    save[1] = c->gpr[4];
    memcpy(&save[8], &c->fpr[1], 8);
}

/* lv2: what ppu_loader.cpp's lv2_syscall does without its diagnostics.
 *
 * That includes delivering pending GCM vblank/flip/user handlers at the timer sleeps (cellGcmSys.c ppu_gcm_pump).
 * They are otherwise delivered only at imports, and ppu_hle.cpp's fast path (uncontended lwmutex lock/unlock)
 * returns before its pump. Katamari Forever's vsync wait (0x36B690) sleeps with a raw sys_timer_usleep(300) until
 * its vblank handler (0x36AA38) has counted enough vblanks; on the console (hw05, 2026-11-19) the main thread sat
 * in it for 90 s after the 7th flip, because by then only the sound mixer was making imports, all fast-path. */
extern void ppu_gcm_pump(void);
void lv2_syscall(ppu_context* c)
{
    if (c->gpr[11] == 141 || c->gpr[11] == 142) ppu_gcm_pump();
    if (lv2_try_syscall(c)) return;
    static int logged = 0;
    if (logged++ < 30) fprintf(stderr, "[rehost] lv2 syscall %llu not implemented\n", (unsigned long long)c->gpr[11]);
    c->gpr[3] = 0;
}

/* save (every platform's rh_sc_common): r3-r11 at [0..8], the site's stack pointer at [9]. The site's trampoline
 * frame sits 512 bytes below that, with the guest LR at +120 and the site at +144 (rehost.c rh_patch_sc). */
void rh_sc_entry(uint64_t* save)
{
    ppu_context* c = cur_ctx();
    for (int i = 0; i < 9; i++) c->gpr[3 + i] = save[i];
    uint32_t caller;
    {   rh_trail* t = &g_rh_trail[c->thread_id % RH_TRAIL_SLOTS];
        const uint8_t* tf = (const uint8_t*)(uintptr_t)(save[9] - 512);
        uint64_t site, lr;
        memcpy(&site, tf + 144, 8);
        memcpy(&lr, tf + 120, 8);
        t->sc = (uint32_t)c->gpr[11];
        t->sc_site = (uint32_t)site;
        t->sc_lr = caller = rh_guest_code(lr);
        t->sc_calls++; }
    c->gpr[1] = save[9];
    rh_prof* p = &g_rh_prof[c->thread_id % RH_TRAIL_SLOTS];
    const int outer = p->depth++ == 0;
    const uint32_t sc = (uint32_t)c->gpr[11];
    const uint32_t t0 = rh_tb();
    lv2_syscall(c);
    p->depth--;
    if (outer) {
        const uint32_t dt = rh_tb() - t0;
        p->sc_ticks += dt;
        /* hw21: keyed on the caller too (RH_SC_KEY), so the report says which loop of the game's waits or sleeps */
        rh_prof_add(p->sc, RH_PROF_SCS, RH_SC_KEY(sc, caller), dt);
    }
    /* r3-r10 back, not r3 alone (hw10 sweep): lv2 returns some results in r4-r7, sys_event_queue_receive the whole
     * event (source, data1-3; sys_event.c), and the game reads them straight after the sc. Only r3 came back, so the
     * sound engine's decoder server (0x412D78) dispatched on stale registers: once real ATRAC decoders existed, a
     * zero "handle" matched an empty slot and it called a null callback (qemu, exit 139). The PC's lifted code
     * shares one context and never lost them. Syscalls that leave r4-r10 alone hand back what they were given. */
    for (int i = 0; i < 8; i++) save[i] = c->gpr[3 + i];
}

/* ---- host -> guest ------------------------------------------------------------------------------------------ */
/* Guest code addresses the runtime still holds in guest terms go to the pool; descriptor code words are patched. */
static uint64_t to_host(uint64_t code) { return code < 0x100000000ull ? rh_host_code((uint32_t)code) : code; }

/* ps3_guest_call(opd, args): a callback into the guest (cellSysutil events, GCM handlers, savedata, ...). It runs
 * in a context of its own, so the HLE call it may be nested in keeps its registers. */
uint64_t ppu_guest_call(uint32_t opd, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5,
                        uint64_t a6, uint64_t a7)
{
    if (!opd) return 0;
    const uint32_t code = vm_read32(opd), toc = vm_read32(opd + 4);
    ppu_context nested;
    ppu_context* outer = g_active_ctx;
    memset(&nested, 0, sizeof nested);
    nested.thread_id = outer ? outer->thread_id : 0;
    nested.gpr[13] = outer ? outer->gpr[13] : rh_tls_main();   /* the guest's own lookups go by stack (rehost.c) */
    g_active_ctx = &nested;
    const uint64_t args[9] = { a0, a1, a2, a3, a4, a5, a6, a7, 0 };
    uint64_t out[2] = { 0, 0 };
    rh_enter(to_host(code), toc, guest_stack_for_this_thread(), args, out);
    g_active_ctx = outer;
    return out[0];
}

static void rh_guest_caller(uint32_t opd, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                            uint64_t a5, uint64_t a6, uint64_t a7)
{
    (void)ppu_guest_call(opd, a0, a1, a2, a3, a4, a5, a6, a7);
}

/* The runtime calls a guest function by code address with its registers in ctx (r2, r3-r10), result in r3. */
void ps3_indirect_call(ppu_context* c)
{
    uint64_t out[2] = { 0, 0 };
    uint64_t args[9];
    for (int i = 0; i < 8; i++) args[i] = c->gpr[3 + i];
    args[8] = c->gpr[12];
    rh_enter(to_host(c->ctr), c->gpr[2], guest_stack_for_this_thread(), args, out);
    c->gpr[3] = out[0];
}

/* sys_ppu_thread_create's threads start here (g_ppu_thread_entry_trampoline): ctx->cia is the entry descriptor,
 * ctx->gpr[1] the guest stack the runtime allocated, r3-r10 the arguments. */
static void rh_thread_entry(ppu_context* c)
{
#if defined(F360_XSDK)
    /* Already on F360_HW_GUEST: sys_ppu_thread.c's ppu_host_thread_proc moves it before its setjmp (hw10). */
    f360_watch_register("guest", (uint32_t)c->thread_id);
#endif
    const uint32_t opd = (uint32_t)c->cia;
    const uint32_t code = vm_read32(opd), toc = vm_read32(opd + 4);
    c->gpr[2] = toc;
    g_active_ctx = c;
    /* Its own TLS (rehost.c, the game's r13 sites), as ppu_loader.cpp's entry gives a lifted thread, and its stack's
     * entries in the lookup: lv2's answer for this thread (written just below its sp, which is unused yet). */
    if (!c->gpr[13]) c->gpr[13] = rh_tls_block(c->thread_id);
    {   extern int64_t sys_ppu_thread_get_stack_information(ppu_context* ctx);
        const uint64_t r3 = c->gpr[3];
        const uint32_t info = ((uint32_t)c->gpr[1] - 256u) & ~15u;
        c->gpr[3] = info;
        (void)sys_ppu_thread_get_stack_information(c);
        c->gpr[3] = r3;
        const uint32_t lo = vm_read32(info), size = vm_read32(info + 4);
        rh_tls_thread(lo, lo + size, (uint32_t)c->gpr[13]);
        /* The first few, then each stack higher than any before: a run whose threads come and go should stop
         * reaching new ones (sys_ppu_thread_create reuses finished threads' stacks). */
        static unsigned logged;
        static uint32_t highest;
        const int fresh = lo + size > highest;
        if (fresh) highest = lo + size;
        if (logged < 16 || (fresh && logged < 64)) {
            logged++;
            fprintf(stderr, "[rehost] thread %llu: TLS r13 0x%08X, stack 0x%08X+0x%X%s\n",
                    (unsigned long long)c->thread_id, (unsigned)c->gpr[13], (unsigned)lo, (unsigned)size,
                    fresh ? " (new)" : "");
        } }
    uint64_t args[9];
    for (int i = 0; i < 8; i++) args[i] = c->gpr[3 + i];
    args[8] = c->gpr[12];
    uint64_t out[2] = { 0, 0 };
    rh_enter(to_host(code), toc, c->gpr[1], args, out);
    c->gpr[3] = out[0];
}

typedef void (*ppu_thread_entry_fn)(ppu_context* ctx);
extern ppu_thread_entry_fn g_ppu_thread_entry_trampoline;
typedef void (*ps3_guest_caller_fn)(uint32_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                    uint64_t);
extern ps3_guest_caller_fn g_ps3_guest_caller;

void rh_install_runtime_hooks(void)
{
    g_ppu_thread_entry_trampoline = rh_thread_entry;
    g_ps3_guest_caller = rh_guest_caller;
}
