"""Read-only validation of the live v1-to-v2 gamepad settings migration."""
import http.client,json,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
before=json.loads((ROOT/'tooling/gamepad-start-select-before.json').read_text())
def get(path):
 c=http.client.HTTPConnection('192.168.4.1',timeout=6)
 try:
  c.request('GET',path);r=c.getresponse();assert r.status==200,(path,r.status);return json.loads(r.read())
 finally:c.close()
end=time.monotonic()+120
while time.monotonic()<end:
 try:
  boot=get('/api/boot');cfg=get('/api/gamepad/config');status=get('/api/status')
  if boot['boot_id']!=before['/api/boot']['boot_id'] and len(cfg['bindings'])==14 and status['running']:break
 except (OSError,http.client.HTTPException,ValueError,AssertionError):pass
 time.sleep(1)
else:raise AssertionError('Updated firmware did not boot')
old=before['/api/gamepad/config'];assert cfg['enabled']==old['enabled']
for i in list(range(8))+[10,11]:
 assert cfg['bindings'][i]==old['bindings'][i],i
 for p in (0,1):assert cfg['maps'][p][i]==old['maps'][p][i],(p,i)
assert cfg['bindings'][8:10]==[264,263]
assert cfg['maps'][0][8:10]==[[8,0],[7,0]]
assert cfg['bindings'][12:14]==old['bindings'][8:10]
for p in (0,1):assert cfg['maps'][p][12:14]==old['maps'][p][8:10]
assert status['rom']==before['/api/status']['rom'] and not status['fault']
backlight=get('/api/backlight')
for k in ('enabled','gpio','brightness','inverted'):assert backlight[k]==before['/api/backlight'][k]
frames=status['lcd_frames_sent'];time.sleep(1);assert get('/api/status')['lcd_frames_sent']>frames
print('Hardware: 14-control migration restored Start/Select, preserved volume directions, custom TRS-80 bindings, Tetris and enabled TFT backlight: PASS',flush=True)
# Capture both decoded BLE tokens and the actual FPGA key register together.
end=time.monotonic()+45;events=[];last=None
while time.monotonic()<end:
 try:
  pad=get('/api/gamepad/status');state=get('/api/status')
  event={'tokens':pad['tokens'],'last_press':pad['last_press'],'press_seq':pad['press_seq'],'waiting_for_release':pad['waiting_for_release'],'fpga_buttons':state['buttons']}
  key=json.dumps(event)
  if key!=last:print(key,flush=True);events.append(event);last=key
 except (OSError,http.client.HTTPException,ValueError,AssertionError):pass
 time.sleep(.15)
(ROOT/'tooling/gamepad-start-select-live.json').write_text(json.dumps({'boot':boot,'config':cfg,'status':status,'backlight':backlight,'events':events},indent=2)+'\n')
