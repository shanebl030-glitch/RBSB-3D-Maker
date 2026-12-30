#!/usr/bin/env bash
set -euo pipefail
binary="$1"
output="$(realpath -m "$2")"
mkdir -p "$output"
root="$(mktemp -d)"
trap 'rm -rf "$root"' EXIT
marker="$root/expected.rbsb3d"
"$binary" --recovery-crash-fixture "$root/protection" "$marker" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; rm -rf "$root"' EXIT
for ((i=0;i<300;i++)); do
    if [[ -s "$marker" ]]; then break; fi
    kill -0 "$pid" 2>/dev/null || { wait "$pid"; exit 1; }
    sleep 0.1
done
test -s "$marker"
# Let the marker flush and the Qt event loop resume before killing.
sleep 0.2
kill -KILL "$pid"
status=0
wait "$pid" || status=$?
test "$status" = 137
"$binary" --recovery-after-crash "$root/protection" "$output" "$marker"
echo "Actual SIGKILL / restart recovery passed."
