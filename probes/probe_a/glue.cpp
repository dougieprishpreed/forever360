// Console probe A: what ps3recomp's lifted code expects from its runtime, for one function, with guest memory
// identity-mapped (vm_base = 0) on a big-endian host. The lifted function comes from tools/probe_a_prepare.py
// (work/probe_a/lifted_<func>.cpp, game-derived, never committed), included here so it sees these definitions.

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include LIFTED_SOURCE

extern "C" {
uint8_t *vm_base = nullptr;
int vm_inline_ok = 1;
int vm_inline_st_ok = 1;
uint32_t ppu_vm_size = 0x10000000u; // inline loads and stores for 0x10000..0x10000000
uint32_t ppu_hle_inject_base = 0xF0000000u; // keeps the gcm poll word out of the window
uint32_t g_barrier_sync_watch = 0;
uint32_t g_null_sweep_hi = 0;
const unsigned char *g_spu_coh_bits = nullptr;
const func_entry function_table[1] = {};
const uint64_t function_table_count = 0;

// The out-of-line paths, reached only outside the inline window. The names are in parentheses because the
// generated header also defines them as function-like macros.
uint8_t (vm_read8)(uint64_t a) { return *(volatile uint8_t *)(uintptr_t)(uint32_t)a; }
uint16_t (vm_read16)(uint64_t a) { return *(volatile uint16_t *)(uintptr_t)(uint32_t)a; }
uint32_t (vm_read32)(uint64_t a) { return *(volatile uint32_t *)(uintptr_t)(uint32_t)a; }
uint64_t (vm_read64)(uint64_t a) { uint64_t v; memcpy(&v, (const void *)(uintptr_t)(uint32_t)a, 8); return v; }
void (vm_write8)(uint64_t a, uint8_t v) { *(volatile uint8_t *)(uintptr_t)(uint32_t)a = v; }
void (vm_write16)(uint64_t a, uint16_t v) { *(volatile uint16_t *)(uintptr_t)(uint32_t)a = v; }
void (vm_write32)(uint64_t a, uint32_t v) { *(volatile uint32_t *)(uintptr_t)(uint32_t)a = v; }
void (vm_write64)(uint64_t a, uint64_t v) { memcpy((void *)(uintptr_t)(uint32_t)a, &v, 8); }

uint64_t ppu_timebase_now(void)
{
	uint64_t t;
	__asm__ volatile("mftb %0" : "=r"(t));
	return t;
}

void ps3_indirect_call(ppu_context *) { abort(); }

void lifted_call(uint32_t toc, uint32_t r3, uint32_t r4, uint32_t r5, float f1, uint32_t stack_top)
{
	static ppu_context ctx;
	ctx.gpr[1] = stack_top;
	ctx.gpr[2] = toc;
	ctx.gpr[3] = r3;
	ctx.gpr[4] = r4;
	ctx.gpr[5] = r5;
	ctx.fpr[1] = f1;
	FUNC_NAME(&ctx);
}
}
