#!/usr/bin/env bash
# Preserve the audited R16 trajectory and R17 metadata. Append R18
# controller counters. Read packing fractions as exact integer strings.
set -euo pipefail
export LC_ALL=C
(( $# )) || { echo "usage: $0 RUN_DIRECTORY..." >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
first=1
for d in "$@"; do
    sol=$d/solution
    if [[ -f $d/RUN.json && ! -d $sol ]]; then sol=$d; fi
    pilot=$'-\t-\t-'
    if [[ -s $sol/evidence/RESULT.json ]]; then
        pilot=$(awk -v keys='work verify_work elapsed_ns' -f "$here/bench-json.awk" "$sol/evidence/RESULT.json")
    fi
    "$here/benchmark-r16-stages.sh" "$d" | RUN="$sol/RUN.json" PILOT="$pilot" awk -F '\t' -v first="$first" '
        function fail(x) { print f ": " x > "/dev/stderr"; exit 1 }
        function field(x,key,    bits) {
            if(!match(x,"\"" key "\"[[:space:]]*:[[:space:]]*(-?[0-9]+|true|false|null)",bits))return "-"
            if(key=="checkpoint" || key=="parent" || key=="repeated_from"){
                if(bits[1]=="null")return -1
                if(bits[1] !~ /^(-1|[0-9]+)$/)fail("invalid stage index for " key)
            }
            return bits[1]
        }
        # R16 infers the pre-campaign cost by subtracting all attempted
        # stages from the final total. Check that residual independently
        # against the cold pilot, optional guidance and both floor probes.
        function charge(key,    value) {
            value=field(top,key)
            if(value !~ /^[0-9]+$/)fail("invalid charge for " key)
            return value+0
        }
        function opening(    p,v,a) {
            split(ENVIRON["PILOT"],a,FS)
            if(field(top,"pilot_limited")=="true"){
                p=int(charge("work_limit")/8)
                if(p>600000000)p=600000000
                v=int(charge("verify_work_limit")/8)
            }else if(a[1]!="-"){
                p=a[1]+0; v=a[2]+0
            }
            v+=charge("guidance_work")
            if(field(top,"screen_work")!="-"){
                p+=charge("screen_work")
                v+=charge("screen_verify")
            }
            if(p!=$16-$14 || v!=$17-$15)fail("unreconciled opening charges")
        }
        BEGIN{
            OFS=FS
            f=ENVIRON["RUN"]
            while((getline line < f)>0)text=text line
            close(f)
            top=text
            if(match(text,/"campaign"[[:space:]]*:[[:space:]]*\[([^][]*)\]/,m)){
                top=substr(text,1,RSTART-1) substr(text,RSTART+RLENGTH)
                n=patsplit(m[1],list,/\{[^{}]*\}/)
                for(i=1;i<=n;++i)if(field(list[i],"stage")!=(i-1))fail("stage index")
            }
            checkpoint=field(top,"checkpoint")
            keys="cap pack_n pack_d rows stalled restore_work startup_work load_ns replay_ns elapsed_ns end_ns repeated restore_limited parent refit_rounds productive"
            fields=split(keys,key," ")
            gsub(/ /,OFS,keys)
        }
        NR==1{
            if(first)print $0,keys,"checkpoint","repeated_from","pilot_work","pilot_verify_work","pilot_elapsed_ns"
            next
        }
        {
            if(NR==2 && ($3=="optimal" || $3=="bounded") && field(top,"resume")=="false")opening()
            x=""
            if($4!="-"){
                if($4+1>n)fail("missing stage")
                x=list[$4+1]
            }
            suffix=""
            for(i=1;i<=fields;++i)suffix=suffix OFS field(x,key[i])
            print $0 suffix,checkpoint,field(x,"repeated_from"),ENVIRON["PILOT"]
        }'
    first=0
done
