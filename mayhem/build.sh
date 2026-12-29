#!/usr/bin/env bash
#
# mayhem/build.sh — OpenOMF: build the fuzz harnesses (sanitized project objects, one libFuzzer
# binary + one -standalone reproducer per target) and the unit-test runner (normal flags).
#
# OpenOMF's CMake build needs SDL2, GL, audio and vcpkg for the whole engine. The untrusted-data
# parsers (formats/, utils/, serial) do not, so this compiles exactly those sources directly with
# clang against apt -dev packages (libpng, libconfuse, SDL2 headers for the path/time platform glue).
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
M="$SRC/mayhem"

SDL_INC="$(sdl2-config --cflags 2>/dev/null || echo -I/usr/include/SDL2)"
DEFS="-DUSE_CONFUSE -DPNG_FOUND -DUSE_EXTENDED_PALETTE -DOMF_HAVE_UCHAR_H"
INC="-I$SRC/src $SDL_INC"

# The sources the harnesses and the unit tests need (no engine, no renderer, no audio).
SOURCES=$(ls src/formats/*.c src/formats/internal/*.c src/utils/*.c \
    src/game/utils/serial.c src/game/utils/settings.c src/game/gui/text/text_layout.c \
    src/game/scenes/mechlab/har_economy.c \
    src/video/vga_palette.c src/video/vga_remap.c \
    src/platform/mutex_sdl.c src/platform/time_sdl.c src/platform/msgbox_sdl.c src/platform/path_sdl.c \
    src/resources/resource_files.c src/resources/trnmanager.c src/resources/resource_paths.c \
    src/resources/fonts.c src/video/surface.c src/video/renderers/common.c src/game/netplay_stub.c \
    mayhem/stubs.c)

# compile_set <outdir> <flags...>: one object per source, in parallel.
compile_set() {
    local out="$1"; shift
    mkdir -p "$out"
    printf '%s\n' $SOURCES | xargs -P "$MAYHEM_JOBS" -I{} bash -c '
        out="$1"; src="$2"; shift 2
        o="$out/$(echo "$src" | tr / _).o"
        $CC -c -O1 "$@" "$src" -o "$o"' _ "$out" {} "$@"
}

# 1) Fuzz objects (ASan+UBSan halting + SanCov for libFuzzer) and plain sanitized objects for the
#    standalone reproducers.
compile_set "$M/build-fuzz" $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link $DEFS $INC
compile_set "$M/build-plain" $SANITIZER_FLAGS $DEBUG_FLAGS $DEFS $INC

# libconfuse parses the config file (the conf target), so it is built from its pinned source
# (Dockerfile: /opt/toolchains/deps/confuse-3.3/src, config.h from ./configure) with the same flags as
# the project, to put SanCov and ASan/UBSan on the parser itself. The objects are named mayhem_* so the
# existing link globs take them; they win over the system -lconfuse.
CONFUSE_DIR=/opt/toolchains/deps/confuse-3.3
for f in confuse lexer; do
    $CC -c -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -DHAVE_CONFIG_H \
        -I"$CONFUSE_DIR" -I"$CONFUSE_DIR/src/src" "$CONFUSE_DIR/src/src/$f.c" -o "$M/build-fuzz/mayhem_confuse_$f.o"
    $CC -c -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -DHAVE_CONFIG_H \
        -I"$CONFUSE_DIR" -I"$CONFUSE_DIR/src/src" "$CONFUSE_DIR/src/src/$f.c" -o "$M/build-plain/mayhem_confuse_$f.o"
done

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$M/lsan_off.cc" -o "$M/build-fuzz/lsan_off.o"

LIBS="-lpng -lconfuse -lSDL2 -lm"
TARGETS="REC AF BK TRN CHR PIC PCX PCXFONT SOUNDS LANGUAGE SCORE SETUP FONT ALTPAL GIMP SCRIPT SERIAL PILOT PNG TEXTLAYOUT CONF"
for T in $TARGETS; do
    t=$(echo "$T" | tr A-Z a-z)
    # shellcheck disable=SC2086
    $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link $DEFS $INC -DFUZZ_$T \
        -DCHR_RESOURCE_DIR="\"$M/chr_resources\"" -c "$M/harness.c" -o "$M/build-fuzz/harness_$t.o"
    $CC $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$M/build-fuzz/harness_$t.o" "$M"/build-fuzz/src_*.o \
        "$M"/build-fuzz/mayhem_*.o "$M/build-fuzz/lsan_off.o" $LIBS -o "$SRC/fuzz_$t"
    $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $DEFS $INC -DFUZZ_$T -DCHR_RESOURCE_DIR="\"$M/chr_resources\"" -c "$M/harness.c" -o "$M/build-plain/harness_$t.o"
    $CC $SANITIZER_FLAGS $DEBUG_FLAGS "$STANDALONE_FUZZ_MAIN" "$M/build-plain/harness_$t.o" "$M"/build-plain/src_*.o \
        "$M"/build-plain/mayhem_*.o "$M/build-fuzz/lsan_off.o" $LIBS -o "$SRC/fuzz_$t-standalone"
done

# 2) Unit tests: upstream's CUnit suites, project's NORMAL flags (no sanitizers), run by test.sh.
TB="$M/build-test"
mkdir -p "$TB"
# Extra engine sources only the unit tests need: text markup (text.c) and the sound tracker with its null
# audio backend and null sources. Not linked into any fuzz target.
TEST_SOURCES="src/game/gui/text/text.c src/audio/audio.c src/audio/backends/null/null_backend.c \
    src/audio/sound_sources/null_sound_source.c src/audio/music_sources/null_music_source.c \
    src/audio/sound_sources/dat_source.c src/resources/sounds_loader.c src/game/audio/audio_sources.c \
    src/game/audio/sound_tracker.c src/resources/ids.c mayhem/test_stubs.c"
TEST_DEFS="-DENABLE_NULL_AUDIO_BACKEND -DENABLE_NULL_AUDIO_SOURCES"
for f in $SOURCES $TEST_SOURCES; do
    $CC -c -O0 $COVERAGE_FLAGS $DEFS $TEST_DEFS $INC "$f" -o "$TB/$(echo "$f" | tr / _).o" &
    while [ "$(jobs -r | wc -l)" -ge "$MAYHEM_JOBS" ]; do sleep 0.1; done
done
wait
TESTS="text_layout video_common text_markup sound_tracker str hashmap vector list array path smallbuffer sstream time cp437 af bk palette rec trn script script_reader ringbuffer c_string_util sprite_packer fixedpt_str"
TOBJ=""
for t in $TESTS; do
    $CC -c -O0 $COVERAGE_FLAGS $DEFS $TEST_DEFS $INC -I"$SRC/testing" -DTESTS_ROOT_DIR=\"$SRC/testing\" \
        "testing/test_$t.c" -o "$TB/test_$t.o"
    TOBJ="$TOBJ $TB/test_$t.o"
done
$CC -c -O0 $DEFS $INC -I"$SRC/testing" testing/misc/parser_test_strings.c -o "$TB/parser_test_strings.o"
$CC -c -O0 "$M/test_main.c" -o "$TB/test_main.o"
# shellcheck disable=SC2086
$CC $COVERAGE_FLAGS "$TB"/test_main.o "$TB"/parser_test_strings.o $TOBJ "$TB"/src_*.o "$TB"/mayhem_*.o \
    -lcunit $LIBS -o "$SRC/openomf_unit_tests"
