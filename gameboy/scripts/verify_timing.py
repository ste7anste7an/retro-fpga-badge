#!/usr/bin/env python3
"""Reject an unconstrained or failing final Supra result before publishing bits."""
from pathlib import Path
import re,sys
log=Path(sys.argv[1]).read_text()
assert re.search(r'Total 0 fatals, 0 errors',log),'Supra errors'
last=log.split('=== User constraints ===')[-1]
clocks=re.findall(r'User constraint:\s+([0-9.]+)MHz, Fmax:\s+([0-9.]+)MHz, Clock:\s+(\S+)',last)
assert len(clocks)>=3 and any(name.rstrip(',')=='gb_clk' for _,_,name in clocks),'Game Boy clock missing'
for target,actual,name in clocks:assert float(actual)>=float(target),(name,target,actual)
slacks=re.findall(r'Worst\s+(?:setup|hold):\s+(-?[0-9.]+)',last)
assert slacks and all(float(v)>=0 for v in slacks),('Timing violation',slacks)
coverage=re.findall(r'User constraints covered[^\n]*coverage:\s+([0-9.]+)%',last)
assert coverage and float(coverage[-1])>=99,('Incomplete clock coverage',coverage)
print('All three FPGA clock domains constrained; setup/hold and coverage checks passed')
