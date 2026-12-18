#!/usr/bin/env bash
# Run paired growth trials, or read existing trials without modifying them.
# Replay source + proof in isolation under R13 in either mode.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-growth: $*" >&2; exit 1; }
(( $# == 3 || $# == 4 )) || die 'usage: benchmark-r14-growth.sh R13_DIR R14_BINARY NEW_AUDIT_DIR [EXISTING_GROWTH_DIR]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
r13=$(realpath -e -- "$1")
r14=$(realpath -e -- "$2")
legacy=$r13/final/install/bin/larch3
digest() { sha256sum | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ -x $r14 && -x $legacy && $(digest < "$legacy") == 0ea3f55794898d13d1b5f90c885b08b0c34ede651f03194421fcf5dcdd03f6ef ]] ||
    die 'missing executable or unrecognized R13 verifier'
[[ ${CPU:-0} =~ ^[0-9]+$ ]] || die 'CPU must identify one processor'
mkdir -- "$3"
out=$(realpath -e -- "$3")
if (( $# == 4 )); then
    growth=$(realpath -e -- "$4")
    collect=1
else
    growth=$out/growth
    mkdir "$growth"
    collect=0
fi
sha256sum -- "$legacy" "$r14" "$here"/{benchmark-r14-growth.sh,bench-json.awk} > "$out/inputs.sha256"
arms=(base reuse more)
if [[ ${TAIL_BINARY:-} ]]; then
    tail_binary=$(realpath -e -- "$TAIL_BINARY")
    [[ -x $tail_binary ]] || die 'missing TAIL_BINARY'
    sha256sum -- "$tail_binary" >> "$out/inputs.sha256"
    arms+=(tail)
fi
# Compare the entire original row bank and terminal slate to the next
# opening. A row is identified by its primitive or cut ordinal. Rows arrive
# before cuts in the next process, so compare sorted records.
snapshot() {
    awk -v frame="$2" -F '\t' '
        BEGIN {OFS=FS}
        $1=="H" || $1=="B" || $1=="W" {print}
        ($1=="M" && $2==frame) || ($1=="R" && (frame>=0 || $2<0)) {$2="-"; print}
    ' "$1/HISTORY.tsv" | sort | digest
}
# The second separator call may have different input prices. Compare
# multisets of whole row definitions excluding the newly assigned ordinal.
batch() {
    awk -v f="$2" -F '\t' '$1=="R" && $2==f {print}' "$1/HISTORY.tsv" | cut -f5- | sort
}

# Independent numerical diagnostic. Only terminal basis keys are persisted.
# See the little-endian lengths in topology_certify_discovery_state.cpp.
basic_rows() {
    local file=$1 np nl nc ni ns keep keys skip n
    local -a words=(od -An -v --endian=little -tu8)
    case $(head -c 8 -- "$file") in L3DISC01|L3DISC02) ;; *) die "unknown checkpoint $file" ;; esac
    [[ $(head -c -32 -- "$file" | digest) == "$(tail -c 32 -- "$file" | od -An -v -tx1 | tr -d ' \n')" ]] ||
        die "checkpoint checksum $file"
    read -r np nl nc ni ns keep keys < <("${words[@]}" -w56 -j200 -N56 -- "$file")
    for n in "$np" "$nl" "$nc" "$ni" "$ns" "$keep" "$keys"; do
        [[ $n =~ ^[0-9]{1,8}$ ]] || die "bad checkpoint extent $file"
    done
    skip=$((296 + 24*(np+ns) + 16*(nl+nc+ni) + keep))
    (( keys > 0 && keys <= 3072 && skip+16*keys <= $(stat -Lc %s -- "$file")-32 )) ||
        die "missing basis $file"
    "${words[@]}" -w16 -j"$skip" -N"$((keys*16))" -- "$file" |
        awk -v p="$np" -v n="$keys" -v c="$nc" '
            NF!=2 || $1>=p+c || (NR>1 && $1<=prev) {exit 1}
            {prev=$1; print "K\t" ($1<p ? "p" $1 : "g" ($1-p))}
            END {if (NR!=n) exit 1}'
}

fitkeys='case arm frame fit_work pivots converged limited numerator denominator packing_floor added base_overlap paid shared_paid immediate delayed_first inherited_first returned'
totals='lower_bound upper_bound generation_work round_pricing_work round_pivots history_work work verify_work peak_bytes elapsed_ns'
reuse='reuse_attempts reused reuse_fallbacks reuse_slots reuse_basics reuse_zero reuse_work'
header="$fitkeys $totals $reuse proof_sha256"
printf '%s\n' "${header// /$'\t'}" > "$out/results.tsv"

summarize() {
    local src=$growth/$id-$arm ref=$growth/$id-base check=$out/$id-$arm
    local report=$src/RESULT.json history=$src/HISTORY.tsv
    local fitstats endpoints dims metrics receipt anchor overlap key common_to=0
    mkdir "$check" "$check/isolated"
    sha256sum -- "$src"/{source.pb,proof.txt,discovery.bin,RESULT.json,HISTORY.tsv} >> "$out/inputs.sha256"
    cp -- "$src"/{source.pb,proof.txt} "$check/isolated/"
    env PATH=/nonexistent "$legacy" verify --certificate "$check/isolated" --seconds 1200 \
        --verify-work 100000000000 --memory-mib 4096 > "$check/replay.json"
    receipt=$(fields "$check/replay.json" proof_sha256)
    basic_rows "$src/discovery.bin" > "$check/basis.tsv"
    [[ $(fields "$check/replay.json" 'verified lower_bound upper_bound') == "$(fields "$report" 'verified lower_bound upper_bound')" &&
       $(fields "$check/replay.json" source_sha256) == "$(digest < "$parent/source.pb")" &&
       $receipt == "$(digest < "$src/proof.txt")" ]] || die "verification mismatch $id $arm"
    [[ $(fields "$report" 'verified mode fast history saved_state rounds history_frames') == \
       "$(tab true full true true true "$rounds" "$((rounds+1))")" &&
       $(fields "$report" prior) == "$(fields "$parent/RESULT.json" lower_bound)" &&
       $(fields "$report" history_sha256) == "$(digest < "$history")" &&
       $(fields "$report" work) -le $cap && $(fields "$report" verify_work) -le 100000000000 ]] ||
       die "unexpected result or history $id $arm"
    anchor=$(digest < "$parent/proof.txt")
    [[ $(awk -F '\t' '$1=="P" {print $3}' "$history") == "$anchor" &&
       $(snapshot "$parent" "$(fields "$parent/RESULT.json" rounds)") == "$(snapshot "$src" -1)" ]] ||
       die "opening proof, coordinates, row definitions or slate changed $id $arm"
    metrics=$'-\t-\t-\t-\t-\t-\t-'
    overlap='- -'
    : > "$check/comparison.tsv"
    if [[ $arm == reuse || $arm == tail ]]; then
        [[ $(fields "$report" incremental) == true ]] || die "incremental mode missing $id"
        metrics=$(fields "$report" "$reuse")
    fi
    if [[ $arm == reuse ]]; then
        # Require identical coordinates, checked slate, numerical starting
        # prices and complete ordered first batch before scoring this pair.
        for key in base reuse; do
            awk -F '\t' '$1=="F" && $2>1 {exit}
                $1=="R" || (($1=="D" || $1=="M") && $2==0) {print}' \
                "$growth/$id-$key/HISTORY.tsv" > "$check/$key.start"
            batch "$growth/$id-$key" 1 > "$check/$key.1"
            batch "$growth/$id-$key" 2 > "$check/$key.2"
            awk -F '\t' '$1=="R" && $2==2' "$growth/$id-$key/HISTORY.tsv" > "$check/$key.ordered"
        done
        cmp "$check/base.start" "$check/reuse.start"
        cmp "$check/base.1" "$check/reuse.1"
        overlap="$(wc -l < "$check/base.1") $(comm -12 "$check/base.2" "$check/reuse.2" | wc -l)"
        # Compare paid ordinals only through the last identical prefix.
        common_to=1
        if cmp -s "$check/base.ordered" "$check/reuse.ordered"; then common_to=2; fi
        awk -F '\t' '$1=="M" && $2>=0 {print "Q\t" $2 "\t" $4}' "$ref/HISTORY.tsv" > "$check/comparison.tsv"
    fi
    endpoints=$(tab "$(fields "$report" "$totals")" "$metrics" "$receipt")
    dims=$(fields "$report" 'rows added final_rows columns paid new_paid')
    fitstats=$(fields "$report" 'pricing_work pivots round_pricing_work round_pivots numerator denominator packing_lower')
    awk -F '\t' -v audit="$check/tight.tsv" -v id="$id" -v arm="$arm" -v rounds="$rounds" -v dims="$dims" -v expected="$fitstats" \
        -v totals="$endpoints" -v overlap="$overlap" -v common_to="$common_to" '
        function bad(msg) {print FILENAME ": " msg >"/dev/stderr"; failed=1; exit 1}
        # Decode nonnegative binary64 prices from decimal bit strings.
        # Split the integer before conversion so each limb is exact.
        function price(bits,    n,hi,lo,q,e,fraction) {
            n=length(bits)
            if (n<5) return (bits+0)*2^(-1074)
            hi=substr(bits,1,n-4)+0
            lo=(hi%65536)*10000+substr(bits,n-3)
            q=int(hi/65536)*10000+int(lo/65536)
            e=int(q/2^36)
            if (e>=2047) bad("invalid price bits")
            fraction=((q%2^36)*65536+lo%65536)/2^52
            return (e ? (1+fraction)*2^(e-1023) : fraction*2^(-1022))
        }
        BEGIN {
            OFS=FS; OFMT=CONVFMT="%.0f"
            split(dims, size); split(expected, costs); split(overlap, common, " ")
            m=split(totals, fields)
            for(i=1;i<=m;i++) blank=blank (i>1?OFS:"") "-"
        }
        $1=="K" {basic[$2]=1; next}
        $1=="Q" {control[$2,$3]=1; next}
        $1=="H" && ($2!=1 || $3!="full" || $9!=1) {bad("history type")}
        $1=="R" {
            if ($4 in born || $3!=0 || $2!=n-1 || NF!=11) bad("row identity")
            born[$4]=$2
            if ($4 in basic) {rhs[$4]=$7; terms[$4]=$9}
            if ($2<0) inherited++
            else added[$2]++
            rows++
        }
        $1=="F" {
            if ($2!=n || $11!=1 || $9<=0 || $10!=int(($8+$9-1)/$9)) bad("frame")
            if (!n && ($5!=costs[1] || $4!=costs[2])) bad("opening accounting")
            if (n) {work+=$5; pivots+=$4}
            if (n==rounds && ($8!=costs[5] || $9!=costs[6] || $10!=costs[7])) bad("final packing")
            result[n++]=$5 OFS $4 OFS $6 OFS $7 OFS $8 OFS $9 OFS $10
        }
        $1=="D" {
            if ($2!=n-1 || $3!=0 || $4!=prices[$2]++) bad("price columns")
            if ($2==rounds) dual[$4]=price($5)
        }
        $1=="M" && $2>=0 {
            f=$2+0; k=$4
            if (!(k in born) || $3!=0 || $5<=0 || $6<=0 || f!=n-1 || (k in last && last[k]>=f)) bad("slate")
            paid[f]++
            if ((f,k) in control) shared[f]++
            if (f==rounds && born[k]>0) purchased++
            if (f>0) {
                if (born[k]==f) first[f]++
                else if (!(k in last)) {
                    if (born[k]>0) delayed[f]++
                    else inherited_first[f]++
                } else if (last[k]<f-1) returned[f]++
            }
            last[k]=f
        }
        $1=="E" {ok=($2==n && n==rounds+1)}
        END {
            if (failed) exit 1
            if (!ok || work!=costs[3] || pivots!=costs[4] || inherited!=size[1] || rows-inherited!=size[2] ||
                rows!=size[3] || paid[rounds]!=size[5] || purchased+0!=size[6]) bad("round accounting")
            for (k in basic) {
                if (!(k in terms)) bad("unknown basic")
                delta=rhs[k]; scale=1; count=split(terms[k], cs, ",")
                for (j=1;j<=count;j++) {
                    if (split(cs[j], a, ":")!=2 || !(a[1] in dual)) bad("basic coefficient")
                    delta-=a[2]*dual[a[1]]
                    v=a[2]<0 ? -a[2] : a[2]
                    if (v>scale) scale=v
                }
                delta=(delta<0 ? -delta : delta)/scale
                if (delta>maximum) maximum=delta
                basics++
            }
            printf "%d\t%.12g\n",basics,maximum > audit
            if (!(maximum<=1e-7)) bad("basic price residual")
            for (f=0;f<n;f++) {
                if (prices[f]!=size[4]) bad("number of prices")
                print id,arm,f,result[f],added[f]+0,(arm=="reuse" && f ? common[f] : "-"),paid[f]+0,
                      (arm=="reuse" && f<=common_to ? shared[f]+0 : "-"),
                      first[f]+0,delayed[f]+0,inherited_first[f]+0,returned[f]+0,(f==rounds?totals:blank)
            }
        }' "$check/basis.tsv" "$check/comparison.tsv" "$history" | tee -a "$out/results.tsv"
}

for id in d3 d4; do
    case $id in
        d3) frozen=$r13/d3-tail; pin=2a30b1a881cf62b08244ce50702a124539168bc9694357525d7b21132a3339e2 ;;
        d4) frozen=$r13/d4/long; pin=337b5cc7f73794c5b1718c1a5a85cae833c1fb5a6dde8030c8719da5e736ad45 ;;
    esac
    [[ $(cd "$frozen" && sha256sum source.pb proof.txt discovery.bin | digest) == "$pin" &&
       $(fields "$frozen/RESULT.json" history_sha256) == "$(digest < "$frozen/HISTORY.tsv")" ]] ||
        die "unexpected frozen input for $id"
    sha256sum -- "$frozen"/{source.pb,proof.txt,discovery.bin,HISTORY.tsv,RESULT.json} >> "$out/inputs.sha256"
    for arm in "${arms[@]}"; do
        producer=$legacy
        rounds=2
        cap=400000000000
        parent=$frozen
        flags=()
        case $arm in
            reuse) producer=$r14; flags=(--incremental) ;;
            more) parent=$growth/$id-base; rounds=4; cap=500000000000 ;;
            tail) parent=$growth/$id-more; producer=$tail_binary; flags=(--incremental) ;;
        esac
        if (( !collect )); then
            command=(env PATH=/nonexistent "$producer" refit --fast --history "${flags[@]}" --rounds "$rounds"
                --resume "$parent" --work "$cap" --verify-work 100000000000 --seconds 3600
                --memory-mib 4096 --out "$growth/$id-$arm")
            if [[ ${CPU:-} ]]; then command=(taskset -c "$CPU" "${command[@]}"); fi
            { printf '%q ' "${command[@]}"; echo; } >> "$out/commands"
            "${command[@]}" > "$out/$id-$arm.log"
            cmp "$out/$id-$arm.log" "$growth/$id-$arm/RESULT.json"
        fi
        summarize
    done
done
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
