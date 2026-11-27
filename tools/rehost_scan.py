"""Finds everything the re-hosted game code needs patched (docs/PLAN.md M5), from the user's decrypted EBOOT.

usage: python -I tools/rehost_scan.py <EBOOT.elf> <loader dir> <out dir>
       (loader dir: work/loader/EBOOT, from ps3recomp's ppu_loader.py; out: work/rehost, game-derived, not committed)

The game's PowerPC code runs from a copy in an executable pool at guest + delta (probe A). What must change in it
and in the data it reads:
  stubs   each import stub (32 bytes in .sceStub.text): replaced by a branch to the HLE thunk with the NID's index
  sc      each `sc` (lv2 syscall): replaced by a branch to a per-site trampoline that keeps LR
  opd     each function descriptor's code word (in the data window): + delta, so every indirect call lands in the pool
  jt      each switch dispatcher's table-base TOC slot (lwz rB,d(r2) ... lwzx rX,rI,rB; add rX,rX,rB; mtctr; bctr):
          + delta, so the table read and the computed target both use the pool copy (the .text-as-data finding)
Writes <out>/rehost.json (readable) and <out>/rehost.bin (what the loader reads; format in console/rehost/patches.h).
"""
import json, os, struct, sys

elf_path, loader_dir, out_dir = sys.argv[1:4]
d = open(elf_path, "rb").read()
phoff = struct.unpack(">Q", d[0x20:0x28])[0]
phnum = struct.unpack(">H", d[0x38:0x3A])[0]
segs = []
for i in range(phnum):
    t, fl, off, va, pa, fs, ms, al = struct.unpack(">IIQQQQQQ", d[phoff + i * 56:phoff + i * 56 + 56])
    if t == 1:
        segs.append((va, off, fs, ms, fl))
code_va, code_off, code_fs = next((s[0], s[1], s[2]) for s in segs if s[4] & 1)


def w(a):
    for va, off, fs, ms, fl in segs:
        if va <= a < va + fs:
            return struct.unpack(">I", d[off + a - va:off + a - va + 4])[0]
    return None


TEXT_END = 0x004B2938      # end of .text; the import stubs follow until 0x004B536C
STUB_END = 0x004B536C
funcs = json.load(open(os.path.join(loader_dir, "EBOOT.functions.json")))
imports = json.load(open(os.path.join(loader_dir, "EBOOT.imports.json")))

# Import stubs.
stubs = sorted((int(x["stub"], 16), int(x["nid"], 16), x["library"]) for x in imports)

# sc sites in .text (0x44000002 = sc 0).
sc = [a for a in range(code_va, TEXT_END, 4) if w(a) == 0x44000002]

# Function descriptors: every OPD the loader found, and every other 8-byte (code, toc) pair in the data segment whose
# toc is one of the game's TOCs and whose code word is a function start (catches descriptors the loader didn't list).
tocs = {int(f["toc"], 16) for f in funcs if f.get("toc")}
starts = {int(f["start"], 16) for f in funcs}
opds = {int(f["opd"], 16) for f in funcs if f.get("opd")}
data_va, data_off, data_fs = next((s[0], s[1], s[2]) for s in segs if not s[4] & 1)
for o in range(0, data_fs - 8, 4):
    c, t = struct.unpack(">II", d[data_off + o:data_off + o + 8])
    if t in tocs and c in starts:
        opds.add(data_va + o)
opds = sorted(opds)

# Jump tables. For each bctr, walk back up to 12 instructions for mtctr rX; add rX,rX,rB (or rB,rX); lwzx rX,rI,rB;
# and lwz rB,d(r2). The TOC is the containing function's.
fstarts = sorted((int(f["start"], 16), int(f["end"], 16), int(f["toc"], 16) if f.get("toc") else None) for f in funcs)
import bisect
fs_keys = [f[0] for f in fstarts]


def func_toc(a):
    i = bisect.bisect_right(fs_keys, a) - 1
    return fstarts[i][2] if i >= 0 and fstarts[i][0] <= a < fstarts[i][1] else None


def fields(ins):
    return (ins >> 26, (ins >> 21) & 31, (ins >> 16) & 31, (ins >> 11) & 31, (ins >> 1) & 1023)


jt = {}
for a in range(code_va, TEXT_END, 4):
    if w(a) != 0x4E800420:                      # bctr
        continue
    mt = None
    for b in range(a - 4, max(code_va, a - 48), -4):
        ins = w(b)
        op, rs, ra, rb, xo = fields(ins)
        if mt is None:
            if op == 31 and xo == 467 and ((ins >> 11) & 0x3FF) == 0x120:   # mtspr CTR (mtctr rS)
                mt = rs
            continue
        if op == 31 and (xo & 511) == 266 and rs == mt:                    # add mt, ra, rb
            cands = (ra, rb)
            base = None
            for c2 in range(b - 4, max(code_va, b - 48), -4):
                ins2 = w(c2)
                op2, rt2, ra2, rb2, xo2 = fields(ins2)
                if op2 == 31 and xo2 == 23 and rt2 in cands and rb2 in cands:  # lwzx rt, ra, rb (base in ra or rb)
                    base = rb2 if rb2 in cands and rb2 != rt2 else ra2
                    for c3 in range(c2 - 4, max(code_va, c2 - 64), -4):
                        ins3 = w(c3)
                        if ins3 >> 26 == 32 and (ins3 >> 21) & 31 == base and (ins3 >> 16) & 31 == 2:  # lwz base,d(r2)
                            disp = ins3 & 0xFFFF
                            disp = disp - 0x10000 if disp & 0x8000 else disp
                            toc = func_toc(c3)
                            if toc is not None:
                                slot = toc + disp
                                tbl = w(slot)
                                if tbl is not None and code_va <= tbl < TEXT_END:
                                    jt[slot] = (tbl, a)
                            break
                    break
            break
jt_slots = sorted(jt)

os.makedirs(out_dir, exist_ok=True)
json.dump({"code_va": code_va, "code_size": code_fs, "text_end": TEXT_END, "stub_end": STUB_END,
           "stubs": [[hex(a), hex(n), lib] for a, n, lib in stubs], "sc": [hex(a) for a in sc],
           "opd": len(opds), "jt": [[hex(s), hex(jt[s][0]), hex(jt[s][1])] for s in jt_slots]},
          open(os.path.join(out_dir, "rehost.json"), "w"), indent=0)
# rehost.bin: magic, version, then four counted u32 arrays (stub addr+nid pairs, sc, opd, jt slots), big-endian.
with open(os.path.join(out_dir, "rehost.bin"), "wb") as f:
    f.write(b"F360RH01")
    f.write(struct.pack(">II", code_va, code_fs))
    f.write(struct.pack(">I", len(stubs)))
    for a, n, _ in stubs:
        f.write(struct.pack(">II", a, n))
    for arr in (sc, opds, jt_slots):
        f.write(struct.pack(">I", len(arr)))
        f.write(struct.pack(">%dI" % len(arr), *arr))
print(f"stubs {len(stubs)}, sc {len(sc)}, opd {len(opds)}, jump-table slots {len(jt_slots)} "
      f"(dispatchers {len(set(v[1] for v in jt.values()))})")
