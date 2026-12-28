#!/bin/bash
# Builds the loader (build/tl2) and an Apple-compatible C++ library (build/libc++.1.dylib) from source.
# Needs: a C compiler, and Zig 0.17 (pip install ziglang==0.17.1, or a "zig" command).
set -e; cd "$(dirname "$0")"; mkdir -p build/obj
CC=${CC:-cc}; "$CC" -O2 -g -w -std=gnu17 -fno-builtin -fno-strict-aliasing ${CC_EXTRA:-$("$CC" -dumpfullversion >/dev/null 2>&1 && ! "$CC" --version | grep -qi clang && echo -fpermissive || echo "-Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-function-pointer-types")} \
  -rdynamic -o build/tl2 src/*.c src/asm.S -ldl -lpthread -lm
echo "built: build/tl2"
[ -f build/libc++.1.dylib ] && [ -z "$REBUILD" ] && { echo "kept: build/libc++.1.dylib (REBUILD=1 makes it again)"; exit 0; }
if command -v zig >/dev/null; then ZIG="zig"; else ZIG="python3 -m ziglang"; fi
L=$($ZIG env | grep -oE '"?\.?lib_dir"? *[:=] *"[^"]+"' | sed -E 's/.*"([^"]+)"$/\1/'); [ -d "$L/libcxx/src" ] || { echo "Zig's library folder was not found ($L)"; exit 1; }
export ZIG F="-target aarch64-macos.12.0 -O2 -w -nostdinc++ -include $PWD/cxx/__config_site -I$L/libcxx/include -I$L/libcxxabi/include -I$L/libcxx/src -I$L/libcxx/src/include -I$L/libcxxabi/src -I$L/libunwind/include -I$L/libunwind/src -I$L/libcxx/libc -fvisibility=default -D_LIBCPP_BUILDING_LIBRARY -D_LIBCXXABI_BUILDING_LIBRARY -DLIBCXX_BUILDING_LIBCXXABI -DHAVE___CXA_THREAD_ATEXIT_IMPL=0 -U_LIBCPP_DISABLE_VISIBILITY_ANNOTATIONS -U_LIBCXXABI_DISABLE_VISIBILITY_ANNOTATIONS -fno-sanitize=all"
one() { s=$1; b=$(basename "${s%.*}"); case $s in *libcxxabi*) b=abi_$b;; */libunwind/*) b=unw_$b;; esac
  case $s in *.cpp) $ZIG c++ $F -std=c++23 -c "$s" -o "build/obj/$b.o";; *) $ZIG cc ${F/-nostdinc++/} -c "$s" -o "build/obj/$b.o";; esac 2>"build/obj/$b.log" || { echo "failed: $s"; head -5 "build/obj/$b.log"; exit 255; }; }
export -f one; rm -f build/obj/*.o
ls "$L"/libcxx/src/*.cpp "$L"/libcxx/src/ryu/*.cpp "$L"/libcxx/src/filesystem/*.cpp "$L"/libcxxabi/src/*.cpp "$L"/libunwind/src/{libunwind.cpp,UnwindRegistersRestore.S,UnwindRegistersSave.S,UnwindLevel1.c,UnwindLevel1-gcc-ext.c} | grep -vE 'strstream|cxa_noexception' | xargs -P "$(nproc)" -I{} bash -c 'one {}'
$ZIG cc -target aarch64-macos.12.0 -dynamiclib -nostdlib -Wl,-undefined,dynamic_lookup -Wl,-install_name,/usr/lib/libc++.1.dylib -o build/libc++.1.dylib build/obj/*.o
echo "built: build/libc++.1.dylib"
