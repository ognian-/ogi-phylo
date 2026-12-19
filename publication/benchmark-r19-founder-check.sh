#!/usr/bin/env bash
# Independent post-search replay. The lower receipt stays pinned to its
# original source. Profiles bind all new upper trees to the same observations.
set -euo pipefail
export LC_ALL=C
(( $# == 3 || $# == 4 )) || { echo "usage: $0 ARCHIVE_ROOT TRIAL CPU [CHECKED_REPLAY]" >&2; exit 1; }
A=$(realpath -e -- "$1")
D=$(realpath -e -- "$2")
taskset -pc "$3" "$BASHPID" >/dev/null
R=$A/larch3-r18.5ojYkZo9
S=$R/cold/Startmat/solution
verifier=$R/final/install/bin/larch3
profile=$A/larch3-r14.Gf6cTdtK/founder/checker/check
digest() { sha256sum < "$1" |cut -d' ' -f1; }
[[ $(digest "$S/source.pb") == 8db65f73d985df23216ea2e74b5cc65a8cf65d1028fe70d23c173bda4f919620 ]]
[[ $(digest "$profile") == 02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16 ]]
[[ $(digest "$verifier") == 113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a ]]
[[ $(digest "$S/certificate/proof.txt") == ea66b7c6952ac9b7b612d334f7b408182cd9aadd254afaf3ac3ebcfa28252f35 ]]
(cd "$D" && sha256sum --quiet -c SHA256SUMS && sha256sum --quiet -c inputs.sha256)
if (( $# == 4 )); then prior=$(realpath -e -- "$4"); fi
mkdir "$D-replay"
cd "$D-replay"
sha256sum -- "$D/SHA256SUMS" "$profile" "$verifier" "$S/source.pb" "$S"/certificate/{source.pb,proof.txt} > inputs.sha256
taskset -pc "$BASHPID" > affinity
TIMEFORMAT='%3R %3U %3S'
if [[ -v prior ]]; then
    (cd "$prior" && sha256sum --quiet -c SHA256SUMS && sha256sum --quiet -c inputs.sha256)
    sha256sum -- "$prior/lower.json" >> inputs.sha256
    cp "$prior/lower.json" lower.json
    printf '%s\n' "$prior" > lower.shared
else
    { time env -i PATH=/nonexistent LC_ALL=C "$verifier" verify --certificate "$S/certificate" \
          --verify-work 120000000000 --seconds 1200 --memory-mib 8192 > lower.json 2> lower.err; } 2> lower.time
fi
trees=("$D/run/source.pb")
for file in "$D/run"/founder-*.pb; do [[ -f $file ]] && trees+=("$file"); done
trees+=("$D/run/witness.pb")
printf '%s\n' "${trees[@]##*/}" > names
{ time env -i PATH=/nonexistent LC_ALL=C "$profile" "$S/source.pb" "${trees[@]}" > profiles.tsv 2> profiles.err; } 2> profiles.time
sha256sum --quiet -c inputs.sha256
sha256sum -- affinity inputs.sha256 lower.* names profiles.* > SHA256SUMS
