#!/usr/bin/env python3
"""Install verified, idempotent GC6E01 generated-C hooks, including intra-chunk calls.

Only small host ABI guards are inserted. No generated game code is redistributed.
The disc/DOL stay untouched by these menu and movie entry guards.
"""
from pathlib import Path
import argparse,re,struct
HOOKS={
    0x801E5548:(None,0x54485056,'optional native THP decoder'),
    0x80114060:(0x281E0000,0x80114060,'recover saves with an unset return room'),
    0x8000D3AC:(0x9421FFF0,0x8000D3AC,'animate added native field menu rows'),
    0x8009AFC0:(0x906D9ED8,0x8009AFC0,'reserve guest menu storage before heap creation'),
    0x8010264C:(0x9421FFF0,0x8010264C,'install native menu records'),
    0x8005D95C:(0x2C030000,0x8005D95C,'native field settings position lookup'),
    0x8005D9AC:(0x2C030000,0x8005D9AC,'native field settings position update'),
    0x8005DA18:(0x2C030000,0x8005DA18,'look up native field settings window'),
    0x8005D9E4:(0x2C030000,0x8005D9E4,'native field settings row count'),
    0x8005D934:(0x800D8148,0x8005D934,'look up extension menu items'),
    0x801028E0:(0x38600000,0x801028E0,'native menu input after key update'),
    0x80104694:(0x4BFFFF3C,0x80104694,'native modal on the waiting caller thread'),
    0x80020618:(0x9421FFC0,0x80020618,'extended options cursor'),
    0x80020EA4:(0x9421FFF0,0x80020EA4,'extended options help'),
    0x80108C14:(0x9421FFD0,0x80108C14,'native option page sprite visibility'),
}
def dol_word(data,address):
    for i in range(18):
        offset,start,size=(struct.unpack_from('>I',data,base+i*4)[0] for base in (0,0x48,0x90))
        if offset and start<=address and address+4<=start+size:
            return struct.unpack_from('>I',data,offset+address-start)[0]
    raise ValueError(f'Hook {address:08X} is outside DOL sections')
def patch(generated):
    dol=(generated/'main.dol').read_bytes()
    sources={path:path.read_text() for path in (generated/'chunks').glob('*.c')}
    changed=set()
    for address,(expected,operation,reason) in HOOKS.items():
        if expected is not None and dol_word(dol,address)!=expected:
            raise ValueError(f'Unexpected GC6E01 hook instruction at {address:08X}')
        pattern=re.compile(rf'(label_{address:08X}:\n)(?:    ctx->pc = 0x{address:08X}u;\n)?')
        matches=[(path,list(pattern.finditer(text))) for path,text in sources.items() if pattern.search(text)]
        if len(matches)!=1 or len(matches[0][1])!=1:raise ValueError(f'Expected one hook label {address:08X}')
        path,found=matches[0];text=sources[path];match=found[0]
        guard=f'    if (ppc_host_call(ctx, 0x{operation:08X}u)) return;'
        # Accept the previous release's THP-only guard without touching it.
        if guard in text[match.end():match.end()+220]:continue
        inserted=f'label_{address:08X}:\n    ctx->pc = 0x{address:08X}u;\n    /* Android: {reason}. */\n{guard}\n'
        sources[path]=text[:match.start()]+inserted+text[match.end():];changed.add(path)
    # Validate every entry before mutating any generated source.
    for path in sorted(changed):
        path.write_text(sources[path]);print('Patched Android guest entries in',path.name,flush=True)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('generated',type=Path)
    patch(parser.parse_args().generated)
