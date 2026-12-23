"""Exact mixed-rate sensitivity for T25. Adapted from the Strassen assessment."""
from collections import defaultdict
from fractions import Fraction as Q
from a15_founder import check,table
from t23_report import CAP


def bill(r):
    return int(r["tbr"]),int(r["profile"]),sum(int(r[k])for k in ("chart","screen","quotes","probe"))


def area(candidates,cost):
    # Barycentric coordinates in the plane T + P + G = 1.
    polygon=[(Q(0),Q(0)),(Q(1),Q(0)),(Q(0),Q(1))]
    def value(c,p):
        t,f=p
        return t*c[0]+f*c[1]+(1-t-f)*c[2]
    for c in candidates:
        if c==cost or not polygon:
            continue
        clipped=[]
        diff=[x-y for x,y in zip(cost,c,strict=True)]
        for i,b in enumerate(polygon):
            a=polygon[i-1]
            u,v=value(diff,a),value(diff,b)
            if u*v<0:
                clipped.append(tuple(x+u*(y-x)/(u-v)for x,y in zip(a,b,strict=True)))
            if v<=0:
                clipped.append(b)
        polygon=clipped
    fraction=sum((polygon[i-1][0]*p[1]-polygon[i-1][1]*p[0]for i,p in enumerate(polygon)),Q(0))
    check(0<=fraction<=1 and all(min(p)>=0 and sum(p)<=1 and
          value(cost,p)==min(value(c,p)for c in candidates)for p in polygon),"unsupported cell")
    return fraction,polygon


def sensitivity(publish,cases):
    cells=[]
    for g,paths in cases.items():
        final=[p[-1]for p in paths.values()]
        best=min(int(r["price"])for r in final)
        tied=[r for r in final if int(r["price"])==best]
        largest=max(int(r["count"])for r in tied)
        for objective in ("score","volume"):
            by_cost=defaultdict(list)
            for r in tied:
                if objective=="score"or int(r["count"])==largest:
                    by_cost[bill(r)].append((r["method"],r["count"]))
            support={}
            for scale,limits in (("raw",(1,1,1)),("caps",CAP)):
                normalize={cost:tuple(Q(x,d)for x,d in zip(cost,limits,strict=True))for cost in by_cost}
                total=0
                for cost,methods in sorted(by_cost.items()):
                    c=normalize[cost]
                    share,polygon=area(normalize.values(),c)
                    total+=share
                    pure="".join(k for i,k in enumerate("TPG")if c[i]==min(x[i]for x in normalize.values()))
                    equal=sum(c)==min(map(sum,normalize.values()))
                    check(support.setdefault(cost,bool(share))==bool(share),"scaling changed support")
                    cells.append([g,objective,scale,best,",".join(m for m,n in methods),
                        ",".join(n for m,n in methods),*cost,pure or "-",int(equal),int(share>0 and not pure),
                        f"{float(share):.12g}",share,";".join(f"{x},{y}"for x,y in polygon)or"-"])
                check(total==1,"mixed rates do not cover the simplex")
    table(publish/"t25-tariff.tsv","group objective rates price methods counts tbr profile grammar "
          "pure equal interior_only share exact vertices",cells)
