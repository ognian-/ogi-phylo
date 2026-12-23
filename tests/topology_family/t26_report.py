"""Price every synchronized work event. Publish fixed thresholds as cross-checks."""
from argparse import ArgumentParser
from bisect import bisect_right
from collections import Counter,defaultdict
from fractions import Fraction as Q
from math import log2
from pathlib import Path
from statistics import median
from a15_founder import check,table
from a15_founder_native import read
from t23_report import CAP
from t25_tariff import bill
from t26_acquire import GROUPS
from t26_branches import BRANCHES
from t26_mix import CELLS,name
from t26_tariff import report as tariffs,REGISTERED

UNIT=40_000_000
FIXED={"cap1":UNIT,"cap1.25":5*UNIT//4,"cap2":2*UNIT,"cap3":3*UNIT,
       "cap4":4*UNIT,"cap5":5*UNIT,"cap6":6*UNIT}
STAGES=(*FIXED,"at-native","at-retry","end")
METHODS=(*REGISTERED,*(name(*k)for k in CELLS))
PAIRS=(("shortcut","native"),("single","shortcut"),("retry","shortcut"),("retry","single"),
       ("immediate","shortcut"),("full","immediate"),("defer","immediate"),("defer","full"),
       ("full","retry"),("defer","retry"),("limited","retry"),("neutral","retry"),
       ("neutral","limited"),("neutral","full"),("retry","native"),
       ("mix-4-0","retry"),("mix-2-0","retry"),("mix-2-0","mix-4-0"),
       ("mix-2-1","mix-2-0"),("mix-2-2","mix-2-1"),("mix-2-2","mix-4-0"),
       ("mix-4-4","mix-4-0"),("mix-4-0","native"),("mix-2-1","native"))


def point(r):
    return max(a*(UNIT//b)for a,b in zip(bill(r),CAP,strict=True))


def select(paths,m,stage):
    if stage=="end":
        return paths[m][-1]
    if stage in FIXED:
        cap=FIXED[stage]
        return next((r for r in reversed(paths[m])if r["tick"]<=cap),None)
    cap=bill(paths[stage[3:]][-1])
    return next((r for r in reversed(paths[m])if all(x<=v for x,v in
                 zip(bill(r),cap,strict=True))),None)


def metric(x,y):
    v=int(y["price"])-int(x["price"])
    bits=0 if v else log2(int(x["count"])/int(y["count"]))
    return (v,bits)


def summarize(cases,publish):
    endpoints=[]
    stats=[]
    pairs=[]
    for stage in STAGES:
        for m in METHODS:
            chosen=[]
            for g,paths in cases.items():
                r=select(paths,m,stage)
                if r:
                    endpoints.append([stage,m,g,r["method"],r["wave"],r["price"],r["count"],
                        r["tick"],*bill(r),r["pending"],r["key"]])
                    chosen.append(r)
            p=[int(r["price"])for r in chosen]
            stats.append([stage,m,len(p),sum(p),p.count(629),min(p,default="-"),
                        median(p)if p else "-",max(p,default="-"),
                        *(sum(bill(r)[i]for r in chosen)for i in range(3))])
        for method,control in PAIRS:
            d=Counter()
            for paths in cases.values():
                x=select(paths,method,stage)
                y=select(paths,control,stage)
                if not x or not y:
                    continue
                gain,bits=metric(x,y)
                t,p,w=(b-a for a,b in zip(bill(x),bill(y),strict=True))
                d.update(n=1,win=int(gain>0),loss=int(gain<0),tie=int(not gain),gain=gain,
                         larger=int(bits>0),smaller=int(bits<0),bits=bits,tbr=t,profile=p,grammar=w,
                         different=int(x["key"]!=y["key"]))
            keys="n win tie loss gain larger smaller bits different tbr profile grammar"
            d["bits"]=round(d["bits"],8)
            pairs.append([stage,method,control,*(d[k]for k in keys.split())])
    table(publish/"t26-endpoints.tsv","stage policy group method wave price count tick tbr profile grammar "
          "pending key",endpoints)
    table(publish/"t26-summary.tsv","stage policy groups sum hits629 minimum median maximum "
          "tbr profile grammar",stats)
    table(publish/"t26-matched.tsv","stage policy control "+keys,pairs)


def sign(x):
    return (x>0)-(x<0)


def sweep(cases,out,publish):
    events=[]
    digest=[]
    segments=[]
    summary=[]
    for method,control in PAIRS:
        schedules=[]
        for paths in cases.values():
            schedules.append(tuple(([r["tick"]for r in paths[m]],paths[m])for m in (method,control)))
        cuts={c for schedule in schedules for ticks,path in schedule for c in ticks}
        lo=max(UNIT,max(ticks[0]for schedule in schedules for ticks,path in schedule))
        hi=max(6*UNIT,((max(cuts)//UNIT)+1)*UNIT)
        edges=sorted({lo,hi}|{v for v in cuts if lo<v<hi})
        accum=Counter()
        for start,end in zip(edges,edges[1:]):
            X=Y=0
            d=Counter()
            for g,schedule in enumerate(schedules):
                x,y=(path[bisect_right(ticks,start)-1]for ticks,path in schedule)
                check(x["tick"]<=start and y["tick"]<=start,"unaffordable event")
                gain,bits=metric(x,y)
                X+=int(x["price"])
                Y+=int(y["price"])
                d.update(win=int(gain>0),loss=int(gain<0),larger=int(bits>0),smaller=int(bits<0))
            events.append([method,control,start,end,X,Y,Y-X,d["win"],d["loss"],d["larger"],d["smaller"]])
            val=sign(Y-X)
            if not segments or segments[-1][:3]!=[method,control,val]:
                segments.append([method,control,val,start,end])
                accum["win_regions"if val>0 else "loss_regions"if val<0 else "tie_regions"]+=1
            else:
                segments[-1][-1]=end
            accum["win"if val>0 else "loss"if val<0 else "tie"]+=end-start
            accum["integral"]+=(Y-X)*(end-start)
        summary.append([method,control,lo,hi,len(edges)-1,accum["win_regions"],accum["tie_regions"],
                        accum["loss_regions"],accum["win"],accum["tie"],accum["loss"],
                        str(Q(accum["integral"],hi-lo))])
    # The unaggregated event ledger includes all 25 policies and their first
    # affordable tick, even below one cap and before a given pair can be compared.
    for g,paths in cases.items():
        for m,path in paths.items():
            ticks=[r["tick"]for r in path]
            for i,r in enumerate(path):
                digest.append([g,m,i,r["method"],r["wave"],ticks[i],ticks[i+1]if i+1<len(path)else "inf",
                               r["price"],r["count"],*bill(r)])
    table(out/"trajectory.tsv","group policy index source wave start end price count tbr profile grammar",digest)
    table(out/"comparisons.tsv","policy control start end score baseline gain wins losses larger smaller",events)
    table(publish/"t26-intervals.tsv","policy control sign start end",segments)
    table(publish/"t26-budgets.tsv","policy control start end cells win_intervals tie_intervals loss_intervals "
          "win_ticks tie_ticks loss_ticks mean_gain",summary)


def aggregate(tables,out):
    inputs=read(tables/"t26-sources.tsv")
    norm=read(out/"normalized.tsv")
    check(len(norm)==2*len(inputs)==8*GROUPS,"missing export control")
    print("first, second matching",*(sum(int(r[m+"_same"])for r in inputs)for m in ("first","second")))
    print("export controls",sum(int(r["same"])for r in norm))
    convergence=read(tables/"t26-identity.tsv")
    rows=[]
    for checkpoint in ("opening","wave1","wave2","wave3","wave8","stop"):
        cluster=[]
        for g in range(GROUPS):
            path=[r for r in convergence if int(r["group"])==g]
            k=-1 if checkpoint=="stop"else 0 if checkpoint=="opening"else int(checkpoint[4:])
            r=path[k]
            cluster.append(r)
        fields="key donor price count language menu free held remaining_bank packet footprint weights"
        rows.append([checkpoint,*("-" if checkpoint=="opening"and k=="donor"else sum(int(r[k])for r in cluster)for k in fields.split())])
    table(tables/"t26-reconvergence.tsv","stage "+fields,rows)
    regimes=[]
    for g in range(GROUPS):
        group=[r for r in convergence if int(r["group"])==g]
        for k in ("key","language","menu","free","held","remaining_bank","footprint","weights"):
            x=[int(r[k])for r in group]
            regimes.append([g,k,x[0],x[-1],sum(a!=b for a,b in zip(x,x[1:])),
                            next((i for i in range(len(x))if all(x[i:])),"-")])
    table(tables/"t26-last-change.tsv","group metric initially_equal terminal_equal switches stable_from",regimes)


def report(out,publish):
    cases={i:defaultdict(list)for i in range(GROUPS)}
    for r in read(out/"verified.tsv"):
        path=cases[int(r["group"])][r["policy"]]
        check(int(r["index"])==len(path),"broken checkpoint order")
        r["tick"]=point(r)
        path.append(r)
    check(all(set(p)==set(METHODS)for p in cases.values()),"missing policy")
    aggregate(publish,out)
    summarize(cases,publish)
    sweep(cases,out,publish)
    tariffs(cases,out,publish)
    print("complete trajectory and tariff summaries",len(cases),len(METHODS))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path)
    a=cli.parse_args()
    report(a.out.resolve(),a.publish.resolve())
