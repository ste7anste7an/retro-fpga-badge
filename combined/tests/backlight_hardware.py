"""Verify settings without driving any GPIO; switch GB -> TRS-80 -> GB."""
import http.client,json,time
from pathlib import Path
HOST='192.168.4.1'
ROOT=Path(__file__).resolve().parents[2]
def req(method,path,body=None,expect=200):
 c=http.client.HTTPConnection(HOST,timeout=12)
 try:
  c.request(method,path,body=None if body is None else json.dumps(body),headers={'Content-Type':'application/json'})
  r=c.getresponse();data=r.read();assert r.status==expect,(path,r.status,data[:200]);return data
 finally:c.close()
def get(path):return json.loads(req('GET',path))
def wait(kind):
 end=time.monotonic()+120
 while time.monotonic()<end:
  try:
   b=get('/api/boot')
   if b['active']==kind and not b['restarting']:
    s=get('/api/status')
    if s['running']:return b,s
  except (OSError,http.client.HTTPException,ValueError,AssertionError):pass
  time.sleep(1)
 raise AssertionError('No boot: '+kind)
def fields(c):return {k:c[k] for k in ('enabled','gpio','brightness','inverted')}
boot,status=wait('gameboy');original=get('/api/backlight');assert not original['enabled'] and not original['active']
assert original['lcd_pins']==[41,42,9,3,2],original
before_pad=json.loads((ROOT/'tooling/backlight-before-gamepad.json').read_text())
pad=get('/api/gamepad/config');assert pad['bindings']==before_pad['bindings'] and pad['maps']==before_pad['maps']
assert pad['bindings'][8:10]==[268,267]
rom=status['rom'];frames=status['lcd_frames_sent'];time.sleep(1)
assert get('/api/status')['lcd_frames_sent']>frames
assert b'TFT backlight' in req('GET','/backlight')
for body in ({},{'enabled':False,'gpio':21,'brightness':101,'inverted':False},{'enabled':True,'gpio':41,'brightness':50,'inverted':False},{'enabled':1,'gpio':21,'brightness':50,'inverted':False},{'enabled':False,'gpio':21,'brightness':1.5,'inverted':False},[]):
 req('POST','/api/backlight',body,400)
 assert fields(get('/api/backlight'))==fields(original)
probe=dict(enabled=False,gpio=21,brightness=37,inverted=True)
req('POST','/api/backlight',probe);assert fields(get('/api/backlight'))==probe
assert not get('/api/backlight')['active']
print('Hardware: corrected +/− bindings persisted, TFT running, invalid requests rejected, disabled settings saved: PASS',flush=True)
try:
 req('POST','/api/boot',{'boot':'trs80','restart':True});wait('trs80')
 c=get('/api/backlight');assert fields(c)==probe and not c['active']
 assert b'/backlight' in req('GET','/')
 print('Hardware: shared settings restored under TRS-80 without driving a GPIO: PASS',flush=True)
finally:
 req('POST','/api/backlight',fields(original))
 req('POST','/api/boot',{'boot':'gameboy','restart':True})
 boot,status=wait('gameboy')
c=get('/api/backlight');assert fields(c)==fields(original) and not c['active']
assert status['rom']==rom,(status['rom'],rom)
pad=get('/api/gamepad/config');assert pad['bindings']==before_pad['bindings'] and pad['maps']==before_pad['maps']
(ROOT/'tooling/backlight-live-status.json').write_text(json.dumps({'backlight':c,'boot':boot,'status':status,'gamepad':pad},indent=2))
print('Hardware: Game Boy restored, cartridge and custom button mappings preserved, GPIO21 remains disabled: PASS',flush=True)
