"""Small independent checks on the slack-one row and packed extension scores."""
from collections import Counter
from random import Random
from itertools import combinations, product

from a35_center import merger
from a35_transfer import implies
from types import SimpleNamespace

from a19_repack import check
from a27_literal import excess
from a33_grow import Growth, WIDTH
from a33_literal import signed_cases, floors, flows
from a34_literal import complements, interventions, near_tight
from a34_projection import components, ranks
from a35_colour import inequality, cells
from b21_distance_literal import trees


def colours():
    rng = Random(3501)
    tally = Counter()
    for trial in range(161):
        if not trial:
            words = [tuple(map(int,s)) for s in '0000 0111 0101 0110 0010 1011 0011 1110'.split()]
        else:
            width = 2+rng.randrange(5)
            words = [tuple(rng.randrange(2+j%2) for j in range(width)) for _ in range(6)]
        cols = list(zip(*words,strict=True))
        sites = tuple(range(len(cols)))
        floors = [len(set(c))-1 for c in cols]
        obs = sorted(set(words))
        costs = [1,3,1,3] if not trial else [f+rng.randrange(2) for f in floors]
        vectors = [tuple(excess(t,c) for c in cols) for t in trees(range(len(words)-1))]
        failures = []
        for mask in range((1<<len(sites))-1):
            c = tuple(i for i in sites if mask>>i&1)
            r = components(obs,c)
            d = len({tuple(w[i] for i in c) for w in obs})
            if sum(costs[i] for i in c)<r-1:
                failures.append((mask,r))
            a = min(r-d,len(sites)-len(c)-1)
            tally['colours'] += 1
            tally['sharper'] += int(a<r-d)
            for x in vectors:
                paid = [u+v for u,v in zip(x,floors,strict=True)]
                slack = sum(paid)-len(obs)+1
                check(slack>=0 and sum(paid[i] for i in c)+a*slack>=r-1,'inadmissible component bill')
            tally['checks'] += len(vectors)
            if r-1+a*(len(obs)-1-sum(floors))<=sum(floors[i] for i in c):
                continue
            body,h = inequality(sites,c,len(obs),r,d,floors)
            for x in vectors:
                check(sum(x[i]*z for i,z in body)>=h,'excluded an actual topology')
            tally['rows'] += 1
            if not trial and c==(0,2):
                check((body,h)==(((0,2),(1,1),(2,2),(3,1)),5),'lost positive control')
                check(min(sum(x[i]*z for i,z in body) for x in vectors)==h,'lost equality witness')
                tally['positive'] += 1
        check(sorted(ranks(obs,costs))==failures,'wrong component count')
    check(tally['positive']==1 and tally['sharper']>0,'vacuous comparison')
    print('near-tight colour checks on 161 alignments',dict(tally))


def scores():
    rng = Random(3502)
    tests = 0
    for _ in range(150):
        n = 15
        ids = tuple(range(1,14))
        cols = {i:tuple(rng.randrange(2+i%3) for _ in range(n+1)) for i in ids}
        patterns = {i:tuple(sum(1<<j for j,y in enumerate(cols[i]) if y==x) for x in set(cols[i]))
                    for i in ids}
        g = Growth(SimpleNamespace(proof=SimpleNamespace(n=n),copies=ids,patterns=patterns),[])
        for size in (3,4,5):
            subset = rng.sample(ids,size)
            current = cells(g,subset)
            fees = [g.fees(u) for u,w in current]
            split = sum(((g.high-g.ones+z)>>10)&g.ones for z in fees)
            for i in ids:
                values = [len({x for j,x in enumerate(cols[i]) if u&(1<<j)}) for u,w in current]
                shift = WIDTH*g.index[i]
                check((split>>shift)&4095==sum(v>1 for v in values),'wrong packed split count')
                check((sum(fees)>>shift)&4095==sum(values)-len(values),'wrong change in cells')
                tests += 1
    print('packed extension scores',tests)


def centers():
    """A distinct pair of components may have no common one-word neighbour."""
    words = [tuple(map(int,s)) for s in '0000 1000 0010 1010 1110 0001 1001 0101'.split()]
    cost = (3,1,2,2)
    hits = []
    tests = 0
    for size in range(1,5):
        for sites in combinations(range(4),size):
            obs = sorted({tuple(v[i] for i in sites) for v in words})
            slack = sum(cost[i] for i in sites)-len(obs)+1
            check(slack>=0,'earlier count suffices')
            for k in range(size):
                for fixed in combinations(range(size),k):
                    distinct = len({tuple(v[i] for i in fixed) for v in obs})
                    amount = sum(cost[sites[i]] for i in fixed)
                    rank = components(obs,fixed)
                    saved = merger(obs,fixed,rank)
                    real = max(rank-components([*obs,x],fixed) for x in product(range(2),repeat=size))
                    check(real==saved,'false saving')
                    first = min(rank-distinct,size-k-1)
                    tests += 1
                    check(amount+first*slack>=rank-1,'A35 condition suffices')
                    twice = min(2*first,max(2*saved,rank-distinct))
                    if 2*amount+twice*slack<2*(rank-1):
                        hits.append((sites,fixed,rank,distinct,saved,twice))
    check(hits==[((0,1,2,3),(1,),3,2,0,1)],'lost one-word example')
    cols = list(zip(*words,strict=True))
    tops = trees(range(7))
    outcomes = {tuple(excess(t,c)+1 for c in cols) for t in tops}
    check(len(tops)==10395 and cost not in outcomes and
          min(2*v[1]+sum(v) for v in outcomes)==11,'wrong witness inequality')
    print('one-word tests',tests,'rooted trees',len(tops),'change vectors',len(outcomes))


def transfers():
    rng = Random(3503)
    count = 0
    for _ in range(120):
        a,b = [tuple(rng.randrange(4) for j in range(3)) for k in range(2)]
        if not any(a) or not any(b):
            continue
        h,k = rng.randint(1,8),rng.randint(1,8)
        left = tuple((i,c) for i,c in enumerate(a) if c),h
        right = tuple((i,c) for i,c in enumerate(b) if c),k
        # A violating coordinate can be truncated to max(h,k) without
        # losing the left payment or increasing the right payment.
        brute = not any(sum(c*y for c,y in zip(a,x))>=h and sum(c*y for c,y in zip(b,x))<k
                        for x in product(range(max(h,k)+1),repeat=3))
        check(implies(left,right,True)==brute and (brute or not implies(left,right,False)),
              'bad one-row implication')
        count += 1
    print('one-row implications checked by enumeration',count)


if __name__=='__main__':
    colours()
    scores()
    centers()
    transfers()
    near_tight()
    complements()
    interventions()
    floors()
    signed_cases()
    flows()
