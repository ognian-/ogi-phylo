"""Cross-check the signed terminal join against enumeration and full histograms."""
from random import Random
from types import SimpleNamespace
from a19_repack import check
from a27_literal import excess
from a27_soft import Layers
from a28_tail import Overflow
from a29_price import strengthen_pairs
from a29_tail import Meter, count
from a29_condition import condition
from a29_signed import partition
from b21_distance_literal import trees, clades


def corners(support,xs):
    rng = Random(29901)
    columns = {j:tuple(rng.randrange(2+j%3) for _ in range(7)) for j in range(12)}
    floor = {j:len(set(c))-1 for j,c in columns.items()}
    bank = SimpleNamespace(proof=SimpleNamespace(floor=floor))
    # Test each site conditional on a previously established unit of
    # excess. The two clades together can then force a second unit.
    p = SimpleNamespace(rows=[],bounds=[(1,6)]*len(columns),
                        bits={x:len(columns)+j for j,x in enumerate(xs)})
    _,rows = strengthen_pairs(p,bank,frozenset(),Layers(6,columns))
    check(rows,'no pair rows')
    direct = [[excess(t,c) for t in trees(range(6))] for c in columns.values()]
    for idx,(site,x,y) in rows.items():
        (_,a),(i,b),(j,c) = p.rows[idx][0]
        check(i==p.bits[x] and j==p.bits[y] and a==1,'wrong corner address')
        rhs = p.rows[idx][1]
        check(max(direct[site])>1,'empty conditional test')
        for t,score in zip(support,direct[site],strict=True):
            if score==0:
                continue
            check(score+b*(x in t)+c*(y in t)>=rhs,'unsound pair price')
    return len(rows)


def run():
    rng = Random(29093)
    n = 6
    support = [frozenset(clades(t)[1]-{63}) for t in trees(range(n))]
    check(len(set(support))==len(support)==945,'wrong literal universe')
    xs = sorted(set().union(*support))
    strict = 0
    hits = 0
    projected = fallback = 0
    for z in range(128):
        sample = rng.choice(support)
        need = frozenset(rng.sample(sorted(sample),z%4))
        ban = frozenset(rng.sample(sorted(set(xs)-sample),z%10))
        if z%8==0:
            need = frozenset()
        def choose():
            fee = {x:rng.randint(1,9) for x in rng.sample(xs,rng.randint(3,len(xs)))}
            return sum(fee.get(x,0) for x in sample),fee
        bank = tuple(choose() for i in range(3))
        for dim in (1,2,3):
            prices = bank[:dim]
            def hit(t):
                return need<=t and all(sum(fee.get(x,0) for x in t)>=a for a,fee in prices)
            loose = [t for t in support if hit(t)]
            target = sum(not t&ban for t in loose)
            check(count(n,need,ban,prices,Meter())==target==count(n,need,ban,prices,Meter(),prefix=False),
                  'literal tail mismatch')
            if z%8==1:
                result = condition(need,ban,prices,Meter())
                actual = 0 if result is None else count(n,*result,Meter())
                check(actual==target,'incorrect pressure elimination')
                projected += 1
            strict += target<len(loose)
            hits += target
        # Signed inclusion-exclusion for two simultaneous existential clauses.
        a = frozenset(xs[z%13:z%13+3])
        b = frozenset(xs[13+z%17:16+z%17])
        poly = [(1,0,need,ban),(-1,0,need,ban|a),(-1,0,need,ban|b),(1,0,need,ban|a|b)]
        _,regions = partition(poly)
        check(all(coef==1 for coef,required,forbidden in regions),'nonpositive test partition')
        signed = 0
        for t in support:
            wanted = int(need<=t and not t&ban and bool(t&a) and bool(t&b))
            actual = sum(coef for coef,u,v in regions if u<=t and not v&t)
            check(actual==wanted,'signed decomposition mismatch')
            signed += wanted and hit(t)
        # Discard every ban and existential clause, keeping the final
        # three-axis licence. The enlarged tail must dominate the group.
        relaxed = count(n,need,frozenset(),bank,Meter())
        check(signed<=relaxed==len(loose),'unsafe fallback')
        fallback += bool(signed)
    check(strict and hits and fallback,'vacuous literal control')
    for b in (Meter(products=0),Meter(scans=0),Meter(slots=0)):
        try:
            count(6,frozenset(),frozenset({3}),((1,{7:1,15:1}),),b)
        except Overflow:
            continue
        raise AssertionError('missing refusal')
    print('945 named trees,',corners(support,xs),'pair rows, 384 signed tails by two recursions,',strict,'strict ban gains,',
          hits,'eligible occurrences,',projected,'condition checks, 128 partitions and fallback bounds,',
          fallback,'positive groups and three resource refusals')


if __name__=='__main__':
    run()
