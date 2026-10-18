#!/usr/bin/env python3
"""Builds the native renderer's shader cache from the player's own game files.

The game's shaders (462 vertex + 764 pixel programs) sit inside the Yuke's
archives of the game. This script pulls every shader container out of them
(tools/pac/extract_shaders.py) and feeds them to the Pacific Rim fork of
XenosRecomp, which translates them to SPIR-V and writes one C++ file holding
the compressed cache that the game compiles in.

  build_shader_cache.py --game <game folder> --xenosrecomp <XenosRecomp executable>
                        --out generated/shader_cache.cpp [--cpus N]

XenosRecomp runs one shader compiler per CPU core at the same time; on a
machine with less than about 16 GB of memory (or WSL's default 8 GB) pass
--cpus 3 on Linux to keep it to three cores. The build (CMakeLists.txt) runs
this when generated/shader_cache.cpp is missing; see docs/building.md.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'pac'))
import extract_shaders  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--game', required=True, help='extracted game folder (holds pac/)')
    ap.add_argument('--xenosrecomp', required=True, help='XenosRecomp executable (the Pacific Rim fork)')
    ap.add_argument('--out', required=True, help='shader_cache.cpp to write')
    ap.add_argument('--prelude', default='',
                    help='shader_common.h of the XenosRecomp checkout (found next to the executable by default)')
    ap.add_argument('--keep', default='', help='keep the extracted containers in this folder')
    ap.add_argument('--cpus', type=int, default=0, help='Linux: run XenosRecomp on this many cores only (taskset)')
    args = ap.parse_args()
    if not args.prelude:
        # <checkout>/build/XenosRecomp/XenosRecomp[.exe] -> <checkout>/XenosRecomp/shader_common.h
        d = os.path.dirname(os.path.abspath(args.xenosrecomp))
        for _ in range(4):
            candidate = os.path.join(d, 'XenosRecomp', 'shader_common.h')
            if os.path.isfile(candidate):
                args.prelude = candidate
                break
            d = os.path.dirname(d)
        else:
            args.prelude = os.path.join(HERE, '..', '..', 'thirdparty', 'XenosRecomp', 'XenosRecomp', 'shader_common.h')

    for path, what in ((os.path.join(args.game, 'pac'), 'game folder'),
                       (args.xenosrecomp, 'XenosRecomp executable'),
                       (args.prelude, 'shader prelude')):
        if not os.path.exists(path):
            print('build_shader_cache: %s not found: %s' % (what, path), file=sys.stderr)
            return 1

    work = args.keep or tempfile.mkdtemp(prefix='pr_shaders_')
    containers = os.path.join(work, 'containers')
    if os.path.isdir(containers):
        shutil.rmtree(containers)
    count = extract_shaders.extract([args.game], containers)
    if count == 0:
        print('build_shader_cache: no shader containers found under %s' % args.game, file=sys.stderr)
        return 1

    out_dir = os.path.dirname(os.path.abspath(args.out))
    os.makedirs(out_dir, exist_ok=True)
    tmp_out = args.out + '.tmp'
    cmd = [args.xenosrecomp, containers, tmp_out, args.prelude]
    if args.cpus > 0 and sys.platform.startswith('linux') and shutil.which('taskset'):
        cmd = ['taskset', '-c', '0-%d' % (args.cpus - 1)] + cmd
    print('build_shader_cache: translating %d containers...' % count, flush=True)
    result = subprocess.run(cmd)
    if result.returncode != 0 or not os.path.isfile(tmp_out):
        print('build_shader_cache: XenosRecomp failed (%s)' % result.returncode, file=sys.stderr)
        return 1
    os.replace(tmp_out, args.out)
    if not args.keep:
        shutil.rmtree(work, ignore_errors=True)
    print('build_shader_cache: wrote %s' % args.out)
    return 0


if __name__ == '__main__':
    sys.exit(main())
