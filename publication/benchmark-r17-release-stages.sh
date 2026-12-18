#!/usr/bin/env bash
# Preserve the audited R16 trajectory and append R17 discovery metadata.
# Keep the raw packing fraction as text, even above exact double range.
set -euo pipefail
export LC_ALL=C
(( $# )) || { echo "usage: $0 RUN_DIRECTORY..." >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
first=1
for d in "$@"; do
    run=$d/solution/RUN.json
    if [[ -f $d/RUN.json && ! -d $d/solution ]]; then run=$d/RUN.json; fi
    "$here/benchmark-r16-stages.sh" "$d" | RUN=$run awk -F '\t' -v first="$first" '
        function field(x,key,    bits) {
            if(!match(x,"\"" key "\"[[:space:]]*:[[:space:]]*([0-9]+|true|false)",bits))return "-"
            return bits[1]
        }
        BEGIN{
            OFS=FS
            f=ENVIRON["RUN"]
            while((getline line < f)>0)text=text line
            close(f)
            if(match(text,/"campaign"[[:space:]]*:[[:space:]]*\[([^][]*)\]/,m)){
                n=patsplit(m[1],list,/\{[^{}]*\}/)
                for(i=1;i<=n;++i)if(field(list[i],"stage")!=(i-1))exit 1
            }
        }
        NR==1{
            if(first)print $0,"cap","pack_n","pack_d","rows","stalled"
            next
        }
        $4=="-"{print $0,"-","-","-","-","-";next}
        {
            if($4+1>n)exit 1
            x=list[$4+1]
            print $0,field(x,"cap"),field(x,"pack_n"),field(x,"pack_d"),field(x,"rows"),field(x,"stalled")
        }'
    first=0
done
