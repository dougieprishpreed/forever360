// Console probe A (docs/PLAN.md, M1; condition C1 in docs/FEASIBILITY.md).
//
// Asks the console three questions in one run:
//  1. Can a title reserve and commit guest memory at the PS3 executable's own addresses, before xsdk's heap takes
//     the low address space? Run 1 claimed from .preinit_array and failed: xsdk's first malloc, in xsdk_lock_init,
//     had already reserved the heap from 0x00070000, and 0x00010000-0x0006FFFF was committed by something else
//     (docs/NOTES.md). Run 2 claims from xsdk_title_preheap (tools/xsdk/patches), first thing in xsdk_start: the
//     whole executable range if it can, else 0x004B0000 up, the EBOOT's read-only data, data and bss, which is all
//     the guest reads as data (0x00010000-0x004B2938 is the ELF header and .text, run from the .jit copy).
//  2. Does the game's own PowerPC code, copied at run time from the user's decrypted EBOOT.elf into the title's
//     executable .jit pool, run correctly when called through a thunk that sets the guest TOC?
//  3. How fast is it against the same function lifted to C by ps3recomp (identity-mapped, byte swaps removed)?
//
// The XEX holds no game code: EBOOT.elf is read from beside the XEX. The test function is 0x2537b0, a leaf that
// builds 4x4 transforms with VMX and reads constants through the TOC.

#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "xsdk/jit.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"

enum {
	FULL_BASE = 0x00010000,
	WINDOW_END = 0x00810000, // the EBOOT's segments end at 0x007F97A0; the test objects sit past them
	DATA_BASE = 0x004B0000, // read-only data starts at 0x004B536C; .text ends at 0x004B2938
	SNAPSHOT_REGIONS = 24,
	GUEST_TOC = 0x005CAD48,
	TEST_FUNC = 0x002537B0,
	TEST_FUNC_END = 0x00253AA0,
	CODE_SEG_VADDR = 0x00010000,
	CODE_SEG_BYTES = 0x0056D560,
	OBJ_A = 0x00800000, // test objects and inputs in the window, past the EBOOT's bss
	OBJ_B = 0x00800800,
	OBJ_BYTES = 0x400,
	VEC_ADDR = 0x0080F000,
	GUEST_STACK_TOP = 0x0080E000, // the lifted version's guest r1
	TIMING_CALLS = 100000,
};

// Filled by xsdk_title_preheap(), which can't log, and logged from main().
static MEMORY_BASIC_INFORMATION snapshot[SNAPSHOT_REGIONS];
static unsigned snapshot_count;
static NTSTATUS snapshot_status;
static NTSTATUS full_status = -1, data_status = -1;
static uint32_t window_lo, window_hi; // the claimed window, 0 if none

static bool claim(uint32_t base, uint32_t end, NTSTATUS *status)
{
	void *at = (void *)(uintptr_t)base;
	uint32_t bytes = end - base;
	*status = NtAllocateVirtualMemory(&at, &bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, 0);
	if (!NT_SUCCESS(*status) || at != (void *)(uintptr_t)base)
		return false;
	window_lo = base;
	window_hi = base + bytes;
	return true;
}

void xsdk_title_preheap(void);

// Runs first in xsdk_start (tools/xsdk/patches/0001-title-preheap-hook.patch): no malloc, stdio or log here.
void xsdk_title_preheap(void)
{
	for (uint32_t address = 0x00010000; address < 0x02000000 && snapshot_count < SNAPSHOT_REGIONS;) {
		MEMORY_BASIC_INFORMATION *info = &snapshot[snapshot_count];
		snapshot_status = NtQueryVirtualMemory(address, info, 0);
		if (!NT_SUCCESS(snapshot_status) || info->region_size == 0)
			break;
		snapshot_count++;
		address = info->base_address + info->region_size;
	}
	if (!claim(FULL_BASE, WINDOW_END, &full_status))
		(void)claim(DATA_BASE, WINDOW_END, &data_status);
}

// rehost.S: calls host code at `code` with r2 = toc, r3-r5 = the arguments (high words cleared), f1 = scale.
void rehost_call(uint32_t code, uint32_t toc, uint32_t r3, uint32_t r4, uint32_t r5, float f1);
// glue.cpp: the lifted function through a ppu_context.
void lifted_call(uint32_t toc, uint32_t r3, uint32_t r4, uint32_t r5, float f1, uint32_t stack_top);

static inline uint64_t timebase(void)
{
	uint64_t t;
	__asm__ volatile("mftb %0" : "=r"(t));
	return t;
}

static bool read_file(const char *path, uint8_t **data, size_t *bytes)
{
	const int fd = open(path, O_RDONLY);
	if (fd < 0) {
		xsdk_log_write("probe_a: cannot open %s", path);
		return false;
	}
	const off_t size = lseek(fd, 0, SEEK_END);
	(void)lseek(fd, 0, SEEK_SET);
	uint8_t *buffer = malloc((size_t)size);
	if (!buffer) {
		close(fd);
		return false;
	}
	size_t done = 0;
	while (done < (size_t)size) {
		const ssize_t got = read(fd, buffer + done, (size_t)size - done);
		if (got <= 0)
			break;
		done += (size_t)got;
	}
	close(fd);
	*data = buffer;
	*bytes = done;
	return done == (size_t)size;
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }

// The code segment's bytes in the file, set by load_segments.
static const uint8_t *code_in_file;

// Copies the EBOOT's PT_LOAD segments to their guest addresses, from the window's start, and zeroes their bss.
static bool load_segments(const uint8_t *elf, size_t bytes)
{
	if (bytes < 64 || memcmp(elf, "\x7f" "ELF", 4) != 0 || elf[4] != 2 || elf[5] != 2) {
		xsdk_log_write("probe_a: EBOOT.elf is not a big-endian ELF64");
		return false;
	}
	const uint64_t phoff = be64(elf + 0x20);
	const unsigned phnum = (unsigned)(elf[0x38] << 8 | elf[0x39]);
	for (unsigned i = 0; i < phnum; i++) {
		const uint8_t *ph = elf + phoff + i * 56u;
		if (be32(ph) != 1)
			continue;
		const uint64_t off = be64(ph + 8), vaddr = be64(ph + 16), filesz = be64(ph + 32), memsz = be64(ph + 40);
		if (memsz == 0)
			continue;
		if (vaddr + memsz > window_hi || off + filesz > bytes) {
			xsdk_log_write("probe_a: segment %u (0x%08X, 0x%X bytes) is outside the window", i, (unsigned)vaddr,
				(unsigned)memsz);
			return false;
		}
		if (vaddr == CODE_SEG_VADDR) {
			if (filesz < CODE_SEG_BYTES) {
				xsdk_log_write("probe_a: the code segment holds 0x%X bytes", (unsigned)filesz);
				return false;
			}
			code_in_file = elf + off;
		}
		// The part below the window is the ELF header and .text, which the guest only runs, from the .jit copy.
		const uint64_t skip = vaddr < window_lo ? window_lo - vaddr : 0;
		const uint64_t copy = filesz > skip ? filesz - skip : 0;
		memcpy((void *)(uintptr_t)(vaddr + skip), elf + off + skip, (size_t)copy);
		if (memsz > filesz)
			memset((void *)(uintptr_t)(vaddr + filesz), 0, (size_t)(memsz - filesz));
		xsdk_log_write("probe_a: segment %u at 0x%08X: 0x%X bytes, 0x%X from the file, first 0x%X left out", i,
			(unsigned)vaddr, (unsigned)memsz, (unsigned)filesz, (unsigned)skip);
	}
	return code_in_file != NULL;
}

static void set_inputs(uint32_t object)
{
	uint8_t *p = (uint8_t *)(uintptr_t)object;
	for (unsigned i = 0; i < OBJ_BYTES; i++)
		p[i] = (uint8_t)(i * 7 + 3);
	memset(p + 0x190, 0, 0x100); // the four 4x4 matrices the function writes
	*(uint32_t *)(p + 0x390) = 0x10;
}

static unsigned compare_objects(void)
{
	const uint8_t *a = (const uint8_t *)OBJ_A, *b = (const uint8_t *)OBJ_B;
	unsigned differ = 0;
	for (unsigned i = 0; i < OBJ_BYTES; i += 4) {
		if (memcmp(a + i, b + i, 4) == 0)
			continue;
		if (differ < 8)
			xsdk_log_write("probe_a: differ at +0x%03X: rehosted %08X lifted %08X", i, (unsigned)be32(a + i),
				(unsigned)be32(b + i));
		differ++;
	}
	return differ;
}

static void dump_object(const char *what, uint32_t object)
{
	const uint8_t *p = (const uint8_t *)(uintptr_t)object;
	for (unsigned row = 0x190; row < 0x290; row += 0x10)
		xsdk_log_write("probe_a: %s +0x%03X: %08X %08X %08X %08X", what, row, (unsigned)be32(p + row),
			(unsigned)be32(p + row + 4), (unsigned)be32(p + row + 8), (unsigned)be32(p + row + 12));
	xsdk_log_write("probe_a: %s +0x390: %08X", what, (unsigned)be32(p + 0x390));
}

static void log_low_memory(void)
{
	MEMORY_BASIC_INFORMATION info;
	for (uint32_t address = 0x00010000; address < 0x01000000;) {
		memset(&info, 0, sizeof info);
		const NTSTATUS status = NtQueryVirtualMemory(address, &info, 0);
		if (!NT_SUCCESS(status)) {
			xsdk_log_write("probe_a: query 0x%08X: 0x%08X", (unsigned)address, (unsigned)status);
			break;
		}
		xsdk_log_write("probe_a: region 0x%08X +0x%08X state 0x%X protect 0x%X allocation 0x%08X type 0x%X",
			(unsigned)info.base_address, (unsigned)info.region_size, (unsigned)info.state, (unsigned)info.protect,
			(unsigned)info.allocation_base, (unsigned)info.type);
		if (info.region_size == 0)
			break;
		address = info.base_address + info.region_size;
	}
}

int main(void)
{
	xsdk_log_write("probe_a: before xsdk's first malloc, %u regions (query 0x%08X):", snapshot_count,
		(unsigned)snapshot_status);
	for (unsigned i = 0; i < snapshot_count; i++)
		xsdk_log_write("probe_a: early region 0x%08X +0x%08X state 0x%X protect 0x%X allocation 0x%08X type 0x%X",
			(unsigned)snapshot[i].base_address, (unsigned)snapshot[i].region_size, (unsigned)snapshot[i].state,
			(unsigned)snapshot[i].protect, (unsigned)snapshot[i].allocation_base, (unsigned)snapshot[i].type);
	xsdk_log_write("probe_a: claim 0x%08X-0x%08X: status 0x%08X", FULL_BASE, WINDOW_END, (unsigned)full_status);
	if (!NT_SUCCESS(full_status))
		xsdk_log_write("probe_a: claim 0x%08X-0x%08X: status 0x%08X", DATA_BASE, WINDOW_END, (unsigned)data_status);
	xsdk_log_write("probe_a: RESULT window 0x%08X-0x%08X%s", (unsigned)window_lo, (unsigned)window_hi,
		window_lo == FULL_BASE ? " (whole executable)" : window_lo ? " (data only)" : " FAILED");
	void *heap_probe = malloc(64);
	xsdk_log_write("probe_a: a malloc after the claim returned 0x%08X", (unsigned)(uintptr_t)heap_probe);
	free(heap_probe);
	log_low_memory();
	if (!window_lo)
		return 1;

	char path[256];
	snprintf(path, sizeof path, "%s", xsdk_log_path());
	char *slash = strrchr(path, '\\');
	if (!slash)
		slash = strrchr(path, '/');
	if (!slash) {
		xsdk_log_write("probe_a: cannot tell the title's folder from %s", xsdk_log_path());
		return 1;
	}
	snprintf(slash + 1, sizeof path - (size_t)(slash + 1 - path), "EBOOT.elf");
	uint8_t *elf;
	size_t elf_bytes;
	if (!read_file(path, &elf, &elf_bytes) || !load_segments(elf, elf_bytes)) {
		xsdk_log_write("probe_a: RESULT load FAILED");
		return 1;
	}

	void *pool;
	size_t pool_bytes;
	xsdk_jit_pool(&pool, &pool_bytes);
	xsdk_log_write("probe_a: .jit pool at 0x%08X, 0x%X bytes", (unsigned)(uintptr_t)pool, (unsigned)pool_bytes);
	if (pool_bytes < CODE_SEG_BYTES) {
		xsdk_log_write("probe_a: RESULT pool too small");
		return 1;
	}
	// The whole code segment goes in at the same offsets, so the guest code's relative branches stay valid and each
	// guest code address maps to the pool by one constant.
	memcpy(pool, code_in_file, CODE_SEG_BYTES);
	free(elf);
	xsdk_code_flush(pool, CODE_SEG_BYTES);
	__asm__ volatile("isync" : : : "memory");
	const uint32_t delta = (uint32_t)(uintptr_t)pool - CODE_SEG_VADDR;
	const uint32_t host_func = TEST_FUNC + delta;
	xsdk_log_write("probe_a: guest 0x%08X-0x%08X runs at 0x%08X (delta 0x%08X)", TEST_FUNC, TEST_FUNC_END,
		(unsigned)host_func, (unsigned)delta);

	const float vec[3] = { 1.5f, -2.25f, 3.0f };
	memcpy((void *)VEC_ADDR, vec, sizeof vec);
	const uint32_t index = 2;
	const float scale = 0.75f;

	set_inputs(OBJ_A);
	set_inputs(OBJ_B);
	rehost_call(host_func, GUEST_TOC, OBJ_A, index, VEC_ADDR, scale);
	xsdk_log_write("probe_a: the re-hosted call returned");
	lifted_call(GUEST_TOC, OBJ_B, index, VEC_ADDR, scale, GUEST_STACK_TOP);
	dump_object("rehosted", OBJ_A);
	dump_object("lifted", OBJ_B);
	const unsigned differ = compare_objects();
	xsdk_log_write("probe_a: RESULT outputs %s (%u words differ)", differ ? "DIFFER" : "MATCH", differ);

	// Timing: each version on its own object, same inputs every call.
	uint64_t start = timebase();
	for (unsigned i = 0; i < TIMING_CALLS; i++)
		rehost_call(host_func, GUEST_TOC, OBJ_A, index, VEC_ADDR, scale);
	const uint64_t rehost_ticks = timebase() - start;
	start = timebase();
	for (unsigned i = 0; i < TIMING_CALLS; i++)
		lifted_call(GUEST_TOC, OBJ_B, index, VEC_ADDR, scale, GUEST_STACK_TOP);
	const uint64_t lifted_ticks = timebase() - start;
	// The time base runs at 49.875 MHz (xsdk docs/HARDWARE.md): 1 tick = 20.05 ns.
	xsdk_log_write("probe_a: RESULT timing per call: rehosted %u ns, lifted %u ns, ratio %u.%02u",
		(unsigned)(rehost_ticks * 20050 / 1000 / TIMING_CALLS), (unsigned)(lifted_ticks * 20050 / 1000 / TIMING_CALLS),
		(unsigned)(lifted_ticks / rehost_ticks), (unsigned)(lifted_ticks * 100 / rehost_ticks % 100));
	xsdk_log_write("probe_a: done");
	return 0;
}
