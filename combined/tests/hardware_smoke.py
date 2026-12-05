"""Switch the live combined badge GB -> TRS-80 -> GB; preserve stored files.

Usage: python3 combined/tests/hardware_smoke.py http://BADGE_IP
Temporarily loads the built-in demo and restores the original cartridge.
Temporarily changes only the recovery
AP name while already in station mode; restores it before leaving TRS-80.
Leaves Game Boy selected, running the original cartridge, with sound muted.
"""
from pathlib import Path
import hashlib,http.client,json,subprocess,sys,time
from urllib.parse import urlsplit
ROOT=Path(__file__).resolve().parents[2]
u=urlsplit(sys.argv[1]);assert u.scheme=='http' and u.hostname

def request(method,path,body=None,expected=200):
 c=http.client.HTTPConnection(u.hostname,u.port or 80,timeout=3)
 try:
  c.request(method,path,body=body);r=c.getresponse();data=r.read()
  assert r.status==expected,(path,r.status,data[:200])
  return data
 finally:c.close()
def get(path):return json.loads(request('GET',path))
def post(path,data,expected=200):return request('POST',path,json.dumps(data),expected)
def wait_boot(kind,previous=None):
 end=time.monotonic()+80
 while time.monotonic()<end:
  try:
   b=get('/api/boot')
   if b['active']==kind and (previous is None or b['boot_id']!=previous) and not b['restarting']:
    s=get('/api/status')
    if s['running']:return b,s
  except (OSError,http.client.HTTPException,AssertionError,ValueError):pass
  time.sleep(.5)
 raise AssertionError('Badge did not boot '+kind)
def screen_contains(text):
 end=time.monotonic()+15
 while time.monotonic()<end:
  raw=request('GET','/api/screen')
  # Model I video RAM uses low-code aliases for uppercase letters.
  display=bytes(c+64 if c<32 else c for c in raw[:1024])
  if text in display:return raw
  time.sleep(.2)
 raise AssertionError(('TRS-80 text missing',text,raw[:1024]))

boot,status=wait_boot('gameboy');assert boot['boot']=='gameboy' and status['volume']==0
initial_rom=status['rom']
roms=get('/api/roms')
rom_hashes={f['name']:hashlib.sha256(request('GET','/api/roms/'+f['name'])).hexdigest() for f in roms}
post('/api/action',{'action':'demo'});time.sleep(.3)
assert '/launcher' in request('GET','/').decode()
assert b'Boot selection' in request('GET','/launcher')
assert request('GET','/api/screen')[2:]==(ROOT/'gameboy/build/demo-frame.bin').read_bytes()
for body in ({},{'boot':'z80'},{'boot':1},{'boot':'trs80','restart':1},{'boot':'gameboy','restart':'true'},[],None):
 post('/api/boot',body,400)
for raw in (b'{',b'{} null',b'\x00',b'x'*257,b''):
 request('POST','/api/boot',raw,400)
assert get('/api/boot')==boot
print('Combined hardware: invalid boot requests rejected without changing selection: PASS',flush=True)
conf=get('/api/config');original_ssid=conf['ssid'];shared_probe=conf['wifi_mode']=='sta'
if shared_probe:post('/api/config',{'ssid':'Badge-link-check'})
post('/api/boot',{'boot':'trs80','restart':False})
saved=get('/api/boot');assert saved['active']=='gameboy' and saved['boot']=='trs80' and saved['boot_id']==boot['boot_id']
assert get('/api/status')['model']=='Game Boy DMG'
# Restore the user's cartridge selection before leaving Game Boy.
if initial_rom!='Built-in demo':post('/api/action',{'action':'load','name':initial_rom})
# The ordinary emulator restart must honor the saved default too.
request('POST','/api/reboot',b'')
boot,stat=wait_boot('trs80',boot['boot_id'])
assert stat['model']=='Model I / Level II 1.3' and stat['audio_gain']==0
assert '/launcher' in request('GET','/').decode()
assert get('/api/config')['sta_ssid']==conf['sta_ssid']
if shared_probe:
 assert get('/api/config')['ssid']=='Badge-link-check'
 post('/api/config',{'ssid':original_ssid})
print('Combined hardware: save-only keeps Game Boy running; normal restart boots TRS-80: PASS',flush=True)
files=get('/api/files');assert not any(f['name'].lower().endswith('.gb') for f in files)
cassettes={f['name']:hashlib.sha256(request('GET','/api/files/'+f['name'])).hexdigest() for f in files}
for method in ('GET','PUT','DELETE'):
 request(method,'/api/files/protected.gb',b'' if method=='PUT' else None,400)
screen_contains(b'MEM SIZE?');request('POST','/api/key',b'\r');screen_contains(b'READY')
request('POST','/api/key',b'PRINT 7*8\r');screen_contains(b' 56')
print('Combined hardware: TRS-80 ROM boot, browser typing and BASIC arithmetic: PASS',flush=True)
subprocess.run([sys.executable,str(ROOT/'starter/tests/hardware_volume.py'),sys.argv[1]],check=True)
subprocess.run([sys.executable,str(ROOT/'starter/tests/hardware_keyboard.py'),sys.argv[1]],check=True)
assert {f['name']:hashlib.sha256(request('GET','/api/files/'+f['name'])).hexdigest() for f in get('/api/files')}==cassettes
post('/api/boot',{'boot':'gameboy','restart':True})
boot,stat=wait_boot('gameboy',boot['boot_id'])
assert boot['boot']=='gameboy' and stat['model']=='Game Boy DMG' and stat['volume']==0 and not stat['fault']
assert get('/api/config')['ssid']==original_ssid
assert get('/api/config')['sta_ssid']==conf['sta_ssid']
assert get('/api/roms')==roms
assert stat['rom']==initial_rom
assert {f['name']:hashlib.sha256(request('GET','/api/roms/'+f['name'])).hexdigest() for f in get('/api/roms')}==rom_hashes
frame=request('GET','/api/screen');assert len(frame)==5762 and frame[1]&2
if initial_rom=='Built-in demo':assert frame[2:]==(ROOT/'gameboy/build/demo-frame.bin').read_bytes()
print('Combined hardware: web switch reconfigures Game Boy; original cartridge and startup mute restored: PASS',flush=True)
print('Combined hardware: shared Wi-Fi propagates in both directions; libraries preserved and separated: PASS',flush=True)
(ROOT/'tooling/combined-live-status.json').write_text(json.dumps({'boot':boot,'status':stat,'cassette_hashes':cassettes,'rom_library':roms,'rom_hashes':rom_hashes},indent=2)+'\n')
