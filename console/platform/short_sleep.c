/* forever360 (hw70): the guest's sleeps of a millisecond or less, on an event.
 *
 * The game waits for the RSX by sleeping 30 or 300 us and looking again: its render thread for a label the walk writes
 * (0x36B654), its main thread for vblanks and its flip (0x36B6B4, 0x36B720). A sleep on the console ends on the
 * kernel's millisecond, so each look came up to 1 ms (hw69: 0.98 ms a call) after what it waited for. The writers of
 * those words (rsx_commands.c's label releases, cellGcmSys.c's pending vblank and flip) call f360_short_wake, and the
 * sleep ends then, or at the millisecond as before.
 *
 * Nothing is missed between a thread's look and its sleep: a wake counts first, and a sleep that finds the count moved
 * since its thread's last one returned goes back at once to look again. */
#include <stdint.h>
#include <xsdk/kernel.h>

enum { SS_SLOTS = 8 };
static HANDLE s_ss_ev[SS_SLOTS];
static volatile int s_ss_on[SS_SLOTS];
static volatile int s_ss_used, s_ss_waiting;
static volatile unsigned s_ss_seq;
static __thread int t_ss_slot;       /* the slot + 1; -1: none to be had */
static __thread unsigned t_ss_seen;
unsigned long long g_f360_ss_n, g_f360_ss_woken, g_f360_ss_at_once;   /* racy, approximate */

void f360_short_wake(void)
{
    __atomic_add_fetch(&s_ss_seq, 1u, __ATOMIC_SEQ_CST);
    if (!__atomic_load_n(&s_ss_waiting, __ATOMIC_SEQ_CST)) return;
    for (int i = 0; i < SS_SLOTS; i++)
        if (__atomic_load_n(&s_ss_on[i], __ATOMIC_SEQ_CST)) NtSetEvent(s_ss_ev[i], NULL);
}

/* 0: not slept here (the caller sleeps as before) */
int f360_short_sleep(uint32_t us)
{
    if (!us || us > 1000u || t_ss_slot < 0) return 0;
    if (!t_ss_slot) {
        const int i = __atomic_fetch_add(&s_ss_used, 1, __ATOMIC_SEQ_CST);
        if (i >= SS_SLOTS || NtCreateEvent(&s_ss_ev[i], NULL, SYNCHRONIZATION_EVENT, 0) < 0) { t_ss_slot = -1; return 0; }
        t_ss_slot = i + 1;
        t_ss_seen = __atomic_load_n(&s_ss_seq, __ATOMIC_SEQ_CST);
    }
    const int i = t_ss_slot - 1;
    g_f360_ss_n++;
    __atomic_add_fetch(&s_ss_waiting, 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&s_ss_on[i], 1, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&s_ss_seq, __ATOMIC_SEQ_CST) == t_ss_seen) {
        const int64_t t = -10000;   /* 1 ms, in 100 ns, from now */
        if (NtWaitForSingleObjectEx(s_ss_ev[i], KERNEL_MODE, 0, &t) == 0) g_f360_ss_woken++;
    } else g_f360_ss_at_once++;
    __atomic_store_n(&s_ss_on[i], 0, __ATOMIC_SEQ_CST);
    __atomic_sub_fetch(&s_ss_waiting, 1, __ATOMIC_SEQ_CST);
    t_ss_seen = __atomic_load_n(&s_ss_seq, __ATOMIC_SEQ_CST);
    return 1;
}
