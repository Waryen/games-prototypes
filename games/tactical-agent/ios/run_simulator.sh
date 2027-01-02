#!/bin/bash
# Runs the installed application in the booted simulator with the given arguments.
# simctl forwards neither exit codes nor, every time, the output: the verdict file written
# by the game at the end of a script decides.
#   run_simulator.sh BUNDLE_ID --out DIR ARGS...
set -u
out=
args=("$@")
for ((i = 0; i < $#; i++)); do
  [ "${args[i]}" = --out ] && out=${args[i + 1]}
done
rm -f "$out/verdict.txt"
xcrun simctl launch --console --terminate-running-process booted "$@" 2>&1
[ "$(cat "$out/verdict.txt" 2>/dev/null)" = PASS ]
