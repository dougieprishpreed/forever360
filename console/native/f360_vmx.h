/* forever360 (hw70): one lane of a vector in all of them. Not vec_splat: the console's GCC (15) folds that into "take the
 * lane as a scalar, make a vector of it", and without direct moves between the register files both halves go through
 * memory (stvx, lwz, stw, lvewx, vspltw): two loads of what was stored a moment before, some 40 cycles each on the
 * Xenon. A shuffle by a constant stays one vspltw. work/vmx/splat_scan.py counts what is left in the program. */
#ifndef F360_VMX_H
#define F360_VMX_H
#define F360_SPLATW(v, k) \
    ((__typeof__(v))__builtin_shuffle((__vector unsigned int)(v), (__vector unsigned int){ (k), (k), (k), (k) }))
#endif
