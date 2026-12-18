#!/usr/bin/env bash
# Run the three-stage d4 follow-up from an intact panel. It does not
# overwrite the cold result or contribute to the strict release gate.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 3 )) || die 'usage: benchmark-r17-d4.sh BIN PANEL_DIRECTORY NEW_DIRECTORY'
bin=$(realpath -e -- "$1")
panel=$(realpath -e -- "$2")
mkdir -- "$3"
dest=$(realpath -e -- "$3")
"$here/benchmark-r17-switch.sh" "$bin" "$panel" d4 "$dest/switch"
"$here/benchmark-r17-depth-tail.sh" "$bin" "$dest/switch" "$dest/first"
[[ $(tail -1 "$dest/first/result.tsv" | cut -f4) == checked ]] || die 'first refit capped'
"$here/benchmark-r17-depth-tail.sh" "$bin" "$dest/first" "$dest/more" --extend
[[ $(tail -1 "$dest/more/result.tsv" | cut -f4) == checked ]] || die 'further refit capped'
cmp "$panel/d4/solution/witness.pb" "$dest/more/run/source.pb"
(cd "$dest" && checksums > SHA256SUMS)
