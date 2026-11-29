#!/usr/bin/env python3
"""Rebuild OS-call/runtime layers in a private LLVM release bundle.

The compiler and libc remain the pinned release. OS-9 startup/POSIX adapters
come from pinned upstream sources; native calls come from this checkout.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def run(args, **kw):
    return subprocess.check_output([str(x) for x in args], **kw).decode().strip()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--toolchain', type=Path, required=True, help='private, writable release bundle')
    p.add_argument('--llvm-source', type=Path, required=True)
    p.add_argument('--picolibc-source', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    a.out = a.out.resolve(); a.out.mkdir(parents=True, exist_ok=True)
    toolchain = a.toolchain.resolve()
    clang, ar = toolchain/'bin/clang', toolchain/'bin/llvm-ar'
    resource = Path(run([clang, '--target=mc6809-unknown-os9', '-print-resource-dir']))
    runtime = resource/'lib/mc6809-unknown-os9'
    sysroot = toolchain/'lib/clang-runtimes/mc6809-unknown-os9'
    upstream = a.llvm_source.resolve()/'compiler-rt/lib/builtins/mc6809-os9'
    flags = [clang, '--target=mc6809-unknown-os9', '-Os', '-nostdinc', '-nostdlib',
             '-I'+str(ROOT/'os9/include'), '-I'+str(ROOT/'include'), '-I'+str(upstream/'include')]
    objects = []
    for name in ('crt0.S', 'crt1.c', 'syscalls.c'):
        obj = a.out/(Path(name).stem+'.o')
        run(flags+['-c', upstream/name, '-o', obj])
        objects.append(obj)
    command = [sys.executable, ROOT/'os9/build.py', '--clang', clang, '--ar', ar,
               '--out', a.out/'native', '--archive', runtime/'libclang_rt.os9.a']
    for obj in objects: command += ['--extra-object', obj]
    run(command)
    shutil.copy2(upstream/'mc6809-os9.lds', runtime/'mc6809-os9.lds')
    for source in (ROOT/'os9/include/os9.h', ROOT/'include/os9raw.h'):
        shutil.copy2(source, resource/'include'/source.name)
    # Replace the release's OS-9 adapters, preserving its fallback members.
    archive = a.out/'libos9.a'
    shutil.copy2(sysroot/'lib/libos9.a', archive)
    members = set(run([ar, 't', archive]).splitlines())
    sources = sorted((a.picolibc_source.resolve()/'libos/os9').glob('*.c'))
    if not sources: raise RuntimeError('no picolibc OS-9 adapter sources')
    for source in sources:
        obj = a.out/(source.name+'.o')
        if obj.name not in members:
            raise RuntimeError('release archive does not contain adapter '+obj.name)
        run([clang, '--target=mc6809-unknown-os9', '--sysroot='+str(sysroot), '-Os',
             '-c', source, '-o', obj])
        run([ar, 'r', archive, obj])
    run([ar, 's', archive])
    shutil.copy2(archive, sysroot/'lib/libos9.a')
    report = {'clang':run([clang, '--version']), 'sysroot':str(sysroot),
              'native_sources':json.loads((a.out/'native/sources.json').read_text()),
              'adapter_sources':{str(s.relative_to(a.picolibc_source.resolve())):
                 hashlib.sha256(s.read_bytes()).hexdigest() for s in sources}}
    (a.out/'runtime.json').write_text(json.dumps(report, indent=2)+'\n')
    print('Rebuilt canonical OS calls and',len(sources),'POSIX adapters')


if __name__ == '__main__': main()
