#!/bin/bash
# Build Oatmeal64 by Fuzzpilz in every format from the same code:
#   Oatmeal64.vst3      self-contained VST3 bundle (clap-wrapper's VST3 layer compiled in; bank + skins in
#                       Contents/Resources), no separate .clap needed
#   Oatmeal64.clap      native CLAP (bank + skins next to it; a bundle with Resources on macOS)
#   Oatmeal64.component Audio Unit v2, macOS only (GarageBand, Logic)
#   ./build_plugin.sh            Linux build (engine/build)
#   ./build_plugin.sh install    ... and install to ~/.vst3 and ~/.clap
#   ./build_plugin.sh linux      ... and package -> dist/Oatmeal64-linux-x86_64(.zip)
#   ./build_plugin.sh win        64-bit Windows build (MinGW-w64, cmake/mingw64.cmake) -> dist/Oatmeal64-win64(.zip)
#   ./build_plugin.sh mac        on macOS: universal (arm64 + x86_64) build of everything (tests too), ad-hoc signed
#                                bundles -> dist/Oatmeal64-macos(.zip)  (CI: .github/workflows/macos.yml)
# Every package carries the original manual ("Oatmeal Manual"), the bank collection and README.txt (install + credits).
# Needs ../third_party/{clap 1.2.11, clap-wrapper v0.18.0, vst3sdk v3.8.0_build_66, macOS: AudioUnitSDK AudioUnitSDK-1.1.0} (see NOTES.md, phase 8).
set -e
E=$(cd "$(dirname "$0")" && pwd); ROOT=$(dirname "$E")
PACK=$ROOT/assets; [ -f "$PACK/oatmealprs.dat" ] || PACK="$HOME/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack"
N=Oatmeal64

resources() {   # $1 = a folder: copy the factory bank and the skins into it
  mkdir -p "$1"; cp "$PACK/oatmealprs.dat" "$1/"
  rm -rf "$1/oatmeal skins"; cp -r "$PACK/oatmeal skins" "$1/"
}

extras() {   # $1 = package folder, $2 = install notes: manual (required), banks, README
  local D=$1
  [ -f "$PACK/oatmeal manual/oatmeal.html" ] || { echo "the manual is missing ($PACK/oatmeal manual)" >&2; exit 1; }
  mkdir -p "$D/Oatmeal Manual"
  cp "$PACK/oatmeal manual/"{oatmeal.html,style.css,gui.png,lfoe.png,midipg.png,vstlogo.png} "$D/Oatmeal Manual/"
  mkdir -p "$D/Banks"; cp -r "$PACK/oatmeal banks/." "$D/Banks/"; cp "$PACK/BLANK.omb" "$D/Banks/"
  { cat <<'TXT'
Oatmeal64 by Fuzzpilz
=====================

Oatmeal is a VST synthesizer by Fuzzpilz (2005-2008). Oatmeal64 is the same synthesizer as a native 64-bit plugin
(VST3, CLAP and, on macOS, Audio Unit), rebuilt from the original so that it sounds the same: the same presets, the
same skins, the same controls. All credit for the instrument goes to Fuzzpilz.

The manual: open "Oatmeal Manual/oatmeal.html" in a web browser. It is the original manual and applies unchanged.

Banks: the factory bank is built in. "Banks" holds the bank collection of the Oatmeal all-in-one pack (.omb files) and
BLANK.omb; load them with the editor's bank load button.

Songs and presets saved with the original 32-bit Oatmeal load as before (.omb / .omp / .fxb / .fxp).

Install
-------
TXT
    printf '%s\n' "$2"; } > "$D/README.txt"
}

if [ "${1:-}" = win ]; then
  B=$E/build-win
  cmake -S $E -B $B -DCMAKE_TOOLCHAIN_FILE=$E/cmake/mingw64.cmake -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build $B -j --target oatmeal_vst3 oatmeal_clap >/dev/null
  resources $B/Release/$N.vst3/Contents/Resources
  D=$E/dist/$N-win64; rm -rf $D $D.zip; mkdir -p $D/CLAP
  cp -r $B/Release/$N.vst3 $D/
  cp $B/$N.clap $D/CLAP/; resources $D/CLAP
  extras $D 'Windows x64.

VST3: copy the folder Oatmeal64.vst3 (as a whole) to  C:\Program Files\Common Files\VST3\
      It is self-contained: the factory bank and the skins are inside it (Contents\Resources).

CLAP (optional, for CLAP hosts): copy everything in the CLAP folder to  %LOCALAPPDATA%\Programs\Common\CLAP\
      (Oatmeal64.clap with oatmealprs.dat and "oatmeal skins" next to it).

The skin chosen with the skin button is remembered per user in %APPDATA%\Oatmeal\skin.'
  sed -i 's/$/\r/' $D/README.txt
  (cd $E/dist && zip -qr $N-win64.zip $N-win64)
  echo "built $D and $D.zip"
  exit 0
fi

if [ "${1:-}" = mac ]; then
  B=$E/build
  cmake -S $E -B $B -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
  cmake --build $B -j ${OAT_JOBS:-4}
  resources $B/$N.vst3/Contents/Resources
  resources $B/$N.clap/Contents/Resources
  resources $B/$N.component/Contents/Resources
  for b in $B/$N.vst3 $B/$N.clap $B/$N.component; do codesign --force --deep --sign - "$b"; done   # arm64 needs a signature
  D=$E/dist/$N-macos; rm -rf $D $D.zip; mkdir -p $D
  cp -R $B/$N.vst3 $B/$N.clap $B/$N.component $D/
  extras $D 'macOS 10.13 or newer, universal (Apple Silicon and Intel).

Audio Unit (GarageBand, Logic): copy Oatmeal64.component to  ~/Library/Audio/Plug-Ins/Components/
VST3: copy Oatmeal64.vst3 to  ~/Library/Audio/Plug-Ins/VST3/
CLAP: copy Oatmeal64.clap to  ~/Library/Audio/Plug-Ins/CLAP/   (optional, for CLAP hosts)
(or the same folders under /Library/Audio/Plug-Ins/ for all users). All are self-contained: the factory bank and the
skins are inside (Contents/Resources).

The plugins are not notarized by Apple. A downloaded copy is quarantined and hosts will refuse it; clear that once
in Terminal, e.g.
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/Oatmeal64.component
and the same for Oatmeal64.vst3 / Oatmeal64.clap if you use them.
GarageBand / Logic: if the instrument does not show up after installing, log out and in again (or restart). It is
listed under Audio Units > Fuzzpilz > Oatmeal64.

The skin chosen with the skin button is remembered in ~/Library/Application Support/Oatmeal/skin.'
  (cd $E/dist && ditto -c -k --keepParent $N-macos $N-macos.zip)
  echo "built $D and $D.zip"
  exit 0
fi

B=$E/build
cmake -S $E -B $B -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build $B -j --target oatmeal_vst3 oatmeal_clap >/dev/null
resources $B/Release/$N.vst3/Contents/Resources
echo "built $B/Release/$N.vst3 and $B/$N.clap"
if [ "${1:-}" = install ]; then
  mkdir -p ~/.clap ~/.vst3
  rm -rf ~/.vst3/$N.vst3 && cp -r $B/Release/$N.vst3 ~/.vst3/
  cp $B/$N.clap ~/.clap/; resources ~/.clap
  echo "installed to ~/.vst3 and ~/.clap"
fi
if [ "${1:-}" = linux ]; then
  D=$E/dist/$N-linux-x86_64; rm -rf $D $D.zip; mkdir -p $D/CLAP
  cp -r $B/Release/$N.vst3 $D/
  cp $B/$N.clap $D/CLAP/; resources $D/CLAP
  extras $D 'Linux x86_64.

VST3: copy the folder Oatmeal64.vst3 (as a whole) to  ~/.vst3/   (or /usr/lib/vst3/ for all users)
      It is self-contained: the factory bank and the skins are inside it (Contents/Resources).
CLAP (optional, for CLAP hosts): copy everything in the CLAP folder to  ~/.clap/
      (Oatmeal64.clap with oatmealprs.dat and "oatmeal skins" next to it).

The editor needs X11 (XWayland is fine). The skin chosen with the skin button is remembered in ~/.config/oatmeal/skin.'
  (cd $E/dist && zip -qr $N-linux-x86_64.zip $N-linux-x86_64)
  echo "built $D and $D.zip"
fi
