"""Audit forecast identity, joint usage, matched omissions and physical endpoints."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from hashlib import sha256
from pathlib import Path

from a15_founder import check,proper,parse,table
from a15_founder_native import read
from t17_founder_starts import assignments
from t20_live import ALL
from t20_menu import Alignment,PINS,PILOTS,SETS,decode


def opportunities(folder,cohort):
    offers=defaultdict(dict)
    for r in read(folder/"nodes.tsv"):
        offers[r["case"]][int(r["id"])]=r
    first={(r["case"],r["a"],r["b"]):r for r in read(folder/"pairs.tsv")}
    truth={}
    data=defaultdict(Counter)
    examples=[]
    for r in read(folder/"labels.tsv"):
        k=r["case"],r["a"],r["b"]
        initial=first[k]
        a,b=[offers[r["case"]][int(i)] for i in k[1:]]
        x,y=decode(a["rules"]),decode(b["rules"])
        check(not x&y and len(x|y)==int(initial["slots"])<=16,"pair violated budget")
        donor=r["case"].split("-")[0]
        v,u,t,p=map(int,(r["base"],r["left"],r["right"],r["price"]))
        check(p<=min(u,t)<=max(u,t)<=v,"invalid omission")
        ca,cb=[int(r[role+"_count"]) if int(r[role])==p else 0 for role in ("left","right")]
        common=int(r["count"])-ca-cb+(int(r["orig"]) if p==v else 0)
        check(common==int(r["shared"])>=0,"wrong inclusion exclusion")
        current=int(initial["shared"])>0
        quiet=any(float(q["usage2"])==0 for q in (a,b))
        young=any(float(q["usage0"])==0<float(q["usage2"]) for q in (a,b))
        connected=any(j in {m for m,_ in x} for _,parts in y for j in parts) or any(
                      j in {m for m,_ in y} for _,parts in x for j in parts)
        joint=p<min(u,t)
        if joint or (not current and common):
            examples.append([cohort,*k,int(current),int(quiet),int(young),int(connected),
                             v,u,t,p,common,r["count"]])
        truth[k]=(int(current),int(quiet),int(young),int(connected))
        for panel in (donor,"all"):
            for name,keep in (("all",True),("no_joint",not current),("quiet",quiet),("young",young),
                              ("novel",not current and quiet),("unlinked",not connected)):
                if keep:
                    data[cohort,panel,name].update(pairs=1,coherent=int(common>0),gains=int(v>p),
                        required=int(joint),both_flat=int(joint and u==v==t),points=v-p,
                        revived=int(common>0 and not current),before=int(current))
    check(truth.keys()==first.keys(),"missing truth")
    return data,examples,truth


def endpoint(out,controls):
    cases=defaultdict(dict)
    for r in read(out/"runs.tsv"):
        cases[r["case"],r["method"]][r["arm"]]=r
    records=[]
    bills=[]
    groups=defaultdict(list)
    for (name,method),results in cases.items():
        check(set(results)==set(ALL),"missing deletion")
        b,x,y,z=(results[k] for k in ALL)
        check(int(x["slots"])+int(y["slots"])==int(z["slots"])<=16,"different split budgets")
        values=[]
        for stage in ("early","late","final"):
            a,l,r,p=[int(q[stage]) for q in (b,x,y,z)]
            values.extend((a,p,a-p,min(l,r)-p))
        bill=[sum(int(q[k]) for q in (b,x,y,z))for k in
              ("joins","work","checks","scans","trials","nni_joins","rebuild")]
        records.append([name,method,z["slots"],*values,*bill])
        for kind in (name.split("-")[0],"all"):
            groups[kind,method].append((b,x,y,z))
    for (kind,m),rows in sorted(groups.items()):
        stats=[len(rows),sum(int(r[-1]["slots"]) for r in rows)]
        for stage in ("early","late","final"):
            v=[[int(a[stage])for a in row] for row in rows]
            stats.extend((sum(b-p for b,x,y,p in v),sum(p<b for b,x,y,p in v),
                          sum(p>b for b,x,y,p in v),sum(p<min(x,y) for b,x,y,p in v)))
        stats.extend(sum(int(z[k]) for b,x,y,z in rows) for k in ("joins","work","scans","trials","nni_joins"))
        bills.append([kind,m,*stats])
    for (name,method),rows in cases.items():
        if method=="reservation":
            continue
        key=controls[name,method]
        for q,p,c in (("base","base","orig"),("a","left","left_count"),
                      ("b","right","right_count"),("both","price","count")):
            check(rows[q]["early"]==key[p] and rows[q]["first_count"]==key[c],"future drift")
    return records,bills,cases


def matched(cases):
    stats=defaultdict(Counter)
    for (name,method),rows in cases.items():
        ref="matched-"+method
        if (name,ref) not in cases:
            continue
        right=cases[name,ref]["both"]
        left=rows["both"]
        check(left["slots"]==right["slots"],"mismatched memory control")
        for stage in ("early","late","final"):
            x,y=int(left[stage]),int(right[stage])
            delta=y-x
            stats[method,stage].update(groups=1,gain=delta,wins=int(delta>0),ties=int(not delta),
                                       losses=int(delta<0),different=int(rows["both"]["id"]!=right["id"]))
    return [[*k,*(r[v] for v in ("groups","gain","wins","ties","losses","different"))]
            for k,r in sorted(stats.items())]


def physical(root,folder):
    traces=defaultdict(list)
    for r in read(folder/"traces.tsv"):
        traces[r["case"],r["id"]].append(r)
    truth=read(folder/"witnesses.tsv")
    costs=[]
    for panel in SETS:
        e=Alignment(root,panel)
        stats=Counter()
        for r in truth:
            case=r["case"]
            if case.split("-")[0]!=panel:
                continue
            t=e.read(parse(r["prior"]))
            check(t.key.hex()==r["initial"],"changed initial tree")
            route=traces[case,r["id"]]
            stats["states"]+=1
            for i,step in enumerate(route):
                check(i==int(step["step"])-1 and int(step["before"])==e.score(t),"invalid price prefix")
                a,b=int(step["x"],16),int(step["y"],16)
                if i+1<len(route):
                    check(a and b and int(step["after"])<int(step["before"]),"premature flat")
                    t=e.move(t,(a,b))
                else:
                    check(a==b==0,"missing flat scan")
                check(int(step["after"])==e.score(t) and t.key.hex()==step["key"],"trace drift")
                stats["scans"]+=1
            check(t.key.hex()==r["key"] and proper(t)==parse(r["final"]),"different final tree")
        costs.append([panel,stats["states"],stats["scans"],e.work["join"]])
    return costs


def report(root,out,publish):
    held=out/"held"
    obs=[]
    evidence=[]
    for cohort in ("train","held"):
        where=out/cohort
        check((where/"lock.sha256").read_text()==assignments(where,PINS),"menu changed")
        data,examples,truth=opportunities(where,cohort)
        evidence.extend(examples)
        for k,r in sorted(data.items()):
            obs.append([*k,*(r[j] for j in ("pairs","before","coherent","revived","gains",
                                            "required","both_flat","points"))])
    table(publish/"t20-opportunity.tsv","cohort panel scope pairs before joint revived strict required "
          "pure points",obs)
    table(publish/"t20-revivals.tsv","cohort case a b current quiet young connected base left right "
          "price shared winners",evidence)
    base={(r["case"],r["a"],r["b"]):r for r in read(held/"labels.tsv")}
    controls={(r["case"],r["method"]):base[r["case"],r["a"],r["b"]] for r in read(held/"actions.tsv")}
    records,bill,cases=endpoint(held,controls)
    table(publish/"t20-cost.tsv","case method slots base4 price4 delta4 synergy4 base8 price8 delta8 "
          "synergy8 baseline final gain paired joins work checks scans trials nni_joins rebuild",records)
    table(publish/"t20-effects.tsv","panel method cases slots plus4 win4 loss4 joint4 plus8 win8 loss8 "
          "joint8 final win loss joint joins work scans trials nni_joins",bill)
    table(publish/"t20-matched.tsv","method stage groups gain wins ties losses different",matched(cases))
    table(publish/"t20-physical.tsv","panel states scans joins",physical(root,held))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","out","publish"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    report(a.root,a.out,a.publish)
