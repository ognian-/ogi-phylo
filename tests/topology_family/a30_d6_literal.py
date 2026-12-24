"""Small labelled controls for the left singleton and residual-cover tests."""
from collections import Counter
from functools import lru_cache
from itertools import product
from random import Random

from a15_marked_oracle import f, sides, trees
from a26_marked import check
from a26_marked_check import tau
from a27_marked_check import sankoff
from a28_d6 import terms, unpack
from a29_d6 import native
from a29_d6_literal import messages
import a30_d6 as prices
import a30_d6_check as audit


def compression():
    # Include two-sided conflicts at the same physical site, charges
    # outside the panel and offers touching both priced and unseen sites.
    E=(3,17,36,272,1536,6144,24576)
    F=(6,144,264,768,1026,5120,12288,34816)
    offers=((2,16385),(1,640),(1,6144))
    ii=tuple(range(14))
    full=2**14-1
    @lru_cache(maxsize=None)
    def cover(mask):
        return sum(tau(tuple(e for e in G if not e&mask)) for G in (E,F))
    measures=[]
    for panel in prices.PANELS:
        selected=1023|(panel<<10)
        values=[]
        part=selected
        while True:
            values.append((part,cover(part)))
            if not part:break
            part=(part-1)&selected
        measures.append(values)
    # List every subset literally for each Hamming plan.
    plans=[]
    for gain,support in offers:
        part=full&~support
        while True:
            plans.append((part,gain+cover(part|support)))
            if not part:break
            part=(part-1)&full&~support
    rng=Random(6342040)
    changed=0
    for _ in range(24):
        d=tuple(rng.randrange(3) for j in ii)
        score=[0]
        for amount in d:score.extend([x+amount for x in score])
        maxima=[max(score[m]+c for m,c in tests) for tests in measures]
        high=max(score[m]+c for m,c in plans)
        changed+=high>maxima[-1]
        for free in range(min(maxima)-1,max(maxima[-1],high)+1):
            rules=prices.schedule(E,F,ii,free,offers)
            raw=prices.permitted(d,3,rules)
            reference=audit.eligible(d,3,(E,F,ii,free,tuple((m,free-g) for g,m in offers)))
            desired=sum(1<<j for j,c in enumerate(maxima) if c<=free)
            if high<=free and desired&64:desired|=128
            check(raw==reference==desired,'different subset payment')
    check(changed,'no strict Hamming fixture')
    return changed


def labelled(engine,nested,counts):
    # A29 order on the first ten observations. In the last four, 634
    # and 2040 reuse the right vectors of 657 and 192 respectively.
    seq=('112212222','221231121','121232222','321122312','111111212',
         '222221223','111111221','111111232','222221122','222221122',
         '122221122','212221221','222221212','222222112')
    q=[tuple(map(int,s)) for s in seq]
    ii=tuple(range(len(q)))
    indexes=(4,5,6,3,1,7,8,12,13)
    forces=[tuple(sum(1<<j for j,t in enumerate(col) if t==z) for z in (1,2))
            for col in zip(*q)]
    required={3:0} if nested else {}
    first=[t for t in trees(31) if required.keys()<=set(sides(t)[1])]
    second=trees(15<<5)
    L,R=([[sankoff(t,col) for col in q] for t in menu] for menu in (first,second))
    tips=tuple(sum(q[i][j]<<(2*k) for k,i in enumerate(indexes)) for j in range(5,9))
    named=native(engine,9,{0:[(4,tips,())]})[0][0]
    direct=unpack(named,(8,)*9)
    check(sorted(direct)==sorted(messages(R,indexes)),'literal nine-site response')
    inputs=({0:(messages(L,(0,2)),messages(L,(0,1,2,3)),[])},{0:direct})
    left,right,colored=prices.responses(*inputs)
    slow_left,slow_right,slow_colors=audit.responses(*inputs)
    factors=((31,required,[0]*14),(15<<5,{},[0]*14))
    offered=((0,0),)
    slots=((),)
    a,b=(prices.side(factor,0,q,forces,ii,slots) for factor in factors)
    u,v=(audit.side_data(factor,0,q,ii,slots) for factor in factors)
    check(u[6][10]==u[6][11]==(1,2 if nested else 3),'wrong literal left root')
    observed=Counter()
    for x,y in product(L,R):
        actual=tuple(min(l[i]+r[j]+(i!=j) for i in (0,1) for j in (0,1))
                     for l,r in zip(x,y))
        observed[actual]+=1
    counts['pairs']+=sum(observed.values())
    for limit in range(min(map(sum,observed)),max(map(sum,observed))+1):
        floors,bills=prices.budget(a,b,ii,limit,offered)
        test,rules=audit.thresholds(u,v,ii,limit,offered)
        check(test==floors,'wrong literal edge floors')
        for ceiling in product((2,3,4),repeat=2):
            caps=(99,)*10+ceiling
            X=left(0,terms(b,ii,floors,caps,(0,2)))
            masks=tuple(t[1] for t in terms(a,ii,floors,caps,(4,5,6,7,8,10,11)))
            Y=right(0,masks,floors[4:],caps[4:],bills[0][0][0][0])
            def mixed(j):
                return floors[j],99,terms(a,ii,floors,caps,(j,))[0][1],a[5][j]
            quoted=prices.stages(prices.join(X,Y,mixed(1),mixed(3),bills),10**10)
            measured=tuple(zip(floors,caps))
            x=slow_left(0,(v[6][0],v[6][2]),(measured[0],measured[2]))
            y=slow_right(0,u[6][4:],floors[4:],caps[4:],rules[3])
            actual=audit.replay(x,y,(u[6][1],u[6][3]),(measured[1],measured[3]),rules)
            check(quoted==actual,('different singleton replay',nested,limit,ceiling,quoted,actual))
            exact=sum(n for z,n in observed.items() if sum(z)<=limit and
                      z[10]<=ceiling[0] and z[11]<=ceiling[1])
            check(quoted[-1]>=exact,'false singleton exclusion')
            if nested:check(quoted[-1]==exact,'inexact forced singleton')
            counts['bills']+=1
            counts['exact']+=quoted[-1]==exact
            counts['conservative']+=quoted[-1]>exact
    for lookup in (left,right,colored,slow_left,slow_right,slow_colors):lookup.cache_clear()


def literal(engine):
    counts=Counter()
    counts['strict_hamming']=compression()
    for nested in (False,True):labelled(engine,nested,counts)
    check(counts['conservative'],'no ambiguous root fixture')
    # A full 17-tip star is supported, including the last score at eight.
    color=(4**9-1)//3
    x=native(engine,9,{0:[(17,tuple([color]*9+[2*color]*8),())]})[0][0]
    check(sum(n for a,b,n in x)==f(17) and max(b>>32 for a,b,n in x)==8,'17-tip bound')
    print('d6 literal controls',dict(counts),flush=True)
