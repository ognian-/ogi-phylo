#!/usr/bin/env bash
# Audit direct payments on an ordered chain of already verified refits.
# This diagnostic reads the private L3DISC01/02 prefix. It confers no bound.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-fast-cohorts: $*" >&2; exit 1; }
(( $# >= 2 )) || die 'usage: benchmark-r13-fast-cohorts.sh INITIAL_RUN NEXT_RUN [NEXT_RUN ...]'
records=$(mktemp)
trap 'unlink -- "$records"' EXIT
last= old_count=0 old_bytes=0 t=0
for dir in "$@"; do
    f=$dir/discovery.bin
    size=$(stat -Lc %s -- "$f")
    (( size >= 328 && size <= 67108864 )) || die "bad discovery size for $dir"
    case $(head -c 8 -- "$f") in L3DISC01|L3DISC02) ;; *) die "unknown discovery format for $dir" ;; esac
    checksum=$(head -c -32 -- "$f" | sha256sum | cut -d' ' -f1)
    [[ $checksum == "$(tail -c 32 -- "$f" | od -An -v -tx1 | tr -d ' \n')" ]] ||
        die "bad discovery checksum for $dir"

    # Five uint64 lengths from the header. Each primitive uses three words
    # followed by its label pairs. The cut table and selection follow.
    words=(od -An -v --endian=little -tu8)
    read -r np nl nc ni ns < <("${words[@]}" -w40 -j200 -N40 -- "$f")
    for n in "$np" "$nl" "$nc" "$ni" "$ns"; do
        [[ $n =~ ^[0-9]{1,8}$ ]] || die "invalid extent in $dir"
    done
    bytes=$((24*np+16*nl))
    cuts=$((16*(nc+ni)))
    start=$((296+bytes+cuts))
    (( np >= old_count && bytes >= old_bytes && start+24*ns <= size-32 )) ||
        die "truncated or shrinking discovery in $dir"
    if [[ $last ]]; then
        # Original observation and reference identities, dimensions,
        # original primitives (including labels), and unchanged cuts.
        cmp -s -i8 -n64 -- "$last" "$f" && cmp -s -i104 -n40 -- "$last" "$f" &&
        cmp -s -i296 -n"$old_bytes" -- "$last" "$f" &&
        (( old_nc == nc && old_cuts == cuts )) &&
        cmp -s -i"$((296+old_bytes)):$((296+bytes))" -n"$cuts" -- "$last" "$f" ||
            die "different basis or non-appending input at $dir"
    fi
    printf 'round %s %s %s\n' "$t" "$np" "$nc" >> "$records"
    "${words[@]}" -w8 -j"$((296+old_bytes))" -N"$((bytes-old_bytes))" -- "$f" |
        awk -v j="$old_count" -v end="$np" '
          BEGIN { pos=1 }
          NR==pos { print "kind", j++, $1 }
          NR==pos+2 { if ($1>4194304) exit 1; pos=NR+1+2*$1 }
          END { if (pos!=NR+1 || j!=end) exit 1 }
        ' >> "$records"
    "${words[@]}" -w24 -j"$start" -N"$((ns*24))" -- "$f" |
        awk -v n="$ns" '
          NF!=3 || $2==0 || $3==0 { exit 1 }
          { print "paid", $1 }
          END { if (NR!=n) exit 1 }
        ' >> "$records"
    last=$f old_count=$np old_bytes=$bytes old_nc=$nc old_cuts=$cuts
    t=$((t+1))
done

awk '
  BEGIN { OFS="\t" }
  $1=="round" { t=$2; np=$3; nc=$4; next }
  $1=="kind" {
      born[$2]=t; kind[$2]=$3; added[t,$3]++
      next
  }
  $1=="paid" {
      j=$2
      if (j>=np+nc || used[t,j]++) { bad=1; exit }
      if (j>=np) next
      b=born[j]; k=kind[j]
      paid[b,t,k]++
      if (!(j in last) || last[j]<t-1) {
          arrivals[b,t,k]++
          if (j in last) returns[b,t,k]++
          else first[b,t,k]++
      }
      if (b==t) eager[j]=1
      if (eager[j]) retained[b,t,k]++
      last[j]=t
  }
  END {
      if (bad) exit 1
      print "born","seen","family","added","paid","newly_active","first_later","first_ever","returned","immediate_retained"
      for (b=0;b<=t;b++) for (k=3;k<=4;k++) for (s=b;s<=t;s++)
          print b,s,(k==3?"incidence":"shape"),added[b,k]+0,paid[b,s,k]+0,arrivals[b,s,k]+0,\
                (b<s?first[b,s,k]+0:0),first[b,s,k]+0,returns[b,s,k]+0,retained[b,s,k]+0
  }
' "$records"
