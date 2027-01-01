"""360convert: prepares your own copy of Katamari Forever (PS3, BLUS30336) for forever360 on the Xbox 360.

360convert.cmd runs it in its own folder, which holds the forever360 folder with the f360.xex you built (f360.xex
right beside 360convert.cmd works too: that folder is then the forever360 folder). It asks for the game's EBOOT.BIN
(a file open dialog; or drop it on 360convert.cmd), then for the movies' languages, then
  1. puts the game's decrypted program in forever360\\ as EBOOT.elf,
  2. scans it for what the re-host patches (ps3recomp's ppu_loader.py, then rehost_scan.py): rehost.bin,
  3. copies the game's PS3_GAME folder, all but its movies, to forever360\\disc\\PS3_GAME, and
  4. converts the movies the console can't play as they are (convert_movies.py, with the ffmpeg in ffmpeg\\): the
     opening and the 15 of Movie\\OsEn, or the opening and all 60 of OsEn, OsFr, OsIt and OsSp.
f360.xex comes from your own build; 360convert does not touch it. Run again after a stop, it goes on where it was:
files copied and movies converted already are kept.

EBOOT.BIN is encrypted, and 360convert holds no keys. It takes the EBOOT.elf your build used (step 1 of the README's
"Building") from the forever360 folder or from beside EBOOT.BIN; with neither, RPCS3 decrypts a copy of EBOOT.BIN
(rpcs3.exe --decrypt). With your OK 360convert downloads RPCS3 for that from its official releases, one version whose
SHA-256 is below, into its work folder, and deletes it afterwards; or you choose the rpcs3.exe you have.

    360convert.cmd [path to EBOOT.BIN] [--languages en|all] [--elf <EBOOT.elf>] [--rpcs3 <rpcs3.exe> | --download]
                   [--out <folder>] [--keep-work] [--no-pause]

From a source checkout, with ffmpeg on the PATH: python tools/convert360/360convert.py ...
"""
import argparse
import ctypes
import glob
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import time
import traceback
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
for _d in (os.path.join(HERE, ".."), HERE):
    sys.path.insert(0, os.path.abspath(_d))
import convert_movies  # noqa: E402

TITLE_ID = "BLUS30336"
# SHA-1 of the program's segments as they load (not of the file: decrypters differ in what they put around them)
SEGMENTS_SHA1 = "dc6e2ccca3aad4ddb778a47ee04adfae02aa5e04"
LANGUAGES = [("OsEn", "English"), ("OsFr", "French"), ("OsIt", "Italian"), ("OsSp", "Spanish")]
MOVIES_A_LANGUAGE = 15
MB = 1 << 20
# What decrypts EBOOT.BIN when the player has nothing that does: RPCS3's official Windows build, and 7-Zip's own small
# unpacker for it (Windows' tar can't open every .7z). (address, bytes, SHA-256); any other file is refused.
RPCS3_VERSION = "0.0.44-20816"
RPCS3_7Z = ("https://github.com/RPCS3/rpcs3-binaries-win/releases/download/build-726ef09504caf7c6f39311bfaccc845e7862b69b/"
            "rpcs3-v0.0.44-20816-726ef095_win64_msvc.7z", 36710524,
            "892547bec5caaf6266d8fb77bf8369190fdbd24620fd8216a59f33906613923e")
SEVEN_ZIP = ("https://github.com/ip7z/7zip/releases/download/26.07/7zr.exe", 601600,
             "62eaefc9b69b9e9946438f552ba465521988c10611ed5e703e6bbb15747f2beb")


class Stop(Exception):
    """What the player reads when 360convert can't go on."""


def helper(name):
    """A helper script: beside this one in the 360convert folder (app/), in tools/ and ps3recomp in a checkout."""
    for d in (HERE, os.path.join(HERE, ".."), os.path.join(HERE, "..", "..", "deps", "ps3recomp", "tools")):
        p = os.path.abspath(os.path.join(d, name))
        if os.path.isfile(p):
            return p
    raise FileNotFoundError(name)


def choose_file(title, filt):
    """A path from the Windows file open dialog, or None."""
    class OPENFILENAMEW(ctypes.Structure):
        _fields_ = [("lStructSize", ctypes.c_uint32), ("hwndOwner", ctypes.c_void_p), ("hInstance", ctypes.c_void_p),
                    ("lpstrFilter", ctypes.c_wchar_p), ("lpstrCustomFilter", ctypes.c_wchar_p),
                    ("nMaxCustFilter", ctypes.c_uint32), ("nFilterIndex", ctypes.c_uint32),
                    ("lpstrFile", ctypes.c_wchar_p), ("nMaxFile", ctypes.c_uint32),
                    ("lpstrFileTitle", ctypes.c_wchar_p), ("nMaxFileTitle", ctypes.c_uint32),
                    ("lpstrInitialDir", ctypes.c_wchar_p), ("lpstrTitle", ctypes.c_wchar_p),
                    ("Flags", ctypes.c_uint32), ("nFileOffset", ctypes.c_uint16), ("nFileExtension", ctypes.c_uint16),
                    ("lpstrDefExt", ctypes.c_wchar_p), ("lCustData", ctypes.c_void_p), ("lpfnHook", ctypes.c_void_p),
                    ("lpTemplateName", ctypes.c_wchar_p), ("pvReserved", ctypes.c_void_p),
                    ("dwReserved", ctypes.c_uint32), ("FlagsEx", ctypes.c_uint32)]
    if os.name != "nt":
        return None
    buf = ctypes.create_unicode_buffer(1024)
    ofn = OPENFILENAMEW()
    ofn.lStructSize = ctypes.sizeof(OPENFILENAMEW)
    ofn.lpstrFilter = filt
    ofn.nFilterIndex = 1
    ofn.lpstrFile = ctypes.cast(buf, ctypes.c_wchar_p)
    ofn.nMaxFile = len(buf)
    ofn.lpstrTitle = title
    ofn.Flags = 0x00001000 | 0x00000800 | 0x00080000 | 0x00000008   # file and path must exist, explorer, keep cwd
    if not ctypes.windll.comdlg32.GetOpenFileNameW(ctypes.byref(ofn)):
        return None
    return buf.value


def ask_languages():
    """"en" or "all", by the player's answer."""
    print("Which movies?\n"
          "  1  English only: the 15 movies in Movie\\OsEn\n"
          "  2  All languages: English, French, Italian and Spanish, 60 movies (about four times as long)\n"
          "The movies differ only in the subtitles drawn into the picture. The opening movie is converted either way.\n",
          flush=True)
    while True:
        try:
            answer = input("1 or 2 (Enter for 1): ").strip()
        except EOFError:
            answer = "1"
        if answer in ("", "1"):
            return "en"
        if answer == "2":
            return "all"


def title_id(game):
    """TITLE_ID from PS3_GAME's PARAM.SFO, or None."""
    try:
        with open(os.path.join(game, "PARAM.SFO"), "rb") as f:
            d = f.read()
        if d[:4] != b"\0PSF":
            return None
        keys, data, n = struct.unpack_from("<III", d, 8)
        for i in range(n):
            ko, _fmt, size, _room, do = struct.unpack_from("<HHIII", d, 20 + 16 * i)
            name = d[keys + ko:d.index(b"\0", keys + ko)]
            if name == b"TITLE_ID":
                return d[data + do:data + do + size].split(b"\0")[0].decode("ascii", "replace")
    except (OSError, ValueError, struct.error):
        pass
    return None


def is_elf(path):
    try:
        with open(path, "rb") as f:
            return f.read(5) == b"\x7fELF\x02"
    except OSError:
        return False


def segments_sha1(path):
    """SHA-1 of a 64-bit big-endian ELF's loaded segments: each one's address and its bytes in the file."""
    with open(path, "rb") as f:
        d = f.read()
    h = hashlib.sha1()
    try:
        phoff, phnum = struct.unpack_from(">Q", d, 0x20)[0], struct.unpack_from(">H", d, 0x38)[0]
        for i in range(phnum):
            t, _fl, off, va, _pa, fs, _ms, _al = struct.unpack_from(">IIQQQQQQ", d, phoff + i * 56)
            if t == 1 and fs:
                skip = max(0, 0x40 - off)       # the ELF header: it names section headers a decrypter may leave out
                h.update(struct.pack(">QQ", va, fs) + d[off + skip:off + fs])
    except struct.error:
        return None
    return h.hexdigest()


def right_elf(path):
    return is_elf(path) and segments_sha1(path) == SEGMENTS_SHA1


def fetch(what, dst, log, show=False):
    """One of the files above, downloaded to dst and checked. False: it couldn't be had (the log says why)."""
    url, size, sha = what

    def good():
        if not os.path.isfile(dst) or os.path.getsize(dst) != size:
            return False
        with open(dst, "rb") as f:
            return hashlib.file_digest(f, "sha256").hexdigest() == sha
    if good():
        return True
    log.write("\n==== %s -> %s\n" % (url, dst))
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "360convert"}), timeout=60) as r, \
                open(dst, "wb") as f:
            got = 0
            while got <= size:
                b = r.read(1 << 18)
                if not b:
                    break
                f.write(b)
                got += len(b)
                if show:
                    print("\r    downloading RPCS3: %d of %d MB" % (got // MB, size // MB), end="", flush=True)
        if show:
            print(flush=True)
    except OSError as e:                # no network, a proxy, a certificate Windows hasn't fetched yet: its own curl, once
        log.write("%s; trying curl\n" % e)
        log.flush()
        curl = os.path.join(os.environ.get("SystemRoot", "C:\\Windows"), "System32", "curl.exe")
        if os.path.isfile(curl):
            subprocess.run([curl, "-L", "-f", "-s", "-S", "-A", "360convert", "-o", dst, url], stdin=subprocess.DEVNULL,
                           stdout=log, stderr=subprocess.STDOUT, timeout=1800)
    if good():
        return True
    log.write("not the file expected: %s\n" % (os.path.getsize(dst) if os.path.isfile(dst) else "nothing there"))
    return False


def download_rpcs3(work, log):
    """rpcs3.exe, downloaded and unpacked into the work folder, or None."""
    d = os.path.join(work, "rpcs3")
    os.makedirs(d, exist_ok=True)
    seven, pack, to = os.path.join(d, "7zr.exe"), os.path.join(d, "rpcs3.7z"), os.path.join(d, "app")
    try:
        if not fetch(SEVEN_ZIP, seven, log) or not fetch(RPCS3_7Z, pack, log, True):
            return None
        log.flush()
        r = subprocess.run([seven, "x", "-y", "-o" + to, pack], stdin=subprocess.DEVNULL, stdout=log,
                           stderr=subprocess.STDOUT, timeout=600)
        log.write("exit %d\n" % r.returncode)
    except (OSError, subprocess.TimeoutExpired) as e:
        log.write("%s\n" % e)
        return None
    exe = os.path.join(to, "rpcs3.exe")
    return exe if r.returncode == 0 and os.path.isfile(exe) else None


def ask_decrypter():
    """True: download RPCS3; False: the player chooses the one they have."""
    print("\nEBOOT.BIN is encrypted, and there is no EBOOT.elf from your build in the forever360 folder or beside it.\n"
          "RPCS3, the PS3 emulator, can decrypt it.\n"
          "  1  Download RPCS3 %s from its official releases on GitHub (%d MB) and delete it when it's done\n"
          "  2  Use the RPCS3 on this PC: choose rpcs3.exe in the next window\n" % (RPCS3_VERSION, RPCS3_7Z[1] // MB), flush=True)
    while True:
        try:
            answer = input("1 or 2 (Enter for 1): ").strip()
        except EOFError:
            answer = "2"                # nobody there to agree to a download
        if answer in ("", "1", "2"):
            return answer != "2"


def choose_rpcs3():
    p = choose_file("360convert: choose rpcs3.exe (it decrypts EBOOT.BIN)",
                    "RPCS3 (rpcs3.exe)\0rpcs3.exe\0Programs\0*.exe\0\0")
    if not p or not os.path.isfile(p):
        raise Stop("No rpcs3.exe chosen. Decrypt EBOOT.BIN yourself, put EBOOT.elf beside it and run 360convert again.")
    return p


def rpcs3_decrypt(rpcs3, eboot, work, log):
    """EBOOT.BIN decrypted by the player's RPCS3, from a copy in work: the .elf it writes beside it, or None."""
    d = os.path.join(work, "eboot")
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    copy = os.path.join(d, "EBOOT.BIN")
    shutil.copyfile(eboot, copy)
    log.write("\n==== %s --decrypt %s\n" % (rpcs3, copy))
    log.flush()
    try:
        r = subprocess.run([rpcs3, "--decrypt", copy], stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                           cwd=os.path.dirname(os.path.abspath(rpcs3)), timeout=300)
        log.write("exit %d\n" % r.returncode)
        if r.returncode & 0xFFFFFFFF == 0xC0000135:
            raise Stop("RPCS3 needs Microsoft's Visual C++ runtime, which isn't on this PC. Install it from\n"
                       "https://aka.ms/vs/17/release/vc_redist.x64.exe and run 360convert again.")
    except (OSError, subprocess.TimeoutExpired) as e:
        log.write("%s\n" % e)
    return next((p for p in glob.glob(os.path.join(d, "*")) if right_elf(p)), None)


def game_files(game):
    """Every file of PS3_GAME but the movies: (path under it, bytes)."""
    out = []
    movie = os.path.normcase(os.path.join(game, "USRDIR", "Movie"))
    for d, dirs, names in os.walk(game):
        dirs[:] = sorted(x for x in dirs if os.path.normcase(os.path.join(d, x)) != movie)
        for n in sorted(names):
            p = os.path.join(d, n)
            rel = os.path.relpath(p, game)
            if rel.lower() == os.path.join("usrdir", "eboot.elf"):
                continue            # what RPCS3 left there: it goes beside f360.xex
            out.append((rel, os.path.getsize(p)))
    return out


def find_movies(usrdir, languages):
    """The .pam files to convert, under USRDIR."""
    movie = os.path.join(usrdir, "Movie")
    if not os.path.isdir(movie):
        raise Stop("There is no Movie folder beside that EBOOT.BIN: 360convert needs the whole disc's PS3_GAME folder.")
    out = [os.path.join("Movie", n) for n in sorted(os.listdir(movie)) if n.lower().endswith(".pam")]
    if not out:
        raise Stop("Movie\\OPENING.pam is missing from the game's folder.")
    for folder, name in LANGUAGES if languages == "all" else LANGUAGES[:1]:
        d = os.path.join(movie, folder)
        found = sorted(n for n in os.listdir(d) if n.lower().endswith(".pam")) if os.path.isdir(d) else []
        if len(found) != MOVIES_A_LANGUAGE:
            raise Stop("Movie\\%s (%s) holds %d movies, not the disc's %d: the dump isn't complete."
                       % (folder, name, len(found), MOVIES_A_LANGUAGE))
        out += [os.path.join("Movie", folder, n) for n in found]
    small = [p for p in out if os.path.getsize(os.path.join(usrdir, p)) < 256 * 1024]
    if small:
        raise Stop("%s is only a movie's header: that folder was converted before. Choose the EBOOT.BIN of the disc's "
                   "own files." % small[0])
    return out


def step(title):
    print(title, flush=True)
    return time.time()


def took(t0):
    s = int(time.time() - t0)
    return "%d s" % s if s < 120 else "%d min" % ((s + 30) // 60)


def run(log, args):
    log.write("\n==== " + " ".join(args) + "\n")
    log.flush()
    # the helper's own folder on the path (its imports: ppu_loader.py takes elf_parser.py from beside it)
    env = dict(os.environ, PYTHONPATH=os.path.dirname(args[0]), PYTHONNOUSERSITE="1")
    r = subprocess.run([sys.executable] + args, stdout=log, stderr=subprocess.STDOUT, env=env)
    if r.returncode:
        raise RuntimeError("%s failed (exit %d)" % (os.path.basename(args[0]), r.returncode))


def convert(a):
    print("360convert: forever360's data from your own Katamari Forever (PS3, %s)\n" % TITLE_ID, flush=True)
    here = os.getcwd()
    out = os.path.abspath(a.out) if a.out else here if os.path.isfile(os.path.join(here, "f360.xex")) else \
        os.path.join(here, "forever360")

    eboot = a.eboot or choose_file("360convert: choose EBOOT.BIN in the game's PS3_GAME\\USRDIR folder",
                                   "EBOOT.BIN\0EBOOT.BIN\0All files\0*.*\0\0")
    if not eboot:
        raise Stop("No EBOOT.BIN chosen: nothing done.")
    eboot = os.path.abspath(eboot)
    if os.path.isdir(eboot):        # a folder dropped on it: the dump's, PS3_GAME or USRDIR
        eboot = next((p for p in (os.path.join(eboot, *s, "EBOOT.BIN") for s in
                                  ((), ("USRDIR",), ("PS3_GAME", "USRDIR"))) if os.path.isfile(p)), eboot)
    usrdir = os.path.dirname(eboot)
    game = os.path.dirname(usrdir)
    if not os.path.isfile(eboot) or not os.path.isfile(os.path.join(usrdir, "kdp_ps3_os.DAT")):
        raise Stop("%s isn't Katamari Forever's: choose the EBOOT.BIN in the game's PS3_GAME\\USRDIR folder (with "
                   "kdp_ps3_os.DAT beside it)." % eboot)
    if os.path.normcase(os.path.join(out, "disc", "PS3_GAME")) == os.path.normcase(game):
        raise Stop("That is the forever360 folder's own copy: choose the EBOOT.BIN of the disc's files.")
    tid = title_id(game)
    if tid and tid != TITLE_ID:
        raise Stop("This is %s. forever360 is made for the North American release, %s." % (tid, TITLE_ID))

    languages = a.languages or ask_languages()
    movies = find_movies(usrdir, languages)

    ffmpeg = os.path.join(HERE, "..", "ffmpeg", "ffmpeg.exe")
    ffmpeg = os.path.abspath(ffmpeg) if os.path.isfile(ffmpeg) else shutil.which("ffmpeg")
    if not ffmpeg:
        raise Stop("ffmpeg isn't on the PATH (the 360convert folder carries its own).")

    # the decrypted program: every question is asked before the long part
    elf = next((p for p in (a.elf, os.path.join(out, "EBOOT.elf"), os.path.join(usrdir, "EBOOT.elf"), eboot)
                if p and right_elf(p)), None)
    if a.elf and elf != a.elf:
        raise Stop("%s isn't %s's decrypted EBOOT." % (a.elf, TITLE_ID))
    rpcs3, download = a.rpcs3, False
    if not elf:
        if rpcs3 and not os.path.isfile(rpcs3):
            raise Stop("%s isn't there." % rpcs3)
        if not rpcs3:
            download = a.download or ask_decrypter()
            if not download:
                rpcs3 = choose_rpcs3()

    files = game_files(game)
    base = os.path.dirname(out) if os.path.normcase(out) != os.path.normcase(here) else out
    os.makedirs(out, exist_ok=True)
    dst_game = os.path.join(out, "disc", "PS3_GAME")

    def have(rel, size):
        p = os.path.join(dst_game, rel)
        return os.path.isfile(p) and os.path.getsize(p) == size
    copy = [(r, s) for r, s in files if not have(r, s)]

    def converted(rel):
        p = os.path.join(dst_game, "USRDIR", os.path.splitext(rel)[0])
        return os.path.isfile(p + ".pam") and os.path.isfile(p + ".mpg")
    todo = [m for m in movies if not converted(m)]
    need = sum(s for _, s in copy) + len(todo) * 40 * MB + 300 * MB
    free = shutil.disk_usage(out).free
    if free < need:
        raise Stop("%s has %.1f GB free; this needs about %.1f GB." % (out, free / 2**30, need / 2**30))

    print("\nGame:   %s\nOutput: %s\nMovies: %d (%s)\n" % (game, out, len(movies), "all languages" if languages == "all"
                                                          else "English"), flush=True)
    work = os.path.join(base, "360convert_work")
    os.makedirs(work, exist_ok=True)
    with open(os.path.join(base, "360convert.log"), "w", encoding="utf-8", errors="replace") as log:
        try:
            log.write("%s -> %s, languages %s, elf %s\n" % (game, out, languages, elf))
            t0 = step("1/4 The game's program")
            if not elf:
                if download:
                    rpcs3 = download_rpcs3(work, log)
                    if not rpcs3:
                        print("    RPCS3 couldn't be downloaded (360convert.log says why): choose the rpcs3.exe you have in the\n"
                              "    next window, or cancel and try again later.", flush=True)
                        rpcs3 = choose_rpcs3()
                elf = rpcs3_decrypt(rpcs3, eboot, work, log)
                if not elf:
                    raise Stop("RPCS3 didn't decrypt this EBOOT.BIN to %s's program. 360convert.log has what it said." %
                               TITLE_ID)
            target = os.path.join(out, "EBOOT.elf")
            if os.path.normcase(os.path.abspath(elf)) != os.path.normcase(target):
                shutil.copyfile(elf, target)
            if download and not a.keep_work:
                shutil.rmtree(os.path.join(work, "rpcs3"), ignore_errors=True)
            print("    done in %s" % took(t0), flush=True)

            t0 = step("2/4 Finding what the console version patches")
            loader = os.path.join(work, "loader", "EBOOT")
            rehost = os.path.join(work, "rehost")
            os.makedirs(rehost, exist_ok=True)
            run(log, [helper("ppu_loader.py"), target, "-o", loader])
            run(log, [helper("rehost_scan.py"), target, loader, rehost])
            shutil.copyfile(os.path.join(rehost, "rehost.bin"), os.path.join(out, "rehost.bin"))
            print("    done in %s" % took(t0), flush=True)

            t0 = step("3/4 Copying the game's files")
            for rel, size in copy:
                p = os.path.join(dst_game, rel)
                os.makedirs(os.path.dirname(p), exist_ok=True)
                shutil.copyfile(os.path.join(game, rel), p)
                log.write("%s %d\n" % (rel, size))
            print("    %d files, %.0f MB%s, in %s" % (len(copy), sum(s for _, s in copy) / MB,
                  " (%d were there already)" % (len(files) - len(copy)) if len(copy) < len(files) else "", took(t0)),
                  flush=True)

            t0 = step("4/4 Converting the movies")
            if len(todo) < len(movies):
                print("    %d are converted already" % (len(movies) - len(todo)), flush=True)
            for i, rel in enumerate(todo):
                t1 = time.time()
                print("    %2d of %d  %s" % (i + 1, len(todo), rel[len("Movie") + 1:-4]), end="", flush=True)
                log.write("\n==== %s\n" % rel)
                log.flush()
                was, now = convert_movies.convert_movie(os.path.join(usrdir, rel),
                                                        os.path.join(dst_game, "USRDIR", rel), ffmpeg, log=log)
                print("  %d MB to %d MB, %s" % (was // MB, now // MB, took(t1)), flush=True)
            print("    done in %s" % took(t0), flush=True)
        except Stop:
            raise
        except Exception:
            log.write("\n" + traceback.format_exc())
            raise
    if not a.keep_work:
        shutil.rmtree(work, ignore_errors=True)

    print("\nDone: %s" % out)
    if not os.path.isfile(os.path.join(out, "f360.xex")):
        print("Put the f360.xex you built in that folder.")
    if languages == "all":
        print("\nYou can delete the languages you don't use from disc\\PS3_GAME\\USRDIR\\Movie: OsEn is English, OsFr French,\n"
              "OsIt Italian, OsSp Spanish. For Spanish alone, keep OsSp and delete the other three. Keep OPENING.pam and\n"
              "OPENING.mpg: the opening plays in every language.")
    what = "disc, EBOOT.elf, rehost.bin and f360.xex (not 360convert's own files) to a folder on" if \
        os.path.normcase(out) == os.path.normcase(here) else "the forever360 folder to"
    print("\nCopy %s the console's drive, for example Apps\\forever360, and start f360.xex." % what)
    return 0


def main():
    ap = argparse.ArgumentParser(description="Prepare your own Katamari Forever (PS3, BLUS30336) for forever360.")
    ap.add_argument("eboot", nargs="?", help="the game's EBOOT.BIN (dropped on 360convert.cmd)")
    ap.add_argument("--languages", choices=["en", "all"], help="the movies: English only, or all four languages")
    ap.add_argument("--elf", help="the decrypted EBOOT, when it isn't in the forever360 folder or beside EBOOT.BIN")
    ap.add_argument("--rpcs3", help="rpcs3.exe, to decrypt EBOOT.BIN with")
    ap.add_argument("--download", action="store_true", help="download RPCS3 for that without asking")
    ap.add_argument("--out", help="the forever360 folder")
    ap.add_argument("--keep-work", action="store_true", help="keep the intermediate files")
    ap.add_argument("--no-pause", action="store_true", help="no \"Press Enter to close\" at the end")
    a = ap.parse_args()
    try:
        return convert(a)
    except Stop as e:
        print("\n%s" % e)
    except Exception as e:
        print("\nFailed: %s\nThe details are in 360convert.log; running 360convert again goes on from here." % e)
    return 1


if __name__ == "__main__":
    code = main()
    if "--no-pause" not in sys.argv[1:]:   # double-clicked: the window stays until it is read
        try:
            input("\nPress Enter to close.")
        except EOFError:
            pass
    sys.exit(code)
