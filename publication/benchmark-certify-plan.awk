# Join the R5 score register, its final native owner replays, literal file
# digests, founder identities and the historical optimization intervals.
BEGIN {
    FS=OFS="\t"
    n=split(cases,order,",")
    if (!n) bad("empty selection")
    for (i=1;i<=n;++i)
        if (order[i]!~/^d([1-9]|10)$/ || want[order[i]]++) bad("invalid or duplicate case " order[i])
}
function bad(s) { print "invalid R5 selection: " s >"/dev/stderr"; failed=1; exit 1 }
FILENAME==ARGV[1] {
    if (FNR>1) { lo[$1]=$2; hi[$1]=$3; obs[$1]=$7; ref[$1]=$8 }
    next
}
FILENAME==ARGV[2] {
    if (FNR>1) { founder[$1]=$3; initial[$1]=$4 }
    next
}
FILENAME==ARGV[3] {
    if (FNR>1) {
        if ($2!="true" || checked[$1]++) bad("unclear replay at " $1)
        low[$1]=$3; high[$1]=$4; names[$1]=$5; reference[$1]=$6; source[$1]=$7; proof[$1]=$8
    }
    next
}
FILENAME==ARGV[4] {
    if (substr($0,65,4)=="  ./" && $0~/\/run\/witness.pb$/) literal[substr($0,69)]=substr($0,1,64)
    next
}
FNR>1 && ($1 in want) {
    c=$1; p=$9; t=$10
    tree=literal[t "/run/witness.pb"]
    if (seen[c]++ || NF!=12 || !(p in checked) || !(t in checked) ||
        $2!=lo[c] || $3!=hi[c] || $4!=low[p] || $5!=high[t] || $6!=$5-$4 ||
        $7!=$2-$4 || $8!=$5-$3 || $11!=proof[p] || $12!=founder[c] ||
        source[t]!=founder[c] || high[p]!=high[t] || p=="" || t=="" ||
        names[t]!=obs[c] || names[p]!=obs[c] || reference[t]!=ref[c] || reference[p]!=ref[c] ||
        length(tree)!=64 || t!~/\/fresh-d([1-9]|10)$/) bad("inconsistent record for " c)
    row[c]=c OFS lo[c] OFS hi[c] OFS $4 OFS $5 OFS initial[c] OFS p OFS t OFS proof[p] OFS \
           founder[c] OFS tree OFS obs[c] OFS ref[c] OFS low[t] OFS proof[t] OFS source[p]
}
END {
    if (failed) exit 1
    print "case","target_lower","target_upper","r5_lower","r5_upper","founder_total","proof_owner","tree_owner",\
          "r5_proof_sha256","founder_sha256","tree_sha256","observations_sha256","reference_sha256",\
          "solution_lower","solution_proof_sha256","r5_owner_source_sha256"
    for (i=1;i<=n;++i) {
        if (!seen[order[i]]) bad("missing " order[i])
        print row[order[i]]
    }
}
