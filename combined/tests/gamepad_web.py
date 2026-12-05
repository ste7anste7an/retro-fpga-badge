"""Exercise gamepad configuration and button learning in Chrome."""
import json,subprocess,tempfile,time,urllib.request
from pathlib import Path
from websockets.sync.client import connect
ROOT=Path(__file__).resolve().parents[1]
FIXTURE=r"""
window.fixture={enabled:true,bindings:[1,2,3,4,257,258,259,260,264,263,261,262,268,267],maps:[[[1,0],[2,0],[3,0],[4,0],[5,0],[6,0],[0,0],[0,0],[8,0],[7,0],[0,0],[0,0],[240,0],[241,0]],[[128,0],[129,0],[130,0],[131,0],[32,0],[13,0],[0,0],[0,0],[12,0],[0,0],[0,0],[0,0],[240,0],[241,0]]],controls:['Right','Left','Up','Down','A','B','X','Y','Start','Select','L','R','Volume +','Volume -'],active_profile:0};
fixture.defaults=JSON.parse(JSON.stringify(fixture));
window.padStatus={connected:true,busy:false,ble_ready:true,learning:false,message:'Connected',name:'Q36',saved_peer:true,press_seq:1,last_press:0,tokens:[],devices:[]};
window.saved=[];window.commands=[];window.fail=false;
window.fetch=async(url,o={})=>{
 if(url==='/api/gamepad/config'){
  if(o.method==='POST'){if(window.fail)return new Response('Test save failure',{status:500});const b=JSON.parse(o.body);saved.push(b);Object.assign(fixture,b)}
  return new Response(JSON.stringify(fixture));
 }
 if(url==='/api/gamepad/status')return new Response(JSON.stringify(padStatus));
 if(url==='/api/gamepad/command'){const b=JSON.parse(o.body);commands.push(b);if(b.action==='learn')padStatus.learning=true;if(b.action==='cancel_learn')padStatus.learning=false;return new Response(JSON.stringify(padStatus))}
 return new Response('Not found',{status:404});
};
"""

def main():
 errors=[]
 with tempfile.TemporaryDirectory(prefix='badge-launcher-chrome-') as profile:
  chrome=subprocess.Popen(['/opt/google/chrome/chrome','--headless','--no-sandbox','--disable-gpu','--no-first-run','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  try:
   portfile=Path(profile)/'DevToolsActivePort'
   for _ in range(100):
    if portfile.exists():break
    time.sleep(.1)
   port=int(portfile.read_text().splitlines()[0]);pages=json.load(urllib.request.urlopen(f'http://127.0.0.1:{port}/json/list'))
   with connect(pages[0]['webSocketDebuggerUrl']) as ws:
    counter=0
    def cdp(method,params=None):
     nonlocal counter
     counter+=1;ws.send(json.dumps({'id':counter,'method':method,'params':params or {}}))
     while True:
      msg=json.loads(ws.recv(timeout=10))
      if msg.get('method')=='Runtime.exceptionThrown':errors.append(msg)
      if msg.get('id')==counter:
       assert 'error' not in msg,msg
       return msg.get('result',{})
    def js(code):
     r=cdp('Runtime.evaluate',{'expression':code,'returnByValue':True,'awaitPromise':True});assert 'exceptionDetails' not in r,r
     return r.get('result',{}).get('value')
    cdp('Runtime.enable');cdp('Page.enable')
    cdp('Emulation.setDeviceMetricsOverride',{'width':1000,'height':1000,'deviceScaleFactor':1,'mobile':False})
    frame=cdp('Page.getFrameTree')['frameTree']['frame']['id']
    html=(ROOT/'ESP/components/gamepad/gamepad.html').read_text().replace('<script>','<script>'+FIXTURE,1)
    cdp('Page.setDocumentContent',{'frameId':frame,'html':html})
    if js('typeof api')=='undefined':js(html.split('<script>',1)[1].split('</script>',1)[0])
    def wait(code):
     for _ in range(50):
      if js(code):return
      time.sleep(.05)
     raise AssertionError(code)
    wait("!document.querySelector('#save').disabled")
    assert js("document.querySelectorAll('#mappings tr').length")==14
    js("document.querySelector('#profile').value='1';document.querySelector('#profile').dispatchEvent(new Event('change'))")
    js("document.querySelector('select[data-control=\"4\"][data-action=\"0\"]').value='13';document.querySelector('select[data-control=\"4\"][data-action=\"0\"]').dispatchEvent(new Event('change'));document.querySelector('select[data-control=\"4\"][data-action=\"1\"]').value='32';document.querySelector('select[data-control=\"4\"][data-action=\"1\"]').dispatchEvent(new Event('change'))")
    assert js('cfg.maps[1][4]')==[13,32]
    assert js('cfg.maps[0][4]')==[5,0]
    js("document.querySelector('[data-learn=\"4\"]').click()")
    wait('padStatus.learning')
    js('padStatus.tokens=[517];padStatus.last_press=517;padStatus.press_seq=2')
    wait('cfg.bindings[4]===517 && !padStatus.learning')
    js("document.querySelector('select[data-control=\"12\"][data-action=\"0\"]').value='240';document.querySelector('select[data-control=\"12\"][data-action=\"0\"]').dispatchEvent(new Event('change'))")
    assert js('cfg.maps[1][12]')==[240,0]
    js("document.querySelector('#profile').value='0';document.querySelector('#profile').dispatchEvent(new Event('change'));document.querySelector('select[data-control=\"13\"][data-action=\"0\"]').value='241';document.querySelector('select[data-control=\"13\"][data-action=\"0\"]').dispatchEvent(new Event('change'))")
    assert js('cfg.maps[0][13]')==[241,0]
    js("document.querySelector('#save').click()")
    wait('saved.length===1')
    assert js('saved[0].maps[1][4]')==[13,32]
    assert js('saved[0].bindings[4]')==517
    assert js('saved[0].maps[1][12]')==[240,0]
    assert js('saved[0].maps[0][13]')==[241,0]
    assert js('saved[0].maps[0][4]')==[5,0]
    js("window.fail=true;document.querySelector('#enabled').click();document.querySelector('#save').click()")
    wait("document.querySelector('#message').textContent.includes('Test save failure')")
    assert js('saved.length')==1
    assert js("document.querySelector('#dirty').textContent")=='Unsaved changes'
    js("window.fail=false;document.querySelector('#defaults').click()")
    assert js('cfg.maps[1][4]')==[32,0]
    assert js('cfg.bindings[4]')==257
    assert js('saved.length')==1
    assert js('cfg.maps[0][8]')==[8,0]
    assert js('cfg.maps[0][9]')==[7,0]
    js('padStatus.tokens=[950]')
    wait("document.querySelector('#live').textContent.includes('Unmapped media controls')")
    js('padStatus.tokens=[264]')
    wait("document.querySelector('#live').textContent.includes('Held: Start')")
    cdp('Emulation.setDeviceMetricsOverride',{'width':390,'height':844,'deviceScaleFactor':1,'mobile':True})
    assert js('document.documentElement.scrollWidth<=innerWidth')
    assert not errors,errors
    print('Gamepad Chrome: profiles, two-action mapping, learn binding, save, rejected save, unsaved defaults and mobile layout: PASS')
  finally:
   chrome.terminate()
   try:chrome.wait(timeout=10)
   except subprocess.TimeoutExpired:chrome.kill();chrome.wait()
if __name__=='__main__':main()
