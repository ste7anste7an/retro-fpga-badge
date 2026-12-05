#!/usr/bin/env python3
"""Create a GitHub-ready source/firmware ZIP without caches or private files."""
from pathlib import Path
import hashlib,sys,zipfile
r=Path(__file__).resolve().parents[1]
out=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else r.parent/(r.name+'.zip')
skip={'.git','build','__pycache__','tools','tooling','managed_components','downloads'}
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for p in sorted(r.rglob('*')):
  rel=p.relative_to(r)
  if any(part in skip for part in rel.parts) or p.name in {'sdkconfig','sdkconfig.old','.env'} or p.suffix in {'.log','.zip','.elf','.map','.pyc'}:continue
  if p.name.startswith('.env') or p.name.startswith('model1-level2.') or p.suffix.lower() in {'.rom','.cas','.gbc'}:continue
  if len(rel.parts)>2 and rel.parts[:2] in {('starter','tapes'),('gameboy','storage')} and p.name!='.gitkeep':continue
  if p.suffix.lower()=='.gb' and str(rel)!='gameboy/roms/demo.gb':continue
  if p.suffix.lower()=='.bin' and not (str(rel).startswith(('starter/bitstreams/','gameboy/bitstreams/','site/firmware/')) or str(rel) in {'starter/roms/setup-monitor.bin','gameboy/roms/boot.bin'}):continue
  if p.is_file():z.write(p,Path(r.name)/rel)
print(out)
print('SHA256 '+hashlib.sha256(out.read_bytes()).hexdigest())
