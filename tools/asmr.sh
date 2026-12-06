#!/bin/bash
# usage: asmr.sh FILE START END  -> asm lines with START <= addr < END (hex, no 0x)
python3 -c '
import sys,re
s,e=int(sys.argv[2],16),int(sys.argv[3],16)
for l in open(sys.argv[1]):
    m=re.match(r"^([0-9a-f]{8}):\t[0-9a-f ]+\t(.*)",l)
    if m and s<=int(m.group(1),16)<e: print(m.group(1),m.group(2))
' "$@"
