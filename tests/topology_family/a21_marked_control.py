"""Literal-tree and fractional pricing controls, including mutation checks."""
from collections import Counter
from itertools import product
from random import Random
from a15_marked_oracle import trees, sides
from a21_marked import check, exact
from a21_marked_audit import second
from a21_marked_pair import paired
from a21_marked_prices import solve, certify
from a21_marked_verify import joint_cap


def score(tree,masks):
    # Sankoff with a charge through the stem, independently of Fitch.
    def visit(t):
        if isinstance(t,int):
            x = masks[t.bit_length()-1]
            return int(not x&1),int(not x&2)
        (a,b),(c,d) = map(visit,t)
        return min(a+c,b+d+1),min(a+c+1,b+d)
    return min(cost for j,cost in enumerate(visit(tree)) if masks[-1]>>j&1)


def must_fail(test):
    try:
        test()
    except AssertionError:
        return
    raise AssertionError('accepted bad witness')


def tiny():
    parts = {7:(1,2,4),63:(7,8,16,32)}
    edges = {3:2,5:4,24:1,40:1,15:3,39:2,31:2,56:1}
    cases = 0
    rng = Random(21)
    sample = list(product((1,2),repeat=7))
    sample += [tuple(rng.randint(1,3) for _ in range(7)) for j in range(16)]
    named = [(t,set(sides(t)[1])) for t in trees(63) if 7 in sides(t)[1]]
    check(len(named)==45, 'wrong mandatory clade')
    for banned in (set(),{6,48,23}):
        for masks in sample:
            want = Counter((score(t,masks),sum(v for e,v in edges.items() if e in clades))
                           for t,clades in named if not banned&clades)
            result = exact(parts,edges,masks,banned)
            check(want==result, 'literal-tree mismatch')
            second(parts,edges,masks,banned,want)
            cases += 1
    want[0,0] += 1
    must_fail(lambda: second(parts,edges,masks,banned,want))

    # For two sites exact integer matching is achieved by pairing
    # extremes of the cheapest possible selected costs on each side.
    prices = 0
    for _ in range(80):
        a,b = [sorted(rng.randrange(4) for _ in range(9)) for j in (0,1)]
        budget = [sum(v<=t for v in column) for column in (a,b) for t in range(3)]
        for d in range(6):
            expected = max(n for n in range(10)
                           if all(u+v<=d for u,v in zip(a[:n],reversed(b[:n]))))
            q,r,p,pack = solve((3,3),d,budget)
            check(min(9,q)==expected, 'wrong two-site maximum')
            must_fail(lambda: certify((3,3),d,budget,r,[0]*6,pack))
            prices += 1
    mixed = 0
    for _ in range(24):
        x,y = (tuple(rng.randint(1,3) for _ in range(7)) for j in (0,1))
        pair = tuple(zip(x,y))
        actual = Counter((score(t,x),score(t,y)) for t,clades in named)
        for reroot in (False,True):
            check(paired(pair[:3],pair[3:-1],pair[-1],reroot)==actual, 'wrong joint scores')
        # One random full price/mark panel, observed directly.
        eligible = Counter()
        escape = Counter()
        joint = Counter()
        live = 0
        for _ in range(100):
            i,j,d = rng.randint(2,7),rng.randint(2,7),rng.randint(0,10)
            if i<=4 and j<=4:
                joint[i,j] += 1
            if min(i-2,3)+min(j-2,3)<=d:
                live += 1
                eligible[d] += 1
                escape[d] += int(max(i,j)>4)
        result = joint_cap([eligible[d] for d in range(11)],
                           [escape[d] for d in range(11)],joint)
        check(result[0]==live,'cut removed a survivor')
        mixed += 1
    print('passed literal trees, pricing, paired scores and cuts',cases,prices,mixed,flush=True)


if __name__ == '__main__':
    tiny()
