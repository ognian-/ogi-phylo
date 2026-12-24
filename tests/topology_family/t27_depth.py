"""Audit the entire exact size/price frontier, including suboptimal degrees."""
from random import Random
from types import SimpleNamespace
from a13_response_junction import Fitch
from a15_founder import check
from t18_small import families,cost
from t26_depth import polynomial


def add(row,d,score,n,must,ever):
    old=row.get(d)
    if old is None or old[0]>score:
        row[d]=(score,n,must,ever)
    elif old[0]==score:
        row[d]=(score,n+old[1],must&old[2],ever|old[3])


def curve(e,menu,bank):
    """Minimum and exact mass for each attainable number of foreign rights.

    Hold degree through the DP. A cheaper profile at a different degree
    cannot be substituted when testing all exact-size offers.
    """
    foreign=sorted(bank-menu)
    bits={r:1<<i for i,r in enumerate(foreign)}
    dp={m:{v.profile:{0:(0,1,0,0)}}for m,v in e.tips.items()}
    terms=0
    for r in sorted(menu|bank):
        m,(a,b)=r
        if a not in dp or b not in dp:
            continue
        dest=dp.setdefault(m,{})
        mark=bits.get(r,0)
        for x,left in dp[a].items():
            for y,right in dp[b].items():
                z,delta=e.fitch.join(x,y)
                row=dest.setdefault(z,{})
                for i,(p,n,L,U)in left.items():
                    for j,(q,k,M,V)in right.items():
                        add(row,i+j+bool(mark),p+q+delta,n*k,L|M|mark,U|V|mark)
                        terms+=1
    best={}
    for x,row in dp[e.full].items():
        _,delta=e.fitch.join(x,e.fitch.leaves[0])
        for d,(p,n,L,U)in row.items():
            add(best,d,p+delta,n,L,U)
    check(0 in best and all(n>0 and L.bit_count()<=d<=U.bit_count()
                           for d,(p,n,L,U)in best.items()),"incomplete size frontier")
    return best,bits,terms


def verify(e,menu,bank):
    best,bits,terms=curve(e,menu,bank)
    low,expected,work=polynomial(e,menu,menu|bank)
    # Independent T26 implementation prunes every nonwinning degree.
    check(low==min(v[0]for v in best.values())and
          {d:row[1:]for d,row in best.items()if row[0]==low}
          =={d:r[:3]for d,r in expected.items()},"size polynomial drift")
    return best,bits,terms,work


def tiny():
    pool=families(31)
    rng=Random(49101)
    seen=set()
    for _ in range(40):
        columns=[[rng.randrange(4)for _ in range(6)]for _ in range(5)]
        f=Fitch([[1<<v for v in x]for x in columns])
        e=SimpleNamespace(full=31,fitch=f,tips={m:SimpleNamespace(profile=p)
                                             for m,p in f.leaves.items()if m})
        a,b=[frozenset.union(*rng.sample(pool,7))for _ in range(2)]
        exact,bits,_,_=verify(e,a,b)
        brute={}
        for t in pool:
            if t<=a|b:
                labels=sum(bits[r]for r in t-a)
                brute.setdefault(len(t-a),[]).append((cost(t,columns),labels))
        check(brute.keys()==exact.keys(),"lost a size")
        for d,values in brute.items():
            p=min(v for v,k in values)
            winners=[k for v,k in values if v==p]
            low=high=winners[0]
            for k in winners:
                low&=k
                high|=k
            check(exact[d]==(p,len(winners),low,high),"literal degree mismatch")
            seen.add(d)
    check(seen==set(range(5)),"missing degree")
    print("verified 40 size curves against exhaustive five-tip families",flush=True)


if __name__=="__main__":
    tiny()
