#!/usr/bin/env bash
#
# mayhem/test.sh — known-answer functional test of the esp_rainmaker message handlers (built by
# mayhem/build.sh with normal flags): set-params JSON (device params, Schedule and Scenes services)
# compared against the exact params report the node publishes, and to-node command TLVs compared
# against the exact from-node response. exit 0 = all cases pass.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

runner=mayhem/out/test_set_params
if [ ! -x "$runner" ]; then
  echo "test.sh: $runner missing — run mayhem/build.sh first" >&2
  emit_ctrf "rmaker-known-answer" 0 1
  exit 1
fi

out=$("$runner" 2>&1); rc=$?
printf '%s\n' "$out"
# Count the per-case lines rather than trusting the summary line, so a runner that exits early
# (or is neutered) reports missing cases as failures.
expected=$(( $(grep -c "^{" mayhem/harnesses/test_set_params.cases) + $(grep -c "^{" mayhem/harnesses/test_cmd_resp.cases) + $(grep -c "^{" mayhem/harnesses/test_user_mapping.cases) + $(grep -c "^{" mayhem/harnesses/test_ota_url.cases) ))
passed=$(printf '%s\n' "$out" | grep -cE '^ok ')
failed=$(printf '%s\n' "$out" | grep -cE '^not ok ')
missing=$(( expected - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
[ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1
emit_ctrf "rmaker-known-answer" "$passed" "$failed"
