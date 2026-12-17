#!/usr/bin/env python3
"""Exercise generated-C hook safety using synthetic files, without game data."""
import importlib.util
from pathlib import Path
import struct,tempfile,unittest
spec=importlib.util.spec_from_file_location('entry_hooks',Path(__file__).with_name('patch-android-entrypoints.py'))
hooks=importlib.util.module_from_spec(spec);spec.loader.exec_module(hooks)
class EntryTests(unittest.TestCase):
    def setUp(self):
        # Use the workspace build folder for disposable test data.
        root=Path(__file__).resolve().parents[1]/'build';root.mkdir(exist_ok=True)
        self.temp=tempfile.TemporaryDirectory(prefix='entry-hook-test-',dir=root)
        self.addCleanup(self.temp.cleanup);self.path=Path(self.temp.name)
        (self.path/'chunks').mkdir()
        self.source=self.path/'chunks/synthetic.c'
        self.source.write_text(''.join(f'label_{a:08X}:\n    ctx->pc = 0x{a:08X}u;\n    /* synthetic body */\n' for a in hooks.HOOKS))
        dol=bytearray(0x200100);struct.pack_into('>I',dol,0,0x100)
        struct.pack_into('>I',dol,0x48,0x80000000);struct.pack_into('>I',dol,0x90,0x200000)
        for address,(word,_,_) in hooks.HOOKS.items():struct.pack_into('>I',dol,0x100+address-0x80000000,word or 0x60000000)
        (self.path/'main.dol').write_bytes(dol)
    def test_idempotent(self):
        hooks.patch(self.path);before=self.source.read_bytes();stamp=self.source.stat().st_mtime_ns
        hooks.patch(self.path)
        self.assertEqual(self.source.read_bytes(),before);self.assertEqual(self.source.stat().st_mtime_ns,stamp)
        self.assertEqual(before.count(b'if (ppc_host_call'),len(hooks.HOOKS))
    def test_signature_failure_does_not_mutate(self):
        dol=bytearray((self.path/'main.dol').read_bytes());dol[0x100+0x8009AFC0-0x80000000]^=1
        (self.path/'main.dol').write_bytes(dol);before=self.source.read_bytes()
        with self.assertRaises(ValueError):hooks.patch(self.path)
        self.assertEqual(self.source.read_bytes(),before)
    def test_duplicate_entry_does_not_mutate(self):
        self.source.write_text(self.source.read_text()+'label_80104694:\n')
        before=self.source.read_bytes()
        with self.assertRaises(ValueError):hooks.patch(self.path)
        self.assertEqual(self.source.read_bytes(),before)
if __name__=='__main__':unittest.main()
