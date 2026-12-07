#!/bin/bash
# Rebuild the engine and run every DLL comparison suite. Exit status != 0 if anything fails.
#   ./run_tests.sh          native build (engine/build): Linux or macOS
#   ./run_tests.sh win      the MinGW Windows build (build-win), run under Wine
#   OAT_RUN="arch -x86_64" ./run_tests.sh     macOS: run every test binary through a prefix (the Intel slice of a
#                           universal build under Rosetta); OAT_NOBUILD=1 skips the cmake step (CI builds separately)
# Data: ref/ (DLL references), assets/ (factory bank + skins; else the original pack folder)
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); E=$ROOT/engine; rc=0
export OAT_ROOT=$ROOT
PACK=$ROOT/assets; [ -f "$PACK/oatmealprs.dat" ] || PACK="$HOME/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack"
BK=$PACK/oatmealprs.dat; SK="$PACK/oatmeal skins"; export OAT_PACK=$PACK
OS=$(uname -s); MODE=${1:-native}
wrap() {   # $1 = folder for wrapper scripts, $2 = command prefix, $3 = binary folder, $4 = suffix
  mkdir -p "$1"
  for t in osc_vs_dll voice_vs_dll preset_vs_dll param_vs_dll oatrender random_vs_dll clap_host_test clap_gui_test; do
    if [ "$2" = wine ]; then   # Wine prints CRLF
      printf '#!/bin/sh\n%s %s "$@" | LC_ALL=C tr -d "\\r"\n' "$2" "$3/$t$4" > "$1/$t"
    else
      printf '#!/bin/sh\nexec %s %s "$@"\n' "$2" "$3/$t$4" > "$1/$t"
    fi
    chmod +x "$1/$t"
  done
}
if [ "$MODE" = win ]; then
  export WINEDEBUG=-all
  BD=$E/build-win
  [ -n "${OAT_NOBUILD:-}" ] || { cmake -S $E -B $BD -DCMAKE_TOOLCHAIN_FILE=$E/cmake/mingw64.cmake -DCMAKE_BUILD_TYPE=Release >/dev/null &&
    cmake --build $BD -j >/dev/null || exit 1; }
  wrap $BD/wrap wine $BD .exe; B=$BD/wrap; NULL=NUL
  CLAP=$BD/Oatmeal64.clap; VST3=$BD/Release/Oatmeal64.vst3; VAL="wine $ROOT/tools/vst3validator/build-win/bin/validator.exe"
else
  BD=$E/build
  [ -n "${OAT_NOBUILD:-}" ] || { cmake -S $E -B $BD -DCMAKE_BUILD_TYPE=Release >/dev/null && cmake --build $BD -j >/dev/null || exit 1; }
  B=$BD; NULL=/dev/null
  if [ -n "${OAT_RUN:-}" ]; then wrap $BD/wrap "$OAT_RUN" $BD ""; B=$BD/wrap; fi
  if [ "$OS" = Darwin ]; then
    CLAP=$BD/Oatmeal64.clap/Contents/MacOS/Oatmeal64; VST3=$BD/Oatmeal64.vst3; VAL=$ROOT/tools/vst3validator/build/bin/validator
    [ -x "$VAL" ] || VAL=$ROOT/tools/vst3validator/build/bin/Release/validator
  else
    CLAP=$BD/Oatmeal64.clap; VST3=$BD/Release/Oatmeal64.vst3; VAL=$ROOT/tools/vst3validator/build/bin/Release/validator
  fi
  [ -n "${OAT_RUN:-}" ] && VAL="$OAT_RUN $VAL"
fi
# the plugin finds the bank / skins next to itself (CLAP) or in the VST3 bundle's Resources
CLAPRES=$(dirname "$CLAP"); [ "$OS" = Darwin ] && [ "$MODE" != win ] && CLAPRES=$(dirname "$CLAPRES")/Resources
mkdir -p "$CLAPRES" "$VST3/Contents/Resources"; cp "$BK" "$CLAPRES/"; cp "$BK" "$VST3/Contents/Resources/"

(cd $ROOT && $B/osc_vs_dll ref/tables ref/dsp | tail -1 | sed 's/^/osc: /') || rc=1
for d in $ROOT/ref/env $ROOT/ref/p1/*/ $ROOT/ref/p2/*/ $ROOT/ref/p3/*/ $ROOT/ref/p4/*/ $ROOT/ref/p5/*/ $ROOT/ref/p6/*/; do
  d=${d%/}; cases=$(cd $d && ls *.omp 2>/dev/null | sed 's/.omp//')
  [ -z "$cases" ] && continue
  res=$(cd $d && $B/voice_vs_dll . $cases) || rc=1
  echo "$res" | grep -E 'FAIL' | sed "s|^|${d#$ROOT/ref/}: |"
  echo "${d#$ROOT/ref/}: $(echo "$res" | tail -1) ($(echo $cases | wc -w | tr -d ' ') cases)"
done
for d in $ROOT/ref/p7 $ROOT/ref/p7/synth; do   # preset loading vs the original's setChunk/getChunk
  res=$($B/preset_vs_dll $d) || rc=1
  echo "$res" | grep -E '^FAIL' | sed "s|^|${d#$ROOT/ref/}: |"
  echo "${d#$ROOT/ref/}: $(echo "$res" | tail -1) ($(echo "$res" | grep -o '^[0-9]* files ([0-9]* programs)'))"
done
for c in "setdiff_init.txt -:0" "setdiff_fac7.txt $BK:7" "setdiff_fac33.txt $BK:33"; do   # parameters vs setParameter
  f=${c%% *}; a=${c#* }; res=$($B/param_vs_dll $ROOT/ref/p8/$f ${a%:*} ${a##*:}) || rc=1; echo "p8/${res#$ROOT/ref/p8/}"
done
res=$($B/param_vs_dll --get $ROOT/ref/p8/sweep_init.tsv 1001) || rc=1; echo "$res" | tail -2 | sed "s|$ROOT/ref/||"
P=$ROOT/ref/p5/reverb/angles0   # renders with parameter overrides (Synth, as the plugin) vs the DLL
for a in $ROOT/ref/p8/render/*.args; do
  n=$(basename $a .args); res=$(OAT_REF=${a%.args}.wav $B/oatrender $P.omp 0 $P.evt $NULL 1 $(cat $a)) || { rc=1; res="FAIL $res"; }
  echo "p8/render/$n: $res"
done
# Random patch (FUN_10017450 + table helpers) vs the DLL (harness "rndfn" / "random", MT seeded with init_genrand)
R=$ROOT/ref/p8/random
res=$($B/random_vs_dll helpers $R/rf 0.6) || rc=1; echo "random helpers: $(echo "$res" | grep -c ' ok ')/18 ok"
for f in $R/no_*.bin $R/yes_*.bin; do
  n=$(basename $f .bin); seed=${n#*_}; y=; [ "${n%%_*}" = yes ] && y=1
  # without x87 (arm64: long double = double) a few generated patches differ from the original's (still valid):
  # reported, not a failure
  if [ "$(uname -m)" = arm64 ] && [ -z "${OAT_RUN:-}" ] || [ "$(uname -m)" = aarch64 ]; then
    res=$(RVD_YES=$y $B/random_vs_dll random $f $seed 44100)
  else
    res=$(RVD_YES=$y $B/random_vs_dll random $f $seed 44100) || rc=1
  fi
  echo "random $n: $(echo "$res" | grep -c ' ok ')/$(echo "$res" | wc -l | tr -d ' ') records exact"
done
# The plugin as a host loads it: render (+ state round trip), and on Linux/Windows compared with the Linux plugin
T=$(mktemp -d)
$B/clap_host_test "$CLAP" $T/p.wav >$T/host.txt 2>&1 || { rc=1; echo "plugin host test FAILED"; cat $T/host.txt; }
grep -q 'max diff 0 ' $T/host.txt && echo "plugin: renders, state round trip identical" || { rc=1; echo "plugin: state round trip DIFFERS"; }
if [ "$MODE" = win ] && [ -x $E/build/clap_host_test ]; then
  $E/build/clap_host_test $E/build/Oatmeal64.clap $T/l.wav >/dev/null 2>&1
  if cmp -s $T/p.wav $T/l.wav; then echo "win plugin: render identical to the Linux plugin"; else echo "win plugin: render DIFFERS"; rc=1; fi
fi
# GUI: knob drag, page switch, waveform drawing + menu, random patch (Linux also save bank through a stand-in dialog)
if [ -d "$SK" ]; then
  res=
  if [ "$MODE" = win ]; then
    command -v xvfb-run >/dev/null && res=$(OATMEAL_SKIN="$SK/default.oms" timeout 300 xvfb-run -a -s "-screen 0 1024x768x24" \
      $B/clap_gui_test "$CLAP" $T/g 2>/dev/null | grep 'GUI test')
  elif [ "$OS" = Darwin ]; then
    [ -n "${OAT_SHOTS:-}" ] && mkdir -p "$(dirname "$OAT_SHOTS")"
    res=$(OATMEAL_SKIN="$SK/default.oms" $B/clap_gui_test "$CLAP" ${OAT_SHOTS:-$T/g} 2>&1 | grep 'GUI test')
  elif command -v xvfb-run >/dev/null; then
    mkdir $T/bin; printf '#!/bin/sh\necho "$FAKE_DIALOG_OUT"\n' > $T/bin/zenity; chmod +x $T/bin/zenity
    res=$(PATH=$T/bin:$PATH FAKE_DIALOG_OUT=$T/t.omb OATMEAL_SKIN="$SK/default.oms" xvfb-run -a -s "-screen 0 800x600x24" \
          $B/clap_gui_test "$CLAP" $T/g | tail -1)
  fi
  [ -n "$res" ] && { echo "gui: $res"; case "$res" in *passed*) ;; *) rc=1;; esac; }
fi
rm -rf $T
# Steinberg's VST3 validator (tools/vst3validator) on the self-contained VST3 bundle
if [ -e "$(echo $VAL | awk '{print $NF}')" ]; then
  res=$($VAL "$VST3" 2>&1 | tr -d '\r' | grep 'Result:') || true
  echo "vst3 validator: ${res:-did not run}"; case "$res" in *" 0 tests failed"*) ;; *) rc=1;; esac
fi
exit $rc
