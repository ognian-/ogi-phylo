# Accept only benchmark.sh's original fresh founder, problem and endpoint pins.
# Replays, warm starts and checkpoint trials never become continuation inputs.
BEGIN { FS=OFS="\t" }
function bad(why) { print "invalid fresh suite: " why >"/dev/stderr"; failed=1; exit 1 }
FNR==1 { next }
FILENAME==ARGV[1] {
    lower[$1]=$2; upper[$1]=$3; ua[$1]=$5; obs[$1]=$7; ref[$1]=$8
    next
}
FILENAME==ARGV[2] {
    src[$1]=$2; hash[$1]=$3; init[$1]=$4; opening[$1]=$5
    next
}
$2=="fresh" {
    c=$3
    if (c=="Startmat") {
        # The d-series interval register omits the large founder.
        lower[c]=52783; upper[c]=59406; ua[c]=1
        obs[c]="d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b"
        ref[c]="cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc"
    }
    if (!(c in lower) || !(c in src) || seen[c]++) bad("unknown or duplicate " c)
    expected="fresh-" c OFS "fresh" OFS c OFS src[c] OFS hash[c] OFS init[c] OFS opening[c] OFS \
             lower[c] OFS upper[c] OFS ua[c] OFS "-" OFS "-" OFS "-" OFS "-" OFS "-" OFS obs[c] OFS ref[c] OFS "-"
    if ($0!=expected) bad("changed plan for " c)
    print "s" suite "-" c, suite, $1, c, hash[c], init[c], lower[c], upper[c], obs[c], ref[c]
    fresh++
}
END { if (!failed && !fresh) bad("no fresh trials") }
