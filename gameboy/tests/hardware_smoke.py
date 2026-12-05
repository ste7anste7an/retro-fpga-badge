"""Exercise the flashed badge's ROM library, SPI screen/input and audio gain.

Usage: python3 tests/hardware_smoke.py http://BADGE_IP
Requires built-in demo and mute. Loads/resets the demo, uploads/downloads/deletes
only unique temporary .gb files, leaves the demo running and volume muted.
"""
from pathlib import Path
import hashlib,http.client,json,sys,time,uuid
from urllib.parse import urlsplit
ROOT=Path(__file__).resolve().parents[1]
url=urlsplit(sys.argv[1]);assert url.scheme=='http' and url.hostname
c=http.client.HTTPConnection(url.hostname,url.port or 80,timeout=10)
def request(method,path,data=None,status=200):
 c.request(method,path,body=data);r=c.getresponse();b=r.read();assert r.status==status,(path,r.status,b[:300]);return b
def state():return json.loads(request('GET','/api/status'))
def action(a,name=None):return request('POST','/api/action',json.dumps({'action':a,'name':name}))
def wait_ready():
 for _ in range(60):
  s=state();assert not s['fault'],s
  if s['ready']:time.sleep(.12);return s
  time.sleep(.1)
 raise AssertionError('No valid Game Boy frame')
s=state();assert s['model']=='Game Boy DMG' and s['rom']=='Built-in demo' and s['volume']==0,s
name='gb-check-'+uuid.uuid4().hex[:8]+'.gb';badname='bad-'+name
uploaded=False
try:
 wait_ready();b=request('GET','/api/screen');assert len(b)==5762 and b[1]&2
 expected=(ROOT/'build/demo-frame.bin').read_bytes()
 assert b[2:]==expected,('Physical screen differs from simulated ROM output',hashlib.sha256(b[2:]).hexdigest())
 request('POST','/api/keys',bytes([17]));assert state()['buttons']==17
 time.sleep(.2);request('POST','/api/keys',bytes([0]));assert state()['buttons']==0
 time.sleep(.1);assert request('GET','/api/screen')[2:]!=expected,'Held-key movement did not update the image'
 request('POST','/api/keys',bytes([1]));time.sleep(1.2);assert state()['buttons']==0,'Browser key lease did not expire'
 action('stop');assert not state()['running']
 for v in (0,25,50,100,0):
  request('POST','/api/audio',json.dumps({'volume':v}));assert state()['volume']==v
 for v in (-1,101,12.5,'50',None,True):request('POST','/api/audio',json.dumps({'volume':v}),400)
 request('POST','/api/keys',bytes(8),400)
 rom=(ROOT/'roms/demo.gb').read_bytes();bad=bytearray(rom);bad[0x147]=1
 checksum=0
 for v in bad[0x134:0x14d]:checksum=(checksum-v-1)&255
 bad[0x14d]=checksum
 request('PUT','/api/roms/'+badname,bad,400)
 request('PUT','/api/roms/'+name,rom);uploaded=True
 assert request('GET','/api/roms/'+name)==rom
 assert any(f['name']==name for f in json.loads(request('GET','/api/roms')))
 action('load',name);wait_ready();assert request('GET','/api/screen')[2:]==expected
 print('Hardware: passive-loaded SM83/PPU framebuffer exactly matches simulation: PASS')
 print('Hardware: live joypad SPI readback, movement, release and timeout: PASS')
 print('Hardware: volume readback while stopped and invalid input rejection: PASS')
 print('Hardware: ROM upload/download/load/readback and unsupported-cartridge rejection: PASS')
finally:
 try:
  request('POST','/api/keys',bytes([0]));request('POST','/api/audio',json.dumps({'volume':0}))
  if uploaded:request('DELETE','/api/roms/'+name)
  action('demo')
 finally:c.close()
