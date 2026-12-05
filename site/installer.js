import { ESPLoader, Transport } from 'https://unpkg.com/esptool-js@0.7.1/bundle.js';
const $=s=>document.querySelector(s);
const log=s=>{const box=$('#log');box.textContent+=String(s)+'\n';box.scrollTop=box.scrollHeight;};
let flashing=false;
export function validateManifest(m,mode){
 if(m.chip!=='ESP32-S3'||m.mode!==mode||!Array.isArray(m.parts))throw Error('Incorrect firmware manifest.');
 const expected=mode==='update'?[0x10000]:[0,0x8000,0x10000,0x210000];
 const limits=new Map([[0,0x8000],[0x8000,0x1000],[0x10000,0x200000],[0x210000,0x5f0000]]);
 if(m.parts.length!==expected.length)throw Error('Incorrect number of firmware parts.');
 m.parts.forEach((p,i)=>{
  if(p.offset!==expected[i]||!Number.isInteger(p.size)||p.size<1||p.size>limits.get(p.offset)||!/^[a-f0-9]{64}$/.test(p.sha256))throw Error('Invalid firmware range or checksum.');
 });
 return m;
}
function refresh(){const initial=$('#mode').value==='initial';$('#acknowledge').hidden=!initial;$('#install').disabled=flashing||(!navigator.serial)||(!isSecureContext)||(initial&&!$('#initialize').checked);}
$('#mode').onchange=refresh;$('#initialize').onchange=refresh;
if(!navigator.serial||!isSecureContext)$('#status').textContent='Use desktop Chrome or Edge over HTTPS (or localhost) for USB installation.';
refresh();
$('#install').onclick=async()=>{
 const mode=$('#mode').value;
 if(flashing||(mode==='initial'&&!$('#initialize').checked))return;
 flashing=true;refresh();$('#mode').disabled=true;$('#initialize').disabled=true;$('#log').textContent='';
 let transport;
 try{
  // Ask for the port during the user gesture, before asynchronous downloads.
  const port=await navigator.serial.requestPort();
  const response=await fetch(mode+'.json',{cache:'no-store'});if(!response.ok)throw Error('Could not fetch firmware manifest.');
  const manifest=validateManifest(await response.json(),mode),files=[];
  for(const part of manifest.parts){
   log('Checking '+part.path+'…');const r=await fetch(part.path,{cache:'no-store'});if(!r.ok)throw Error('Could not fetch '+part.path);
   const data=new Uint8Array(await r.arrayBuffer());
   const digest=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',data)),b=>b.toString(16).padStart(2,'0')).join('');
   if(data.length!==part.size||digest!==part.sha256)throw Error('Checksum mismatch: '+part.path);
   files.push({data,address:part.offset});
  }
  transport=new Transport(port,true);
  const terminal={clean:()=>{},write:s=>log(s),writeLine:s=>log(s)};
  const loader=new ESPLoader({transport,baudrate:460800,terminal});
  $('#status').textContent='Connecting to the badge…';await loader.main();
  if(loader.chip?.CHIP_NAME!=='ESP32-S3')throw Error('This firmware is only for the ESP32-S3 badge.');
  const size=await loader.detectFlashSize();if(size!=='8MB')throw Error('Expected the badge’s 8 MB flash, detected '+size+'.');
  await loader.writeFlash({fileArray:files,flashSize:'8MB',flashMode:'dio',flashFreq:'80m',eraseAll:false,compress:true,
   reportProgress:(file,written,total)=>{const percent=Math.round(written*100/total);$('#progress').value=percent;$('#status').textContent=`Writing file ${file+1}/${files.length}: ${percent}%`;}});
  await loader.after('hard_reset');$('#progress').value=100;
  $('#status').textContent='Installed and verified. Join the badge Wi-Fi and open http://192.168.4.1/ (or its existing station IP).';
  log('Done. The USB port is being released.');
 }catch(error){$('#status').textContent='Installation failed: '+error.message;log(error.stack||error.message);}
 finally{if(transport)try{await transport.disconnect();}catch{}flashing=false;$('#mode').disabled=false;$('#initialize').disabled=false;refresh();}
};
