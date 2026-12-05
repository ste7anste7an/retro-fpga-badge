"""Exercise gamepad configuration and button learning in Chrome."""
import json,subprocess,tempfile,time,urllib.request
from pathlib import Path
from websockets.sync.client import connect
ROOT=Path(__file__).resolve().parents[1]
FIXTURE=r"""
window.fixture={enabled:false,gpio:21,brightness:100,inverted:false,active:false,conflict:false};
window.saved=[];window.fail=false;
window.fetch=async(url,o={})=>{
 if(url!='/api/backlight')return new Response('Not found',{status:404});
 if(o.method==='POST'){
  if(window.fail)return new Response('Test save failure',{status:500});
  const b=JSON.parse(o.body);saved.push(b);Object.assign(fixture,b);fixture.active=b.enabled;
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
    html=(ROOT.parent/'shared/backlight.html').read_text().replace('<script>','<script>'+FIXTURE,1)
    cdp('Page.setDocumentContent',{'frameId':frame,'html':html})
    if js('typeof api')=='undefined':js(html.split('<script>',1)[1].split('</script>',1)[0])
    def wait(code):
     for _ in range(50):
      if js(code):return
      time.sleep(.05)
     raise AssertionError(code)
    wait("!document.querySelector('#save').disabled")
    assert js("document.querySelector('#gpio').value")=='21'
    assert js("document.querySelector('#enabled').checked")==False
    js("$('#brightness').value='35';$('#brightness').dispatchEvent(new Event('input'))")
    assert js("$('#percent').textContent")=='35%'
    assert js('saved.length')==0
    js("$('#enabled').checked=true;$('#gpio').value='47';$('#inverted').checked=true;$('#save').click()")
    wait('saved.length===1 && !document.querySelector("#save").disabled')
    assert js('saved[0]')==dict(enabled=True,gpio=47,brightness=35,inverted=True)
    assert 'active' in js("$('#status').textContent")
    js("window.fail=true;$('#brightness').value='0';$('#save').click()")
    wait('document.querySelector("#message").textContent.includes("Test save failure")')
    assert js('saved.length')==1
    assert js("$('#save').disabled")==False
    js("window.fail=false;$('#enabled').checked=false;$('#save').click()")
    wait('saved.length===2')
    assert js('saved[1].enabled')==False
    assert not errors,errors
    print('Backlight web: disabled default, explicit save, PWM/polarity fields, failed save and disable: PASS')
  finally:
   chrome.terminate();chrome.wait(timeout=10)
if __name__=='__main__':main()
