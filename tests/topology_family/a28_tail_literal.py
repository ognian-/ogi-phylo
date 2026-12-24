"""Brute-force histogram, strip cover, implication and truncation controls."""
from collections import Counter
from random import Random
from types import SimpleNamespace
from a19_repack import check, crosses
from a24_volume import Factors
from a28_tight import install
from a28_tail import Budget, Overflow, contains, cover, histogram, scalar
from b21_distance_literal import clades, trees


def run():
    n = 6
    labels = {x:1<<x for x in range(1,1<<n)}
    bank = SimpleNamespace(proof=SimpleNamespace(n=n),bit=labels)
    install(bank)
    for x in labels:
        check(bank.rule(x)==sum(label for y,label in labels.items() if crosses(x,y)),
              'changed crossing set')
    rng = Random(2851)
    families = [frozenset(clades(t)[1]-{(1<<n)-1}) for t in trees(range(n))]
    check(len(set(families))==len(families)==945,'named-tree control')
    strict = pairs = nested = 0
    for i in range(96):
        need = frozenset(rng.sample(sorted(rng.choice(families)),i%4))
        free = [x for x in range(1,(1<<n)-1) if x.bit_count()>1 and x not in need
                and all(not crosses(x,t) for t in need)]
        def new_price():
            return {x:rng.randint(1,8) for x in rng.sample(free,rng.randint(0,len(free)))}
        a,b = new_price(),new_price()
        if i%7==0:
            b = a
        def score(t,p):
            return sum(w for x,w in p.items() if x in t)
        truth = Counter((score(t,a),score(t,b)) for t in families if need<=t)
        f = Factors(n,need,frozenset())
        c = {x:a.get(x,0)+b.get(x,0) for x in a.keys()|b.keys()}
        for z in range(5):
            ta = rng.randrange(max(x for x,y in truth)+2) if z else 0
            tb = rng.randrange(max(y for x,y in truth)+2) if z else 0
            hit = {(x,y):v for (x,y),v in truth.items() if x>=ta and y>=tb}
            expected = sum(hit.values())
            check(histogram(f,(ta,a),(tb,b),Budget())==hit,'incorrect simultaneous count')
            ha,hb,hs = (scalar(f,scheme,Budget()) for scheme in ((ta,a),(tb,b),(ta+tb,c)))
            for h,p,q,t in ((ha,1,0,ta),(hb,0,1,tb),(hs,1,1,ta+tb)):
                out = Counter()
                for (x,y),v in truth.items():
                    if p*x+q*y>=t:
                        out[p*x+q*y] += v
                check(h==out,'incorrect scalar tail')
            if contains(ta,a,tb,b) or contains(tb,b,ta,a):
                check(expected==min(sum(ha.values()),sum(hb.values())),'false containment')
                nested += 1
            single = min(sum(ha.values()),sum(hb.values()),sum(hs.values()))
            cost,_,_ = cover(ta,tb,ha,hb,hs,Budget())
            # Exhaust all integer offsets, including gaps in each support.
            def below(h,t):
                return [sum(v for k,v in h.items() if k<t+i)
                        for i in range(max(h,default=t)-t+1)]
            sa,sb = below(ha,ta),below(hb,tb)
            diag = [sum(v for k,v in hs.items() if k>=ta+tb+r) for r in range(len(sa)+len(sb))]
            brute = min([single]+[x+y+diag[i+j] for i,x in enumerate(sa) for j,y in enumerate(sb)])
            check(expected<=cost==brute<=single,'bad offset cover')
            strict += cost<single
            pairs += expected<cost
    for cap in (Budget(products=0),Budget(slots=0)):
        try:
            scalar(Factors(6,frozenset(),frozenset()),(1,{3:2}),cap)
        except Overflow:
            continue
        raise AssertionError('missing budget refusal')
    check(strict and pairs and nested,'vacuous literal comparison')
    print('63 crossing sets, 945 named trees, 480 simultaneous and 1440 scalar tails,',nested,'implications,',
          strict,'strict covers,',pairs,'further joint gains, two refusals')


if __name__=='__main__':
    run()
