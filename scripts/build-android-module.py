#!/usr/bin/env python3
"""Generate an Android game module locally from a verified USA GC6E01 disc."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
from importlib.util import spec_from_file_location, module_from_spec

ROOT = Path(__file__).resolve().parent.parent
RUNTIME = ROOT / 'lib/ModernGekko/vendor/dolphin'

def run(*args, **kwargs):
    subprocess.run([str(a) for a in args], check=True, cwd=ROOT, **kwargs)

def cross_compile(generated, output, ndk, jobs, ipo=False):
    # A wrapper overrides the module template's desktop filename and SONAME.
    wrapper = output / 'source'
    wrapper.mkdir(parents=True, exist_ok=True)
    (wrapper / 'CMakeLists.txt').write_text(f'''cmake_minimum_required(VERSION 3.25)
project(android_game_module C)
add_subdirectory("{RUNTIME / 'module-template'}" module)
set_target_properties(gGC6E01_recomp PROPERTIES PREFIX "lib")
target_compile_options(gGC6E01_recomp PRIVATE -g0)
target_link_options(gGC6E01_recomp PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,--undefined-version")
''')
    build = output / 'build'
    # Bound concurrency using currently available memory as well as --jobs.
    available_kib = next(int(line.split()[1]) for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))
    limit_mb = 1536 if jobs >= 3 else 2048
    safe_jobs = max(1, (available_kib - 1024 * 1024) // (limit_mb * 1024))
    jobs = min(jobs, safe_jobs)
    compiler_env = os.environ.copy()
    compiler_env['COLOSSEUM_COMPILER_MEMORY_MB'] = str(limit_mb)
    print(f'Module compiler jobs: {jobs}; compiler/linker address-space cap: {limit_mb} MiB each; debug info off', flush=True)
    launcher = f'{sys.executable};{ROOT / "scripts/limited-compiler.py"}'
    run('cmake', '-Wno-deprecated', '-S', wrapper, '-B', build, '-G', 'Ninja',
        f'-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake',
        '-DANDROID_ABI=arm64-v8a', '-DANDROID_PLATFORM=android-28', '-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON',
        '-DGAME_ID=GC6E01', f'-DGENERATED_DIR={generated}',
        f'-DCMAKE_C_COMPILER_LAUNCHER={launcher}', f'-DCMAKE_C_LINKER_LAUNCHER={launcher}',
        '-DRECOMPCORE_MODULE_NO_FASTMEM=ON', '-DRECOMPCORE_MODULE_OPT_LEVEL=2',
        f'-DRECOMPCORE_MODULE_ENABLE_IPO={"ON" if ipo else "OFF"}')
    run('cmake', '--build', build, '--parallel', jobs, env=compiler_env)
    return build / 'module/libgGC6E01_recomp.so'

def generation_key(extractor, patched_dol, env):
    digest = hashlib.sha256(b'colosseum-android-c-v1\0--backend=c --cpu gekko --gamecube\0')
    digest.update(patched_dol.read_bytes())
    digest.update(extractor.read_bytes())
    options = {key: value for key, value in env.items() if key.startswith('DOLRECOMP_')}
    digest.update(json.dumps(options, sort_keys=True).encode())
    return digest.hexdigest()

def generate(iso, tools, output, jobs):
    spec = spec_from_file_location('standalone_setup', ROOT / 'scripts/setup-standalone.py')
    setup = module_from_spec(spec); spec.loader.exec_module(setup)
    extractor = setup.find_tool(tools, 'dolrecomp')
    extracted = ROOT / 'extracted/Pokemon-Colosseum-USA'
    verify = [sys.executable, ROOT / 'scripts/verify-disc.py', iso]
    run(*verify)
    if not extracted.exists(): run(extractor, 'extract', iso, extracted)
    run(*verify, extracted)
    source = extracted / 'sys/main.dol'
    if not source.is_file():
        candidates = list(extracted.rglob('main.dol'))
        if len(candidates) != 1: raise ValueError('Cannot uniquely locate extracted main.dol')
        source = candidates[0]
    dol = bytearray(source.read_bytes())
    def be32(offset): return struct.unpack_from('>I', dol, offset)[0]
    with (ROOT / 'patches/GC6E01-native-widescreen.csv').open() as stream:
        for patch in csv.DictReader(stream):
            address = int(patch['address'], 16)
            for i in range(18):
                start, size, offset = be32(0x48+i*4), be32(0x90+i*4), be32(i*4)
                if offset and start <= address and address+4 <= start+size:
                    at = offset+address-start
                    if be32(at) != int(patch['expected'], 16): raise ValueError(f'Unexpected DOL word at {address:08X}')
                    struct.pack_into('>I', dol, at, int(patch['replacement'], 16))
                    break
            else: raise ValueError(f'Patch {address:08X} outside DOL sections')
    output.mkdir(parents=True, exist_ok=True)
    patched = output / 'patched-main.dol'; patched.write_bytes(dol)
    env = os.environ.copy()
    with (ROOT / 'patches/GC6E01-native-substitutions.csv').open() as stream:
        env['DOLRECOMP_NATIVE_SUBST'] = ','.join(row['guest']+':'+row['symbol'] for row in csv.DictReader(stream))
    # Keep the expensive game-code compile incremental while invalidating codegen
    # whenever the patched DOL, recompiler binary, or emitter settings change.
    generated_parent = output / 'dolrecomp-output'
    generated = generated_parent / 'generated'
    stamp = generated_parent / '.android-codegen-key'
    key = generation_key(extractor, patched, env)
    required = ['generated.h', 'generated_smc.txt', 'main.dol']
    if (stamp.is_file() and stamp.read_text().strip() == key
            and all((generated / name).is_file() for name in required)
            and any((generated / 'chunks').glob('*.c'))):
        print('Reusing verified generated game code', flush=True)
        return generated
    if generated_parent.exists(): shutil.rmtree(generated_parent)
    run(extractor, f'-j{jobs}', '--backend=c', '--cpu', 'gekko', '--gamecube', patched, generated_parent, env=env)
    generated = generated_parent / 'generated'
    shutil.copy2(patched, generated / 'main.dol')
    if not (generated / 'generated_smc.txt').exists(): (generated / 'generated_smc.txt').write_text('')
    stamp.write_text(key + '\n')
    return generated

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('iso', type=Path)
    parser.add_argument('--tools', type=Path, default=ROOT/'build/host-tools')
    parser.add_argument('--ndk', type=Path, default=Path(os.environ.get('ANDROID_NDK_HOME','/opt/android-sdk/ndk/27.2.12479018')))
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--ipo', action='store_true')
    args = parser.parse_args()
    if args.jobs < 1: parser.error('--jobs must be positive')
    output = ROOT / 'build/android-module'
    generated = generate(args.iso.resolve(), args.tools.resolve(), output, args.jobs)
    hook_aware = output / 'hook-aware/generated'
    if hook_aware.exists():
        shutil.rmtree(hook_aware)
    run(sys.executable, ROOT / 'scripts/make-hook-aware-module.py',
        '--src', generated, '--dst', hook_aware,
        '--functions', ROOT / 'patches/GC6E01-functions.csv',
        '--mods', ROOT / 'mods',
        '--idle-continuation', '800FEB9C',
        '--idle-loop', '800D31E0:800D321C')
    run(sys.executable, ROOT/"scripts/patch-android-entrypoints.py", hook_aware)
    module = cross_compile(hook_aware, output, args.ndk.resolve(), args.jobs, args.ipo)
    destination = ROOT / 'android/app/src/main/jniLibs/arm64-v8a/libgGC6E01_recomp.so'
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(module, destination.with_suffix('.so.tmp'))
    destination.with_suffix('.so.tmp').replace(destination)
    print(f'Personal game module: {destination}')

if __name__ == '__main__': main()
