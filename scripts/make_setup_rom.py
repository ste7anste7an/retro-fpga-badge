#!/usr/bin/env python3
"""Generate the original 12 KiB Z80 setup ROM (no commercial ROM bytes)."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
lines=['RETRO FPGA BADGE - TRS-80 SETUP','','OPEN THE BADGE WEB PAGE.','UPLOAD A MODEL I LEVEL II SYSTEM ROM','USING THE SYSTEM ROM PANEL, THEN REBOOT.','','EXPECTED ROM SIZE: 12288 BYTES.','','GAME BOY WORKS WITHOUT A SYSTEM ROM.']
text=''.join(line.ljust(64) for line in lines).encode('ascii')
rom=bytearray(12288)
rom[:18]=bytes([0xf3,0x31,0xff,0xbf,0x21,0,1,0x11,0,0x3c,1,len(text)&255,len(text)>>8,0xed,0xb0,0x76,0x18,0xfd])
rom[0x100:0x100+len(text)]=text
out=ROOT/'starter/roms/setup-monitor.bin';out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(rom)
(ROOT/'starter/roms/setup-monitor.hex').write_text(''.join(f'{v:02x}\n' for v in rom))
print(out)
