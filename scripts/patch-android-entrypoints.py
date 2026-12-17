#!/usr/bin/env python3
"""Add the optional host THP call at its verified generated SDK entry only.

This is a generated-C hook, not a change to the disc. It also covers direct
intra-chunk calls which never return through the outer host dispatcher.
"""
from pathlib import Path
import argparse
ENTRY='label_801E5548:\n    ctx->pc = 0x801E5548u;'
HOOK='\n    /* Android host THP decoding: decline leaves the original SDK path intact. */\n    if (ppc_host_call(ctx, 0x54485056u)) return;'
def patch(generated):
    matches=[]
    for path in (generated/'chunks').glob('*.c'):
        text=path.read_text()
        if ENTRY in text:matches.append((path,text))
    if len(matches)!=1:raise ValueError('Expected exactly one GC6E01 THPVideoDecode entry')
    path,text=matches[0]
    if ENTRY+HOOK in text:return
    if text.count(ENTRY)!=1:raise ValueError('Duplicate THP entry')
    path.write_text(text.replace(ENTRY,ENTRY+HOOK,1))
    print('Enabled optional native THP entry in',path.name,flush=True)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('generated',type=Path)
    patch(parser.parse_args().generated)
