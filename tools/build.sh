#!/usr/bin/env bash
# Cross-compilation Windows x86 depuis Ubuntu 24.04 (mingw-w64, cmake, ninja, python3, git, zip).
# Usage : tools/build.sh <dossier_de_travail_vide>
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
W="$(mkdir -p "$1" && cd "$1" && pwd)"
fetch() { git init -q "$3"; git -C "$3" fetch -q --depth 1 "$1" "$2"; git -C "$3" checkout -q FETCH_HEAD; }

fetch https://github.com/FWGS/xash3d-fwgs bc1b4515e1f61ebdb76465b498aec1bedde12217 "$W/xash"
fetch https://github.com/Velaron/cs16-client 4120cba6ca205bed0e0b5e02a9ed51e08d73b080 "$W/cs16"
fetch https://github.com/libsdl-org/SDL 98d1f3a45aae568ccd6ed5fec179330f47d4d356 "$W/sdl2"
git -C "$W/cs16" submodule update --init --recursive --depth 1
cd "$W/xash"
for m in $(git config -f .gitmodules --get-regexp path | awk '{print $2}' | grep -vE 'bzip2|nanogl|gl-wes|gl4es|glslang|maintui|opengnm|openssl|zsign'); do
  git submodule update --init --recursive --depth 1 --force "$m"
done
# gitlab.com peut être bloqué : miroir GitHub au même commit
fetch https://github.com/libarchive/bzip2 66c46b8c9436613fd81bc5d03f63a61933a4dcc3 3rdparty/bzip2/bzip2

git -C "$W/xash" apply "$HERE/patches/xash3d-fwgs-mingw.patch"
git -C "$W/cs16" apply "$HERE/patches/cs16-client-mingw.patch"
git -C "$W/cs16/3rdparty/mainui_cpp" apply "$HERE/patches/mainui_cpp-mingw.patch"

cmake -S "$W/sdl2" -B "$W/b-sdl" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HERE/tools/mingw32.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DSDL_STATIC=OFF -DCMAKE_INSTALL_PREFIX="$W/sdl-inst"
ninja -C "$W/b-sdl" install
mkdir -p "$W/sdlpath/i686-w64-mingw32" && cp -r "$W/sdl-inst/include" "$W/sdl-inst/lib" "$W/sdlpath/i686-w64-mingw32/"

( cd "$W/xash"
  export CC=i686-w64-mingw32-gcc-posix CXX=i686-w64-mingw32-g++-posix AR=i686-w64-mingw32-ar
  export WINRC="$HERE/tools/windres.py" PKGCONFIG=/bin/false
  export LINKFLAGS="-static -static-libgcc -static-libstdc++" LDFLAGS="-static -static-libgcc -static-libstdc++"
  ./waf configure -s "$W/sdlpath" -T release --skip-sdl2-sanity-check
  ./waf build
  ./waf install --destdir="$W/dist" )

cmake -S "$W/cs16" -B "$W/b-cs" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HERE/tools/mingw32.cmake" -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_YY_THUNKS=OFF -DBUILD_SERVER=OFF -DCMAKE_CXX_FLAGS="-fpermissive -w" -DCMAKE_C_FLAGS="-w"
ninja -C "$W/b-cs"
cmake --install "$W/b-cs" --prefix "$W/dist"

cmake -S "$W/cs16/3rdparty/yapb" -B "$W/b-yapb" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$HERE/tools/mingw32.cmake" -DCMAKE_BUILD_TYPE=Release
ninja -C "$W/b-yapb"
cp "$W/b-yapb/yapb.dll" "$W/dist/cstrike/"
cp "$W/sdl-inst/bin/SDL2.dll" "$W/dist/"
for d in libstdc++-6.dll libwinpthread-1.dll libgcc_s_dw2-1.dll; do cp "$(i686-w64-mingw32-g++-posix -print-file-name=$d)" "$W/dist/"; done
rm -f "$W"/dist/cstrike/cl_dlls/*.a
i686-w64-mingw32-strip --strip-debug "$W"/dist/*.dll "$W"/dist/*.exe "$W"/dist/cstrike/cl_dlls/*.dll "$W"/dist/cstrike/yapb.dll
echo "Binaires dans $W/dist"
