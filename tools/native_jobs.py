"""forever360 (hw56b): hand over lifted SPU job functions to their native versions (console/native/f360_native_jobs.c).

usage: python -I tools/native_jobs.py [<lifted jobs dir>]   (default work/spu_jobs/lifted; tools/lift_spu_jobs.py runs it)

Each replaced function's lifted definition is renamed <name>_lifted, so every call site, the job's address table and
the dispatcher reach the native function of the original name, which can still call the lifted one (F360_NATIVE_JOBS=0
or 2). Idempotent. A function listed here must be defined in f360_native_jobs.c, and the reverse."""
import os, re, sys

NATIVE = {
    "kfjob_00541900": ["00003D38", "00003FD8", "00003558", "00003518", "00000920", "00000900", "00000798",
                       "00001730", "00001CA8", "00001D28", "00001BB0", "00001C20", "00003A80", "00001D80", "00001DF0",
                       "00000FD0", "00000F90", "00000DA8", "00000E10",
                       "000007B8", "00000810", "00000978"],
}

here = os.path.dirname(os.path.abspath(__file__))
lifted = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "work", "spu_jobs", "lifted")
for job, funcs in NATIVE.items():
    p = os.path.join(lifted, job, "spu_recomp.c")
    if not os.path.exists(p):
        print(f"{job}: not lifted here ({p})")
        continue
    s = open(p, encoding="latin-1").read()
    done = 0
    for f in funcs:
        name = f"{job}_spu_func_{f}"
        old = f"void {name}(spu_context* ctx) {{"
        new = f"void {name}_lifted(spu_context* ctx) {{"
        if new in s:
            continue
        if s.count(old) != 1:
            sys.exit(f"{job}: {name}'s definition found {s.count(old)} times")
        s = s.replace(old, new)
        done += 1
    if done:
        open(p, "w", encoding="latin-1", newline="\n").write(s)
    print(f"{job}: {len(funcs)} functions native ({done} renamed now)")
