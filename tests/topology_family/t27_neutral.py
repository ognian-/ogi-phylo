"""Exploratory count-maximizing neutral transfer, no new physical donors."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from itertools import combinations
from pathlib import Path
from random import Random
from types import SimpleNamespace
from a13_response_junction import Fitch
from a15_founder import Experiment,check,parse,proper,table
from a15_founder_native import read
from t18_policy import price
from t18_small import families,cost
from t19_replan import merged
from t20_live import argmax
from t20_menu import encode
from t22_audit import physical
from t24_predict import neutral_four
from t26_acquire import BINARY,GROUPS
from t26_live import prefix,timeline
from t27_acquire import select
from t27_depth import verify

OUT="group method score base count extra used full winner_masks covered chart withdrawals key rights"
VOLUME="group slots active candidates optimum offers"
WORK="group extras joins products optional unions submasks retained t24_screen"


def usage(e,left,side,limit):
    # Optimize price without a cap. Truncate only the count polynomial.
    # An empty counter can still carry the globally winning price.
    bits={r:1<<i for i,r in enumerate(sorted(side-left))}
    dp={m:{v.profile:(0,{0:1})}for m,v in e.tips.items()}
    cost=Counter()
    for r in sorted(left|side):
        m,(a,b)=r
        if a not in dp or b not in dp:
            continue
        dest=dp.setdefault(m,{})
        flag=bits.get(r,0)
        for x,(p,g)in dp[a].items():
            for y,(q,h)in dp[b].items():
                cost["joins"]+=1
                z,d=e.fitch.join(x,y)
                if z not in dest or p+q+d<dest[z][0]:
                    dest[z]=p+q+d,Counter()
                if p+q+d==dest[z][0]:
                    out=dest[z][1]
                    for i,n in g.items():
                        for j,k in h.items():
                            cost["products"]+=1
                            label=i|j|flag
                            if label.bit_count()<=limit:
                                out[label]+=n*k
    hist=Counter()
    best=None
    for z,(p,g)in dp[e.full].items():
        cost["joins"]+=1
        score=p+e.fitch.join(z,e.fitch.leaves[0])[1]
        if best is None or score<best:
            best=score
            hist.clear()
        if score==best:
            hist.update(g)
    return best,bits,hist,cost


def candidates(hist,limit,work):
    # Every purchasing set can be shrunk to the union of all successful
    # footprints it covers, with the exact same winners.
    choices={0}
    for y in sorted(hist):
        if not y:
            continue
        additions=set()
        for x in choices:
            work["unions"]+=1
            if (x|y).bit_count()<=limit:
                additions.add(x|y)
        choices|=additions
    result={}
    for mask in sorted(choices):
        n=hits=0
        sub=mask
        while True:
            work["submasks"]+=1
            n+=hist[sub]
            hits+=int(sub!=0 and hist[sub]>0)
            if not sub:
                break
            sub=(sub-1)&mask
        result[mask]=n,hits
    return result


def maximize(choices,d):
    valid=[k for k in choices if k.bit_count()<=d]
    key=min(valid,key=lambda k:(-choices[k][0],k.bit_count(),k))
    return key,len(valid),sum(choices[k][0]==choices[key][0]for k in valid)


def tiny():
    pool=families(31)
    rng=Random(27051)
    trials=seen=0
    while trials<32:
        cols=[[rng.randrange(4)for _ in range(6)]for _ in range(4)]
        f=Fitch([[1<<v for v in x]for x in cols])
        e=SimpleNamespace(full=31,fitch=f,tips={m:SimpleNamespace(profile=p)
                                             for m,p in f.leaves.items()if m})
        a,b=[frozenset.union(*rng.sample(pool,3))for _ in range(2)]
        level=1+trials%5
        best,bits,hist,work=usage(e,a,b,level)
        labels={t:cost(t,cols)for t in pool if t<=a|b}
        check(best==min(labels.values())and hist==Counter(sum(bits[r]for r in t-a)
              for t,v in labels.items()if v==best and len(t-a)<=level),"truncated histogram")
        if not hist[0]:
            continue
        choices=candidates(hist,level,work)
        foreign=sorted(b-a)
        n=0
        for d in range(level+1):
            for subset in combinations(foreign,d):
                menu=a|frozenset(subset)
                n=max(n,sum(v==best and t<=menu for t,v in labels.items()))
            check(choices[maximize(choices,d)[0]][0]==n,"wrong neutral maximum")
            seen+=1
        trials+=1
    print("verified",seen,"literal neutral slot budgets",flush=True)


def run(root,folder,publish):
    select()
    e=Experiment(root)
    results,work,volumes,certs=[],[],[],[]
    for g in range(GROUPS):
        row=timeline(e,folder,g)[-1]
        _,history=prefix(e,folder,g,"shortcut")
        bank=merged(history[-2:])
        menu=row["menu"]
        held=row["held"]
        branch=folder/f"branches-{g}"
        receipts={r["source"]:r for r in read(branch/"donors.tsv")}
        job=row["row"]
        for job in read(branch/"runs.tsv")[:2]:
            donor=physical(e,receipts[job["source"]])
            menu|=donor
            held-=donor
        check(len(held)+5<=16 and int(job["rules"])==len(menu),"wrong neutral prefix")
        base=int(job["count"])
        # This follow-up is restricted to the ten observed score ties.
        p,bits,hist,meter=usage(e,menu,bank,5)
        check(p==int(job["price"])and base==hist[0],"outside neutral panel")
        curve,_,_,_=verify(e,menu,bank)
        total=sum(v[1]for v in curve.values()if v[0]==p)
        for d in range(6):
            expected=curve.get(d)
            check(sum(n for k,n in hist.items()if k.bit_count()==d)==
                  (expected[1]if expected and expected[0]==p else 0),"degree count")
        offers=candidates(hist,5,meter)
        first=min(k.bit_count()for k in hist if k)
        check(first==min(d for d,v in curve.items()if d and v[0]==p),"not smallest")
        def unpack(mask):
            return frozenset(r for r,x in bits.items()if mask&x)
        chosen={}
        for d in range(6):
            mask,n,ties=maximize(offers,d)
            value=offers[mask][0]
            volumes.append([g,d,mask.bit_count(),n,value,ties])
            if d in (4,5):
                chosen[f"best{d}"]=unpack(mask)
        chosen["minimal"]=unpack(maximize(offers,first)[0])
        t=e.read(parse(job["clades"]))
        chosen["graft"],fee,_=neutral_four(e,t,history[-2:],menu)
        work.append([g,len(bits),meter["joins"],meter["products"],len(hist)-1,
                     meter["unions"],meter["submasks"],len(offers),fee])
        for k,n in sorted(hist.items()):
            certs.append([g,format(k,"x"),k.bit_count(),n,encode(unpack(k))or"-"])
        target=folder/f"neutral-{g}"
        target.mkdir()
        charts=argmax(root/BINARY,target,"install",e,{k:menu|v for k,v in chosen.items()})
        samples=defaultdict(set)
        for m,s in chosen.items():
            check(s<=bank-menu and len(s)<=5,"illegal transfer")
            tree,q,n,_,charge,_=charts[m]
            key=sum(bits[r]for r in s)
            expected=sum(v for k,v in hist.items()if not k&~key)
            check(q==p and n==expected and (m=="graft"or n==offers[key][0]),"neutral volume")
            if m!="graft":
                check(all(price(e,menu|(s-{r}))[:2]<(p,n) and
                          price(e,menu|(s-{r}))[0]==p for r in s),"redundant permission")
            samples[p].add(proper(tree))
            covered=sum(bool(k)and not k&~key for k in hist)
            results.append([g,m,p,base,n,n-base,len(s),total,len(hist)-1,covered,
                            charge if s else 0,len(s)if m!="graft"else 0,tree.key.hex(),encode(s)or"-"])
        e.verify(samples)
        print("neutral",g,len(hist)-1,len(offers),first,flush=True)
    table(folder/"neutral-masks.tsv","group mask degree count rights",certs)
    table(publish/"t27-neutral.tsv",OUT,results)
    table(publish/"t27-neutral-work.tsv",WORK,work)
    table(publish/"t27-neutral-slots.tsv",VOLUME,volumes)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("publish",type=Path)
    args=cli.parse_args()
    tiny()
    run(args.root.resolve(),args.folder.resolve(),args.publish.resolve())
