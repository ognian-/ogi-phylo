"""Price every synchronized cap event and every observed first-attainment bill."""
from argparse import ArgumentParser
from bisect import bisect_right
from collections import Counter,defaultdict
from pathlib import Path
from statistics import median

from a15_founder import check,table
from a15_founder_native import read
from t25_tariff import bill
from t26_report import UNIT,FIXED,select,point,metric
from t26_tariff import regions,thresholds
from t27_policy import BASE,ARMS,CHECKPOINTS

METHODS=(*BASE,*(f"r{i}-{m}"for i in CHECKPOINTS for m in ARMS))
PAIRS=(("shortcut","native"),("retry","shortcut"),("r2-stay","shortcut"),
       ("r2-four","r2-stay"),("r2-five","r2-four"),("r2-variable","r2-five"),
       ("r2-direct-five","r2-five"),("r2-direct-variable","r2-variable"),
       ("r2-full","r2-five"),("r2-full","r2-variable"),("r2-full","r2-retry"),
       ("r2-direct-full","r2-full"),("r2-retry","retry"),
       ("r2-five-retry","r2-retry"),("r2-variable-retry","r2-retry"),
       ("r2-direct-full","retry"),("r4-direct-full","retry"),
       ("r2-direct-full","r0-direct-full"),("r4-direct-full","r2-direct-full"),
       ("r2-five","retry"),("r2-variable","retry"),("r2-full","retry"))
STAGES=(*FIXED,"at-native","at-retry","at-r2-retry","at-r2-full","at-r2-direct-full","end")


def compare(pairs):
    c=Counter()
    for x,y in pairs:
        if x and y:
            score,vol=metric(x,y)
            c.update(groups=1,gain=score,wins=score>0,losses=score<0,
                     larger=vol>0,smaller=vol<0,different=x["key"]!=y["key"])
            a,b,d=(v-u for u,v in zip(bill(x),bill(y),strict=True))
            c.update(tbr_saved=a,profile_saved=b,grammar_saved=d)
    return [c[k]for k in COUNTS.split()]


COUNTS="groups gain wins losses larger smaller different tbr_saved profile_saved grammar_saved"


def panels(cases,report):
    stats,ends,matched=[],[],[]
    for stage in STAGES:
        for m in METHODS:
            chosen=[]
            for g,paths in cases.items():
                r=select(paths,m,stage)
                if r:
                    chosen.append(r)
                    if stage in ("at-retry","at-r2-retry","at-r2-direct-full","end"):
                        ends.append([stage,m,g,r["method"],r["wave"],r["price"],r["count"],
                                     r["tick"],*bill(r),r["pending"],r["key"]])
            prices=[int(r["price"])for r in chosen]
            stats.append([stage,m,len(prices),sum(prices),prices.count(629),
                          min(prices,default="-"),median(prices)if prices else "-",
                          max(prices,default="-"),*(sum(bill(r)[j]for r in chosen)for j in range(3))])
        for a,b in PAIRS:
            pairs=[(select(p,a,stage),select(p,b,stage))for p in cases.values()]
            matched.append([stage,a,b,*compare(pairs)])
    table(report/"t27-summary.tsv","stage policy groups sum hits629 minimum median maximum "
          "tbr profile grammar",stats)
    table(report/"t27-endpoints.tsv","stage policy group method wave price count tick tbr profile "
          "grammar pending key",ends)
    table(report/"t27-matched.tsv","stage policy control "+COUNTS,matched)


def sweep(cases,out,report):
    ledger,summary=[],[]
    for a,b in PAIRS:
        schedules=[tuple(([r["tick"]for r in p[m]],p[m])for m in (a,b))for p in cases.values()]
        ticks={v for schedule in schedules for t,_ in schedule for v in t}
        lo=max(UNIT,max(t[0]for schedule in schedules for t,_ in schedule))
        hi=max(6*UNIT,(1+max(ticks)//UNIT)*UNIT)
        edges=sorted({lo,hi}|{x for x in ticks if lo<x<hi})
        c=Counter()
        for start,end in zip(edges,edges[1:]):
            pairs=[tuple(p[bisect_right(t,start)-1]for t,p in schedule)for schedule in schedules]
            check(all(r["tick"]<=start for pair in pairs for r in pair),"unfunded probe")
            stats=compare(pairs)
            ledger.append([a,b,start,end,*(sum(int(r["price"])for r in arm)
                           for arm in zip(*pairs,strict=True)),*stats])
            n,gain,wins,losses,larger,smaller=stats[:6]
            c["win"if gain>0 else "loss"if gain<0 else "tie"]+=end-start
            if wins+losses==0:
                c["larger"if larger and not smaller else "smaller"if smaller and not larger
                  else "mixed"if larger else "same"]+=end-start
        summary.append([a,b,lo,hi,len(edges)-1,*(c[k]for k in
                       ("win","tie","loss","larger","smaller","mixed","same"))])
    table(out/"comparisons.tsv","policy control start end sum baseline "+COUNTS,ledger)
    table(report/"t27-budgets.tsv","policy control start end cells win_ticks tie_ticks loss_ticks "
          "larger_ticks smaller_ticks mixed_ticks same_ticks",summary)


def tariffs(cases,out,report):
    flat,targets=[],[]
    for g,paths in cases.items():
        final=[(m,path[-1])for m,path in paths.items()]
        best=min(int(r["price"])for m,r in final)
        score=[(m,r)for m,r in final if int(r["price"])==best]
        count=max(int(r["count"])for m,r in score)
        for objective in ("score","volume"):
            keep=[(m,r)for m,r in score if objective=="score"or int(r["count"])==count]
            flat.extend([g,objective,best,*r]for r in regions(keep))
        for p,n,available in thresholds(paths):
            targets.extend([g,p,n,*r]for r in regions(available))
    keys="rates methods counts tbr profile grammar pure equal interior_only fraction vertices"
    table(out/"tariff-targets.tsv","group target minimum_count "+keys,targets)
    table(report/"t27-tariff.tsv","group objective price "+keys,flat)


def report(out,report):
    cases=defaultdict(lambda:defaultdict(list))
    for r in read(out/"verified.tsv"):
        if r["panel"]=="T26":
            continue
        path=cases[int(r["group"])][r["policy"]]
        check(int(r["index"])==len(path) and point(r)==int(r["tick"]),"wrong billing")
        r["tick"]=int(r["tick"])
        path.append(r)
    check(set(cases)==set(range(10)) and all(set(p)==set(METHODS)for p in cases.values()),
          "incomplete policy set")
    panels(cases,report)
    sweep(cases,out,report)
    tariffs(cases,out,report)
    print("verified",len(METHODS),"policies and",len(PAIRS),"budget comparisons",flush=True)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("folder",type=Path)
    cli.add_argument("publish",type=Path)
    a=cli.parse_args()
    report(a.folder.resolve(),a.publish.resolve())
