"""Small charged observations, display conditions and intervention controls."""
from collections import Counter
from itertools import combinations, product
from random import Random
from types import SimpleNamespace

from a19_repack import check
from a27_literal import excess
from a33_literal import signed_cases, floors, flows
from a33_flow import bound
from a33_refine import Node
from a34_display import row, translate, actual
from a34_gates import candidate
from a34_projection import certificate, components, ranks
from b21_distance_literal import trees


def colours():
    rng = Random(3401)
    tops = trees(range(5))
    tally = Counter()
    seen = set()
    for trial in range(120):
        if not trial:
            words = [(0,0,0),(0,0,1),(0,1,0),(0,1,1),(1,0,0),(1,1,1)]
        else:
            width = 2+rng.randrange(5)
            words = [tuple(rng.randrange(2+j%2) for j in range(width)) for _ in range(6)]
        cols = list(zip(*words,strict=True))
        sites = tuple(range(len(cols)))
        floors = [len(set(c))-1 for c in cols]
        obs = sorted(set(words))
        if not trial:
            # The observed graph is connected, but forbidding changes of the
            # first colour leaves two isolated words and the binary square.
            costs = [1,2,2]
            check(components(obs,[])==1 and components(obs,[0])==3,'wrong counterexample')
        else:
            costs = [f+rng.randrange(2) for f in floors]
        vectors = {tuple(excess(t,c) for c in cols) for t in tops}
        if not trial:
            check(min(sum(v) for v in vectors)==2 and (0,1,1) not in vectors,
                  'no sharp change allocation')
        failures = []
        for mask in range(1<<len(sites)):
            removed = tuple(i for i in sites if mask>>i&1)
            parts = components(obs,removed)
            distinct = len({tuple(w[i] for i in removed) for w in obs})
            cost = sum(costs[i] for i in removed)
            if not trial:
                check(cost>=distinct-1,'some ordinary count suffices')
            if cost<parts-1 and len(removed)<len(sites):
                failures.append((mask,parts))
            tally['subsets'] += 1
            if parts==distinct:
                continue
            rhs = parts-1-sum(floors[i] for i in removed)
            rhs += (parts-distinct)*(len(obs)-1-sum(floors))
            if rhs<=0:
                continue
            body,h = certificate(sites,removed,len(obs),parts,distinct,floors)
            tally['cuts'] += 1
            tally['proper'] += int(bool(removed))
            if not trial and removed==(0,):
                check((body,h)==(((0,2),(1,1),(2,1)),3),'lost conditional test')
                seen.add(0)
            for x in vectors:
                check(sum(x[i]*c for i,c in body)>=h,'excluded an actual topology')
            tally['trees'] += len(tops)
        check(sorted(ranks(obs,costs))==failures,'wrong component count')
    check(0 in seen and tally['proper']>0,'vacuous colour test')
    print('component checks on 120 five-tip alignments',dict(tally))


def near_tight():
    """Uncredited follow-up. One extra word may merge only two components here."""
    words = [tuple(map(int,s)) for s in '0000 0111 0101 0110 0010 1011 0011 1110'.split()]
    cost = (1,3,1,3)
    hits = []
    tests = 0
    for size in range(1,5):
        for sites in combinations(range(4),size):
            obs = {tuple(v[i] for i in sites) for v in words}
            slack = sum(cost[i] for i in sites)-len(obs)+1
            check(slack>=0,'earlier count suffices')
            for k in range(size):
                for fixed in combinations(range(size),k):
                    distinct = len({tuple(v[i] for i in fixed) for v in obs})
                    amount = sum(cost[sites[i]] for i in fixed)
                    rank = components(obs,fixed)
                    tests += 1
                    check(amount+(rank-distinct)*slack>=rank-1,'earlier colour test suffices')
                    if amount+(size-k-1)*slack<rank-1:
                        hits.append((sites,fixed,rank,distinct))
    check(hits==[((0,1,2,3),(0,2),5,3)],'lost near-tight example')
    cols = list(zip(*words,strict=True))
    tops = trees(range(7))
    outcomes = {tuple(excess(t,c)+1 for c in cols) for t in tops}
    check(len(tops)==10395 and cost not in outcomes and
          min(v[0]+v[2]+sum(v) for v in outcomes)==11,'wrong witness inequality')
    print('near-tight tests',tests,'rooted trees',len(tops),'change vectors',len(outcomes))


def complements():
    marks = {3,12,48}
    chosen = row(9,1,4,marks)
    count = 0
    for status in product(range(3),repeat=3):
        need = {x for x,v in zip(sorted(marks),status,strict=True) if v==2}
        bits = {x:j+1 for j,(x,v) in enumerate(zip(sorted(marks),status,strict=True)) if v==1}
        body,h = translate(SimpleNamespace(bits=bits),{9:0},need,chosen)
        for mask in range(8):
            pos = {x for j,x in enumerate(sorted(marks)) if mask>>j&1}|need
            for y in range(6):
                x = {0:y,**{j:int(m in pos) for m,j in bits.items()}}
                before = actual(chosen,{9:y},pos)-chosen[1]
                after = sum(x[i]*c for i,c in body)-h
                check(after>=before and (after==before or pos-need-bits.keys()),
                      'wrong display relaxation')
                count += 1
    print('display complement translations',count)


def interventions():
    def node(z):
        return Node((),frozenset(),frozenset(),z,None,{})
    a = ('a',)
    top,x,y = node(10),node(7),node(3)
    top.kids = (('r0',x),('r1',y))
    cols = {'L':10,'R':10}
    paths = {(a,'r'):top,(a,'r0'):x,(a,'r1'):y}
    matrix = {(k,b):10 for k in paths for b in cols}
    matrix[(a,'r0'),'R'] = 0
    caps = lambda v:bound({a:top},cols,v,1)[0]
    calls,offer = candidate(caps,paths,matrix,cols,10,set())
    check(calls==3 and offer==(a,'r0',['L'],3),'missed best intervention')
    matrix[(a,'r0'),'L'] = 0
    calls,offer = candidate(caps,paths,matrix,cols,3,{(a,'r0')})
    check(calls==2 and offer==(a,'r',['L','R'],0),'lost two-gate block')
    print('single-cell and two-cell cut reductions checked')


if __name__=='__main__':
    colours()
    near_tight()
    complements()
    interventions()
    floors()
    signed_cases()
    flows()
