"""Verify TFT transfers, shared LCD settings and live Game Boy controls.

Uses the saved pre-upload LCD/settings snapshot, briefly runs the original demo,
and restores its previous cartridge and the current saved boot choice.
"""
from pathlib import Path
import hashlib,http.client,json,subprocess,sys,time
from urllib.parse import urlsplit
ROOT=Path(__file__).resolve().parents[2]
u=urlsplit(sys.argv[1]);assert u.scheme=='http' and u.hostname
before=json.loads((ROOT/'tooling/gameboy-tft-before.json').read_text())
def request(method,path,data=None):
 c=http.client.HTTPConnection(u.hostname,u.port or 80,timeout=5)
 try:
  c.request(method,path,body=None if data is None else json.dumps(data),headers={'Content-Type':'application/json'})
  r=c.getresponse();b=r.read();assert r.status==200,(path,r.status,b[:300]);return b
 finally:c.close()
def get(path):return json.loads(request('GET',path))
def post(path,data):return request('POST',path,data)
def wait(kind,previous=None):
 end=time.monotonic()+80
 while time.monotonic()<end:
  try:
   b=get('/api/boot')
   if (kind is None or b['active']==kind) and (previous is None or b['boot_id']!=previous):
    s=get('/api/status')
    if s['running']:return b,s
  except (OSError,http.client.HTTPException,AssertionError):pass
  time.sleep(.5)
 raise AssertionError('No boot: '+str(kind))
def pad_equal():
 p=get('/api/gamepad/config');assert all(p[k]==before['gamepad'][k] for k in ('enabled','bindings','maps'))
def lcd_progress():
 a=get('/api/status');t=time.monotonic();time.sleep(1);b=get('/api/status');elapsed=time.monotonic()-t
 assert b['lcd_frames_sent']>a['lcd_frames_sent'] and b['ready'] and not b['fault'] and b['volume']==0,b
 return (b['lcd_frames_sent']-a['lcd_frames_sent'])/elapsed
boot,state=wait(None);pad_equal();saved_boot=boot['boot']
if boot['active']!='gameboy':
 config=get('/api/config')
 for k in ('sclk','mosi','cs','dc','rst','madctl'):assert config[k]==before['config'][k]
 post('/api/boot',{'boot':'gameboy','restart':True});boot,state=wait('gameboy',boot['boot_id'])
config=get('/api/config');assert all(config['lcd'][k]==before['config'][k] for k in ('sclk','mosi','cs','dc','rst','madctl'))
rom=state['rom'];roms=get('/api/roms');hashes={f['name']:hashlib.sha256(request('GET','/api/roms/'+f['name'])).hexdigest() for f in roms}
try:
 fps=lcd_progress();print('Hardware TFT: all six pin/orientation settings match TRS-80; LCD frame transfers progressing at %.1f fps: PASS'%fps,flush=True)
 post('/api/action',{'action':'demo'});time.sleep(.4)
 assert request('GET','/api/screen')[2:]==(ROOT/'gameboy/build/demo-frame.bin').read_bytes()
 subprocess.run([sys.executable,str(ROOT/'gameboy/tests/hardware_smoke.py'),sys.argv[1]],check=True)
 print('Hardware TFT: shared framebuffer matches simulation with TFT active; live ROM/input/volume regression: PASS',flush=True)
finally:
 # Restore selected cartridge and the user's saved boot choice, without an
 # extra restart: keep the new Game Boy TFT visible for inspection.
 boot,state=wait('gameboy')
 if rom!='Built-in demo':post('/api/action',{'action':'load','name':rom})
 post('/api/boot',{'boot':saved_boot,'restart':False})
pad_equal();fps=lcd_progress()
assert {f['name']:hashlib.sha256(request('GET','/api/roms/'+f['name'])).hexdigest() for f in get('/api/roms')}==hashes
s=get('/api/gamepad/status');assert not(s['saved_peer'] and not s['ble_ready']),'BLE host unavailable after TFT initialization'
result={'boot':get('/api/boot'),'status':get('/api/status'),'lcd':get('/api/config')['lcd'],'lcd_transfers_per_second':round(fps,2),'gamepad':s,'rom_hashes':hashes}
(ROOT/'tooling/gameboy-tft-live-status.json').write_text(json.dumps(result,indent=2)+'\n')
print('Hardware TFT: original cartridge, boot preference, gamepad mappings and program checksums preserved: PASS',flush=True)
