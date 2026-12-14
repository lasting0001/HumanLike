#!/usr/bin/env bash
# build_release.sh - zero-dependency protocol-only engine + internal test runner
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

MGBIN="${MGBIN:-$LOCALAPPDATA/Microsoft/WinGet/Packages/BrechtSanders.WinLibs.POSIX.MSVCRT_Microsoft.Winget.Source_8wekyb3d8bbwe/mingw64/bin}"
CXX="$MGBIN/g++.exe"
[ -x "$CXX" ] || { echo "error: g++ not found at $CXX"; exit 1; }

V=vendor/eleeye-official
CORE="$V/eleeye/pregen.cpp $V/eleeye/position.cpp $V/eleeye/genmoves.cpp \
$V/eleeye/hash.cpp $V/eleeye/book.cpp $V/eleeye/movesort.cpp \
$V/eleeye/preeval.cpp $V/eleeye/evaluate.cpp $V/eleeye/search.cpp"

FLAGS="-DNDEBUG -O2 -w -std=gnu++98 -fpermissive -static -static-libgcc -static-libstdc++ \
-finput-charset=GBK -fexec-charset=GBK -DHUMANLIKE_NO_UCCI"

mkdir -p dist build

echo "[1/2] release: HumanLike_v0.2.exe (protocol only, zero dependency)"
"$CXX" $FLAGS -I"$V" -o dist/HumanLike_v0.2.exe $CORE \
  src/params.cpp src/engine_io.cpp src/persona.cpp src/util.cpp src/main_engine.cpp

echo "[2/2] internal test runner (not shipped)"
"$CXX" $FLAGS -I"$V" -o build/humanlike_test.exe $CORE $V/base/pipe.cpp \
  src/params.cpp src/engine_io.cpp src/persona.cpp src/util.cpp src/cli.cpp src/accept.cpp src/main_test.cpp

ls -l dist/HumanLike_v0.2.exe build/humanlike_test.exe
