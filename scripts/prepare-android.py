#!/usr/bin/env python3
"""Stage Java from the exact SDL CMake source."""
import argparse
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parent.parent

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
    if args.sdl_source: stage_java(args.sdl_source.resolve())
