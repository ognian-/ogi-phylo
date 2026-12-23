"""Exact rate cells for terminal bills and every observed output target."""
from collections import defaultdict
from functools import lru_cache
from fractions import Fraction as Q
from a15_founder import check,table
from t23_report import CAP
from t25_tariff import area,bill
from t26_live import MODES
from t26_branches import BRANCHES

REGISTERED=(*MODES,*BRANCHES)
SCALE={"raw":(1,1,1),"caps":CAP}


@lru_cache(maxsize=256)
def cells(bills,rates):
    limits=SCALE[rates]
    vectors=[tuple(Q(x,d)for x,d in zip(k,limits,strict=True))for k in bills]
    total=0
    results=[]
    for c in vectors:
        share,vertices=area(vectors,c)
        total+=share
        pure="".join(k for i,k in enumerate("TPG")if c[i]==min(x[i]for x in vectors))
        equal=int(sum(c)==min(map(sum,vectors)))
        results.append((pure or "-",equal,int(share>0 and not pure),share,vertices))
    check(total==1,"unsupported rate region")
    return results


def regions(rows):
    by_cost=defaultdict(list)
    for m,r in rows:
        by_cost[bill(r)].append((m,int(r["count"])))
    bills=tuple(sorted(by_cost))
    positive=None
    for rate in SCALE:
        result=cells(bills,rate)
        shape=[bool(x[3])for x in result]
        check(positive is None or shape==positive,"scaling changed support")
        positive=shape
        for work,(pure,equal,missed,share,vertices)in zip(bills,result,strict=True):
            labels=by_cost[work]
            yield [rate,",".join(m for m,n in labels),",".join(str(n)for m,n in labels),*work,
                   pure,equal,missed,share,";".join(f"{p},{q}"for p,q in vertices)or"-"]


def thresholds(paths):
    """First sufficient prefix dominates all later sufficient prefixes in every tariff."""
    goals={(int(r["price"]),int(r["count"]))for p in paths.values()for r in p}
    goals.update((p,0)for p,n in list(goals))
    for p,n in sorted(goals):
        suitable=[]
        for m,path in paths.items():
            first=next((r for r in path if int(r["price"])<p or
                        (int(r["price"])==p and int(r["count"])>=n)),None)
            if first:
                suitable.append((m,first))
        yield p,n,suitable


def report(cases,out,publish):
    terminal=[]
    targets=[]
    support=[]
    for g,paths in cases.items():
        for scope in ("registered","expanded"):
            subset={m:v for m,v in paths.items()if m in REGISTERED or
                    (scope=="expanded"and m!="mix-4-4")}
            final=[(m,v[-1])for m,v in subset.items()]
            price=min(int(r["price"])for m,r in final)
            best=[(m,r)for m,r in final if int(r["price"])==price]
            count=max(int(r["count"])for _,r in best)
            for objective in ("score","volume"):
                rows=[(m,r)for m,r in best if objective=="score"or int(r["count"])==count]
                stats=list(regions(rows))
                terminal.extend([g,scope,objective,price,*r]for r in stats)
            for p,n,rows in thresholds(subset):
                stats=list(regions(rows))
                targets.extend([g,scope,p,n,*r]for r in stats)
                raw=[r for r in stats if r[0]=="raw"]
                support.append([g,scope,p,n,len(raw),sum(r[-2]>0 for r in raw),
                                sum(r[-3]for r in raw)])
    fields="rates methods counts tbr profile grammar pure equal interior_only fraction vertices"
    table(publish/"t26-tariff.tsv","group scope objective price "+fields,terminal)
    table(out/"tariff-targets.tsv","group scope target minimum_count "+fields,targets)
    table(publish/"t26-support.tsv","group scope target minimum_count bills positive interior_only",support)
