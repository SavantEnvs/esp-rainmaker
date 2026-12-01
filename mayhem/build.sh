#!/usr/bin/env bash
#
# mayhem/build.sh — host (non-ESP-IDF) build of the esp_rainmaker component's message handlers
# with libFuzzer + ASan/UBSan, plus the known-answer test driver used by mayhem/test.sh.
#
# Upstream only builds inside ESP-IDF firmware. Here the REAL component sources are compiled for the
# host against mayhem/shim (stub ESP-IDF headers, a fake MQTT transport, NVS that stores nothing) and
# the component's real dependencies, cached in the image under /opt/toolchains/deps (pinned zips/commits
# fetched by mayhem/Dockerfile): json_parser, jsmn, json_generator, esp_schedule, esp_daylight,
# rmaker_common (headers + cmd_resp.c), plus Debian's libprotobuf-c-dev (uninstrumented).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${RMAKER_DEPS:=/opt/toolchains/deps}"
cd "$SRC"

D="$RMAKER_DEPS"
JP="$D/json_parser-2.0.0/src"; JG="$D/json_generator-2.1.0/src"; JS="$D/jsmn-1.2.0/src"
RC="$D/rmaker_common-37d9cb9/src"
ES="$D/esp_schedule-1.3.3/src"; DL="$D/esp_daylight-1.0.1/src"
COMP=components/esp_rainmaker
OUT=mayhem/out

INC=(-Imayhem/shim/include -Imayhem/shim -Imayhem/harnesses
     -I"$COMP/include" -I"$COMP/src/core" -I"$COMP/src/mqtt" -I"$COMP/src/ota"
     -I"$JP/include" -I"$JS/include" -I"$JG/include" -I"$RC/include" -I"$ES/include" -I"$ES/src" -I"$DL/include")
for c in "$RC"/components/*/include; do INC+=(-I"$c"); done
DEFS=(-include sdkconfig.h -include newlib_compat.h -D_GNU_SOURCE)

# The component sources under test: instrumented (ASan/UBSan + SanCov). esp_rmaker_schedule.c and
# esp_rmaker_scenes.c are compiled through mayhem/harnesses/rmaker_{schedule,scenes}_tu.c, which
# #include them unchanged and add the fixture's per-input list reset.
RMAKER_SRCS=("$COMP/src/core/esp_rmaker_param.c" "$COMP/src/core/esp_rmaker_device.c"
             "$COMP/src/core/esp_rmaker_node.c" "$COMP/src/core/esp_rmaker_node_config.c"
             "$COMP/src/core/esp_rmaker_cmd_resp_manager.c" "$COMP/src/core/esp_rmaker_param_cmd_resp.c"
             "$COMP/src/core/esp_rmaker_user_mapping.c" "$COMP/src/core/esp_rmaker_user_mapping.pb-c.c"
             mayhem/harnesses/rmaker_schedule_tu.c mayhem/harnesses/rmaker_scenes_tu.c
             "$COMP/src/standard_types/esp_rmaker_standard_services.c"
             "$COMP/src/standard_types/esp_rmaker_standard_params.c"
             "$COMP/src/ota/esp_rmaker_ota_using_topics.c")
# The cached dependencies (SPEC §6.2 item 19). The JSON layer (json_parser + jsmn, json_generator) and
# esp_schedule/esp_daylight parse and render every input of every target, so they ARE fuzzed code here:
# built from their /opt/toolchains/deps/.../src with the fuzz flags (ASan/UBSan + SanCov), objects out of
# tree under mayhem/out. jsmn is header-only and is compiled into json_parser.c.
DEP_SRCS=("$JP/src/json_parser.c" "$JG/src/json_generator.c"
          "$ES/src/esp_schedule.c" "$ES/src/esp_schedule_nvs.c" "$DL/src/esp_daylight.c")
# rmaker_common's cmd_resp.c (the to-node TLV framing) is fuzzed code too, with full ASan/UBSan. Its known
# 1-byte header over-read is skipped by a precondition in mayhem/harnesses/fuzz_cmd_resp.c (see there);
# fuzz_cmd_resp-unguarded-standalone is built without it to reproduce mayhem/cmd-resp/known/*.
DEP_SRCS+=("$RC/components/rmaker_cmd_resp/src/cmd_resp.c")
# Our shim + fixture: sanitized, no coverage.
SHIM_SRCS=(mayhem/shim/shim.c mayhem/harnesses/rmaker_fixture.c mayhem/harnesses/rmaker_ota_fixture.c)

# compile <objdir> <cflags...> -- <sources...>; the object paths are left in OBJS.
compile() {
  local dir="$1"; shift
  local flags=()
  while [ "$1" != "--" ]; do flags+=("$1"); shift; done; shift
  mkdir -p "$dir"
  OBJS=()
  for s in "$@"; do
    local o="$dir/$(basename "${s%.c}").o"
    $CC -c -std=gnu11 "${flags[@]}" "${INC[@]}" "${DEFS[@]}" "$s" -o "$o"
    OBJS+=("$o")
  done
}

# protobuf-c runtime for the pre-generated *.pb-c.c files: Debian's libprotobuf-c-dev (static, uninstrumented).
LIBS="-l:libprotobuf-c.a -lm"
mkdir -p "$OUT"
# --- fuzz build: project with sanitizers + coverage instrumentation ---
compile "$OUT/obj-fuzz" -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -- "${RMAKER_SRCS[@]}"; R_OBJS=("${OBJS[@]}")
compile "$OUT/obj-dep" -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -- "${DEP_SRCS[@]}"; D_OBJS=("${OBJS[@]}")
compile "$OUT/obj-shim" -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -- "${SHIM_SRCS[@]}"; D_OBJS+=("${OBJS[@]}")
$CXX -c $SANITIZER_FLAGS $DEBUG_FLAGS mayhem/lsan_off.cc -o "$OUT/lsan_off.o"
$CC -c $SANITIZER_FLAGS $DEBUG_FLAGS "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

for h in fuzz_set_params fuzz_cmd_resp fuzz_schedules fuzz_scenes fuzz_user_mapping fuzz_ota_url; do
  $CC -c -std=gnu11 -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link "${INC[@]}" "${DEFS[@]}" \
      "mayhem/harnesses/$h.c" -o "$OUT/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/$h.o" "${R_OBJS[@]}" "${D_OBJS[@]}" \
      "$OUT/lsan_off.o" $LIBS -o "$OUT/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/$h.o" "${R_OBJS[@]}" "${D_OBJS[@]}" \
      "$OUT/lsan_off.o" $LIBS -o "$OUT/$h-standalone"
done
# Reproducer for the known cmd_resp.c TLV over-read: the cmd-resp harness without its precondition.
$CC -c -std=gnu11 -O1 $SANITIZER_FLAGS $DEBUG_FLAGS "${INC[@]}" "${DEFS[@]}" -DRMAKER_NO_TLV_GUARD \
    mayhem/harnesses/fuzz_cmd_resp.c -o "$OUT/fuzz_cmd_resp_unguarded.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/fuzz_cmd_resp_unguarded.o" "${R_OBJS[@]}" \
    "${D_OBJS[@]}" "$OUT/lsan_off.o" $LIBS -o "$OUT/fuzz_cmd_resp-unguarded-standalone"

# --- test build: NORMAL flags, no sanitizers, for mayhem/test.sh ---
compile "$OUT/obj-test" -O2 $COVERAGE_FLAGS -- "${RMAKER_SRCS[@]}" "${DEP_SRCS[@]}" "${SHIM_SRCS[@]}" mayhem/harnesses/test_set_params.c; T_OBJS=("${OBJS[@]}")
$CC -O2 $COVERAGE_FLAGS "${T_OBJS[@]}" $LIBS -o "$OUT/test_set_params"
echo "built: $(ls "$OUT" | grep -v '^obj' | tr '\n' ' ')"
