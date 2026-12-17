#!/usr/bin/env python3
"""Cross-compile a synthetic module through the real NDK module pipeline."""
from importlib.util import spec_from_file_location, module_from_spec
from pathlib import Path
import os
import struct
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parent.parent
spec=spec_from_file_location('android_module',ROOT/'scripts/build-android-module.py')
builder=module_from_spec(spec);spec.loader.exec_module(builder)
ndk=Path(os.environ.get('ANDROID_NDK_HOME','/opt/android-sdk/ndk/27.2.12479018'))
(ROOT/'build').mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=ROOT/'build',prefix='android-module-smoke-') as temporary:
    output=Path(temporary); generated=output/'generated';(generated/'chunks').mkdir(parents=True)
    (generated/'generated.h').write_text('''#pragma once
#include "core/cpu.h"
#define DOLRECOMP_ENTRY_POINT 0x80003100u
void func_80003100(CPUState* ctx);
static inline int dolrecomp_call(CPUState* ctx, u32 address) {
  if (address >= 0x80003100u && address < 0x80003104u) {func_80003100(ctx);return 1;}
  return 0;
}
''')
    (generated/'generated_smc.txt').write_text('')
    (generated/'chunks/chunk_000.c').write_text('#include "generated.h"\nvoid func_80003100(CPUState* ctx) { ctx->pc = ctx->lr; }\n')
    dol=bytearray(0x104)
    for offset,value in [(0,0x100),(0x48,0x80003100),(0x90,4),(0xe0,0x80003100),(0x100,0x4e800020)]:struct.pack_into('>I',dol,offset,value)
    (generated/'main.dol').write_bytes(dol)
    binary=builder.cross_compile(generated,output,ndk,2)
    tools=ndk/'toolchains/llvm/prebuilt/linux-x86_64/bin'
    elf=subprocess.check_output([str(tools/'llvm-readelf'),'-h','-d',str(binary)],text=True)
    assert 'AArch64' in elf and '[libgGC6E01_recomp.so]' in elf
    symbols=subprocess.check_output([str(tools/'llvm-nm'),'-D','--defined-only',str(binary)],text=True)
    assert 'staticrecomp_get_module' in symbols
    print('Synthetic Android game module passed: AArch64, SONAME, ABI export. Nothing installed into the APK.')
