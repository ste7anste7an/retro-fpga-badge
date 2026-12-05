"""Exercise the embedded boot selector in an isolated Chrome profile."""
import json,subprocess,tempfile,time,urllib.request
from pathlib import Path
from websockets.sync.client import connect
ROOT=Path(__file__).resolve().parents[1]
FIXTURE=r"""
window.fixture={active:'gameboy',boot:'gameboy',boot_id:123,requests:[],fail:false};
window.fetch=async(url,o={})=>{
 if(url!='/api/boot')return new Response('Not found',{status:404});
 if(o.method==='POST'){
  const b=JSON.parse(o.body);fixture.requests.push(b);
  if(fixture.fail)return new Response('Test save failure',{status:500});
  fixture.boot=b.boot;fixture.restarting=b.restart;
 }
 return new Response(JSON.stringify(fixture));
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
    html=(ROOT/'ESP/components/emulator_launcher/launcher.html').read_text().replace('<script>','<script>'+FIXTURE,1)
    cdp('Page.setDocumentContent',{'frameId':frame,'html':html})
    if js('typeof api')=='undefined':js(html.split('<script>',1)[1].split('</script>',1)[0])
    def wait(code):
     for _ in range(50):
      if js(code):return
      time.sleep(.05)
     raise AssertionError(code)
    wait("!document.querySelector('#save').disabled")
    assert js("document.querySelector('#current').textContent")=='Running: Game Boy. Saved boot choice: Game Boy.'
    js("document.querySelector('[value=trs80]').click();document.querySelector('#save').click()")
    wait("fixture.requests.length===1 && !document.querySelector('#save').disabled")
    assert js('fixture.requests[0]')=={'boot':'trs80','restart':False}
    assert js('fixture.active')=='gameboy'
    assert 'Saved. TRS-80' in js("document.querySelector('#message').textContent")
    js("fixture.fail=true;document.querySelector('[value=gameboy]').click();document.querySelector('#save').click()")
    wait("document.querySelector('#message').textContent==='Test save failure'")
    assert js('fixture.boot')=='trs80'
    assert not js("document.querySelector('#restart').disabled")
    js("fixture.fail=false;window.observedReconnect=null;reconnect=async(...args)=>{window.observedReconnect=args};document.querySelector('[value=trs80]').click();document.querySelector('#restart').click()")
    wait('window.observedReconnect!==null')
    assert js('fixture.requests.at(-1)')=={'boot':'trs80','restart':True}
    assert js('window.observedReconnect')==['trs80',123]
    assert js("document.querySelector('#restart').disabled")
    cdp('Emulation.setDeviceMetricsOverride',{'width':390,'height':844,'deviceScaleFactor':1,'mobile':True})
    assert js('document.documentElement.scrollWidth<=innerWidth')
    assert not errors,errors
    print('Launcher Chrome: saved boot choice, save without reboot, failure recovery, restart target/boot identity, mobile layout: PASS')
  finally:
   chrome.terminate()
   try:chrome.wait(timeout=10)
   except subprocess.TimeoutExpired:chrome.kill();chrome.wait()
if __name__=='__main__':main()
