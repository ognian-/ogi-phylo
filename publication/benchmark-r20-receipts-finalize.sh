#!/usr/bin/env bash
# Build the two evidence archives. Optionally prepare expensive panels in
# advance with benchmark-r20-release-solutions.sh. Always read back from
# the compressed files into a separate directory and replay every member.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r20-release-solutions.sh"
(( $# == 4 )) ||
    die 'usage: benchmark-r20-receipts-finalize.sh BINARY BUNDLE_ROOT R19_ARCHIVE R20_ARCHIVE'
start_check "$1"
mkdir -p -- "$2"
out=$(realpath -e -- "$2")
old=$(realpath -e -- "$3")
archive=$(realpath -e -- "$4")
solution=$here/benchmark-r20-release-solutions.sh
receipt=$here/benchmark-r20-receipts.sh
cd -- "$out"
for kind in proofs solutions; do
    [[ ! -e larch3-r20-$kind.tar.gz && ! -L larch3-r20-$kind.tar.gz &&
       ! -e $kind.sha256 && ! -L $kind.sha256 ]] || die "existing $kind archive or digest"
done
for mode in "${modes[@]}"; do
    for panel in "${panels[@]}"; do
        if [[ ! -d solutions/$mode/$panel ]]; then
            "$solution" "$bin" "$out" "$mode" "$panel" "$archive"
        fi
    done
done
"$receipt" "$bin" "$out" "$old" "$archive"
for mode in "${modes[@]}"; do
    for panel in "${panels[@]}"; do
        for name in runs launches; do
            cmp "solutions/$mode/$panel/$name.tsv" "receipts/attempts/$mode/$panel/$name.tsv"
        done
    done
done

# Form both archives before extraction. No path in the extraction points
# back into the input tree or into an earlier release.
cd -- "$tmp"
for kind in proofs solutions; do
    folder=solutions
    if [[ $kind == proofs ]]; then folder=receipts; fi
    regular "$out/$folder"
    tar -C "$out" --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner \
        -cf - "$folder" | gzip -n > "larch3-r20-$kind.tar.gz"
    sha256sum "larch3-r20-$kind.tar.gz" > "$kind.sha256"
    tar -xzf "larch3-r20-$kind.tar.gz"
done
"$receipt" "$bin" "$tmp"
"$solution" "$bin" "$tmp"
cp -- larch3-r20-{proofs,solutions}.tar.gz {proofs,solutions}.sha256 "$out/"
cd -- "$out"
sha256sum -c proofs.sha256 solutions.sha256
