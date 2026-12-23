"""Independently verify tie ranks and exposed NNI prices on five named leaves."""
from collections import Counter
from hashlib import sha256
from random import Random

from a13_response_junction import Fitch
from a15_founder import Experiment,Node,check
from t18_small import families,cost
from t19_replan import literal_tree
from t24_predict import distribution,predict,exposed,triples


def enumerate_checks():
    rng=Random(40100)
    trees=families(31)
    counts=Counter()
    for trial in range(24):
        cols=[[rng.randrange(4)for _ in range(6)]for _ in range(8)]if trial else [[0]*6]
        prices={t:cost(t,cols)for t in trees}
        e=Experiment.__new__(Experiment)
        e.columns=[[1<<i for i in c]for c in cols]
        e.n,e.full,e.work=5,31,Counter()
        e.fitch=Fitch(e.columns)
        e.tips={m:Node(m,f,0,sha256(m.to_bytes(40,"little")).digest())
                for m,f in e.fitch.leaves.items()if m}
        for size in (1,5,18,105):
            menu=frozenset.union(*rng.sample(trees,size))
            low=min(v for t,v in prices.items()if t<=menu)
            winners={t for t,v in prices.items()if t<=menu and v==low}
            p,n,build,_=distribution(e,menu)
            variants=[build(j)for j in range(n)]
            check(p==low and n==len(winners)and {literal_tree(t)for t in variants}==winners,
                  "missing or repeated winning rank")
            anchor=variants[0]
            options,ledger=predict(e,str(trial),str(size),menu,anchor,p,n)
            check(len(ledger)==len({r[6]for r in ledger})==min(6,n-1)
                  and all(t.key!=anchor.key or n==1 for m,(t,w)in options.items()if m!="canonical"),
                  "alternative sampling bias")
            known={(r.mask,c.mask,c.left.mask)for r,c,s in triples(anchor)}
            for t in variants[1:]:
                direct=[]
                for root,c,s in triples(t):
                    if (root.mask,c.mask,c.left.mask)in known:
                        continue
                    for a in (c.left,c.right):
                        rule=literal_tree(e.move(t,(a.mask,s.mask)))
                        if not rule<=menu:
                            direct.append(low-prices[rule])
                observed=exposed(e,t,p,menu,known)
                check(observed[:4]==(max(direct,default=-999),sum(g>0 for g in direct),
                    sum(g==0 for g in direct),len(direct)),"outside disagrees with literal NNI")
                counts["contacts"]+=len(direct)
            counts.update(menus=1,ranks=n)
    print("verified menus, ranks, exposed prices",counts["menus"],counts["ranks"],counts["contacts"])


if __name__=="__main__":
    enumerate_checks()
