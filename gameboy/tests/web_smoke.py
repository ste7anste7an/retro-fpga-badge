"""Test the actual Game Boy web client with Chrome and an API fixture."""
import base64,json,subprocess,tempfile,time,urllib.request
from pathlib import Path
from websockets.sync.client import connect
ROOT=Path(__file__).resolve().parents[1]
packet=bytes([1,3])+(ROOT/'build/demo-frame.bin').read_bytes()
FIXTURE=r"""
window.fixture={files:{'demo.gb':32768},keys:[],actions:[],volume:0,config:{ssid:'GameBoy-TEST',wifi_mode:'ap',sta_ssid:'',lcd:{sclk:42,mosi:41,cs:2,dc:9,rst:3,madctl:104}}};
fixture.packet=Uint8Array.from(atob('PACKET'),c=>c.charCodeAt(0));
window.fetch=async(url,o={})=>{
 const s=fixture;
 if(url==='/api/config'){if(o.method==='POST')s.config=JSON.parse(o.body);return new Response(JSON.stringify(s.config));}
 if(url==='/api/status')return new Response(JSON.stringify({rom:'Built-in demo',running:true,ready:true,fault:false,wifi_mode:'Access point',wifi_ip:'192.168.4.1',volume:s.volume}));
 if(url==='/api/screen')return new Response(s.packet);
 if(url==='/api/keys'){s.keys.push(o.body[0]);return new Response('OK');}
 if(url==='/api/audio'){s.volume=JSON.parse(o.body).volume;return new Response('OK');}
 if(url==='/api/action'){s.actions.push(JSON.parse(o.body));return new Response('OK');}
 if(url==='/api/roms')return new Response(JSON.stringify(Object.entries(s.files).map(([name,size])=>({name,size}))));
 if(url.startsWith('/api/roms/')&&o.method==='PUT'){s.files[url.split('/').pop()]=(await o.body.arrayBuffer()).byteLength;return new Response('OK');}
 return new Response('Not found',{status:404});
};
""".replace('PACKET',base64.b64encode(packet).decode())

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
                cdp("Emulation.setDeviceMetricsOverride", {"width":1280,"height":1100,"deviceScaleFactor":1,"mobile":False})
                cdp("Emulation.setScriptExecutionDisabled", {"value": False})
                cdp("Page.setBypassCSP", {"enabled": True})
                frame = cdp("Page.getFrameTree")["frameTree"]["frame"]["id"]
                html = (ROOT / "ESP/main/index.html").read_text()
                html = html.replace("<script>", "<script>" + FIXTURE, 1)
                cdp("Page.setDocumentContent", {"frameId": frame, "html": html})
                # Some managed Chrome builds leave document.write scripts inert.
                # Explicitly execute the exact embedded script in that case.
                if js("typeof fixture") == "undefined":
                    js(html.split("<script>", 1)[1].split("</script>", 1)[0])
                for _ in range(100):
                    if js("document.querySelector('#roms')?.options.length || 0") == 1:
                        break
                    time.sleep(.1)
                assert js("document.querySelector('#roms').options.length") == 1
                assert "SCLK 42, MOSI 41, CS 2, D/C 9, RESET 3, MADCTL 104" in js("document.querySelector('#lcdPins').textContent")
                js("document.querySelector('#roms').value='demo.gb';document.querySelector('#load').click()")
                time.sleep(.1)
                assert js("fixture.actions.at(-1)") == {'action':'load','name':'demo.gb'}
                def key(kind, code):
                    target = "document.querySelector('#screen')" if kind == 'keydown' else 'window'
                    js(target + ".dispatchEvent(new KeyboardEvent(" + json.dumps(kind) + "," + json.dumps({'code':code,'bubbles':True}) + "))")
                key('keydown','ArrowRight');key('keydown','KeyZ');time.sleep(.1)
                assert js("fixture.keys.at(-1)") == 17
                key('keyup','ArrowRight');time.sleep(.05)
                assert js("fixture.keys.at(-1)") == 16, (errors,js("({keys:fixture.keys,held:Array.from(held),view:[innerWidth,innerHeight],msg:document.querySelector('#message').textContent})"))
                js("window.dispatchEvent(new Event('blur'))");time.sleep(.05)
                assert js("fixture.keys.at(-1)") == 0
                js("""document.querySelector('[data-bit="4"]').scrollIntoView({block:'center'})""")
                box = js("""(()=>{const b=document.querySelector('[data-bit="4"]').getBoundingClientRect();return {x:b.x+b.width/2,y:b.y+b.height/2};})()""")
                cdp('Input.dispatchMouseEvent', {'type':'mousePressed','button':'left','buttons':1,'clickCount':1,**box})
                time.sleep(.05)
                assert js("fixture.keys.at(-1)") == 16, (errors,js("({keys:fixture.keys,held:Array.from(held),view:[innerWidth,innerHeight],msg:document.querySelector('#message').textContent})"))
                cdp('Input.dispatchMouseEvent', {'type':'mouseReleased','button':'left','buttons':0,'clickCount':1,**box})
                time.sleep(.05)
                assert js("fixture.keys.at(-1)") == 0
                js("document.querySelector('#volume').value=50;document.querySelector('#volume').dispatchEvent(new Event('input'))")
                time.sleep(.2)
                assert js("fixture.volume") == 50
                js("document.querySelector('#mute').click()");time.sleep(.1)
                assert js("fixture.volume") == 0
                upload=Path(profile)/'test cart.gb';upload.write_bytes((ROOT/'roms/demo.gb').read_bytes())
                cdp('DOM.enable');doc=cdp('DOM.getDocument')
                node=cdp('DOM.querySelector',{'nodeId':doc['root']['nodeId'],'selector':'#file'})
                cdp('DOM.setFileInputFiles',{'nodeId':node['nodeId'],'files':[str(upload)]})
                js("document.querySelector('#upload').requestSubmit()");time.sleep(.2)
                assert js("fixture.files['test_cart.gb']") == 32768
                js("document.querySelector('#demo').click()");time.sleep(.1)
                assert js("fixture.actions.at(-1).action") == 'demo'
                js("document.querySelector('#wifiMode').value='sta';document.querySelector('#wifiMode').dispatchEvent(new Event('change'));document.querySelector('[name=sta_ssid]').value='Home';document.querySelector('[name=sta_password]').value='testpass123';document.querySelector('#configuration').requestSubmit()")
                time.sleep(.1)
                assert js("fixture.config.sta_ssid") == 'Home'
                js("poll=()=>{}");time.sleep(.2)
                js("render(fixture.packet)")
                pixels=js("Array.from(context.getImageData(0,0,160,144).data)")
                source=(ROOT/'build/demo-frame.bin').read_bytes()
                palette=[(155,188,15),(139,172,15),(48,98,48),(15,56,15)]
                for i in range(23040):
                    color=palette[(source[i//4]>>((i%4)*2))&3]
                    assert pixels[i*4:i*4+4] == [*color,255], i
                assert not errors, errors
                image = js("document.querySelector('#screen').toDataURL('image/png')")
                (ROOT / "build").mkdir(exist_ok=True)
                (ROOT / "build/web-screen.png").write_bytes(base64.b64decode(image.split(",", 1)[1]))
                print("Game Boy browser: real-core framebuffer pixels, ROM upload/play/demo, held keys, touch controls, volume/mute and Wi-Fi settings: PASS")
        finally:
            chrome.terminate()
            chrome.wait(timeout=10)


if __name__ == "__main__":
    main()
