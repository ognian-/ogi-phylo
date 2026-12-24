"""Small exact checks of conditional inequalities and signed box pricing."""
from itertools import product
from random import Random
from types import SimpleNamespace
from a19_repack import check, crosses
from a19_repack_rows import DEN
from a27_literal import excess
from a28_cut_support import Support
from a28_cut_display import prove
from b21_distance_literal import trees, clades


def literal():
    # Tight single-character projection events. Each exact minimum has to
    # display one of the recorded whole clade sets. Use the actual trees to
    # supply a disjunction for a multistate event and check all conclusions.
    rng = Random(28501)
    pool = trees(range(6))
    cuts = [clades(t)[1]-{63} for t in pool]
    masks = sorted(set.union(*cuts))
    bit = {x:1<<j for j,x in enumerate(masks)}
    def decode(t):
        return [v for v in masks if t&bit[v]]
    bad = {x:sum(bit[y] for y in masks if crosses(x,y)) for x in masks}
    def kills(t):
        result = 0
        for x in decode(t):
            result |= bad[x]
        return result
    cols = [[0]+[int(x>>j&1) for j in range(6)] for x in (3,7,12,24,35,48)]
    cols += [[rng.randrange(2+j%3) for _ in range(7)] for j in range(16)]
    seq = [{i:excess(t,c) for i,c in enumerate(cols,1)} for t in pool]
    groups = {-i:[bit[x]] for i,x in enumerate((3,7,12,24,35,48),1)}
    # This event has several possible clade witnesses by construction.
    groups[0] = [bit[3]|bit[7],bit[3]|bit[12]]
    def event(j):
        if j==0:
            return ((1,1),),0
        return ((-j,1),),0
    proof = SimpleNamespace(n=6,cols=cols,floor={i:len(set(c))-1 for i,c in enumerate(cols,1)})
    a = SimpleNamespace(event=event,groups=groups,kills=kills,decode=decode)
    b = SimpleNamespace(proof=proof,copies=proof.floor)
    c = SimpleNamespace(need=frozenset(),ban=frozenset(),drop=0,paid={})
    guard = Support(SimpleNamespace(b=b,c=c,atlas=a))
    tests = contradictions = disjunctions = 0
    for ids,hub in [((-3,-2),None),((-6,-3,-1),None),((-6,-2,-1),None),
                    ((-6,0),0),((-5,0),0)]:
        prices = guard.floor(ids,hub)
        sites = [0] if prices is None else [i for i,v in enumerate(prices,1) if v]
        for i in sites:
            (body,rhs),tag = guard.prove(i,ids,hub,audit=True)
            # If hub 0 is used, restrict the test universe to the named
            # language whose perfect first site requires one of the two pairs.
            count = 0
            for top,x in zip(cuts,seq,strict=True):
                if hub==0 and x[1]==0 and not (3 in top and (7 in top or 12 in top)):
                    continue
                check(sum(x[j]*v for j,v in body)>=rhs,'false cut')
                count += 1
            check(count,'empty control')
            tests += count
            contradictions += int(i==0)
            disjunctions += int(hub==0)
    check(contradictions and disjunctions,'narrow controls')
    for _ in range(100):
        cost = [rng.randrange(3) for _ in range(4)]
        rows = [(tuple((j,rng.randrange(-3,4)) for j in range(4)),rng.randrange(-2,3))
                for _ in range(7)]
        box = [(0,rng.randrange(1,4)) for _ in range(4)]
        dual = {j:rng.randrange(1,DEN*3) for j in range(len(rows))}
        actual = prove(375,cost,rows,box,dual)
        expected = min((375+sum(c*y for c,y in zip(cost,x)))*DEN+
                       sum(dual[j]*(rhs-sum(x[k]*v for k,v in body))
                           for j,(body,rhs) in enumerate(rows))
                       for x in product(*(range(hi+1) for lo,hi in box)))
        check(actual==expected,'invalid joint dual')
    print(tests,'conditional inequalities on literal trees, 100 independent box minima')


if __name__=='__main__':
    literal()
