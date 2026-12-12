#!/usr/bin/env bash
# Build an Arduino sketch into a wasm-rtos program.
#
#   arduino/build.sh sketch.ino [library directory or source file ...] -o program.wasm
#
# A library directory contributes its .cpp and .c files (also under src/)
# and its headers. Needs clang++ with a WASI target, libc++ for it, and
# wasm-ld. CXX (default clang++), WASI_SYSROOT (default: the compiler's own)
# and WASI_TARGET (default wasm32-wasip1) override the defaults; WASM_RTOS
# (default: wasm-rtos next to this repository) is the wasm-rtos checkout
# whose program/wasm-rtos.h the core is built against.
set -euo pipefail

ARDUINO_DIR="$(cd "$(dirname "$0")" && pwd)"
KERNEL_DIR="${WASM_RTOS:-$(dirname "$(dirname "$ARDUINO_DIR")")/wasm-rtos}"
if [ ! -f "$KERNEL_DIR/program/wasm-rtos.h" ]; then
    echo "build.sh: no program/wasm-rtos.h in $KERNEL_DIR; set WASM_RTOS to a wasm-rtos checkout" >&2
    exit 1
fi
CXX="${CXX:-clang++}"
WASI_TARGET="${WASI_TARGET:-wasm32-wasip1}"
target=(--target="$WASI_TARGET")
if [ -n "${WASI_SYSROOT:-}" ]; then
    target+=(--sysroot="$WASI_SYSROOT")
fi
output=""
sources=()
includes=(-I"$ARDUINO_DIR/cores/wasm-rtos" -I"$KERNEL_DIR/program" -I"$(dirname "$ARDUINO_DIR")/devices")
for library in "$ARDUINO_DIR"/libraries/*/; do
    includes+=(-I"${library%/}")
done

while [ "$#" -gt 0 ]; do
    case "$1" in
        -o) output="$2"; shift 2 ;;
        *)
            if [ -d "$1" ]; then
                for root in "$1" "$1/src"; do
                    [ -d "$root" ] || continue
                    includes+=(-I"$root")
                    while IFS= read -r file; do sources+=("$file"); done \
                        < <(find "$root" -maxdepth 1 \( -name '*.cpp' -o -name '*.c' \) | sort)
                done
            else
                sources+=("$1")
            fi
            shift
            ;;
    esac
done
[ -n "$output" ] && [ "${#sources[@]}" -gt 0 ] || { echo "usage: $0 sketch.ino [libraries...] -o program.wasm" >&2; exit 2; }

objects=()
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
index=0
for source in "${sources[@]}" "$ARDUINO_DIR"/cores/wasm-rtos/*.cpp "$ARDUINO_DIR"/libraries/*/*.cpp; do
    object="$work/$index.o"
    index=$((index + 1))
    case "$source" in
        *.c) language=(-x c -std=gnu11) ;;
        *.ino) language=(-x c++ -std=gnu++17 -include Arduino.h) ;;
        *) language=(-x c++ -std=gnu++17) ;;
    esac
    "$CXX" "${target[@]}" -O2 -fno-exceptions -fno-rtti \
        -DARDUINO=10819 "${includes[@]}" "${language[@]}" -c "$source" -o "$object"
    objects+=("$object")
done
# Without the C library's debug information (DWARF, several times the code): a board that reads a program
# into RAM reads all of it. Function names stay, for traces.
"$CXX" "${target[@]}" -fno-exceptions -fno-rtti -Wl,--strip-debug "${objects[@]}" -o "$output"
