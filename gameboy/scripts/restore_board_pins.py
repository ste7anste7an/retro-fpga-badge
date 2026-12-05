#!/usr/bin/env python3
"""Restore AGM locations after compiling with an Intel front-end placeholder."""
from pathlib import Path
import re,sys
p=Path(sys.argv[1]);board=(p/'board.qsf').read_text()
pins=dict((name,pin) for pin,name in re.findall(r'set_location_assignment PIN_(\d+) -to (\S+)',board))
qsf=(p/'rtl.qsf').read_text()
qsf='\n'.join(line for line in qsf.splitlines() if not line.startswith('set_location_assignment'))+'\n'+board
(p/'rtl.qsf').write_text(qsf)
lines=(p/'rtl.pin').read_text().splitlines();seen=set()
for i,line in enumerate(lines):
 parts=line.split(':')
 if len(parts)>2 and parts[0].strip() in pins:
  name=parts[0].strip();parts[1]=' '+pins[name].ljust(10);lines[i]=':'.join(parts);seen.add(name)
assert set(pins)<=seen,set(pins)-seen
(p/'rtl.pin').write_text('\n'.join(lines)+'\n')
print('Restored',len(pins),'AG10KL144H board pad assignments for Supra')
