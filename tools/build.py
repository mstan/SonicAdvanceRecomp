#!/usr/bin/env python3
"""Build one pinned standalone title from private ROM/BIOS inputs. Never publishes."""
from pathlib import Path
import argparse, hashlib, json, os, shutil, subprocess, sys, time

ROOT = Path(__file__).resolve().parents[1]
META = json.loads((ROOT/'release.json').read_text())

def run(*args):
    print('+', *map(str,args), flush=True)
    subprocess.run(list(map(str,args)), cwd=ROOT, check=True)

def verify(path, expected):
    if hashlib.sha1(path.read_bytes()).hexdigest() != expected:
        raise SystemExit(f'Input SHA-1 mismatch: {path}')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--rom',type=Path,required=True)
    p.add_argument('--bios',type=Path,required=True)
    p.add_argument('--engine',type=Path,default=ROOT/'gbarecomp')
    p.add_argument('--ui',type=Path,default=ROOT/'recomp-ui')
    p.add_argument('--producer',type=Path,help='Reuse a recompiler built from the pinned engine')
    p.add_argument('--build-dir',type=Path)
    p.add_argument('--usa',action='store_true',help='SA1 USA instead of default Europe')
    p.add_argument('--skip-regen',action='store_true')
    p.add_argument('--package',action='store_true')
    p.add_argument('--jobs',type=int,choices=range(1,5),default=4)
    a=p.parse_args()
    if a.usa and META['title']!=1: p.error('--usa is only supported by Sonic Advance 1')
    if os.name=='nt':
        prefix=Path('C:/msys64/mingw64/bin')
        os.environ['PATH']=str(prefix)+os.pathsep+os.environ['PATH']
        cmake=prefix/'cmake.exe'
        import ctypes
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(),0x4000)
    else:
        cmake='cmake'
        os.nice(10)
    engine=a.engine.resolve(); ui=a.ui.resolve()
    for path in (engine/'CMakeLists.txt',ui/'recomp_ui.cmake'):
        if not path.is_file(): raise SystemExit(f'Missing submodule: {path}; initialize submodules first')
    # Alternate worktrees must match the exact committed submodule pins too.
    for module,path in [('gbarecomp',engine),('recomp-ui',ui)]:
        expected=subprocess.check_output(['git','ls-tree','HEAD',module],cwd=ROOT,text=True).split()[2]
        actual=subprocess.check_output(['git','rev-parse','HEAD'],cwd=path,text=True).strip()
        if expected!=actual: raise SystemExit(f'{module} must use pinned commit {expected}, got {actual}')
    rom=a.rom.resolve(); bios=a.bios.resolve()
    verify(rom,'d842afa7dd1e84de08addb94a51506f1bcafd551' if a.usa else META['rom_sha1'])
    verify(bios,'300c20df6731a33952ded8c436f7f186d25d3492')
    variant='usa' if a.usa or META['title']>1 else 'europe'
    build=(a.build_dir or ROOT/f'build-{"windows" if os.name=="nt" else "linux"}-{variant}').resolve()
    build.mkdir(parents=True,exist_ok=True)
    generated=ROOT/'generated'/variant if META['title']==1 else ROOT/'generated'
    config='game-usa.toml' if a.usa else 'game.toml'
    # One shared lock also coordinates Windows and WSL builds on the owner's host.
    lock=Path('F:/Projects/gbarecomp/_mmz_build.lock' if os.name=='nt' else '/mnt/f/Projects/gbarecomp/_mmz_build.lock')
    if not lock.parent.exists(): lock=ROOT/'.build.lock'
    while True:
        try: lock.mkdir(); break
        except FileExistsError: print('Waiting for build lock',lock,flush=True); time.sleep(5)
    try:
        compiler=[]
        if os.name=='nt':
            compiler=['-DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/cc.exe',
                      '-DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/c++.exe',
                      '-DSDL2_INCLUDE_DIR=C:/msys64/mingw64/include/SDL2',
                      '-DSDL2_LIBRARY=C:/msys64/mingw64/lib/libSDL2.dll.a']
        producer=a.producer.resolve() if a.producer else build/'tools'/('gba_recompile.exe' if os.name=='nt' else 'gba_recompile')
        if not a.producer:
            run(cmake,'-S',engine,'-B',build/'tools','-G','Ninja','-DCMAKE_BUILD_TYPE=Release',
                '-DGBARECOMP_BUILD_ORACLE=OFF',*compiler)
            run(cmake,'--build',build/'tools','--target','gba_recompile','--parallel',a.jobs)
        if not a.skip_regen or not (generated/'dispatch_table.cpp').is_file():
            cmd=[producer,'--rom',rom,'--config',ROOT/config]
            if META['title']==1 and not a.usa:
                cmd+=['--config',ROOT/'symbols/ASOP_symbols.toml','--symbols',ROOT/'symbols/imported_symbols.tsv',
                      '--data-symbols',ROOT/'symbols/imported_data_symbols.tsv']
            run(*cmd,'--out',generated,'--max-functions','65536')
        run(producer,'--bios',bios,'--config',engine/'bios/gba_bios.toml',
            '--out',build/'generated-bios','--max-functions','4096')
        flags=[f'-DGBARECOMP_ROOT={engine.as_posix()}',f'-DRECOMP_UI_ROOT={ui.as_posix()}',
               f'-DGBARECOMP_RUNTIME_UI_ROOT={ui.as_posix()}',f'-DGBA_GAME_GENERATED_ROOT={generated.as_posix()}',
               f'-DGBARECOMP_GENERATED_BIOS_DIR={(build/"generated-bios").as_posix()}',
               '-DGBARECOMP_BUILD_ORACLE=OFF','-DRECOMP_UI_ENABLE_MODS=ON']
        if META['title']==1: flags+=[f'-DSA1_USA_ROM={"ON" if a.usa else "OFF"}']
        run(cmake,'-S',ROOT,'-B',build,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release',*flags,*compiler)
        run(cmake,'--build',build,'--target',META['target'],'--parallel',a.jobs)
        shutil.copy2(ROOT/config,build/config)
    finally: lock.rmdir()
    if a.package:
        run(sys.executable,ROOT/'tools/package.py','--build-dir',build,'--variant',variant)

if __name__=='__main__': main()
