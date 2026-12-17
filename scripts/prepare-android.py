#!/usr/bin/env python3
"""Apply tracked runtime fixes and stage Java from the exact SDL CMake source."""
import argparse
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent
RUNTIME = ROOT / 'lib/ModernGekko/vendor/dolphin'

def patch_runtime():
    patch = ROOT / 'android/patches/gxruntime-android.patch'
    def git(*args): return subprocess.run(['git', '-C', str(RUNTIME), 'apply', *args, str(patch)], capture_output=True, text=True)
    if git('--reverse', '--check').returncode == 0: return
    check = git('--check')
    if check.returncode: raise RuntimeError('Runtime patch conflicts with checkout: '+check.stderr)
    result = git()
    if result.returncode: raise RuntimeError(result.stderr)

def stage_java(source):
    package = source / 'android-project/app/src/main/java/org/libsdl/app'
    if not package.is_dir(): raise ValueError(f'SDL Java source missing: {package}')
    destination = ROOT / 'android/app/src/main/java/org/libsdl/app'
    destination.mkdir(parents=True, exist_ok=True)
    for path in package.glob('*.java'): shutil.copy2(path, destination/path.name)
    surface = destination/'SDLSurface.java'
    text = surface.read_text()
    # Inject into lifecycle methods rather than duplicating SDL's surface implementation.
    declaration = '    public static native void auroraNativeSetSurfaceReady(boolean ready);\n'
    start = text.index('{', text.index('class SDLSurface')) + 1
    text = text[:start]+'\n'+declaration+text[start:]
    # Clear readiness before SDL starts surface teardown; restore it only after
    # SDL has installed the resized/recreated ANativeWindow.
    at = text.index('{', text.index('void surfaceDestroyed('))+1
    text=text[:at]+'\n        auroraNativeSetSurfaceReady(false);'+text[at:]
    text=text.replace('SDLActivity.onNativeSurfaceChanged();',
        'SDLActivity.onNativeSurfaceChanged();\n        auroraNativeSetSurfaceReady(true);')
    surface.write_text(text)

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdl-source',type=Path)
    args=parser.parse_args()
    patch_runtime()
    if args.sdl_source: stage_java(args.sdl_source.resolve())
