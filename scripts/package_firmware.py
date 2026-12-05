#!/usr/bin/env python3
"""Export only built images and deterministic browser-installer manifests."""
from pathlib import Path
import hashlib,json,shutil
r=Path(__file__).resolve().parents[1];b=r/'combined/ESP/build';out=r/'site/firmware';out.mkdir(parents=True,exist_ok=True)
images=[('bootloader.bin',b/'bootloader/bootloader.bin',0,0x8000),('partitions.bin',b/'partition_table/partition-table.bin',0x8000,0x1000),('app.bin',b/'badge_emulators.bin',0x10000,0x200000)]
parts=[]
for name,source,offset,limit in images:
 data=source.read_bytes();assert 0<len(data)<=limit,(name,len(data));shutil.copyfile(source,out/name)
 parts.append(dict(path='firmware/'+name,offset=offset,size=len(data),sha256=hashlib.sha256(data).hexdigest()))
# The same SPIFFS name length and geometry as sdkconfig.defaults.
import subprocess,sys,os
subprocess.run([sys.executable,str(Path(os.environ['IDF_PATH'])/'components/spiffs/spiffsgen.py'),'0x5f0000',str(r/'gameboy/storage'),str(out/'storage.bin'),'--page-size','256','--block-size','4096','--obj-name-len','64','--meta-len','4','--use-magic','--use-magic-len'],check=True)
data=(out/'storage.bin').read_bytes();parts.append(dict(path='firmware/storage.bin',offset=0x210000,size=len(data),sha256=hashlib.sha256(data).hexdigest()))
base=dict(name='Retro FPGA Badge',version=(r/'VERSION').read_text().strip(),chip='ESP32-S3',flash_size='8MB')
for mode,selected in [('initial',parts),('update',[parts[2]])]:
 manifest={**base,'mode':mode,'parts':selected}
 (r/'site'/f'{mode}.json').write_text(json.dumps(manifest,indent=2)+'\n')
checks={}
for file in sorted(out.iterdir()):
 if file.is_file() and file.name!='SHA256SUMS':checks[file.name]=hashlib.sha256(file.read_bytes()).hexdigest()
(out/'SHA256SUMS').write_text(''.join(f'{digest}  {name}\n' for name,digest in checks.items()))
print('Packaged browser firmware:',out)
