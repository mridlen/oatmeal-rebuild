#!/bin/bash
# usage: dis.sh START END  (hex addresses, no 0x) -> compact disassembly from out/full.asm
awk -v s="$1" -v e="$2" 'BEGIN{s=tolower(s);e=tolower(e)} {a=substr($1,1,8)} a>=s && a<=e && $0 !~ /\tnop$/ {print substr($0,1,10) substr($0,33)}' ~/re/oatmeal/out/full.asm
