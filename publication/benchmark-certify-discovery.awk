# The parent native report passed bench-json.awk. Preserve every scalar in
# its discovery object, including counters exclusive to either executable.
BEGIN { FS=OFS="\t" }
function bad() { print "invalid discovery object at line " NR >"/dev/stderr"; fail=1; exit 1 }
function take(pattern) {
    sub(/^[[:space:]]*/,"",line)
    if (!match(line,pattern) || RSTART!=1) return 0
    token=substr(line,1,RLENGTH)
    line=substr(line,RLENGTH+1)
    return 1
}
{
    if (NF!=5) bad()
    prefix[NR]=$1 OFS $2 OFS $3 OFS $4
    line=$5
    if (!take("^[{]")) bad()
    do {
        if (!take("^\"[a-zA-Z_][a-zA-Z_0-9]*\"")) bad()
        k=substr(token,2,length(token)-2)
        if (!take("^:") || ((NR,k) in value)) bad()
        if (take("^\"([^\"\\\\]|\\\\.)*\"")) x=substr(token,2,length(token)-2)
        else if (take("^(true|false|null|-?[0-9]+([.][0-9]+)?([Ee][-+]?[0-9]+)?)")) x=token
        else bad()
        if (!seen[k]++) name[++n]=k
        value[NR,k]=x
    } while (take("^,"))
    if (!take("^[}]") || line!~/^[[:space:]]*$/) bad()
}
END {
    if (fail || !NR) exit 1
    printf "case\tsource\tarm\tpass"
    for (j=1;j<=n;j++) printf "\t%s", name[j]
    printf "\n"
    for (i=1;i<=NR;i++) {
        printf "%s",prefix[i]
        for (j=1;j<=n;j++) printf "\t%s",((i,name[j]) in value ? value[i,name[j]] : "-")
        printf "\n"
    }
}
