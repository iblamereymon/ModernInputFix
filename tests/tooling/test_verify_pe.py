"""Adversarial checks against the actual Windows DLL, not a simulated compiler."""
import pathlib
import struct
import sys
import unittest
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[2]/'tools'))
from verify_pe import inspect
binary=pathlib.Path(sys.argv.pop(1)).read_bytes() if len(sys.argv)>1 else b''
class PEValidation(unittest.TestCase):
    def test_real_binary(self):
        report=inspect(binary)
        self.assertEqual(report['machine'],'i386')
        self.assertEqual(report['format'],'PE32 DLL')
        self.assertTrue(report['imports'])
    def reject_change(self,offset,fmt,value):
        modified=bytearray(binary);struct.pack_into(fmt,modified,offset,value)
        with self.assertRaises(ValueError): inspect(modified)
    def test_reject_non_pe(self):
        with self.assertRaises(ValueError): inspect(b'not a PE')
    def test_reject_x64(self): self.reject_change(struct.unpack_from('<I',binary,60)[0]+4,'<H',0x8664)
    def test_reject_exe(self):
        offset=struct.unpack_from('<I',binary,60)[0]+22
        self.reject_change(offset,'<H',struct.unpack_from('<H',binary,offset)[0]&~0x2000)
    def test_reject_pe32plus(self): self.reject_change(struct.unpack_from('<I',binary,60)[0]+24,'<H',0x20b)
    def test_reject_truncated_sections(self):
        with self.assertRaises(ValueError): inspect(binary[:512])
    def test_reject_disabled_aslr(self):
        opt=struct.unpack_from('<I',binary,60)[0]+24
        self.reject_change(opt+70,'<H',struct.unpack_from('<H',binary,opt+70)[0]&~0x40)
    def test_reject_disabled_nx(self):
        opt=struct.unpack_from('<I',binary,60)[0]+24
        self.reject_change(opt+70,'<H',struct.unpack_from('<H',binary,opt+70)[0]&~0x100)
    def test_reject_invalid_import_rva(self): self.reject_change(struct.unpack_from('<I',binary,60)[0]+24+104,'<I',0xfffffff0)
if __name__=='__main__': unittest.main()
