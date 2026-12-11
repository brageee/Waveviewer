#!/usr/bin/env bash
# Assemble a release folder: the executable, the docs and every license text
# that can be found. Used by .github/workflows/release.yml.
#
#   packaging/package.sh <build dir> <output folder>
set -euo pipefail

build=$1
out=$2
src=$(cd "$(dirname "$0")/.." && pwd)

mkdir -p "$out/licenses"
if [ -f "$build/waveviewer.exe" ]; then
    cp "$build/waveviewer.exe" "$out/"
else
    cp "$build/waveviewer" "$out/"
    strip "$out/waveviewer"
fi
cp "$src/README.md" "$out/"
cp "$src/License.txt" "$out/LICENSE-waveviewer.txt"
cp "$src/packaging/THIRD_PARTY.md" "$out/"

copy() { # copy <file> <name>, if it exists
    if [ -f "$1" ]; then cp "$1" "$out/licenses/$2"; echo "  $2"; fi
}
echo "Licenses:"
copy "$src/imgui/LICENSE.txt"                 imgui.txt
copy "$src/implot/LICENSE"                    implot.txt
copy "$src/imgui-filebrowser/LICENSE"         imgui-filebrowser.txt
copy "$build/_deps/liquid-src/LICENSE"        liquid-dsp.txt
copy "$build/_deps/glfw-src/LICENSE.md"       glfw.txt
# FFTW (GPL-2.0-or-later): its COPYING and COPYRIGHT, kept in the repo
# because the MSYS2 package does not ship them
copy "$src/packaging/licenses/fftw-COPYING.txt"   fftw-COPYING.txt
copy "$src/packaging/licenses/fftw-COPYRIGHT.txt" fftw-COPYRIGHT.txt
# Windows build: statically linked GCC and mingw-w64 runtimes, glfw from MSYS2
lic=/ucrt64/share/licenses
copy "$lic/glfw/LICENSE"                glfw.txt
copy "$lic/libgcc/COPYING.RUNTIME"      gcc-runtime-exception.txt
copy "$lic/libgcc/COPYING3"             gcc-COPYING3.txt
copy "$lic/libwinpthread/COPYING"       winpthreads.txt
copy "$lic/crt/COPYING.MinGW-w64-runtime.txt" mingw-w64-runtime.txt

[ -f "$out/licenses/fftw-COPYING.txt" ] || { echo "error: FFTW license missing" >&2; exit 1; }
