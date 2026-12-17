# Extract required top-level scalar fields from a native RESULT or verify
# report. Nested producer metadata must not supply a missing checked field.
function bad(why) { print FILENAME ": " why >"/dev/stderr"; exit 1 }
function take(pattern) {
    sub(/^[[:space:]]*/, "", input)
    if (!match(input, pattern) || RSTART!=1) return ""
    token=substr(input,1,RLENGTH)
    input=substr(input,RLENGTH+1)
    return token
}
function item(root,    k,closechar,x) {
    if (take("^[{[]")) {
        closechar=(token=="{" ? "}" : "]")
        if (take("^\\" closechar)) return
        do {
            if (closechar=="}") {
                if (!take(string_token)) bad("expected JSON key")
                k=substr(token,2,length(token)-2)
                if (root && names[k]++) bad("duplicate field " k)
                if (!take("^:")) bad("missing JSON colon")
            }
            x=item(0)
            if (root) data[k]=x
        } while (take("^,"))
        if (!take("^\\" closechar)) bad("expected " closechar)
        return ""
    }
    if (take(string_token)) return substr(token,2,length(token)-2)
    if (take("^(true|false|null|-?[0-9]+([.][0-9]+)?([Ee][-+]?[0-9]+)?)")) return token
    bad("expected scalar")
}
{ input=input $0 "\n" }
END {
    string_token="^\"([^\"\\\\]|\\\\.)*\""
    item(1)
    if (input !~ /^[[:space:]]*$/) bad("unexpected trailing data")
    n=split(keys,want," ")
    for(i=1;i<=n;++i) {
        k=want[i]
        if (data[k] !~ /^[A-Za-z0-9_.-]+$/ || data[k]=="null") bad("missing or invalid " k)
        printf "%s%s",data[k],(i==n?"\n":"\t")
    }
}
