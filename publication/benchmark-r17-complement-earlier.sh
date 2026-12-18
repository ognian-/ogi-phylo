#!/usr/bin/env bash
# The R15 price fit precedes contact generation. Keep that fit and
# only the original R12 rows. Try the R17 payments on this smaller bank.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 R12_ARCHIVE R15_ARCHIVE R17_RUNS" >&2; exit 1; }
here=$(cd -- "$(dirname -- "$0")" && pwd)
old=$1/portfolio/trials/d1/retained/portfolios/run
a=$2/contact/complements/run
b=$2/contact/mixed/run
sha() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(sha "$a/HISTORY.tsv") == 5928742a5de3d4abcbf39f594b78c8dc71ca98bb09411069557b2408ebd79784 &&
   $(sha "$b/HISTORY.tsv") == 83adcee38466d2e7f027f2533ecac6092efb1c7a6fa313f874d8e84480605a7d &&
   $(sha "$old/proof.txt") == 94c79f9a41dbd0c74dd2fa53e574d9b8d2fa3fdf16114d2ac7b51cdf11866bd5 ]]
cmp "$a/proof.txt" "$b/proof.txt"
cmp "$old/source.pb" "$a/source.pb"
cmp "$a/source.pb" "$b/source.pb"
opening() {
    awk -F '\t' -v OFS='\t' -v pin="$(sha "$old/proof.txt")" '
      $1=="H" {print}
      $1=="P" {if($2 || $3!=pin || $5!=23094 || $6!=1727) exit 1; p++}
      $1=="F" && $2==0 {if($6!=1 || $7 || $8!=21998 || $9!=2) exit 1; f++}
      $1=="R" && $2==-1 {print; rows++}
      $1=="M" && $2==0 {$2=1; print; paid++}
      END {if(p!=1 || f!=1 || rows!=24821 || paid!=317) exit 1}
    ' "$1/HISTORY.tsv"
}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
opening "$a" > "$tmp/a"
opening "$b" > "$tmp/b"
cmp "$tmp/a" "$tmp/b"
gawk -f "$here/benchmark-r17-complement-audit.awk" "$tmp/a" "$a/proof.txt" "$3/d1-release/run/proof.txt"
