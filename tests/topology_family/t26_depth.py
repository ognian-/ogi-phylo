"""Exploratory support-size distribution of the post hoc T26 pooled winners.

Run separately on an acquired T26 archive. This analysis never selects donors.
"""
from argparse import ArgumentParser
from functools import reduce
from operator import and_
from pathlib import Path
from random import Random
from types import SimpleNamespace
from a13_response_junction import Fitch
from a15_founder import Experiment,check,table
from a15_founder_native import read
from t18_policy import price
from t18_small import families,cost
from t20_menu import encode
from t26_acquire import GROUPS
from t26_mix import CELLS,name

FIELDS=("group probes side price count unchanged positive_min minimum_trees mandatory possible "
        "one_bundle_extra through_four pair_work coefficient_work polynomial chosen all_required")


def update(target,k,count,common,possible,witness):
    if k in target:
        v,x,y,z=target[k]
        count+=v
        common&=x
        possible|=y
        witness=min(witness,z)
    target[k]=count,common,possible,witness


def polynomial(e,left,menu):
    """At each degree carry count, intersection, union and one actual footprint."""
    extras=sorted(menu-left)
    mark={x:1<<i for i,x in enumerate(extras)}
    dp={m:{v.profile:(0,{0:(1,0,0,0)})}for m,v in e.tips.items()}
    terms=0
    for r in sorted(menu):
        m,(a,b)=r
        if a not in dp or b not in dp:
            continue
        dest=dp.setdefault(m,{})
        bit=mark.get(r,0)
        for x,(p,g)in dp[a].items():
            for y,(q,h)in dp[b].items():
                z,d=e.fitch.join(x,y)
                value=p+q+d
                if z not in dest or value<dest[z][0]:
                    dest[z]=value,{}
                if value==dest[z][0]:
                    for i,(l,L,U,A)in g.items():
                        for j,(k,M,V,B)in h.items():
                            update(dest[z][1],i+j+bool(bit),l*k,L|M|bit,U|V|bit,A|B|bit)
                            terms+=1
    best=None
    winners={}
    for x,(v,poly)in dp[e.full].items():
        p=v+e.fitch.join(x,e.fitch.leaves[0])[1]
        if best is None or p<best:
            winners.clear()
            best=p
        if best==p:
            for i,stats in poly.items():
                update(winners,i,*stats)
    return best,winners,terms


def tiny():
    rng=Random(46101)
    trees=families(31)
    for _ in range(24):
        cols=[[rng.randrange(4)for _ in range(6)]for _ in range(4)]
        f=Fitch([[1<<v for v in column]for column in cols])
        e=SimpleNamespace(n=5,full=31,fitch=f,tips={m:SimpleNamespace(profile=p)
                          for m,p in f.leaves.items()if m})
        left,right=[frozenset.union(*rng.sample(trees,7))for _ in range(2)]
        menu=left|right
        masks=sorted(menu-left)
        trees_in_menu=[(cost(t,cols),sum(1<<j for j,k in enumerate(masks)if k in t))
                       for t in trees if t<=menu]
        p,stats,_=polynomial(e,left,menu)
        oracle={}
        check(p==min(v for v,k in trees_in_menu),"oracle price")
        for v,k in trees_in_menu:
            if v==p:
                update(oracle,k.bit_count(),1,k,k,k)
        check(stats==oracle,"oracle coefficients")


def first_request(e,path):
    # The shortcut is the first main request at each wave for which it is live.
    with path.open()as f:
        next(f)
        n,w,blocks,rules,room,cap=map(int,next(f).split())
        check((e.n,len(e.columns),room)==(n,w,0),"wrong request")
        spans=list(e.tips)
        for m in [0,*spans]:
            check(int(next(f),16)==e.fitch.leaves[m],"changed taxon")
        spans.extend(int(next(f),16)for _ in range(blocks-n))
        active=set()
        for _ in range(rules):
            m,a,b,optional=map(int,next(f).split())
            check(not optional,"unexpected reservation")
            active.add((spans[m],(spans[a],spans[b])))
        return frozenset(active)


def analyze(root,folder,out):
    e=Experiment(root)
    rows=[]
    for g in range(GROUPS):
        main=folder/f"main-{g}"
        branch=folder/f"branches-{g}/native"
        last=next(r for r in read(main/"runs.tsv")if r["method"]=="shortcut"and r["stall"]=="1")
        primary=[first_request(e,main/"native"/f"chart-{last['wave']}.in")]
        primary+=[first_request(e,branch/f"retry-{i}.in")for i in range(1,5)]
        other=[first_request(e,branch/f"side-{i}.in")for i in range(5)]
        labels={r["method"]:r for r in read(folder/f"mix-{g}/runs.tsv")}
        cache={}
        for i,j in CELLS:
            a,b=primary[i],other[j]
            menu=a|b
            if (a,menu)not in cache:
                cache[a,menu]=polynomial(e,a,menu),price(e,menu)
            (p,stats,work),(v,n,pairs)=cache[a,menu]
            row=labels[name(i,j)]
            check(p==v==int(row["price"])and sum(x[0]for x in stats.values())==n==int(row["count"]),
                  "merged minimum or volume drift")
            old=stats.get(0,[0])[0]
            first=min((k for k in stats if k),default=0)
            count,common,possible,key=stats.get(first,(0,0,0,0))if first else (0,0,0,0)
            chosen={t for z,t in enumerate(sorted(menu-a))if key>>z&1}
            q,m,_=price(e,a|chosen)
            check(len(chosen)==first and q==p and m>=old and (not first or m>old),
                  "unrealizable minimal support")
            if common==possible:
                check(m==old+count,"shared support")
            core=reduce(and_,(x[1]for x in stats.values()))
            check(not core&~key,"unstable support")
            rows.append([g,i,j,p,n,old,first,count,common.bit_count(),possible.bit_count(),
                         m-old,sum(x[0]for k,x in stats.items()if 0<k<=4),pairs,work,
                         ",".join(f"{k}/{stats[k][0]}"for k in sorted(stats)),encode(chosen)or"-",
                         core.bit_count()])
    table(out,FIELDS,rows)
    print("verified support-size polynomials",len(rows))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("out",type=Path)
    a=cli.parse_args()
    tiny()
    analyze(a.root.resolve(),a.folder.resolve(),a.out.resolve())
