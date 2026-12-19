# GNU awk. Score only the d10 pair after the R20 collector has validated
# sealed trials, command lines, solution identities, owners and charges.
BEGIN { FS=OFS="\t" }
function bad(s) { print "d10 pair: " s >"/dev/stderr"; invalid=1; exit 1 }
FNR==1 { next }
ARGIND==1 {
    if($1!="d10" || $3!="public" || $4!=(FNR==2?"cold":"repeat") ||
       $2 in panel || $4 in trial || $6!=($4=="cold"?"witness.pb":$2 ".pb"))bad("bad launch")
    trial[$4]=$2; panel[$2]=$4
    next
}
ARGIND==2 {
    t=$2
    if($1!="d10" || !(t in panel) || seen[t]++ || $3!=binary ||
       $4!=3900 || $5!=4 || $6!=16384 || $7!=1040000000000 || $8!=120000000000 ||
       $9!="4" || $60!=799403361 || $12!=629 || $13!=628)bad("foreign or off-budget trial")
    tree[t]=$16; lower[t]=$18
    if($15=="bounded" || $15=="optimal"){
        if($47!=0 || $16!~/^[0-9]+$/ || $18!~/^[0-9]+$/)bad("invalid replay")
        valid[t]=1; ++verified
        a=($16<=629); b=($18>=628)
        trees+=a; bounds+=b; both+=(a && b)
    }
    next
}
ARGIND==3 {
    if($1!="d10" || !($2 in seen))bad("foreign stage")
    ++stages[$2]
    # The R20 stage reader already reconciles every cumulative charge.
    # Check the per-call ceiling as well, including capped attempts.
    if(valid[$2] && $4!="-" && ($27!~/^[0-9]+$/ || $14+0>$27+0))bad("bad stage cap")
    next
}
ARGIND==4 && $1=="d10" {
    if(++gates!=1 || $2!=629 || $3!=628 || $5!=2 || $6!=verified+0 ||
       $12!=trees+0 || $13!=bounds+0 || $15!=both+0 || $21!=1 || $22!="MATCH" ||
       $23!=(both==2?"PASS":"FAIL"))bad("inconsistent R20 pair")
}
END {
    if(invalid)exit 1
    if(length(trial)!=2 || length(seen)!=2 || length(stages)!=2 || gates!=1)bad("missing pair")
    c=trial["cold"]; r=trial["repeat"]
    print "strict","case","mode","attempts","verified","tree_target","lower_target",
          "tree_hits","lower_hits","both_hits","cold_trial","cold_tree","cold_lower",
          "repeat_trial","repeat_tree","repeat_lower","binary_sha256"
    print (both==2?"PASS":"FAIL"),"d10","public",2,verified+0,629,628,
          trees+0,bounds+0,both+0,c,tree[c],lower[c],r,tree[r],lower[r],binary
}
