import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from cmd_to_cas import convert,parse_cmd,parse_system


class ConversionTests(unittest.TestCase):
    def test_known_machine_code_record(self):
        cmd=bytes.fromhex('01 05 00 42 3e 42 c9 02 02 00 42')
        expected=bytes(256)+b'\xa5\x55HELLO '+bytes.fromhex('3c 03 00 42 3e 42 c9 8b 78 00 42')
        self.assertEqual(convert(cmd,'HELLO'),expected)

    def test_wrapped_cmd_record_lengths(self):
        for size in [1,254,255,256]:
            with self.subTest(size=size):
                payload=bytes((i%256 for i in range(size)))
                cmd=bytes([1,(size+2)%256,0,0x50])+payload+bytes([2,0,0,0x50])
                tape=convert(cmd,'TEST')
                _,blocks,entry,tail=parse_system(tape)
                self.assertEqual(blocks,[(0x5000,payload)])
                self.assertEqual(entry,0x5000)
                self.assertEqual(tail,b'')

    def test_rom_and_unmapped_ram_rejected(self):
        for address in [0x1000,0xc000]:
            with self.subTest(address=address):
                cmd=bytes([1,3,address&255,address>>8,0,2,2,0,0x50])
                with self.assertRaises(ValueError):convert(cmd,'BAD')

    def test_bad_checksum_rejected(self):
        cmd=bytes.fromhex('01 05 00 42 3e 42 c9 02 02 00 42')
        tape=bytearray(convert(cmd,'HELLO'));tape[-4]^=1
        with self.assertRaises(ValueError):parse_system(tape)

    def test_missing_transfer_and_truncation_rejected(self):
        for data in [b'',bytes([1,3,0,0x50]),bytes([5,12,65]),bytes([0,2])]:
            with self.subTest(data=data):
                with self.assertRaises(ValueError):parse_cmd(data)


if __name__=='__main__':unittest.main()
