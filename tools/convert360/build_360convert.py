"""build_360convert: the 360convert folder players run, the official signed Python beside the converter's sources.

    work/convert360/release/360convert/
      360convert.cmd    what players run: double-click it (a dialog asks for the game's EBOOT.BIN), or drop EBOOT.BIN on
                        it; the forever360 folder with their f360.xex goes beside it
      README.txt        how to use it
      python/           the Python that runs this script, laid out as python.org's embeddable package: python.exe, its
                        DLLs, the standard library compiled into python3XY.zip, python3XY._pth (its paths; no installed
                        Python, PYTHONPATH or user folder is looked at), no Tcl/Tk
      app/              360convert.py, convert_movies.py, pam_audio.py, rehost_scan.py and ps3recomp's ppu_loader.py and
                        elf_parser.py, with ps3recomp's licence
      ffmpeg/           ffmpeg.exe (it re-encodes the movies), its licence notice and where its source is
    work/convert360/release/360convert.zip   that folder, zipped

No program of ours is in the folder: antivirus engines flag new unsigned programs, PyInstaller's above all. python.exe
and its DLLs carry the Python Software Foundation's signature, the C runtime Microsoft's, and ffmpeg.exe is the ffmpeg
build it was given, unchanged (clover360, isaac360 and journey360 do the same).

    py -3.13 tools\\convert360\\build_360convert.py [--ffmpeg C:\\ffmpeg\\ffmpeg.exe]
"""
import argparse
import os
import py_compile
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
ROOT = os.path.dirname(TOOLS)
OUT = os.path.join(ROOT, 'work', 'convert360', 'release', '360convert')
TAG = 'python%d%d' % sys.version_info[:2]

PS3RECOMP = os.path.join(ROOT, 'deps', 'ps3recomp')
APP = [os.path.join(HERE, '360convert.py')] + \
      [os.path.join(TOOLS, m + '.py') for m in ('convert_movies', 'pam_audio', 'rehost_scan')] + \
      [os.path.join(PS3RECOMP, 'tools', m + '.py') for m in ('ppu_loader', 'elf_parser')]

# Python's own files: the program, its DLLs, and every extension module of the embeddable package
CORE = ['python.exe', TAG + '.dll', 'python3.dll', 'vcruntime140.dll', 'vcruntime140_1.dll', 'LICENSE.txt']
NOT_EMBEDDED = {'_tkinter.pyd', 'tcl86t.dll', 'tk86t.dll', 'zlib1.dll'}   # Tcl/Tk: the file dialog is the Windows one
# standard library folders no converter run uses (the embeddable package leaves out the same, and the tests)
SKIP_DIRS = {'site-packages', 'test', 'tests', 'idle_test', 'idlelib', 'tkinter', 'turtledemo', 'ensurepip', 'venv',
             '__pycache__', 'pydoc_data', '__phello__'}


def stdlib_zip(lib, dst):
    """The standard library's modules compiled (sourceless .pyc, as in the embeddable package) into dst."""
    count = 0
    tmp = tempfile.mkdtemp()
    try:
        with zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as z:
            for dirpath, dirnames, filenames in os.walk(lib):
                dirnames[:] = sorted(d for d in dirnames if d not in SKIP_DIRS)
                for name in sorted(filenames):
                    if not name.endswith('.py'):
                        continue
                    src = os.path.join(dirpath, name)
                    rel = os.path.relpath(src, lib).replace(os.sep, '/')
                    pyc = os.path.join(tmp, 'm.pyc')
                    try:
                        py_compile.compile(src, cfile=pyc, dfile=rel, doraise=True,
                                           invalidation_mode=py_compile.PycInvalidationMode.UNCHECKED_HASH)
                    except py_compile.PyCompileError:
                        continue                    # a file meant not to compile (none outside the tests)
                    z.write(pyc, rel[:-3] + '.pyc')
                    count += 1
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return count


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--ffmpeg', default=shutil.which('ffmpeg'), help='ffmpeg.exe (from the PATH unless given)')
    a = ap.parse_args()
    base = sys.base_prefix
    if os.name != 'nt' or sys.maxsize <= 2 ** 32:
        raise SystemExit('build_360convert: a 64-bit Windows Python from python.org runs this')
    if not a.ffmpeg or not os.path.isfile(a.ffmpeg):
        raise SystemExit('build_360convert: no ffmpeg.exe (put it on the PATH or pass --ffmpeg)')
    release = os.path.dirname(OUT)
    if os.path.isdir(release):
        shutil.rmtree(release)
    py = os.path.join(OUT, 'python')
    app = os.path.join(OUT, 'app')
    ff = os.path.join(OUT, 'ffmpeg')
    for d in (py, app, ff):
        os.makedirs(d)
    for name in CORE:
        shutil.copy2(os.path.join(base, name), py)
    for name in sorted(os.listdir(os.path.join(base, 'DLLs'))):
        if (name.endswith('.pyd') or name.endswith('.dll')) and name not in NOT_EMBEDDED:
            shutil.copy2(os.path.join(base, 'DLLs', name), py)
    modules = stdlib_zip(os.path.join(base, 'Lib'), os.path.join(py, TAG + '.zip'))
    with open(os.path.join(py, TAG + '._pth'), 'w', newline='\r\n') as f:
        f.write('%s.zip\n.\n..\\app\n' % TAG)
    for src in APP:
        shutil.copy2(src, app)

    shutil.copy2(os.path.join(PS3RECOMP, 'LICENSE'), os.path.join(app, 'ps3recomp-LICENSE.txt'))

    shutil.copy2(a.ffmpeg, os.path.join(ff, 'ffmpeg.exe'))
    version = subprocess.run([a.ffmpeg, '-hide_banner', '-version'], capture_output=True, text=True).stdout
    notice = subprocess.run([a.ffmpeg, '-hide_banner', '-L'], capture_output=True, text=True).stdout
    with open(os.path.join(ff, 'README.txt'), 'w', newline='\r\n', encoding='utf-8') as f:
        f.write('ffmpeg.exe is FFmpeg (https://ffmpeg.org), distributed here unchanged under its own licence, below.\n'
                'Its source: https://ffmpeg.org/download.html; this build\'s configuration is in the version text below\n'
                '(Windows builds of this kind: https://www.gyan.dev/ffmpeg/builds/). 360convert runs it to re-encode the\n'
                'movies.\n\n' + version + '\n' + notice)

    with open(os.path.join(OUT, '360convert.cmd'), 'w', newline='\r\n') as f:
        f.write('@echo off\n'
                'rem 360convert: prepares your own Katamari Forever (PS3, BLUS30336) for the forever360 Xbox 360 port. It\n'
                'rem runs app\\360convert.py on the official Python in python\\ (signed by the Python Software Foundation)\n'
                'rem and fills the forever360 folder beside this file. Double-click it, or drop EBOOT.BIN on it.\n'
                'cd /d "%~dp0"\n'
                '"%~dp0python\\python.exe" "%~dp0app\\360convert.py" %*\n')
    shutil.copy2(os.path.join(HERE, 'README.txt'), OUT)

    # the folder's Python looks only inside the folder and finds everything the converter imports; ffmpeg runs, and has
    # what the movies need
    probe = ('import sys, os;'
             'assert all(p.lower().startswith(sys.argv[1].lower()) for p in sys.path), sys.path;'
             'import argparse, bisect, ctypes, glob, hashlib, json, shutil, struct, subprocess, pathlib, traceback;'
             'import convert_movies, pam_audio, elf_parser, ppu_loader;'
             'assert all(m.__file__.lower().startswith(sys.argv[1].lower()) for m in (convert_movies, ppu_loader, json));'
             'print("probe ok", sys.version.split()[0])')
    env = dict(os.environ, PYTHONPATH='', PYTHONHOME='')
    r = subprocess.run([os.path.join(py, 'python.exe'), '-c', probe, OUT], cwd=OUT, env=env,
                       capture_output=True, text=True)
    if r.returncode:
        raise SystemExit('build_360convert: the folder\'s Python failed its probe:\n%s%s' % (r.stdout, r.stderr))
    fexe = os.path.join(ff, 'ffmpeg.exe')
    has = ''.join(subprocess.run([fexe, '-hide_banner', w], capture_output=True, text=True).stdout
                  for w in ('-encoders', '-decoders'))
    lacks = [c for c in (' mpeg1video ', ' mp2 ', ' mpeg2video ', ' atrac3plus ') if c not in has]
    if lacks:
        raise SystemExit('build_360convert: the folder\'s ffmpeg.exe does not run or lacks%s' % ''.join(lacks))
    for d, dirnames, _ in os.walk(OUT):             # the probe's own leftovers
        if '__pycache__' in dirnames:
            shutil.rmtree(os.path.join(d, '__pycache__'))
    size = sum(os.path.getsize(os.path.join(d, n)) for d, _, ns in os.walk(OUT) for n in ns)
    print('%s (%d standard library modules, %.1f MB in all)' % (r.stdout.strip(), modules, size / 1048576.0))

    zpath = os.path.join(release, '360convert.zip')
    with zipfile.ZipFile(zpath, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for d, dirnames, names in os.walk(OUT):
            dirnames.sort()
            for n in sorted(names):
                full = os.path.join(d, n)
                z.write(full, os.path.relpath(full, release))
    print('built %s (ship that folder whole; players run 360convert.cmd)' % OUT)
    print('zipped %s (%.1f MB)' % (zpath, os.path.getsize(zpath) / 1048576.0))


if __name__ == '__main__':
    main()
