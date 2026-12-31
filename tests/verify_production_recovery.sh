#!/usr/bin/env bash
# Kills the application during a Production Studio edit while a second one
# stays open, recovers the work, then repeats on a small disk that is full.
set -euo pipefail
binary="$1"
output="$(realpath -m "$2")"
mkdir -p "$output"
root="$(mktemp -d)"
pids=()
cleanup() { for p in "${pids[@]}"; do kill -KILL "$p" 2>/dev/null || true; done; rm -rf "$root"; }
trap cleanup EXIT
store="$root/protection"
for n in 1 2; do
    "$binary" --recovery-production-fixture "$store" "$root/ready$n" &
    pids+=($!)
done
for n in 1 2; do
    for ((i=0;i<600;i++)); do
        if [[ -s "$root/ready$n" ]]; then break; fi
        kill -0 "${pids[$((n-1))]}" || { echo "Fixture $n stopped early"; exit 1; }
        sleep 0.1
    done
    test -s "$root/ready$n"
done
copies() { find "$store/production-recovery" -name '*.recovery' | wc -l; }
test "$(copies)" = 2
kill -KILL "${pids[0]}"
status=0; wait "${pids[0]}" || status=$?
test "$status" = 137
# Only the killed session may be offered; the open one keeps its copy.
"$binary" --recovery-production-after "$store" "$output"
kill -0 "${pids[1]}"
test "$(copies)" = 1
echo "Production recovery after SIGKILL passed beside a second open application."

# A small memory disk, filled completely. Mounting needs administrator rights.
as_root=()
[[ "$(id -u)" = 0 ]] || as_root=(sudo -n)
disk="$root/disk"; mkdir "$disk"
if ! "${as_root[@]}" mount -t tmpfs -o "size=256k,mode=0777" tmpfs "$disk"; then
    echo "SKIPPED: the full disk check could not mount a small disk." >&2
    [[ "${REQUIRE_FULL_DISK:-0}" = 0 ]]; exit
fi
trap '"${as_root[@]}" umount "$disk" || true; cleanup' EXIT
mkdir "$disk/protection"
project="$disk/project.rbsbshow"; cp "$output/recovered-production.rbsbshow" "$project"
before="$(sha256sum "$project")"
dd if=/dev/zero of="$disk/filler" bs=4k 2>/dev/null || true
test "$(df --output=avail "$disk" | tail -1 | tr -d ' ')" = 0
"$binary" --recovery-production-full "$disk/protection" "$project"
test "$(sha256sum "$project")" = "$before"
echo "Production full disk check passed."
