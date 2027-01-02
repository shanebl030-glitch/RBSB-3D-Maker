#!/bin/bash
# Goes through every step of every lesson from every side, and checks that the
# lesson card never covers the marked control, in windows of several sizes.
# Usage: verify_lesson_places.sh BINARY PICTURES "SCALES". Created By Shane BlackbuRn
set -u
here=$(dirname "$(realpath "$0")")
binary=$(realpath "$1"); pictures=$2; scales=${3:-1}
mkdir -p "$pictures"; pictures=$(realpath "$pictures")
folders=$(mktemp -d)
one() {
    local scale=$1 lesson=$2 part=$3 look=$4 out="$5/$1-$4"
    mkdir -p "$out"
    local log="$out/$lesson-$part.log"
    QT_SCALE_FACTOR=$scale timeout 300 xvfb-run -a -s "-screen 0 3840x2160x24" python3 -B "$here/practice_folder.py" "$binary" "$6" \
        "$lesson" 0 --lesson-walk "$part" "$out" $([ "$look" = light ] && echo light) >"$log" 2>&1
    local result=$?
    grep -q "Lesson .* passed" "$log" || result=1
    echo "$scale $look: $(grep -h 'Lesson .*\(passed\|failed\)' "$log" || tail -3 "$log")"
    return $result
}
export -f one; export here binary
for scale in $scales; do for lesson in ${LESSONS:-first-text saving first-production first-keyframes timing smoother camera export-video}; do
    echo "$scale $lesson places dark"; echo "$scale $lesson places light"; echo "$scale $lesson steps dark"
done; done | xargs -P"${JOBS:-4}" -L1 bash -c 'one "$1" "$2" "$3" "$4" "$0/places" "$0/work"' "$folders"
result=$?
cp -r "$folders/places/." "$pictures/"
rm -rf "${folders:?}"
[ $result = 0 ] && echo "Lesson places checked at $scales"
exit $result
