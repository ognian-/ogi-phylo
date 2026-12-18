#!/usr/bin/env bash
# Small installed-binary smoke test. Keep these deliberate errors out of
# the qualification set.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo "usage: $0 BINARY NEW_DIR" >&2; exit 1; }
bin=$(realpath -e -- "$1")
tool=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)/benchmark-r16-release.sh
mkdir -- "$2"
cd -- "$2"
run() { "$tool" run "$bin" "$1" "$PWD/$2" 30 1 4096 "$3" 24000000000 > "$2.log"; }
run d5 a 12000000000
run d5 b 12000000000
run d10 interval 12000000000
run d2 failed 1
"$tool" collect report a b interval failed >report.log
awk -F '\t' '
    $1=="d5" {if($5!=2||$6!=2||$8!=392||$9!=392)exit 1; ++n}
    $1=="d10"{if($5!=1||$6!=1)exit 1; ++n}
    $1=="d2" {if($5!=1||$6||$8!="-"||$12||$19!="FAIL")exit 1; ++n}
    $1=="Startmat"{if($5||$19!="MISSING")exit 1; ++n}
    END{if(n!=4)exit 1}' report/gates.tsv
awk -F '\t' '$1=="d5"{if($9!=2||$10!=2)exit 1;++n}END{if(n!=1)exit 1}' report/variation.tsv
(cd report && sha256sum --quiet -c SHA256SUMS)
rc=0
"$tool" strict partial a b >partial.log || rc=$?
[[ $rc == 3 ]]
if "$tool" collect duplicate a a >duplicate.log 2>&1; then exit 1; fi
cp -R a altered
printf '\n' >> altered/solution/witness.pb
if "$tool" collect bad altered >bad.log 2>&1; then exit 1; fi
# Even freshly re-hashed files must produce the archived row.
(cd altered && find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum >SHA256SUMS)
if "$tool" collect changed altered >changed.log 2>&1; then exit 1; fi
if env -i PATH=/nonexistent LC_ALL=C "$bin" verify --solution "$PWD/altered/solution" >tamper.log 2>&1; then exit 1; fi
printf 'release harness smoke tests passed\n'
