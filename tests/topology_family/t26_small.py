"""Brute-force joint packet and vector budget controls on five leaves."""
from collections import Counter
from random import Random
from types import SimpleNamespace
from a13_response_junction import Fitch
from a15_founder import check
from t18_small import families,cost
from t26_audit import profile
from t26_report import point,select,UNIT


def tiny():
    rng=Random(46100)
    trees=families(31)
    for _ in range(32):
        cols=[[rng.randrange(4)for _ in range(6)]for _ in range(rng.randrange(1,9))]
        f=Fitch([[1<<v for v in column]for column in cols])
        e=SimpleNamespace(n=5,full=31,fitch=f,tips={m:SimpleNamespace(profile=p)
                          for m,p in f.leaves.items()if m})
        left,right=[frozenset.union(*rng.sample(trees,9))for _ in range(2)]
        packet=tuple(rng.sample(sorted(left|right),8))
        for menu in (left,right,left|right):
            charges=[(cost(t,cols),sum(1<<j for j,k in enumerate(packet)if k in t))
                     for t in trees if t<=menu]
            p=min(v for v,k in charges)
            counts=Counter(k for v,k in charges if v==p)
            check(profile(e,menu,packet)==(p,counts),"wrong joint marker counts")
    v=dict(tbr=8000000,profile=5000000,chart=9999997,screen=1,quotes=1,probe=1)
    w=dict(v,probe=2)
    v["tick"]=point(v)
    w["tick"]=point(w)
    paths=dict(test=[v,w],late=[w])
    check(v["tick"]==UNIT and w["tick"]==UNIT+4 and select(paths,"test","cap1")==v
          and select(paths,"late","cap1")is None and select(paths,"test","cap2")==w,
          "affordability boundary")
    print("verified 96 joint marker histograms and exact cap boundaries")


if __name__=="__main__":
    tiny()
