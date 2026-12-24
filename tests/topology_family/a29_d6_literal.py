"""Small named checks of the physical twin fees and shared-edge joins."""
from collections import Counter
from itertools import product

from a15_marked_oracle import f, sides, trees
from a26_marked import check
from a26_marked_check import tau
from a27_marked_budget import local_floor
from a27_marked_check import sankoff
from a28_d6 import terms, unpack
from a28_d6_check import geometry
from a29_d6_check import replay, state_tables, thresholds
from a29_d6 import additions, budget, join, native, responses, schedule


def compression():
    # Also test sites incident on both sides and sites outside the panel.
    A=(3,17,36,272,1536)
    B=(6,144,264,768,1026)
    ii=tuple(range(10))
    _,seven,more=schedule(A,B,ii,9)
    limits=[]
    for mask in range(1024):
        h=9-sum(tau(tuple(e for e in G if not e&mask)) for G in (A,B))
        limits.append((tuple(j for j in ii if mask>>j&1),h))
    for k in range(1024):
        charges=tuple((k>>j)&1 for j in ii)
        direct=all(sum(charges[j] for j in group)<=h for group,h in limits)
        cost=sum(charges)
        test=cost<=seven[7] and all(cost<=h+sum(charges[j] for j in g) for h,g in more)
        check(direct==test,'compressed residual test')
    room=(1,)*8
    flags,extra=additions(1,2,(1,1,1),(3,3,3),0,0,room,room)
    check(extra==(0,1,1) and 1 in flags and 2 in flags and 5 not in flags,'duplicate fee dropped')


def messages(cells,ii):
    counts=Counter()
    for costs in cells:
        row=[]
        for i in ii:
            a,b=costs[i]
            row.extend((int(a<=b)+2*int(b<=a),min(a,b)))
        counts[tuple(row)]+=1
    return [(*r,n) for r,n in counts.items()]


def scenario(engine,overflow,counts,nested=False):
    # All sites are in PHYSICAL order. The two physical copies have
    # identical masks. The 1188 analogue is a different right-hand split.
    seq=('112212222','221231121','121232223','321122312','111111212',
         '222221223','111111221','111111232','222221122','222221122')
    n=10 if overflow else 5
    q=[]
    for i,s in enumerate(seq):
        prefix=('12'*5 if i in overflow else ''.join(c+c for c in s[:5])) if overflow else s[:5]
        q.append(tuple(map(int,prefix+s[5:])))
    def expand(t):
        if isinstance(t,int):
            i=2*(t.bit_length()-1)
            return (1<<i,2<<i)
        return expand(t[0]),expand(t[1])
    mandatory={3<<n:0} if nested else {}
    second=[t for t in trees(15<<n) if mandatory.keys()<=set(sides(t)[1])]
    menus=([expand(t) if overflow else t for t in trees(31)],second)
    left,right=([[sankoff(t,col) for col in q] for t in menu] for menu in menus)
    ii=(4,5,6,3,1,7,8)
    tips=tuple(sum(q[i][j]<<(2*k) for k,i in enumerate(ii)) for j in range(n,n+4))
    tree=[(2,tips[:2],()),(3,tips[2:],(0,))] if nested else [(4,tips,())]
    named=native(engine,7,{0:tree})[0][0]
    direct=unpack(named,(8,)*7)
    check(sorted(direct)==sorted(messages(right,ii)),'different literal seven-site profiles')
    full=messages(left,(0,1,2,3))
    pair=messages(left,(0,2))
    check(all(any(r[j]>cap for j,cap in zip((1,3,5,7),(4,4,5,4)))==bool(overflow)
              for r in full),'invalid overflow fixture')
    inputs=({0:(pair,[] if overflow else full,pair if overflow else [])},{0:direct})
    L,R=responses(*inputs)
    first,second=state_tables(*inputs)
    arcs={3<<(2*i):0 for i in range(5)} if overflow else {}
    factors=(((1<<n)-1,arcs,[0]*10),(15<<n,mandatory,[0]*10))
    forces=[tuple(sum(1<<j for j,t in enumerate(col) if t==z) for z in (1,2))
            for col in zip(*q)]
    ii=tuple(range(10))
    a,b=(local_floor(factor,0,q,forces,ii) for factor in factors)
    u,v=(geometry(factor,0,q,ii) for factor in factors)
    hist=Counter()
    for x,y in product(left,right):
        actual=tuple(min(l[i]+r[j]+(i!=j) for i in (0,1) for j in (0,1))
                     for l,r in zip(x,y))
        hist[actual]+=1
    counts['pairs']+=sum(hist.values())
    for limit in range(min(map(sum,hist)),max(map(sum,hist))+1):
        floors,bills=budget(a,b,ii,limit)
        loose=(99,)*10
        X=L(0,terms(b,ii,floors,loose,(0,2)))
        rt=terms(a,ii,floors,loose,(4,5,6,7,8))
        Y=R(0,rt[:3]+(rt[3][1],rt[4][1]))
        def shared(j):
            return floors[j],99,terms(a,ii,floors,loose,(j,))[0][1],a[5][j]
        for caps in product((1,2,3),repeat=3):
            base,values=join(X,Y,shared(1),shared(3),floors[7:],caps,bills)
            _,_,test=thresholds(u,v,ii,limit)
            offers=tuple(zip(floors,(99,)*7+caps))
            src=(4,5,6,7,8,9)
            x=first(0,(v[6][0],v[6][2]),(offers[0],offers[2]))
            y=second(0,tuple(u[6][j] for j in src),tuple(offers[j] for j in src))
            measured=replay(x,y,(u[6][1],u[6][3]),(offers[1],offers[3]),test)
            check(tuple(measured[i] for i in (0,1,2,3,5,6,7,9,10,11,12))==(base,*values),
                  ('literal bill replay',overflow,limit,caps,measured,(base,*values)))
            literal=sum(t for z,t in hist.items() if sum(z)<=limit and
                        all(k<=h for k,h in zip(z[7:],caps)))
            check(values[-1]>=literal,'false exclusion')
            if not overflow:check(values[-1]==literal,'different named count')
            counts['bills']+=1
            counts['exact']+=values[-1]==literal
            counts['strict_twins']+=values[5]<min(values[1],values[2])
    L.cache_clear()
    R.cache_clear()


def literal(engine):
    compression()
    counts=Counter()
    for overflow in ((),(0,),(1,),(3,),(1,3)):scenario(engine,overflow,counts)
    scenario(engine,(),counts,True)
    # A complete 17-tip star exercises the top coordinate at score eight.
    tips=tuple([5461]*9+[10922]*8)
    high=native(engine,7,{0:[(17,tips,())]})[0][0]
    check(sum(n for a,b,n in high)==f(17) and max(b>>24 for a,b,n in high)==8,'17-tip maximum')
    print('d6 literal controls',dict(counts),flush=True)
