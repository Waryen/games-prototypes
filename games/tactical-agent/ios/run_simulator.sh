#!/bin/bash
# Runs the installed application in the booted simulator with the given arguments.
# simctl does not forward exit codes: the verdict printed by the test runner decides.
#   run_simulator.sh BUNDLE_ID ARGS...
set -u
log=$(mktemp)
trap 'rm -f "$log"' EXIT
xcrun simctl launch --console --terminate-running-process booted "$@" > "$log" 2>&1
cat "$log"
grep -q '^PASS (' "$log"
