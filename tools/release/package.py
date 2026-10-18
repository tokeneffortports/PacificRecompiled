#!/usr/bin/env python3
"""Assembles the Windows release package (no game data inside):

  release/PacificRecompiled-windows-x64/  + .zip   from out/build/native

  package.py [--build out/build/native] [--launcher tools/launcher/build]
             [--out release] [--version <from src/pr_version.h>] [--vcredist <CRT dir>]

The package: the game, its runtime library, the Visual C++ runtime, the
launcher (setup + options + play), the player readme and the licences.
The Linux package is staged by tools/build_linux.sh.
"""
import argparse
import glob
import os
import re
import shutil
import sys
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))


def version():
    m = re.search(r'kVersion = "([^"]+)"', open(os.path.join(ROOT, 'src', 'pr_version.h')).read())
    return m.group(1) if m else ''


def vcredist_dir(given):
    """The x64 Microsoft.VC14x.CRT folder of a Visual Studio / Build Tools install."""
    if given:
        return given
    candidates = []
    for root in (os.environ.get('ProgramFiles', r'C:\Program Files'),
                 os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)')):
        candidates += glob.glob(os.path.join(root, 'Microsoft Visual Studio', '*', '*', 'VC', 'Redist', 'MSVC', '*', 'x64', 'Microsoft.VC*.CRT'))
    candidates = [c for c in candidates if os.path.isfile(os.path.join(c, 'msvcp140.dll'))]
    return sorted(candidates)[-1] if candidates else ''


def windows(build, launcher, out, ver, vcredist):
    dest = os.path.join(out, 'PacificRecompiled-windows-x64')
    if os.path.isdir(dest):
        shutil.rmtree(dest)
    os.makedirs(dest)
    shutil.copy(os.path.join(ROOT, 'packaging', 'README.txt'), os.path.join(dest, 'README.txt'))
    shutil.copy(os.path.join(ROOT, 'LICENSE'), os.path.join(dest, 'LICENSE'))
    shutil.copytree(os.path.join(ROOT, 'packaging', 'licenses'), os.path.join(dest, 'licenses'))
    for src in (os.path.join(build, 'pacificrim.exe'), os.path.join(build, 'rexruntime.dll'),
                os.path.join(launcher, 'PacificRecompiled.exe')):
        if not os.path.isfile(src):
            print('missing %s' % src, file=sys.stderr)
            return None
        shutil.copy(src, dest)
    crt = vcredist_dir(vcredist)
    for name in ('msvcp140.dll', 'msvcp140_atomic_wait.dll', 'vcruntime140.dll', 'vcruntime140_1.dll'):
        src = os.path.join(crt, name) if crt else ''
        if not os.path.isfile(src):
            print('missing Visual C++ runtime file %s (pass --vcredist <Microsoft.VC14x.CRT folder>)' % name, file=sys.stderr)
            return None
        shutil.copy(src, dest)
    archive = dest + ('-%s' % ver if ver else '') + '.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
        for dirpath, _, files in os.walk(dest):
            for f in sorted(files):
                p = os.path.join(dirpath, f)
                # UTC timestamps: the package says nothing about the machine's time zone.
                info = zipfile.ZipInfo(os.path.join('PacificRecompiled', os.path.relpath(p, dest)).replace(os.sep, '/'),
                                       date_time=time.gmtime(os.path.getmtime(p))[:6])
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o644 << 16
                with open(p, 'rb') as src:
                    z.writestr(info, src.read())
    print('wrote %s' % archive)
    return archive


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--build', default=os.path.join(ROOT, 'out', 'build', 'native'))
    ap.add_argument('--launcher', default=os.path.join(ROOT, 'tools', 'launcher', 'build'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'release'))
    ap.add_argument('--version', default=version())
    ap.add_argument('--vcredist', default='')
    args = ap.parse_args()
    return 0 if windows(args.build, args.launcher, args.out, args.version, args.vcredist) else 1


if __name__ == '__main__':
    sys.exit(main())
