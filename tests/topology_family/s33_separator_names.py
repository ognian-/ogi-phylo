"""Finite exact-name controls against S32 and the prior direct and factored solvers."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
from time import perf_counter_ns

from optimal import brute, check
from s31_census import save
from s32_separator_cases import Case,data,panels
from s32_separator_exact import name_digest,native
from s32_separator_native import OPTIONS,PIN,invoke,source
from s33_separator_oracle import anatomy,preprocess,price,signed
from s33_separator_panel import COMPARISONS,encode
from s33_separator_run import PREVIOUS,execute,table

LIMIT=250000


def literal(z,n,tool,file):
    expected=None
    header,*body=execute(tool,file,"--all",str(LIMIT)).decode("ascii").splitlines()
    score,count=map(int,header.split()[1:3])
    if n<=7:
        optimum,expected=brute(z.rows[0],z.rows[1:])
        check((optimum,len(expected))==(score,count),"Sankoff floor")
    names=[]
    clades=Counter({1<<i:count for i in range(n)})
    rules=Counter()
    tips=preprocess(z.rows)
    for line in body:
        if line.startswith("support"):
            continue
        kind,r,text=line.split("\t")
        check(kind=="tree" and int(r)==len(names),"ordinal sequence")
        masks=tuple(int(x,16) for x in text.split(","))
        check(price(tips,masks)==score,"literal rescore")
        if expected is not None:
            expected.remove(masks)
        # Reconstruct the physical daughter rules from the laminar masks.
        bank={1<<i:0 for i in range(n)}
        owner=[1<<i for i in range(n)]
        for x in masks:
            bit=(x&-x).bit_length()-1
            u=owner[bit]
            v=x^u
            owner[bit]=x
            if u>v:
                u,v=v,u
            rules[x,u,v]+=1
            clades[x]+=1
            bank[x]=x | (bank.pop(u)<<n) | (bank.pop(v)<<(n*u.bit_count()))
        check(len(bank)==1,"unresolved tree")
        names.append(bank[(1<<n)-1])
    check(not expected and len(names)==count,"missing names")
    names.sort()
    return names,clades,rules


def prior(tool,reference,z,n,file,out,values):
    path=out/"native"/(z.name+".pb")
    raw=source(z)
    path.write_bytes(raw)
    marks=anatomy(z.rows,z.signal)
    clock=[]
    ledger=[]
    for setting in ("direct","decompose"):
        target=out/"native"/(z.name+"-"+setting)
        options=["--source",path,*OPTIONS]
        if setting=="decompose":
            options.append("--decompose")
        t0=perf_counter_ns()
        result=invoke(reference,["optimal-topologies","--out",target,*options])
        t1=perf_counter_ns()
        replay=invoke(reference,["verify-topologies","--result",target,*options])
        t2=perf_counter_ns()
        summary=json.loads((target/"RESULT.json").read_text())
        check(result["complete"] and replay["complete"] and summary["complete"] and
              summary["source_sha256"]==sha256(raw).hexdigest() and summary["global_coverage"] and
              summary["minimum_changes"]==marks[-1],"reference coverage")
        grammar=target/"grammar.tsv"
        other=native(grammar,n)
        check(other==values,"different native names or physical supports")
        names=other[0]
        check(int(summary["represented_trees"])==len(names),"count mismatch")
        # Give the native index external complete trees, without any derivation choices.
        args=[]
        expected=[]
        for i in sorted({0,len(names)//2,len(names)-1}):
            masks=sorted(names[i]>>(j*n)&((1<<n)-1) for j in range(n-1))
            text=",".join(f"{m:x}" for m in masks)
            expected.append(text)
            args.extend(["--rank",text])
        trees=execute(tool,file,*args).decode().splitlines()[-len(expected):]
        check(expected==[x.split()[2] for x in trees],"external rank")
        ledger.append((z.name,setting,n,summary["minimum_changes"],len(names),result["work"],
                       summary["chart_work"],summary["replay_work"],replay["work"],
                       len(other[1]),len(other[2]),len(trees),sha256(grammar.read_bytes()).hexdigest()))
        clock.append((z.name,setting,t1-t0,t2-t1))
    return ledger,clock


def run(tool,reference,out):
    check(sha256(reference.read_bytes()).hexdigest()==PIN,"wrong S31 build")
    historical={r["case"]:r for r in table(PREVIOUS/"s32-separator-verify.tsv")}
    cases=[Case("crown-4",data([0]*4)),Case("offset-4",data([0,1,1,1])),
           Case("remote",data([0],extras=((1,"A"),))),
           Case("constant",tuple(x+"T"+c for x,c in zip(data([0,1]),"AAAAACG",strict=True)))]
    cases.extend(z for z in panels() if 0<int(historical[z.name]["named"])<=LIMIT)
    folder=out/"native"
    folder.mkdir()
    ledger,controls,times=[],[],[]
    for z in cases:
        t=perf_counter_ns()
        n=len(z.rows)-1
        path=folder/(z.name+".txt")
        path.write_text(encode(z))
        values=literal(z,n,tool,path)
        names,clades,rules=values
        digest=name_digest(names,n)
        shape=anatomy(z.rows,z.signal)
        count,support=signed(shape)
        check(len(names)==count and all(clades[k]==v for k,v in support.items()),"marker moments")
        if z.name in historical:
            row=historical[z.name]
            check(digest==row["named_sha256"] and int(row["clades"])==len(clades) and
                  int(row["rules"])==len(rules),"different S32 named set")
        times.append((z.name,"literal",perf_counter_ns()-t,0))
        if z.name in COMPARISONS:
            result,clock=prior(tool,reference,z,n,path,out,values)
            controls.extend(result)
            times.extend(clock)
        ledger.append((z.name,n,shape[-1],len(names),len(clades),len(rules),int(n<=7),
                       int(z.name in historical),2*int(z.name in COMPARISONS),digest))
        print(z.name,len(names),digest,flush=True)
    save(out/"s33-separator-names.tsv","case tips score trees clades rules sankoff s32 native_arms named_sha256",ledger)
    save(out/"s33-separator-native.tsv","case setting tips score trees work chart replay verify "
         "clades rules external_ranks grammar_sha256",controls)
    save(out/"names-clock.tsv","case setting build_ns verify_ns",times)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("tool",type=Path)
    cli.add_argument("reference",type=Path)
    args=cli.parse_args()
    run(args.tool,args.reference,args.out)
