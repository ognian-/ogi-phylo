#!/usr/bin/env bash
# Compare compact branch traversals in a completed benchmark-pivots campaign.
# A record is a zero-based split(column,cut) or a leaf. Payment witnesses
# are parsed for framing only. This diagnostic never verifies an exclusion.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-prefix: $*" >&2; exit 1; }
if [[ ${1:-} == --help || ${1:-} == -h ]]; then
    echo 'Usage: publication/benchmark-prefix.sh CAMPAIGN_DIR'
    exit 0
fi
[[ $# == 1 ]] || die 'expected one benchmark-pivots campaign directory'
cd -- "$1"
tmp=$(mktemp -d)
cleanup() {
    local file
    for file in "$tmp"/{trials,records}; do
        if [[ -f $file ]]; then unlink "$file"; fi
    done
    rmdir -- "$tmp"
}
trap cleanup EXIT

# Check only the local archive files we consume, allowing the campaign
# directory to be relocated without opening paths from a checksum list.
pinned() {
    local want actual
    want=$(awk -v path="/$2" '
        substr($0,length($0)-length(path)+1)==path {print $1; ++hits}
        END {if(hits!=1) exit 1}' "$1") || die "missing or ambiguous digest for $2"
    actual=$(sha256sum < "$2")
    [[ ${actual%% *} == "$want" ]] || die "digest mismatch for $2"
}

# Follow the declared extent. L3DISC02 has five counters after the prefix.
decode() {
    local name=$1 file=$2 nodes=$3 leaves=$4 bytes=$5
    local size actual trailer=32 len offset base bound sites columns rows prim flags total full_prim
    size=$(stat -c %s -- "$file")
    ((size > 328 && size <= 67108864)) || die "$name invalid discovery size"
    actual=$(head -c -32 -- "$file" | sha256sum)
    [[ ${actual%% *} == "$(tail -c32 -- "$file" | od -An -v -tx1 | tr -d ' \n')" ]] ||
        die "$name invalid embedded digest"
    case $(head -c8 -- "$file") in
        L3DISC01) ;;
        L3DISC02) trailer=72 ;;
        *) die "$name unsupported discovery version" ;;
    esac
    read -r len < <(od -An -tu8 --endian=little -j288 -N8 "$file")
    [[ $len =~ ^[0-9]{2,7}$ && ($bytes == - || $bytes == "$len") ]] || die "$name wrong prefix length"
    offset=$((size - trailer - len))
    ((offset >= 296 && len > 89 && len <= 8388608)) || die "$name invalid prefix extent"
    [[ $(dd if="$file" bs=1 skip="$offset" count=8 status=none) == L3BOX002 ]] ||
        die "$name unsupported branch version"
    read -r base bound sites columns rows prim < <(
        od -An -tu8 --endian=little -w48 -j"$((offset+8))" -N48 "$file")
    read -r flags < <(od -An -tu1 -j"$((offset+88))" -N1 "$file")
    if [[ $name == seed ]]; then
        [[ $bound =~ ^[0-9]{1,8}$ && $sites =~ ^[1-9][0-9]{0,7}$ && $columns =~ ^[1-9][0-9]{0,7}$ ]] &&
            ((sites <= columns && bound <= 10000000)) || die 'invalid seed domain'
        domain="$base $bound $sites $columns"
    fi
    [[ "$base $bound $sites $columns" == "$domain" ]] || die "$name incompatible box dimensions or target"
    [[ $rows =~ ^[1-9][0-9]{0,8}$ && $prim =~ ^[0-9]{1,9}$ ]] && ((prim <= rows)) ||
        die "$name invalid compact matrix"
    case $flags in
        2|3) ;;
        6|7|14|15)
            read -r total full_prim < <(od -An -tu8 --endian=little -j"$((size-trailer-16))" -N16 "$file")
            [[ $total =~ ^[1-9][0-9]{0,7}$ && $full_prim =~ ^[0-9]{1,8}$ ]] &&
                ((total >= rows && full_prim <= total && full_prim >= prim && total-full_prim >= rows-prim)) ||
                die "$name invalid row mask"
            len=$((len - 16 - ((total+7)/8)*(1+((flags&8)!=0)))) ;;
        *) die "$name unsupported compact flags" ;;
    esac
    ((len > 89)) || die "$name empty prefix"
    od -An -v -w256 -tu1 -j"$((offset+89))" -N"$((len-89))" "$file" |
    awk -v name="$name" -v limit="$bound" -v columns="$columns" -v rows="$rows" \
        -v nodes="$nodes" -v leaves="$leaves" -v bytes="$((len-89))" '
    function bad(s) {print "benchmark-prefix: " name " " s > "/dev/stderr"; exit 1}
    # Consume unsigned LEB128. Check even the high byte of a 64-bit
    # payment without converting its value to an inexact awk number.
    function varint(mass,   b,n,p,i) {
        p=1
        for(i=0;i<10;i++) {
            if(pos==NF) {
                if((getline)<=0) bad("short varint")
                pos=0
            }
            b=$(++pos); used++
            if((i==9 && b>1) || (!mass && i>4)) bad("integer overflow")
            if(!mass) n+=(b%128)*p
            if(b<128) {
                if(!b && (i || mass)) bad("noncanonical or zero payment")
                return n+0
            }
            p*=128
        }
        bad("unterminated varint")
    }
    # Canonical ranges let different split orders describe the same box.
    function box(   i,j,x,n,key) {
        for(i=1;i<=depth;i++) {
            x=col[i]
            if(seen[x]==count) continue
            seen[x]=count
            j=++n
            while(j>1 && order[j-1]>x) {order[j]=order[j-1]; j--}
            order[j]=x
        }
        for(i=1;i<=n;i++) {
            x=order[i]
            key=key x "=" low[x] "-" high[x] ","
        }
        return "box:" key
    }
    BEGIN {
        OFS="\t"
        while(used<bytes) {
            if(done) bad("records after completed traversal")
            x=varint(0); v=varint(0); count++
            if(x) {
                if(!(x in high)) {low[x]=0; high[x]=limit}
                if(x>columns || v<low[x] || v>=high[x]) bad("illegal split")
                col[++depth]=x; lo[depth]=low[x]; hi[depth]=high[x]
                cut[depth]=v; right[depth]=0; high[x]=v
                print name,"split(" (x-1) "," v ")","-"
                continue
            }
            if(!v || v>rows || v>(bytes-used)/2) bad("invalid payment count")
            nextrow=0
            for(i=0;i<v;i++) {
                nextrow+=varint(0)+1
                if(nextrow>rows) bad("bad payment index")
                varint(1)
            }
            closed++
            print name,"leaf",box()
            while(depth && right[depth]) {
                x=col[depth]; low[x]=lo[depth]; high[x]=hi[depth]; depth--
            }
            if(!depth) done=1
            else {
                x=col[depth]; low[x]=cut[depth]+1; high[x]=hi[depth]; right[depth]=1
            }
        }
        if(used!=bytes || (nodes!="-" && (count!=nodes || closed!=leaves)))
            bad("checkpoint totals disagree")
    }' >> "$tmp/records"
}

pinned outputs.sha256 results.tsv
awk '
    BEGIN {FS=OFS="\t"}
    NR==1 {for(i=1;i<=NF;i++) col[$i]=i; next}
    function val(k) {if(!(k in col)) exit 1; return $(col[k])}
    {
        if($1 !~ /^(pivots|work)$/ || $2 !~ /^(measure|siblings|both)$/ ||
           val("checkpoint_nodes") !~ /^[1-9][0-9]*$/ || val("checkpoint_leaves") !~ /^[0-9]+$/ ||
           val("checkpoint_bytes") !~ /^[1-9][0-9]*$/ ||
           seen[$1,$2]++ || val("checkpointed")!="true") exit 1
        print $1 "-" $2,val("state"),val("checkpoint_nodes"),val("checkpoint_leaves"),val("checkpoint_bytes")
    }
    END {if(NR<2) exit 1}
' results.tsv > "$tmp/trials" || die 'malformed campaign results'
seed=
while IFS=$'\t' read -r arm state nodes leaves bytes; do
    pinned outputs.sha256 "$arm/profile.sha256"
    pinned "$arm/profile.sha256" "$arm/outputs.sha256"
    pinned "$arm/outputs.sha256" "$arm/pins.sha256"
    pinned "$arm/pins.sha256" "$arm/seed/discovery.bin"
    if [[ -z $seed ]]; then
        seed=$arm/seed/discovery.bin
        decode seed "$seed" - - -
    fi
    cmp -s "$seed" "$arm/seed/discovery.bin" || die "different seed for $arm"
    run=$arm/long-plain/s1/run/discovery.bin
    actual=$(sha256sum < "$run")
    [[ ${actual%% *} == "$state" ]] || die "$arm state digest differs from results"
    cmp -s -i8 -n64 "$seed" "$run" || die "$arm observation or reference changed"
    decode "$arm" "$run" "$nodes" "$leaves" "$bytes"
done < "$tmp/trials"

awk '
    BEGIN {FS=OFS="\t"}
    !($1 in n) {arms[++m]=$1}
    {r[$1,++n[$1]]=$2; if($2=="leaf") boxes[$1,$3]=1}
    END {
        print "left","right","nodes_left","nodes_right","shared_records","shared_prefix_leaves", \
              "shared_leaf_boxes","next_left","next_right"
        for(i=1;i<m;i++) for(j=i+1;j<=m;j++) {
            a=arms[i]; b=arms[j]; leaves=shared=0
            for(k=1;k<=n[a] && k<=n[b] && r[a,k]==r[b,k];k++) leaves+=r[a,k]=="leaf"
            for(pair in boxes) {
                split(pair,key,SUBSEP)
                if(key[1]==a && (b,key[2]) in boxes) shared++
            }
            print a,b,n[a],n[b],k-1,leaves,shared,(k>n[a]?"end":r[a,k]),(k>n[b]?"end":r[b,k])
        }
    }
' "$tmp/records"
