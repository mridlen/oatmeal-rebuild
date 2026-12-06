#!/bin/bash
# Wrapper: run oathost under the dedicated Wine prefix. Linux paths are converted automatically.
# usage: oat.sh info | params FILE PROG OUT.tsv | sweep FILE PROG STEPS OUT.tsv | render FILE PROG EVENTS OUT.wav [SR] [TAIL]
export WINEPREFIX=~/re/oatmeal/wineprefix WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
DLL="${OATMEAL_DLL:-/home/mridlen/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack/Oatmeal.dll}"
args=()
for a in "$@"; do
  if [[ "$a" == /* || "$a" == ./* || "$a" == ../* || ( "$a" == *.* && "$a" != *[0-9].[0-9]* ) ]]; then
    case "$a" in /*) ;; *) a="$PWD/$a";; esac
    args+=("Z:${a//\//\\}")
  else args+=("$a"); fi
done
cd "$(dirname "$DLL")" && exec wine ~/re/oatmeal/harness/oathost.exe "Z:${DLL//\//\\}" "${args[@]}"
