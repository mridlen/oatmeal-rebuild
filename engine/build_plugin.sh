#!/bin/bash
# Build the plugin in both formats from the same code:
#   Oatmeal.vst3 — self-contained VST3 bundle (clap-wrapper's VST3 layer compiled in; bank + skins in
#                  Contents/Resources), no separate .clap needed
#   Oatmeal.clap — native CLAP (bank + skins next to it)
#   ./build_plugin.sh            Linux build (engine/build)
#   ./build_plugin.sh install    ... and install to ~/.vst3 and ~/.clap
#   ./build_plugin.sh win        64-bit Windows build (MinGW-w64, cmake/mingw64.cmake) -> dist/Oatmeal-win64(.zip)
#   ./build_plugin.sh mac        on macOS: universal (arm64 + x86_64) build of everything (tests too), ad-hoc signed
#                                bundles -> dist/Oatmeal-macos(.zip)  (CI: .github/workflows/macos.yml)
# Needs ../third_party/{clap 1.2.11, clap-wrapper v0.18.0, vst3sdk v3.8.0_build_66} (see NOTES.md, phase 8).
set -e
E=$(cd "$(dirname "$0")" && pwd); ROOT=$(dirname "$E")
PACK=$ROOT/assets; [ -f "$PACK/oatmealprs.dat" ] || PACK="$HOME/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack"

resources() {   # $1 = a folder: copy the factory bank and the skins into it
  mkdir -p "$1"; cp "$PACK/oatmealprs.dat" "$1/"
  rm -rf "$1/oatmeal skins"; cp -r "$PACK/oatmeal skins" "$1/"
}

if [ "${1:-}" = win ]; then
  B=$E/build-win
  cmake -S $E -B $B -DCMAKE_TOOLCHAIN_FILE=$E/cmake/mingw64.cmake -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build $B -j --target oatmeal_vst3 oatmeal_clap >/dev/null
  resources $B/Release/Oatmeal.vst3/Contents/Resources
  D=$E/dist/Oatmeal-win64; rm -rf $D $D.zip; mkdir -p $D/CLAP
  cp -r $B/Release/Oatmeal.vst3 $D/
  cp $B/Oatmeal.clap $D/CLAP/; resources $D/CLAP
  cat > $D/README.txt <<'TXT'
Oatmeal (64-bit rebuild) for Windows x64

VST3: copy the folder Oatmeal.vst3 (as a whole) to  C:\Program Files\Common Files\VST3\
      It is self-contained: the factory bank and the skins are inside it (Contents\Resources).

CLAP (optional, for CLAP hosts): copy everything in the CLAP folder to  %LOCALAPPDATA%\Programs\Common\CLAP\
      (Oatmeal.clap with oatmealprs.dat and "oatmeal skins" next to it).

The skin chosen with the skin button is remembered per user in %APPDATA%\Oatmeal\skin.
TXT
  sed -i 's/$/\r/' $D/README.txt
  (cd $E/dist && zip -qr Oatmeal-win64.zip Oatmeal-win64)
  echo "built $D and $D.zip"
  exit 0
fi

if [ "${1:-}" = mac ]; then
  B=$E/build
  cmake -S $E -B $B -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
  cmake --build $B -j ${OAT_JOBS:-4}
  resources $B/Oatmeal.vst3/Contents/Resources
  resources $B/Oatmeal.clap/Contents/Resources
  for b in $B/Oatmeal.vst3 $B/Oatmeal.clap; do codesign --force --deep --sign - "$b"; done   # arm64 needs a signature
  D=$E/dist/Oatmeal-macos; rm -rf $D $D.zip; mkdir -p $D
  cp -R $B/Oatmeal.vst3 $B/Oatmeal.clap $D/
  cat > $D/README.txt <<'TXT'
Oatmeal (64-bit rebuild) for macOS 10.13+, universal (Apple Silicon and Intel)

VST3: copy Oatmeal.vst3 to  ~/Library/Audio/Plug-Ins/VST3/   (or /Library/Audio/Plug-Ins/VST3/ for all users)
CLAP: copy Oatmeal.clap to  ~/Library/Audio/Plug-Ins/CLAP/   (optional, for CLAP hosts)
Both are self-contained: the factory bank and the skins are inside (Contents/Resources).

The plugins are not notarized by Apple. A downloaded copy is quarantined and hosts will refuse it; clear that once
in Terminal:
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Oatmeal.vst3 ~/Library/Audio/Plug-Ins/CLAP/Oatmeal.clap

The skin chosen with the skin button is remembered in ~/Library/Application Support/Oatmeal/skin.
TXT
  (cd $E/dist && ditto -c -k --keepParent Oatmeal-macos Oatmeal-macos.zip)
  echo "built $D and $D.zip"
  exit 0
fi

B=$E/build
cmake -S $E -B $B -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build $B -j --target oatmeal_vst3 oatmeal_clap >/dev/null
resources $B/Release/Oatmeal.vst3/Contents/Resources
echo "built $B/Release/Oatmeal.vst3 and $B/Oatmeal.clap"
if [ "${1:-}" = install ]; then
  mkdir -p ~/.clap ~/.vst3
  rm -rf ~/.vst3/Oatmeal.vst3 && cp -r $B/Release/Oatmeal.vst3 ~/.vst3/
  cp $B/Oatmeal.clap ~/.clap/; resources ~/.clap
  echo "installed to ~/.vst3 and ~/.clap"
fi
