#!/usr/bin/env bash
#
# mayhem/build.sh — build mapnik (static libmapnik + static input plugins + svg2png) with the
# sanitizer flags, then link every libFuzzer harness in mayhem/harnesses/ (fuzzer + standalone)
# and the behavioural oracle used by mayhem/test.sh.
#
# Outputs (all under the gitignored mayhem/out/):
#   mayhem/out/fuzz_<name>              libFuzzer binaries (Mayhem targets)
#   mayhem/out/fuzz_<name>-standalone   run-once reproducers
#   mayhem/out/svg2png                  upstream utility (used by test.sh)
#   mayhem/out/mapnik_oracle            known-answer checks run by test.sh
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
B="$SRC/mayhem/build-fuzz"
OUT="$SRC/mayhem/out"
mkdir -p "$B" "$OUT"

# The header-only mapbox deps are git submodules (the CI checkout fetches them recursively).
for d in geometry polylabel protozero variant; do
    [ -n "$(ls -A "deps/mapbox/$d" 2>/dev/null)" ] || { echo "missing submodule deps/mapbox/$d" >&2; exit 1; }
done

# LeakSanitizer off for every ASan binary (SPEC §6.2 item 15).
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o"

# SanCov edge instrumentation for the library too (libFuzzer only links its runtime into the
# harness binaries; the sanitizer runtimes provide the callbacks for svg2png and the oracle).
COV_FLAGS=""
[ -z "$LIB_FUZZING_ENGINE" ] || COV_FLAGS="-fsanitize=fuzzer-no-link"
CFLAGS_ALL="-O1 $SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS"

# 1) The project, instrumented. Static lib + static plugins; only the plugins whose parsing is
#    mapnik's own (gdal/ogr/postgis/sqlite/tiles parse in third-party code or need servers).
cmake -G Ninja -S . -B "$B" \
    -DCMAKE_BUILD_TYPE=None \
    -DCMAKE_C_FLAGS="$CFLAGS_ALL" \
    -DCMAKE_CXX_FLAGS="$CFLAGS_ALL" \
    -DCMAKE_EXE_LINKER_FLAGS="$B/lsan_off.o" \
    -DCMAKE_CXX_SCAN_FOR_MODULES=OFF \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_SHARED_PLUGINS=OFF -DBUILD_TESTING=OFF \
    -DBUILD_DEMO_VIEWER=OFF -DBUILD_DEMO_CPP=OFF -DBUILD_BENCHMARK=OFF \
    -DUSE_CAIRO=OFF -DUSE_AVIF=OFF -DUSE_NDEBUG=OFF \
    -DUSE_PLUGIN_INPUT_GDAL_OGR=OFF -DUSE_PLUGIN_INPUT_POSTGIS_PGRASTER=OFF \
    -DUSE_PLUGIN_INPUT_TILES=OFF -DUSE_PLUGIN_INPUT_SQLITE=OFF \
    -DBUILD_UTILITY_PGSQL2SQLITE=OFF -DBUILD_UTILITY_GEOMETRY_TO_WKB=OFF \
    -DBUILD_UTILITY_MAPNIK_INDEX=OFF -DBUILD_UTILITY_SHAPEINDEX=OFF \
    -DBUILD_UTILITY_MAPNIK_RENDER=OFF -DBUILD_UTILITY_SVG2PNG=ON \
    -DINSTALL_DEPENDENCIES=OFF
cmake --build "$B" -j"$MAYHEM_JOBS"
cp -f "$B/out/svg2png" "$OUT/svg2png"

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
DEFS="-DBIGINT -DBOOST_REGEX_HAS_ICU -DGRID_RENDERER -DHAVE_JPEG -DHAVE_LIBXML2 -DHAVE_PNG -DHAVE_TIFF
      -DHAVE_WEBP -DMAPNIK_MEMORY_MAPPED_FILE -DMAPNIK_STATIC_DEFINE -DMAPNIK_STATIC_PLUGINS
      -DMAPNIK_THREADSAFE -DMAPNIK_USE_PROJ -DSVG_RENDERER"
INCS="-Iinclude -Ideps -Ideps/agg/include -Ideps/mapbox/geometry/include -Ideps/mapbox/polylabel/include
      -Ideps/mapbox/variant/include -Ideps/mapbox/protozero/include -Iinclude/mapnik/util
      -isystem /usr/include/freetype2 -isystem /usr/include/harfbuzz -isystem /usr/include/libxml2"
LIBS="-Wl,--start-group $(ls "$B"/out/lib/*.a | tr '\n' ' ') -Wl,--end-group
      -lboost_regex -lboost_program_options -licui18n -licuuc -licudata -lfreetype -lharfbuzz -lxml2
      -lpng -ljpeg -ltiff -lwebp -lproj -lz -ldl -lpthread -lm"
CXXF="-std=c++20 -O1 $SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS"

$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
for h in mayhem/harnesses/fuzz_*.cpp; do
    n=$(basename "$h" .cpp)
    $CXX $CXXF $DEFS $INCS -c "$h" -o "$B/$n.o"
    # shellcheck disable=SC2086
    $CXX $CXXF $LIB_FUZZING_ENGINE "$B/$n.o" "$B/lsan_off.o" $LIBS -o "$OUT/$n"
    # shellcheck disable=SC2086
    $CXX $CXXF "$B/standalone_main.o" "$B/$n.o" "$B/lsan_off.o" $LIBS -o "$OUT/$n-standalone"
done

# 3) Oracle for test.sh: known-answer checks through the public API (same libmapnik).
$CXX $CXXF $DEFS $INCS mayhem/oracle.cpp "$B/lsan_off.o" $LIBS -o "$OUT/mapnik_oracle"

ls -l "$OUT"
