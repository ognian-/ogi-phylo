# Derive one immutable work list from the interval register, the released
# receipt list, and the original founder pins. All paths are archive-relative.
BEGIN { FS = OFS = "\t"; n = split(cases, ids, ",")
    for (i=1; i<=n; ++i) {
        id=ids[i]
        if (id !~ /^(d[1-9]|d10|Startmat)$/ || selected[id]++) bad("invalid or duplicate case " id)
    }
    print "trial","kind","case","source","source_sha256","initial","initial_UA",\
          "expected_lower","expected_upper","expected_UA","version","proof","proof_sha256",\
          "witness","witness_sha256","observations_sha256","reference_sha256","prior_source_sha256"
}
function bad(reason) { print "invalid benchmark plan: " reason >"/dev/stderr"; failed=1; exit 1 }
function wanted(kind,c) { return selected[c] && (mode==kind || (mode=="all" && kind!="checkpoint") || mode=="inputs") }
function emit(tag,kind,c,src,sh,start,a,l,u,ua,v,proof,ph,wit,wh) {
    if (!wanted(kind,c)) return
    print tag,kind,c,src,sh,start,a,l,u,ua,v,proof,ph,wit,wh,obs[c],ref[c],(kind=="checkpoint" ? priorpin[c] : "-")
    count++
}
FNR == 1 { next }
FILENAME==ARGV[1] {
    if ($1!="d" ++cases_read || $3-$2!=$4 || $22!="all_topologies" || $23!="unit_free_internal_fixed_reference_ua")
        bad("interval row " FNR)
    prior[$1]=$11; priorpin[$1]=$20; receipt[$1]=$17; tree[$1]=$12 "/source.pb"; treepin[$1]=$21
    low[$1]=$2; high[$1]=$3; ua[$1]=$5; obs[$1]=$7; ref[$1]=$8
    for (i=0;i<2;++i) {
        owner=$1 SUBSEP $(11+i)
        source[owner]=$(20+i); proof[owner]=$(17+i)
        if (!i) lower[owner]=$2; else upper[owner]=$3
    }
    next
}
FILENAME==ARGV[2] {
    if (FNR>19) next # The final row is a nonwinning d10 path challenger.
    owner=$1 SUBSEP $2
    if (seen[owner]++ || source[owner]!=$14 || proof[owner]!=$15 ||
        $11!=obs[$1] || $12!=ref[$1] || $5!=ua[$1] ||
        (owner in lower && lower[owner]!=$3) || (owner in upper && upper[owner]!=$4) ||
        $3>low[$1] || $4<high[$1]) bad("wrong or duplicate endpoint " $2)
    emit(sprintf("replay-%02d-%s",FNR-1,$1),"replay",$1,$2 "/source.pb",$14,
         "-","-",$3,$4,$5,$6,$2 "/proof.txt",$15,"-","-")
    receipts++
    next
}
FILENAME==ARGV[3] {
    if (FNR==2) {
        c="Startmat"; dir="atg-ab.AcpRA1PF/proofs/Startmat/lower"
        low[c]=52783; high[c]=59406; ua[c]=1
        obs[c]="d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b"
        ref[c]="cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc"
        prior[c]=dir; tree[c]=dir "/witness.pb"
        priorpin[c]="292f11e70b4255982cf5aa9b415d8526a73ec4cbab0357e79ee7a11686fd73f6"
        receipt[c]="410302b3c80083f89c716c04f7ae206278482950600d3227b24efd9aa1566ec3"
        treepin[c]="bf9eef054968992bd9b2b398eff964f016f0098786551d17295255cd19dd343b"
        emit("replay-19-Startmat","replay",c,dir "/source.pb",priorpin[c],
             "-","-",low[c],high[c],1,4,dir "/proof.txt",receipt[c],tree[c],treepin[c])
        emit("warm-d4","warm","d4","atg-ab.AcpRA1PF/proofs/d4/lower/source.pb",
             "6dd3a0e3957272fe13bed834c1d9dfb432acba8d65909d01022c4fb01ebb5789",
             14229,0,low["d4"],high["d4"],ua["d4"],"-","-","-","-","-")
    }
    if (!($1 in low) || founders[$1]++) bad("founder row " FNR)
    emit("checkpoint-" $1,"checkpoint",$1,tree[$1],treepin[$1],high[$1],ua[$1],
         low[$1],high[$1],ua[$1],"-",prior[$1] "/proof.txt",receipt[$1],"-","-")
    emit("fresh-" $1,"fresh",$1,$2,$3,$4,$5,low[$1],high[$1],ua[$1],"-","-","-","-","-")
}
END {
    if (failed) exit 1
    for (owner in source) if (!(owner in seen)) bad("missing endpoint")
    for (c in low) if (!(c in founders)) bad("missing founder " c)
    if (cases_read!=10 || receipts!=18 || !count) bad("incomplete or empty trial list")
}
