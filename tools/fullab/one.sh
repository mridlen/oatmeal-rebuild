#!/bin/bash
# one.sh FILE PROGRAM OUTDIR -> one TSV line: file, program, name, DLL result, engine result
# The DLL renders under Wine (OAT_BPM=120, as the engine's default tempo); differing engine renders are kept in OUTDIR.
f=$1; p=$2; out=$3; R=$(cd "$(dirname "$0")/../.." && pwd)
id=$(basename "$f" | tr -c 'A-Za-z0-9_\n-' '_')_$p; tmp=$(mktemp -d)
d=$(OAT_BPM=120 $R/oat.sh render "$f" $p $R/tools/fullab/phrase.evt $tmp/ref.wav ${OAT_SR:-44100} 2 2>/dev/null | tr -d '\r' | tail -1)
if [ -s $tmp/ref.wav ]; then
  e=$(OAT_REF=$tmp/ref.wav OAT_KEEP=$out/$id.new.wav $R/engine/build/oatrender "$f" $p $R/tools/fullab/phrase.evt /dev/null 2 2>&1 | tail -1)
  [ -f $out/$id.new.wav ] && mv $tmp/ref.wav $out/$id.ref.wav
else e="no reference"; fi
printf '%s\t%s\t%s\t%s\n' "$f" "$p" "$d" "$e"
rm -rf $tmp
