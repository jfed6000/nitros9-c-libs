#!/usr/bin/env python3
"""Build canonical C contract tests, install on a private disk, run in MAME."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
TESTS = ('oscontracttest', 'forktest', 'pipetest', 'filetest')


def run(args, log, **kw):
    with log.open('wb') as output:
        result = subprocess.run([str(x) for x in args], stdout=output, stderr=subprocess.STDOUT, **kw)
    if result.returncode:
        raise RuntimeError(str(args)+'\n'+log.read_text(errors='replace')[-5000:])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler', choices=('c3','llvm'), required=True)
    p.add_argument('--c3', type=Path)
    p.add_argument('--llvm-bin', type=Path)
    p.add_argument('--sysroot', type=Path)
    p.add_argument('--disk', type=Path, required=True)
    p.add_argument('--rompath', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    a.out = a.out.resolve(); a.out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, LC_ALL='C')
    if a.compiler == 'c3':
        if not a.c3: p.error('--c3 required')
        c3 = a.c3.resolve(); library = a.out/'library'
        run([sys.executable, ROOT/'c3/build.py', '--c3', c3, '--out', library], a.out/'library.log', env=env)
        sys.path.insert(0, str(ROOT/'c3'))
        from runtime import stage
        from native_sources import c_view
        runtime = stage(c3, library/'libc3.a', a.out/'runtime')
        env.update(C3BASE=str(c3), C3LW_HOME=str(runtime))
        env['PATH'] = os.pathsep.join(str(c3/'build/unix'/x) for x in ('exec','prep','comp','optx'))+os.pathsep+str(runtime)+os.pathsep+env['PATH']
    else:
        if not a.llvm_bin or not a.sysroot: p.error('--llvm-bin and --sysroot required')
        clang = a.llvm_bin.resolve()/'clang'
        run(['make','-C',ROOT/'llvm','LLVM_BIN='+str(a.llvm_bin.resolve()),
             'OS9_SYSROOT='+str(a.sysroot.resolve())], a.out/'library.log', env=env)
    report = {'compiler':a.compiler, 'programs':[]}
    for test in TESTS:
        work = a.out/test; work.mkdir(exist_ok=True)
        source = ROOT/'unittest'/(test+'.c')
        if a.compiler == 'c3':
            (work/'test.c').write_text(c_view(source.read_text()))
            command = ['c3','-y','-q','-v='+str(library/'include'),'test.c','-f='+test]
        else:
            command = [clang,'--target=mc6809-unknown-os9','--sysroot='+str(a.sysroot.resolve()),
                       '-Os','-I'+str(ROOT/'llvm/include'),'-include',ROOT/'llvm/include/cmoc_os9_legacy.h',
                       source,ROOT/'llvm/out/Os/libcmoc_os9_compat.a','-o',test]
        run(command,work/'compile.log',cwd=work,env=env)
        report['programs'].append({'name':test,'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
                                   'module_bytes':(work/test).stat().st_size})
    disk = a.out/'contracts.dsk'; shutil.copy2(a.disk.resolve(), disk)
    for test in TESTS:
        run(['os9','copy','-r',a.out/test/test,str(disk)+',CMDS/'+test],a.out/(test+'-install.log'),env=env)
        run(['os9','attr','-q','-e','-pe',str(disk)+',CMDS/'+test],a.out/(test+'-attr.log'),env=env)
    env.update(DISK_SRC=str(disk),ROMPATH=str(a.rompath.resolve()),TESTS=' '.join(TESTS),
               RESULTS=str(a.out/'results'),KNOWN_FAILURES='',JOBS='4')
    result = subprocess.run(['bash',str(ROOT/'recipes/coco3/citest.sh')],cwd=ROOT,env=env)
    for program in report['programs']:
        status = a.out/'results'/(program['name']+'.status')
        program['status'] = status.read_text().strip() if status.exists() else 'MISSING'
    (a.out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    if result.returncode or any(p['status']!='PASS' for p in report['programs']): raise SystemExit(1)


if __name__ == '__main__': main()
