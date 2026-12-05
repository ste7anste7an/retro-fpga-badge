"""Exercise the embedded browser client using Chrome and an in-page API fixture.
Uses the workspace ESP-IDF Python's websockets package. No badge is required.
This verifies UI behavior; ESP Wi-Fi/HTTP runtime still needs hardware testing.
"""
import base64
import json
import re
from pathlib import Path
import subprocess
import tempfile
import time
import urllib.request
from websockets.sync.client import connect

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = r"""
window.fixture={files:{'demo.cas':[0,165,1]},keys:[],actions:[],config:{
 sclk:41,mosi:42,cs:9,dc:3,rst:2,madctl:40,ssid:'TRS80-TEST',wifi_mode:'ap',sta_ssid:''},debugActions:[],debugReads:0,paused:false,pc:16384,matrices:[],keyDelay:0,volume:0,volumePosts:[],audioDelay:0};
window.fetch=async(url,o={})=>{
 const s=window.fixture;
 if(url==='/api/audio'){
  const d=JSON.parse(o.body);s.volumePosts.push(d.volume);
  if(s.audioDelay)await new Promise(r=>setTimeout(r,s.audioDelay));
  s.volume=d.volume;return new Response(JSON.stringify({volume:s.volume,gain:Math.round(s.volume*255/100)}));
 }
 if(url==='/api/config'){
  if(o.method==='POST')s.config=JSON.parse(o.body);
  return new Response(JSON.stringify(s.config));
 }
 if(url.startsWith('/api/debug')){
  if(o.method==='POST'){
   const d=JSON.parse(o.body);s.debugActions.push(d);
   if(d.action==='pause')s.paused=true;
   if(d.action==='resume'||d.action==='disable')s.paused=false;
   if(d.action==='step'){s.paused=true;s.pc+=2;}
   return new Response('OK');
  }
  s.debugReads++;return new Response(JSON.stringify({paused:s.paused,running:true,breakpoint:0,break_enabled:false,memory_address:16384,memory:'3E42C9'+'00'.repeat(253),
   registers:{PC:s.pc,SP:49136,AF:16896,BC:4660,DE:0,HL:0,IX:0,IY:0,AF2:0,BC2:0,DE2:0,HL2:0,IR:1,INT:0,HALT:0},
   disassembly:[{address:s.pc,bytes:'3E 42 ',text:'LD A,$42'}]}));
 }
 if(url==='/api/keys'){const b=Array.from(o.body);if(s.keyDelay)await new Promise(r=>setTimeout(r,s.keyDelay));s.matrices.push(b);return new Response('OK');}
 if(url==='/api/key'){s.keys.push(o.body);return new Response('OK');}
 if(url==='/api/action'){s.actions.push(JSON.parse(o.body));return new Response('OK');}
 if(url.startsWith('/api/files/')&&o.method==='PUT'){
  s.files[url.split('/').pop()]=Array.from(new Uint8Array(await o.body.arrayBuffer()));return new Response('OK');
 }
 if(url==='/api/files')return new Response(JSON.stringify(Object.entries(s.files).map(([name,b])=>({name,size:b.length}))));
 if(url==='/api/status')return new Response(JSON.stringify({model:'Model I / Level II 1.3',running:true,flash_used:6,flash_total:6000000,tape_status:0,tape:'Stopped',audio_volume:s.volume}));
 if(url==='/api/screen'){
  const b=new Uint8Array(1025);b.fill(32,0,1024);b.set([82,69,65,68,89]);return new Response(b);
 }
 return new Response('Not found',{status:404});
};
"""


def main():
    errors = []
    with tempfile.TemporaryDirectory(prefix="trs80-browser-") as profile:
        chrome = subprocess.Popen(["/opt/google/chrome/chrome", "--headless", "--no-sandbox",
                                   "--disable-gpu", "--no-first-run", "--remote-debugging-port=0",
                                   "--user-data-dir=" + profile, "--window-size=1280,1100", "about:blank"],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            port_file = Path(profile) / "DevToolsActivePort"
            for _ in range(100):
                if port_file.exists():
                    break
                time.sleep(.1)
            port = int(port_file.read_text().splitlines()[0])
            pages = json.load(urllib.request.urlopen(f"http://127.0.0.1:{port}/json/list"))
            with connect(pages[0]["webSocketDebuggerUrl"]) as ws:
                counter = 0

                def cdp(method, params=None):
                    nonlocal counter
                    counter += 1
                    ws.send(json.dumps({"id": counter, "method": method, "params": params or {}}))
                    while True:
                        msg = json.loads(ws.recv(timeout=10))
                        if msg.get("method") == "Runtime.exceptionThrown":
                            errors.append(msg)
                        if msg.get("id") == counter:
                            assert "error" not in msg, msg
                            return msg.get("result", {})

                def js(expr):
                    r = cdp("Runtime.evaluate", {"expression": expr, "returnByValue": True, "awaitPromise": True})
                    assert "exceptionDetails" not in r, r
                    return r.get("result", {}).get("value")

                cdp("Runtime.enable")
                cdp("Page.enable")
                cdp("Emulation.setScriptExecutionDisabled", {"value": False})
                cdp("Page.setBypassCSP", {"enabled": True})
                frame = cdp("Page.getFrameTree")["frameTree"]["frame"]["id"]
                html = (ROOT / "ESP/main/trs80/index.html").read_text()
                html = html.replace("<script>", "<script>" + FIXTURE, 1)
                cdp("Page.setDocumentContent", {"frameId": frame, "html": html})
                # Some managed Chrome builds leave document.write scripts inert.
                # Explicitly execute the exact embedded script in that case.
                if js("typeof fixture") == "undefined":
                    js(html.split("<script>", 1)[1].split("</script>", 1)[0])
                for _ in range(100):
                    if js("document.querySelector('#fileList')?.options.length || 0") == 1:
                        break
                    time.sleep(.1)
                assert js("document.querySelector('#fileList').options.length") == 1, (errors, js("document.querySelector('#message').textContent"), js("typeof fixture"), js("document.body.innerText.slice(0,2000)"))
                assert js("document.querySelector('[name=sclk]').value") == "41"
                js("document.querySelector('#text').value='PRINT 2+2';document.querySelector('#typing').requestSubmit()")
                time.sleep(.1)
                assert js("fixture.keys") == ["PRINT 2+2\r"]
                def key_event(kind, key, code, repeat=False):
                    target = "document.querySelector('#screen')" if kind == 'keydown' else 'window'
                    js(target + ".dispatchEvent(new KeyboardEvent(" + json.dumps(kind) + "," + json.dumps({'key':key,'code':code,'repeat':repeat,'bubbles':True}) + "))")
                key_event('keydown','ArrowLeft','ArrowLeft')
                key_event('keydown',' ','Space')
                key_event('keydown','Shift','ShiftLeft')
                time.sleep(.1)
                assert js("fixture.matrices.at(-1)") == [0,0,0,0,0,0,160,1]
                counts = js("(()=>{const n=fixture.matrices.length;document.querySelector('#screen').dispatchEvent(new KeyboardEvent('keydown',{key:'ArrowLeft',code:'ArrowLeft',repeat:true,bubbles:true}));return [n,fixture.matrices.length];})()")
                assert counts[0] == counts[1]
                key_event('keyup','ArrowLeft','ArrowLeft')
                time.sleep(.05)
                assert js("fixture.matrices.at(-1)") == [0,0,0,0,0,0,128,1]
                key_event('keyup',' ','Space')
                key_event('keyup','Shift','ShiftLeft')
                time.sleep(.05)
                assert js("fixture.matrices.at(-1)") == [0]*8
                # Input transitions remain ordered even if each HTTP response is slow.
                js("fixture.keyDelay=80;fixture.matrices=[]")
                key_event('keydown','a','KeyA')
                key_event('keydown','b','KeyB')
                key_event('keyup','a','KeyA')
                key_event('keyup','b','KeyB')
                time.sleep(.5)
                assert js("fixture.matrices") == [[2,0,0,0,0,0,0,0],[6,0,0,0,0,0,0,0],[4,0,0,0,0,0,0,0],[0]*8]
                js("fixture.keyDelay=0")
                key_event('keydown','a','KeyA')
                renew_start = js("fixture.matrices.length")
                time.sleep(.6)
                assert js("fixture.matrices.length") > renew_start
                # A held key is renewed while there are no repeat events.
                assert js("fixture.matrices.at(-1)") == [2,0,0,0,0,0,0,0]
                js("window.dispatchEvent(new Event('blur'))")
                time.sleep(.05)
                assert js("fixture.matrices.at(-1)") == [0]*8
                assert js("Array.from(keyRows('Home'))") == [0,0,0,0,0,0,2,0]
                assert js("Array.from(keyRows(" + json.dumps('"') + "))") == [0,0,0,0,4,0,0,1]
                js("document.querySelector('#fileList').value='demo.cas';document.querySelector('#play').click()")
                time.sleep(.1)
                assert js("fixture.actions.at(-1)") == {"action": "play", "name": "demo.cas"}
                upload = Path(profile) / "upload.cas"
                upload.write_bytes(b"\0\xa5new")
                cdp("DOM.enable")
                doc = cdp("DOM.getDocument")
                node = cdp("DOM.querySelector", {"nodeId": doc["root"]["nodeId"], "selector": "#file"})
                cdp("DOM.setFileInputFiles", {"nodeId": node["nodeId"], "files": [str(upload)]})
                js("document.querySelector('#upload').requestSubmit()")
                time.sleep(.1)
                assert js("fixture.files['upload.cas']") == list(upload.read_bytes())
                js("document.querySelector('#configuration').requestSubmit()")
                time.sleep(.1)
                assert js("fixture.config.mosi") == 42
                assert js("document.querySelector('#volume').value") == '0'
                js("document.querySelector('#volume').value=35;document.querySelector('#volume').dispatchEvent(new Event('input'))")
                time.sleep(.2)
                assert js("fixture.volume") == 35
                assert js("document.querySelector('#volumeValue').textContent") == '35%'
                # A mute click must follow an in-flight slider update in order.
                js("fixture.audioDelay=80;sendVolume(75);document.querySelector('#mute').click()")
                time.sleep(.25)
                assert js("fixture.volume") == 0
                assert js("fixture.volumePosts.slice(-2)") == [75,0]
                assert js("document.querySelector('#volumeValue').textContent") == '0% (muted)'
                js("fixture.audioDelay=0")
                # Debugger has no background SPI/HTTP reads until explicitly enabled.
                time.sleep(1.2)
                assert js("fixture.debugReads") == 0
                assert js("document.querySelector('#debugControls').disabled")
                js("document.querySelector('#debugEnabled').click()")
                time.sleep(.1)
                js("document.querySelector('[data-debug=pause]').click()")
                time.sleep(.1)
                assert js("fixture.debugActions.at(-1).action") == "pause"
                assert "Paused" in js("document.querySelector('#debugState').textContent")
                js("document.querySelector('[data-debug=step]').click()")
                time.sleep(.1)
                assert js("fixture.pc") == 16386
                assert "LD A" in js("document.querySelector('#disassembly').textContent")
                assert "3E 42 C9" in js("document.querySelector('#memoryDump').textContent")
                js("document.querySelector('#debugEnabled').click()")
                time.sleep(.1)
                assert js("fixture.debugActions.at(-1).action") == "disable"
                assert not js("fixture.paused")
                reads = js("fixture.debugReads")
                time.sleep(1.2)
                assert js("fixture.debugReads") == reads
                js("document.querySelector('#instant').click()")
                time.sleep(.1)
                assert js("fixture.actions.at(-1).action") == "fastload"
                js("document.querySelector('#wifiMode').value='sta';document.querySelector('#wifiMode').dispatchEvent(new Event('change'));document.querySelector('[name=sta_ssid]').value='HomeTest';document.querySelector('[name=sta_password]').value='unittest123';document.querySelector('#configuration').requestSubmit()")
                time.sleep(.1)
                assert js("fixture.config.wifi_mode") == "sta"
                assert js("fixture.config.sta_ssid") == "HomeTest"
                assert js("Array.from(document.querySelector('#screen').getContext('2d').getImageData(0,0,320,240).data).some((v,i)=>i%4===1&&v>0)")
                # Freeze background painting, then inspect all 256 codes, aliases,
                # lowercase, graphics and 32-column even-address selection pixel by pixel.
                js("poll=()=>{}")
                time.sleep(.2)
                font_rows = [[int(v,16) for v in re.findall(r'0x[0-9a-f]+', line)]
                             for line in (ROOT / 'ESP/main/trs80/font.h').read_text().splitlines()
                             if '// ' in line and '{' in line]
                for wide in (False, True):
                    js("{const b=new Uint8Array(1025);for(let i=0;i<1024;i++)b[i]=i%256;b[1024]=" + str(8 if wide else 0) + ";renderScreen(b);}")
                    pixels = js("Array.from(ctx.getImageData(0,0,320,240).data)")
                    scale = 2 if wide else 1
                    for y in range(240):
                        for x in range(320):
                            on = False
                            if 24 <= y < 216:
                                row, cy = divmod(y-24,12)
                                col, cx = divmod(x,5*scale)
                                cx //= scale
                                code = (row*64+col*scale)%256
                                if code >= 128:
                                    on = bool(code & (1 << ((cy//4)*2 + (cx>=2))))
                                elif 2 <= cy < 9 and cx < 4:
                                    mapped = code+64 if code < 32 else code
                                    on = bool(font_rows[mapped-32][cy-2] & (8>>cx))
                            i = (y*320+x)*4
                            assert pixels[i:i+4] == ([114,255,130,255] if on else [0,0,0,255]), (wide,x,y)
                # Publication setup: wrong-size ROM rejected, raw 12 KiB upload/reboot.
                js("document.querySelector('#uploadSystemRom').click()")
                assert '12288-byte' in js("document.querySelector('#romMessage').textContent")
                js("{const dt=new DataTransfer();dt.items.add(new File([new Uint8Array(12288).fill(90)],'my-rom.bin'));document.querySelector('#systemRom').files=dt.files;document.querySelector('#uploadSystemRom').click();}")
                for _ in range(50):
                    if js("fixture.files['model1-level2.rom']?.length===12288"):break
                    time.sleep(.05)
                assert js("fixture.files['model1-level2.rom'].length")==12288
                assert js("fixture.files['model1-level2.rom'].every(b=>b===90)")
                assert not errors, errors
                image = js("document.querySelector('#screen').toDataURL('image/png')")
                (ROOT / "build").mkdir(exist_ok=True)
                (ROOT / "build/web-screen.png").write_bytes(base64.b64decode(image.split(",", 1)[1]))
                print("Browser UI: screen, typing, cassette upload, instant load, held keys/arrows/simultaneous keys/blur release/ordered input, debugger off/on, all 256 character codes, both widths, FPGA volume/mute and station settings: PASS")
        finally:
            chrome.terminate()
            chrome.wait(timeout=10)


if __name__ == "__main__":
    main()
