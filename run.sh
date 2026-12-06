#!/bin/bash
# usage: run.sh Script.java [args...]   (read-only on project)
s=$1; shift
~/tools/ghidra/ghidra/support/analyzeHeadless ~/re/oatmeal/project Oatmeal -process Oatmeal.dll -noanalysis \
  -scriptPath ~/re/oatmeal/scripts -postScript "$s" "$@" > ~/re/oatmeal/out/last.log 2>&1 || { tail -30 ~/re/oatmeal/out/last.log; exit 1; }
grep -E "ERROR|Exception" ~/re/oatmeal/out/last.log | head
