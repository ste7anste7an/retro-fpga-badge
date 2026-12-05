"""Exercise the browser installer using a mock USB loader; no device writes."""
import base64,http.server,json,os,shutil,subprocess,tempfile,threading,time,urllib.request
from pathlib import Path
from websockets.sync.client import connect
ROOT=Path(__file__).resolve().parents[1]
MOCK='''
export class Transport{constructor(port){this.port=port}async disconnect(){window.disconnected++}}
export class ESPLoader{
 constructor(){this.chip={CHIP_NAME:window.testChip||'ESP32-S3'}}
 async main(){} async detectFlashSize(){return '8MB'}
 async writeFlash(o){if(!o.fileArray.every(f=>f.data instanceof Uint8Array))throw Error('wrong binary data type');window.writes.push({eraseAll:o.eraseAll,addresses:o.fileArray.map(f=>f.address)});o.reportProgress?.(0,100,100)}
 async after(){window.resets++}
}
'''
class Handler(http.server.SimpleHTTPRequestHandler):
 def __init__(self,*a,**kw):super().__init__(*a,directory=str(ROOT.parent),**kw)
 def log_message(self,*a):pass
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
threading.Thread(target=server.serve_forever,daemon=True).start()
chrome_bin=os.environ.get('CHROME') or shutil.which('google-chrome') or shutil.which('chromium') or '/opt/google/chrome/chrome'
errors=[]
with tempfile.TemporaryDirectory(prefix='retro-installer-chrome-') as profile:
 chrome=subprocess.Popen([chrome_bin,'--headless','--no-sandbox','--disable-gpu','--no-first-run','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 try:
  pf=Path(profile)/'DevToolsActivePort'
  for _ in range(100):
   if pf.exists():break
   time.sleep(.1)
  port=int(pf.read_text().splitlines()[0]);pages=json.load(urllib.request.urlopen(f'http://127.0.0.1:{port}/json/list'))
  page=next(p for p in pages if p['type']=='page')
  with connect(page['webSocketDebuggerUrl'],max_size=4*1024*1024) as ws:
   counter=0
   def cdp(method,params=None):
    global counter
    counter+=1;ident=counter;ws.send(json.dumps(dict(id=ident,method=method,params=params or {})))
    while True:
     m=json.loads(ws.recv(timeout=20))
     if m.get('method')=='Fetch.requestPaused':
      counter+=1;ws.send(json.dumps(dict(id=counter,method='Fetch.fulfillRequest',params={'requestId':m['params']['requestId'],'responseCode':200,'responseHeaders':[{'name':'Content-Type','value':'text/javascript'},{'name':'Access-Control-Allow-Origin','value':'*'}],'body':base64.b64encode(MOCK.encode()).decode()})));continue
     if m.get('method')=='Runtime.exceptionThrown':errors.append(m)
     if m.get('id')==ident:
      assert 'error' not in m,m
      return m.get('result',{})
   def js(code):
    v=cdp('Runtime.evaluate',dict(expression=code,returnByValue=True,awaitPromise=True));assert 'exceptionDetails' not in v,v
    return v.get('result',{}).get('value')
   def wait(code):
    for _ in range(200):
     if js(code):return
     time.sleep(.05)
    raise AssertionError((code,js("({url:location.href,ready:document.readyState,serial:!!navigator.serial,secure:isSecureContext,status:document.querySelector('#status')?.textContent,html:document.body?.innerHTML.slice(-400)})"),errors))
   cdp('Runtime.enable');cdp('Page.enable')
   cdp('Fetch.enable',{'patterns':[{'urlPattern':'https://unpkg.com/esptool-js@0.7.1/bundle.js'}]})
   cdp('Page.addScriptToEvaluateOnNewDocument',{'source':"window.writes=[];window.disconnected=0;window.resets=0;Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>({})}});"})
   url=f'http://127.0.0.1:{server.server_port}/{ROOT.name}/site/index.html'
   cdp('Page.navigate',{'url':url});wait("document.querySelector('#install') && !document.querySelector('#install').disabled")
   js("document.querySelector('#install').click()")
   wait("document.querySelector('#status').textContent.startsWith('Installed and verified')")
   assert js('writes')==[{'eraseAll':False,'addresses':[65536]}]
   wait('disconnected===1');assert js('resets')==1
   js("document.querySelector('#mode').value='initial';document.querySelector('#mode').dispatchEvent(new Event('change'))")
   assert js("document.querySelector('#install').disabled")
   js("document.querySelector('#initialize').click();document.querySelector('#install').click()")
   wait('writes.length===2 && disconnected===2')
   assert js('writes[1]')=={'eraseAll':False,'addresses':[0,32768,65536,2162688]}
   # Reject a different ESP family before any flash write.
   js("window.testChip='ESP32';document.querySelector('#mode').value='update';document.querySelector('#mode').dispatchEvent(new Event('change'));document.querySelector('#install').click()")
   wait("document.querySelector('#status').textContent.includes('only for the ESP32-S3')")
   assert js('writes.length')==2
   # Bad hashes are rejected before the serial loader is used.
   js("window.testChip='ESP32-S3';window.nativeFetch=window.fetch;window.fetch=async(...args)=>{const r=await nativeFetch(...args);if(args[0]==='update.json'){const m=await r.json();m.parts[0].sha256='0'.repeat(64);return new Response(JSON.stringify(m))}return r};document.querySelector('#install').click()")
   wait("document.querySelector('#status').textContent.includes('Checksum mismatch')")
   assert js('writes.length')==2
   cdp('Emulation.setDeviceMetricsOverride',{'width':390,'height':844,'deviceScaleFactor':1,'mobile':True})
   assert js('document.documentElement.scrollWidth<=innerWidth')
   assert not errors,errors
   print('Browser installer: app-only update, explicit storage acknowledgement, initial offsets, no full erase, binary data, wrong-chip/hash rejection, USB release and mobile layout: PASS')
 finally:
  chrome.terminate();chrome.wait(timeout=10);server.shutdown();server.server_close()
