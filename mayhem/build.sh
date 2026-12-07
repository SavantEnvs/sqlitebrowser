#!/usr/bin/env bash
# mayhem/build.sh — DB Browser for SQLite: upstream's Qt test suite (normal flags) + the fuzz harnesses
# (project sources compiled with $SANITIZER_FLAGS $DEBUG_FLAGS). Idempotent, offline.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# 1) Upstream's own unit tests (QtTest), normal Release flags. build-tests/ is covered by upstream's
#    `build*/` .gitignore entry, so `git clean -ffdX` removes it.
cmake -S . -B build-tests -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTING=ON \
      -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build build-tests -j"$MAYHEM_JOBS" \
      --target test-sqlobjects test-import test-regex test-cache test-global-filter

# 2) Fuzz harnesses. Objects go to build-fuzz/ (gitignored by upstream's `build*/`).
OUT=build-fuzz
mkdir -p "$OUT"
FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1"
# SanitizerCoverage on the project objects too (not only the harness), so the fuzzer sees edges in
# the parsers. The sancov callbacks are satisfied by libFuzzer or, in the -standalone link, by the
# sanitizer runtime's weak defaults.
CFLAGS_PROJ="$FLAGS -fsanitize=fuzzer-no-link"
QTCORE_CFLAGS=$(pkg-config --cflags Qt5Core)
QTCORE_LIBS=$(pkg-config --libs Qt5Core)

$CXX $FLAGS -c mayhem/lsan_off.cc -o "$OUT/lsan_off.o"
$CC $FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

# extension-formats.c is a loadable SQLite extension (not part of the CMake build); compile it as
# upstream documents and register it in-process with sqlite3_auto_extension.
$CC $CFLAGS_PROJ -fPIC -c src/extensions/extension-formats.c -o "$OUT/extension-formats.o"

# SQL parser + object model: the same sources as upstream's test-sqlobjects.
SQL_OBJS=()
for f in sql/sqlitetypes.cpp sql/Query.cpp sql/ObjectIdentifier.cpp sql/parser/ParserDriver.cpp \
         sql/parser/sqlite3_lexer.cpp sql/parser/sqlite3_parser.cpp; do
  o="$OUT/$(echo "$f" | tr / _).o"
  $CXX $CFLAGS_PROJ -std=c++17 -Isrc -Isrc/sql -c "src/$f" -o "$o"
  SQL_OBJS+=("$o")
done

$CXX $CFLAGS_PROJ -std=c++17 -fPIC $QTCORE_CFLAGS -Isrc -c src/csvparser.cpp -o "$OUT/csvparser.o"

link() { # name, harness, extra objs/libs...
  local name=$1 src=$2; shift 2
  $CXX $FLAGS -std=c++17 -fPIC $QTCORE_CFLAGS -Isrc -Imayhem/harnesses -c "$src" -o "$OUT/$name.o"
  $CXX $FLAGS $LIB_FUZZING_ENGINE "$OUT/$name.o" "$OUT/lsan_off.o" "$@" -o "/mayhem/$name"
  $CXX $FLAGS "$OUT/standalone_main.o" "$OUT/$name.o" "$OUT/lsan_off.o" "$@" -o "/mayhem/$name-standalone"
}
link fuzz_plist     mayhem/harnesses/fuzz_plist.cc     "$OUT/extension-formats.o" -lsqlite3 -lm
link fuzz_base64    mayhem/harnesses/fuzz_base64.cc    "$OUT/extension-formats.o" -lsqlite3 -lm
link fuzz_sqlparser mayhem/harnesses/fuzz_sqlparser.cc "${SQL_OBJS[@]}"
link fuzz_csv       mayhem/harnesses/fuzz_csv.cc       "$OUT/csvparser.o" $QTCORE_LIBS

# 3) App-level harness (fuzz_dbopen): the whole application compiled with the fuzz flags into
#    build-fuzz-app/ (gitignored by `build*/`), then its objects relinked with the harness in place
#    of src/main.cpp, using CMake's own link line so the Qt/QScintilla/QHexEdit/QCustomPlot libraries
#    match the app's.
cmake -S . -B build-fuzz-app -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_C_FLAGS="$CFLAGS_PROJ" -DCMAKE_CXX_FLAGS="$CFLAGS_PROJ" \
      -DCMAKE_C_FLAGS_DEBUG="" -DCMAKE_CXX_FLAGS_DEBUG=""
cmake --build build-fuzz-app -j"$MAYHEM_JOBS" --target sqlitebrowser
APP_INC="-Isrc -Ibuild-fuzz-app -Ibuild-fuzz-app/sqlitebrowser_autogen/include $(pkg-config --cflags Qt5Widgets Qt5Core)"
link_app() { # name, harness
  local name=$1 src=$2
  $CXX $CFLAGS_PROJ -std=c++17 -fPIC $APP_INC -c "$src" -o "$OUT/$name.o"
  local line
  line=$(cat build-fuzz-app/CMakeFiles/sqlitebrowser.dir/link.txt)
  line=${line/CMakeFiles\/sqlitebrowser.dir\/src\/main.cpp.o/}
  line=${line/ -o sqlitebrowser / -o __OUT__ }
  case "$line" in *__OUT__*) ;; *) echo "unexpected link line: $line" >&2; exit 1 ;; esac
  (cd build-fuzz-app && eval "${line/__OUT__//mayhem/$name} $LIB_FUZZING_ENGINE $SRC/$OUT/$name.o $SRC/$OUT/lsan_off.o")
  (cd build-fuzz-app && eval "${line/__OUT__//mayhem/$name-standalone} $SRC/$OUT/standalone_main.o $SRC/$OUT/$name.o $SRC/$OUT/lsan_off.o")
}
link_app fuzz_dbopen mayhem/harnesses/fuzz_dbopen.cc
