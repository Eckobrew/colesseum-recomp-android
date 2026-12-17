#!/usr/bin/env python3
"""Check APK signatures, AArch64 ELF dependencies and required JNI exports."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

ROOT=Path(__file__).resolve().parent.parent
SYSTEM={'libc.so','libm.so','libdl.so','liblog.so','libandroid.so','libvulkan.so','libGLESv2.so','libGLESv1_CM.so','libEGL.so','libOpenSLES.so','libaaudio.so','libz.so','libjnigraphics.so','libmediandk.so','libnativewindow.so','libatomic.so'}

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('apk',type=Path);args=parser.parse_args()
    sdk=Path(os.environ.get('ANDROID_HOME','/opt/android-sdk'))
    ndk=Path(os.environ.get('ANDROID_NDK_HOME',sdk/'ndk/27.2.12479018'))
    tools=ndk/'toolchains/llvm/prebuilt/linux-x86_64/bin'
    subprocess.run([str(sdk/'build-tools/35.0.0/apksigner'),'verify',str(args.apk)],check=True)
    (ROOT/'build').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/'build',prefix='apk-verify-') as temp, zipfile.ZipFile(args.apk) as apk:
        libs=[name for name in apk.namelist() if name.startswith('lib/') and name.endswith('.so')]
        assert libs and all(name.startswith('lib/arm64-v8a/') for name in libs), libs
        names={Path(name).name for name in libs}
        assert {'libmain.so','libc++_shared.so'} <= names, names
        for name in libs:
            binary=Path(temp)/Path(name).name;binary.write_bytes(apk.read(name))
            text=subprocess.check_output([str(tools/'llvm-readelf'),'-h','-d','-l',str(binary)],text=True)
            assert 'AArch64' in text, name
            loads=[line.split() for line in text.splitlines() if line.strip().startswith('LOAD ')]
            assert loads and all(int(row[-1],16)>=16384 for row in loads), f'{name}: needs 16 KB page alignment'
            import re
            needed=set(re.findall(r'\(NEEDED\).*?\[(.*?)\]',text))
            assert needed <= SYSTEM|names, (name,needed-SYSTEM-names)
            if binary.name=='libmain.so':
                symbols=subprocess.check_output([str(tools/'llvm-nm'),'-D','--defined-only',str(binary)],text=True)
                for symbol in ['SDL_main','JNI_OnLoad','Java_org_libsdl_app_SDLSurface_auroraNativeSetSurfaceReady','Java_com_colosseum_recomp_ColosseumActivity_nativeDiscSelected','Java_com_colosseum_recomp_ColosseumActivity_nativeTogglePause']:
                    assert symbol in symbols, f'Missing export {symbol}'
            if binary.name=='libgGC6E01_recomp.so':
                assert 'Library soname: [libgGC6E01_recomp.so]' in text, 'Incorrect game module SONAME'
        bundled='assets/game.iso' in apk.namelist()
        if bundled:
            assert 'libgGC6E01_recomp.so' in names, 'Bundled disc has no compiled game module'
            assert apk.getinfo('assets/game.iso').compress_type == zipfile.ZIP_STORED, 'Disc asset must be uncompressed'
            expected=apk.read('assets/game.iso.sha256').decode('ascii').strip()
            digest=hashlib.sha256()
            with apk.open('assets/game.iso') as disc:
                for block in iter(lambda:disc.read(4*1024*1024),b''):digest.update(block)
            assert digest.hexdigest()==expected, 'Packaged disc checksum mismatch'
        print('Verified APK signature, arm64-v8a libraries, NDK dependencies and JNI exports.')
        print('Game module packaged:', 'libgGC6E01_recomp.so' in names)
        print('Bundled disc packaged:', bundled)
if __name__=='__main__':main()
