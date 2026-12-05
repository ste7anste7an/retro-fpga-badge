"""Validate gamepad settings against the live badge; preserve its mappings.

Usage: python gamepad_hardware.py http://BADGE_IP
Config changes are restored. With --reboot, also restart the active emulator
and verify NVS persistence; it ends the running RAM/game session.
"""
import copy,http.client,json,sys,time
from pathlib import Path
from urllib.parse import urlsplit
u=urlsplit(sys.argv[1]);assert u.scheme=='http' and u.hostname

def api(method,path,body=None,expected=200):
 c=http.client.HTTPConnection(u.hostname,u.port or 80,timeout=5)
 try:
  data=None if body is None else json.dumps(body)
  c.request(method,path,body=data,headers={'Content-Type':'application/json'});r=c.getresponse();b=r.read();assert r.status==expected,(path,r.status,b[:200])
  return json.loads(b) if b[:1]in(b'{',b'[') else b
 finally:c.close()
def get(path):return api('GET',path)
def post(path,data,expected=200):return api('POST',path,data,expected)
def clean(c):return {k:c[k] for k in ('enabled','bindings','maps')}
root='/api/gamepad/';initial=get(root+'config');original=clean(initial);boot=get('/api/boot');test=copy.deepcopy(original)
try:
 assert b'/gamepad' in get('/')
 for value in (None,{}, {'enabled':True},[],'bad'):
  post(root+'config',value,400)
 for mut in ('enabled','token','gb','trs','rows','columns'):
  invalid=copy.deepcopy(original)
  if mut=='enabled':invalid['enabled']=1
  if mut=='token':invalid['bindings'][0]=1024
  if mut=='gb':invalid['maps'][0][0][0]=9
  if mut=='trs':invalid['maps'][1][0][0]=255
  if mut=='rows':invalid['maps'][1].pop()
  if mut=='columns':invalid['maps'][1][0].append(13)
  post(root+'config',invalid,400)
 assert clean(get(root+'config'))==original
 post(root+'command',{'action':'unknown'},400);post(root+'command',{'action':'connect','index':99},400)
 test['maps'][1][4]=[13,32];test['maps'][0][4]=[6,0];test['enabled']=False
 post(root+'config',test);assert clean(get(root+'config'))==test
 print('Hardware gamepad settings: both profiles, two-action chord, disabled input, invalid settings leave configuration unchanged: PASS',flush=True)
 s=post(root+'command',{'action':'learn'});assert s['learning']
 s=post(root+'command',{'action':'cancel_learn'});assert not s['learning']
 print('Hardware gamepad learning start/cancel: PASS',flush=True)
 if '--reboot' in sys.argv:
  api('POST','/api/reboot',{})
  end=time.monotonic()+80
  while time.monotonic()<end:
   try:
    now=get('/api/boot')
    if now['boot_id']!=boot['boot_id'] and now['active']==boot['boot']:break
   except (OSError,http.client.HTTPException,AssertionError):pass
   time.sleep(.5)
  else:raise AssertionError('No restart')
  assert clean(get(root+'config'))==test
  print('Hardware gamepad configuration persists across ESP reboot: PASS',flush=True)
finally:
 post(root+'config',original)
 assert clean(get(root+'config'))==original
 print('Original gamepad mappings restored: PASS',flush=True)
