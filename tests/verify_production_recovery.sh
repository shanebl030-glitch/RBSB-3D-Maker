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

# Kill the application in the middle of a save: before the previous version is
# backed up, just before the file is replaced, and just after.
for stage in backup commit committed; do
    place="$root/$stage"; mkdir -p "$place"; file="$place/interrupted.rbsbshow"
    cp "$output/recovered-production.rbsbshow" "$file"
    before="$(sha256sum < "$file")"
    RBSB_HOLD_SAVE=$stage "$binary" --recovery-production-interrupt "$place/protection" "$place" &
    saver=$!; pids+=("$saver")
    for ((i=0;i<600;i++)); do
        if [[ -s "$place/ready" ]]; then break; fi
        kill -0 "$saver" || { echo "Interrupted save fixture stopped early"; exit 1; }
        sleep 0.1
    done
    test -s "$place/ready"
    kill -KILL "$saver"; status=0; wait "$saver" || status=$?; test "$status" = 137
    after="$(sha256sum < "$file")"
    mapfile -t kept < <(find "$place/protection/production-backups" -name '*.backup')
    if [[ $stage = committed ]]; then [[ "$after" != "$before" ]]; else [[ "$after" = "$before" ]]; fi
    if [[ $stage = backup ]]; then
        test "${#kept[@]}" = 0
    else
        # The backup holds the previous file exactly, after one header line.
        test "${#kept[@]}" = 1
        test "$(tail -n +2 "${kept[0]}" | sha256sum)" = "$before"
    fi
    "$binary" --recovery-production-interrupted "$place/protection" "$place"
done
echo "Interrupted saves kept a complete file, its backup and the recovery copy."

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

# With that disk still full there is no backup folder and no lock. Separate
# applications now save to one new name on another disk: one must win and the
# others must be refused, never report a save that was replaced.
other="${OTHER_DISK:-$root/other}"; mkdir -p "$other"
for round in 1 2 3 4 5 6 7 8; do
    # Odd rounds: full disk. Even rounds: a file where the folder should be.
    protection="$disk/protection"; ((round%2)) || protection="$disk/filler"
    target="$other/shared$round.rbsbshow"; savers=(); won=0
    for n in 1 2 3; do
        QT_QPA_PLATFORM=offscreen "$binary" --production-first-save "$protection" "$target" "Writer-$n" "$root/go$round" >"$root/saver$n" 2>&1 &
        savers+=($!); pids+=($!)
    done
    sleep 0.7; touch "$root/go$round"
    for n in 1 2 3; do
        status=0; wait "${savers[$((n-1))]}" || status=$?
        case "$status" in
            0) won=$((won+1)); winner="Writer-$n";;
            3) grep -q "has just created a file with this name\|saved by another instance\|Cannot create a backup folder\|cannot be backed up" "$root/saver$n" || { cat "$root/saver$n"; exit 1; };;
            *) cat "$root/saver$n"; exit 1;;
        esac
    done
    test "$won" = 1 || { echo "$won of 3 applications reported success"; exit 1; }
    grep -aq "$winner" "$target" || { echo "The saved file is not from $winner"; exit 1; }
    rm "$target"
done
# A new file that does not fit leaves nothing behind, not even an empty file.
status=0; touch "$root/go"
QT_QPA_PLATFORM=offscreen "$binary" --production-first-save "$disk/protection" "$disk/new.rbsbshow" Writer "$root/go" >"$root/saver" 2>&1 || status=$?
grep -qi "no space left" "$root/saver" || { cat "$root/saver"; exit 1; }
test "$status" = 3
left="$(find "$disk" "$other" -name 'new.rbsbshow*' -o -name 'shared*')"
test -z "$left" || { echo "Files left behind: $left"; exit 1; }
echo "Simultaneous new files without a backup folder passed."
