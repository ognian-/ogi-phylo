"""Diagnostic d10 continuation through the external TBR donors' last flat scans."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import check, parse, proper, table
from a15_founder_native import read
from t18_founder_addresses import trajectories
from t19_replan import carry, merged
from t20_live import ALL, argmax
from t20_menu import Alignment,PILOTS,decode,records


def test(tool,root,out,publish):
    held=out/"held"
    arms=defaultdict(dict)
    items={(r["case"],r["id"]):decode(r["rules"])for r in read(held/"nodes.tsv")}
    for r in read(held/"actions.tsv"):
        c=r["case"]
        arms[c][r["method"]]=items[c,r["a"]],items[c,r["b"]]
    for r in read(held/"reservations.tsv"):
        arms[r["case"]]["reservation"]=tuple(decode(r[k]) if r[k]!="-" else frozenset()
                                              for k in ("a","b"))
    by_case=defaultdict(list)
    for r in read(held/"runs.tsv"):
        by_case[r["case"]].append(r)
    prior={(r["case"],r["id"]):parse(r["final"]) for r in read(held/"witnesses.tsv")}
    paths=sorted(trajectories(out).items())
    traces=[]
    pricing=[]
    terminal=[]
    e=Alignment(root,"d10")
    verify=defaultdict(set)
    for panel in PILOTS:
        source=records(e,out,panel,True)
        n=int(panel[4:])
        for g in range(4):
            case=f"{panel}-{g}"
            # First sampled update by which all three donors went flat.
            horizon=max(len(p)-1 for _,p in paths[g*6:g*6+3])-n
            offsets=range(12,horizon+4,4)
            ledger={}
            carrier={}
            cache={}
            for r in by_case[case]:
                if r["id"] not in cache:
                    cache[r["id"]]=e.read(prior[case,r["id"]])
                key=r["method"],r["arm"]
                carrier[key]=cache[r["id"]]
                check(e.score(carrier[key])==int(r["final"]),"different hand-off")
                a,b=arms[case][key[0]]
                ledger[key]=dict(zip(ALL,(frozenset(),a,b,a|b),strict=True))[key[1]]
            first=next(iter(arms[case]))
            for h in offsets:
                stream=source(g,h)
                updates={k:carry(e,t,stream) for k,t in carrier.items()}
                jobs={k:merged(updates[k])|ledger[k] for k in carrier}
                results=argmax(tool,out,case+"-tail-"+str(h),e,jobs)
                baseline=results[first,"base"][1]
                for key,(t,p,z,joins,work,checks) in results.items():
                    verify[p].add(proper(t))
                    traces.append([case,h,*key,baseline,p,z,t.key.hex(),joins,work,checks])
                    carrier[key]=min(updates[key],key=lambda q:(e.score(q),q.key))
                    if p<e.score(carrier[key]):
                        carrier[key]=t
                for m in arms[case]:
                    v,a,b,c=(results[m,k][1] for k in ALL)
                    check(v==baseline,"unequal zero-storage controls")
                    pricing.append([case,h,m,v,a,b,c,v-c,min(a,b)-c,
                                    *(sum(results[m,k][ix]for k in ALL)for ix in (3,4,5))])
            done=offsets[-1] if offsets else 8
            for m in arms[case]:
                if offsets:
                    values=[results[m,k][1]for k in ALL]
                    witness=results[m,"both"][0]
                else:
                    values=[e.score(carrier[m,k])for k in ALL]
                    witness=carrier[m,"both"]
                v,a,b,c=values
                terminal.append([case,n+done,m,v,a,b,c,v-c,min(a,b)-c,witness.key.hex()])
            print("terminal donors",case,n+done,flush=True)
    e.verify(verify)
    table(held/"tail-traces.tsv","case offset method arm base price count key joins work checks",traces)
    table(publish/"t20-tail.tsv","case offset method base left right price gain paired joins work checks",pricing)
    table(publish/"t20-donors.tsv","case step method base left right price gain paired key",terminal)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("tool","root","out","publish"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    test(a.tool,a.root,a.out,a.publish)
