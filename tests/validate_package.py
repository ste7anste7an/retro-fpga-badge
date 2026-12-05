"""Validate release image contents, install ranges and ROM exclusions."""
from pathlib import Path
import hashlib,json
r=Path(__file__).resolve().parents[1]
for mode,expected in [('update',[0x10000]),('initial',[0,0x8000,0x10000,0x210000])]:
 m=json.loads((r/'site'/f'{mode}.json').read_text());assert m['chip']=='ESP32-S3'
 assert [p['offset'] for p in m['parts']]==expected
 for p in m['parts']:
  b=(r/'site'/p['path']).read_bytes();assert len(b)==p['size'];assert hashlib.sha256(b).hexdigest()==p['sha256']
  assert p['offset']+len(b)<=0x800000
assert (r/'site/firmware/storage.bin').stat().st_size==0x5f0000
app=(r/'site/firmware/app.bin').read_bytes();assert 0<len(app)<=0x200000
for rel in ['starter/bitstreams/trs80-volume.bin','gameboy/bitstreams/gameboy.bin','starter/roms/setup-monitor.bin','gameboy/roms/demo.gb']:
 assert (r/rel).read_bytes() in app,rel
assert not (r/'starter/roms/model1-level2.bin').exists()
assert {p.name for p in (r/'gameboy/roms').glob('*.gb')}=={'demo.gb'}
assert b'RETRO FPGA BADGE - TRS-80 SETUP' in app
print('Release images: hashes, 8 MB ranges, app-only update, embedded FPGA/setup/demo and excluded commercial ROMs: PASS')
