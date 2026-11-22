#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
generator=()
case "$(uname -s)" in
    MINGW*|MSYS*|UCRT*|CLANG*) generator=(-G 'MinGW Makefiles') ;;
esac
cmake -S . -B build/cmake-shell "${generator[@]}" -DCMAKE_CXX_COMPILER=g++ \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$PWD/build"
cmake --build build/cmake-shell --parallel
cp -R data build/
printf 'Built successfully. Run ./build/dungeon-maintenance\n'
