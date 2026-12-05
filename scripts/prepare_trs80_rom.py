#!/usr/bin/env python3
"""Combine user-supplied 8 KiB ROM A and 4/8 KiB ROM B; no ROMs are fetched."""
import argparse
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('rom_a',type=Path);p.add_argument('rom_b',type=Path);p.add_argument('-o','--output',type=Path,default=Path('model1-level2.rom'));a=p.parse_args()
x=a.rom_a.read_bytes();y=a.rom_b.read_bytes()
if len(x)!=8192 or len(y) not in (4096,8192):p.error('ROM A must be 8192 bytes and ROM B 4096 or 8192 bytes')
a.output.write_bytes(x+y[:4096]);print(str(a.output)+' (12288 bytes)')
