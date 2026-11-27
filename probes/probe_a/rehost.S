# Console probe A: the title's executable pool and the host-to-guest thunk.

# 6 MB of executable image pages: the EBOOT's whole first segment (code + read-only data, 0x56D560 bytes) is copied
# here at run time (xsdk docs/GUIDE.md, "Generated code").
	.section .jit,"awx",@nobits
	.balign 0x10000
	.skip 0x600000

	.text
# void rehost_call(uint32_t code, uint32_t toc, uint32_t r3, uint32_t r4, uint32_t r5, float f1)
# Calls guest code with the PS3 ABI's view of the registers: r2 = the guest TOC, arguments in r3-r5 with their high
# words cleared, f1 as passed. The thunk keeps its LR and the host's r2 in its own frame, not in the caller's, so it
# doesn't depend on where the host convention keeps them. The guest code may use up to 288 bytes below r1 (the PS3
# red zone); the console writes nothing within 1348 bytes below r1 (xsdk docs/HARDWARE.md).
	.globl rehost_call
	.type rehost_call, @function
	.balign 16
rehost_call:
	stwu r1, -128(r1)
	mflr r0
	stw r0, 124(r1)
	std r2, 112(r1)
	mtctr r3
	mr r2, r4
	clrldi r3, r5, 32
	clrldi r4, r6, 32
	clrldi r5, r7, 32
	bctrl
	ld r2, 112(r1)
	lwz r0, 124(r1)
	mtlr r0
	addi r1, r1, 128
	blr
	.size rehost_call, . - rehost_call
