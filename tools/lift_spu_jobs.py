"""Lifts Katamari Forever's SPURS job binaries (Sony "JOBCRT Ver11" jobs linked into the EBOOT) for ps3recomp.

usage: python -I tools/lift_spu_jobs.py <EBOOT.elf> <out dir>   (default work/spu_jobs; game-derived, not committed)

ps3recomp's PORT_SPU_INPUTS finds the EBOOT's embedded SPU ELFs, but a SPURS job binary is a raw image: its own
entry code at offset 0 (four `ila` signature words, then the CRT entry stubs), "JOBCRT Ver11" at +0x30. The
runtime loads a job at LS 0 and finds its lifted code by the FNV-1a-64 fingerprint of its sizeBinary bytes
(runtime/spu/spu_workload.c, spu_workload_dispatch_job). So for each job this
  1. finds the binary (the string's offset - 0x30) and its size (a (binary, size) word pair in the data segment),
  2. wraps it as an SPU ELF at base 0, entry 0 (ps3recomp tools/wrap_spu_elf.py) in <out>/images,
  3. lifts them with ps3recomp's build_spu_workloads.py into <out>/lifted and <out>/spu_jobs.c,
  4. adds a registration under each job's raw-binary fingerprint, the one job dispatch computes.
"""
import os, re, struct, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
sdk_tools = os.path.join(here, "..", "deps", "ps3recomp", "tools")
sys.path.insert(0, sdk_tools)
from wrap_spu_elf import wrap  # noqa: E402

# hw21: lifted with --merge-chunks unless --no-merge-chunks: each run of chunks between call targets becomes one C
# function with gotos, where a chunk per branch target returned to the trampoline at every branch (each loop's back
# edge a lookup and an indirect call; on xsdk the trampoline's thread-local is emutls). Every chunk stays registered.
merge = "--no-merge-chunks" not in sys.argv
args = [a for a in sys.argv[1:] if not a.startswith("--")]
elf_path = args[0]
out = args[1] if len(args) > 1 else os.path.join(here, "..", "work", "spu_jobs")
d = open(elf_path, "rb").read()
phoff = struct.unpack(">Q", d[0x20:0x28])[0]
phnum = struct.unpack(">H", d[0x38:0x3A])[0]
segs = []
for i in range(phnum):
    t, fl, off, va, pa, fs, ms, al = struct.unpack(">IIQQQQQQ", d[phoff + i * 56:phoff + i * 56 + 56])
    if t == 1:
        segs.append((va, off, fs))


def to_va(fo):
    for va, off, fs in segs:
        if off <= fo < off + fs:
            return va + fo - off


def to_fo(va):
    for sva, off, fs in segs:
        if sva <= va < sva + fs:
            return off + va - sva


def fnv1a64(b):
    h = 1469598103934665603
    for x in b:
        h = ((h ^ x) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


starts = sorted(to_va(m.start() - 0x30) for m in re.finditer(rb"JOBCRT Ver11", d))
# Sizes: every aligned (start, size) word pair in the data segment that names a job start.
data_va, data_off, data_fs = max(segs, key=lambda s: s[0])
sizes = {}
for o in range(data_off, data_off + data_fs - 8, 4):
    a, s = struct.unpack(">II", d[o:o + 8])
    if a in starts and 0x100 <= s <= 0x40000 and s % 16 == 0 or (a in starts and 0x100 <= s <= 0x40000):
        sizes.setdefault(a, set()).add(s)
os.makedirs(os.path.join(out, "images"), exist_ok=True)
jobs = []
for a in starts:
    cand = sorted(sizes.get(a, ()))
    if not cand:
        print(f"job 0x{a:08X}: no size found in the data segment, skipped")
        continue
    # A job descriptor holds sizeBinary in 16-byte units, and the runtime fingerprints sizeBinary << 4 bytes: the
    # table's size rounded up to 16, padding included (0x5888 in the table is a 0x5890-byte image at dispatch).
    size = (cand[0] + 15) & ~15
    raw = d[to_fo(a):to_fo(a) + size]
    name = f"kfjob_{a:08X}"
    open(os.path.join(out, "images", name + ".elf"), "wb").write(wrap(raw, base=0, entry=0))
    jobs.append((name, a, size, fnv1a64(raw)))
    print(f"job 0x{a:08X}: 0x{size:X} bytes{' (other sizes ' + str([hex(c) for c in cand[1:]]) + ')' if len(cand) > 1 else ''}"
          f", fingerprint 0x{fnv1a64(raw):016X}")

reg = os.path.join(out, "spu_jobs.c")
r = subprocess.run([sys.executable, "-I", os.path.join(sdk_tools, "build_spu_workloads.py"),
                    "--images", os.path.join(out, "images"), "--lifted", os.path.join(out, "lifted"),
                    "--out", reg, "--register-fn", "f360_spu_jobs_register", "--constructor",
                    "--title", "Katamari Forever SPURS jobs", "--relift"] + (["--merge-chunks"] if merge else []),
                   capture_output=True, text=True)
sys.stdout.write(r.stdout[-3000:])
if r.returncode != 0:
    sys.stderr.write(r.stderr[-3000:])
    sys.exit("build_spu_workloads.py failed")

text = open(reg, encoding="latin-1").read()
added = 0
for name, a, size, fp in jobs:
    m = re.search(r"spu_workload_register_img\(0x[0-9A-F]+ULL, (\w+), (\d+), \"(\w*" + name + r"\w*)\"\);", text)
    if not m:
        print(f"{name}: no registration found in {reg}")
        continue
    line = (f'    spu_workload_register_img(0x{fp:016X}ULL, {m.group(1)}, {m.group(2)}, "{name}.job");'
            f"  /* raw job binary, 0x{size:X} bytes at 0x{a:08X} (forever360) */\n")
    text = text.replace(m.group(0) + "\n", m.group(0) + "\n" + line, 1)
    added += 1
open(reg, "w", encoding="latin-1", newline="\n").write(text)
print(f"{len(jobs)} jobs lifted, {added} raw-binary registrations added to {reg}")
# hw56b: the functions console/native/f360_native_jobs.c replaces
r = subprocess.run([sys.executable, "-I", os.path.join(here, "native_jobs.py"), os.path.join(out, "lifted")])
if r.returncode != 0:
    sys.exit("native_jobs.py failed")
