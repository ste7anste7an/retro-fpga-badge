"""Read-only validation of automatic reconnect after the firmware reboot."""
import http.client,json,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
before=json.loads((ROOT/'tooling/gamepad-reconnect-before.json').read_text())
def get(path):
 c=http.client.HTTPConnection('192.168.4.1',timeout=6)
 try:
  c.request('GET',path);r=c.getresponse();data=r.read();assert r.status==200,(path,r.status,data[:100]);return json.loads(data)
 finally:c.close()
end=time.monotonic()+120;observations=[];last=None
while time.monotonic()<end:
 try:
  boot=get('/api/boot');pad=get('/api/gamepad/status')
  if boot['boot_id']!=before['/api/boot']['boot_id'] and 'auto_reconnect' in pad:
   key=(pad['connected'],pad['message'],pad.get('saved_address'))
   if key!=last:print(json.dumps(pad),flush=True);observations.append(pad);last=key
   if pad['connected'] and pad['auto_reconnect']:break
 except (OSError,http.client.HTTPException,ValueError,AssertionError):pass
 time.sleep(1)
else:raise AssertionError('No automatic gamepad reconnect; controller must be awake and advertising')
config=get('/api/gamepad/config');status=get('/api/status');backlight=get('/api/backlight')
for k in ('enabled','bindings','maps'):assert config[k]==before['/api/gamepad/config'][k],k
for k in ('enabled','gpio','brightness','inverted'):assert backlight[k]==before['/api/backlight'][k],k
assert status['rom']==before['/api/status']['rom'] and status['running'] and not status['fault']
assert pad['saved_peer'] and pad['saved_address']
result={'boot':boot,'gamepad':pad,'config':config,'status':status,'backlight':backlight,'observations':observations,'manual_connect_requests_sent':0}
(ROOT/'tooling/gamepad-reconnect-live.json').write_text(json.dumps(result,indent=2)+'\n')
print('Hardware: automatic Q36 connection after reboot without a Connect request; mappings, cartridge and TFT backlight preserved: PASS',flush=True)
