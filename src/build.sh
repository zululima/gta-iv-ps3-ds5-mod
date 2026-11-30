#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Builds the three GTA IV plugins into src/build with clang, lld and llvm-dlltool, no Windows SDK.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
for plugin in console-loading ps3-rumble ps5-triggers; do
  src="$here/plugins/$plugin"
  out="$here/build/$plugin"
  mkdir -p "$out"
  libs=
  for def in "$src"/*.def; do
    lib="$out/$(basename "$def" .def).lib"
    llvm-dlltool -m i386 -k -d "$def" -l "$lib"
    libs="$libs $lib"
  done
  clang --target=i686-pc-windows-msvc -O2 -ffreestanding -fno-builtin -fno-stack-protector -Wall \
    -c "$src/$plugin.c" -o "$out/$plugin.o"
  # shellcheck disable=SC2086
  lld-link /dll /entry:DllMain /nodefaultlib /machine:x86 /safeseh:no /Brepro "/out:$out/$plugin.asi" \
    "$out/$plugin.o" $libs
  cp "$out/$plugin.asi" "$here/build/$plugin.asi"
done
echo "built: $here/build/console-loading.asi, ps3-rumble.asi and ps5-triggers.asi"
