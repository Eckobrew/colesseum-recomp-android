#!/usr/bin/env python3
"""Stage a verified personal disc inside the APK; never adds game data to Git."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parent.parent

def bundle(iso):
    subprocess.run([sys.executable,str(ROOT/'scripts/verify-disc.py'),str(iso)],check=True)
    destination=ROOT/'android/app/build/generated/assets/game.iso'
    destination.parent.mkdir(parents=True,exist_ok=True)
    temporary=destination.with_suffix('.iso.tmp')
    digest=hashlib.sha256()
    try:
        with iso.open('rb') as source, temporary.open('wb') as target:
            for block in iter(lambda:source.read(4*1024*1024),b''):
                digest.update(block);target.write(block)
        temporary.replace(destination)
        destination.with_suffix('.iso.sha256').write_text(digest.hexdigest()+'\n')
    finally:temporary.unlink(missing_ok=True)
    print(f'Bundled personal disc: {destination.stat().st_size} bytes')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('iso',type=Path)
    bundle(parser.parse_args().iso.resolve())
