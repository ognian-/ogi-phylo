"""Small independent controls for charged growth, signed weights and nested flows."""
from collections import Counter
from itertools import combinations, product
from random import Random
from types import SimpleNamespace

from a19_repack import check
from a19_repack_rows import parse_terms
from a27_literal import excess
from a27_soft import Layers
from a33_condition import conditioned
from a33_flow import bound
from a33_grow import Growth, WIDTH
from a33_refine import Node
from a33_signed import signed
from a33_terminal import shrink
from b21_distance_literal import trees, clades


def growth():
    rng = Random(3301)
    named = trees(range(5))
    ids = tuple(range(1,13))
    count = Counter()
    for iteration in range(160):
        cols = {i:tuple(rng.randrange(2+i%2) for _ in range(6)) for i in ids}
        values = lambda g:list(zip(*(cols[i] for i in g),strict=True))
        pat = {i:tuple(sum(1<<j for j,y in enumerate(cols[i]) if y==x) for x in set(cols[i]))
               for i in ids}
        f = {i:len(set(v))-1 for i,v in cols.items()}
        proof = SimpleNamespace(n=5,floor=f,values=values)
        bank = SimpleNamespace(proof=proof,copies=ids,patterns=pat)
        seeds = [(g,len(set(values(g)))-1-sum(f[i] for i in g)) for g in combinations(ids,3)]
        rows = Growth(bank,seeds)
        # Compare all packed marginal counts with literal splitting, including
        # empty projections, repeated columns and the charged reference.
        for _ in range(12):
            g = rng.sample(ids,rng.randrange(1,5))
            cells = (63,)
            for j in g:
                cells = rows.split(cells,j)
            packed = sum(rows.fees(c) for c in cells)
            for k,i in enumerate(ids):
                delta = len(set(values((*g,i))))-len(cells)
                check((packed>>(WIDTH*k))%4096==delta,'wrong lane')
                count['deltas'] += 1
        # Five tips have too few observed cells to pay a positive split on
        # all three seed sites. A wider simulated panel below supplies hits.
        t = rng.choice(named)
        x = {i:excess(t,cols[i]) for i in ids}
        check(not rows.test(x,0,0)[1],'rejected tree')
    for _ in range(120):
        cols = {i:tuple(rng.randrange(2) for _ in range(13)) for i in ids}
        pat = {i:tuple(sum(1<<j for j,y in enumerate(cols[i]) if y==x) for x in set(cols[i]))
               for i in ids}
        f = {i:len(set(v))-1 for i,v in cols.items()}
        proof = SimpleNamespace(n=12,floor=f,values=values)
        bank = SimpleNamespace(proof=proof,copies=ids,patterns=pat)
        seeds = [(g,len(set(values(g)))-1-sum(f[i] for i in g)) for g in combinations(ids,3)]
        x = {i:rng.randrange(2) for i in ids}
        tests,rows = Growth(bank,seeds).test(x,0,0)
        for r in rows:
            g = tuple(parse_terms(r[4]))
            check(len(set(values(g)))-1-sum(f[i] for i in g)==r[7]>sum(x[i] for i in g),
                  'bad projection inequality')
            for i in g:
                subset = set(g)-{i}
                check(len(set(values(subset)))-1<=sum(f[j]+x[j] for j in subset),
                      'redundant witness')
        count['rows'] += len(rows)
        count['seeds'] += tests[2]
    check(count['rows']>0,'vacuous growth')
    print('packed marginal changes',dict(count))


def signed_cases():
    rng = Random(3302)
    tops = [frozenset(clades(t)[1]-{63}) for t in trees(range(6))]
    masks = sorted(frozenset.union(*tops))
    hit = 0
    for _ in range(128):
        target = rng.choice(tops)
        u = frozenset(rng.sample(sorted(target),rng.randrange(3)))
        v = frozenset(rng.sample(sorted(set(masks)-target),rng.randrange(6)))
        x = rng.choice(sorted(target-u))
        terms = [(1,None,u,v),(-1,None,u,v|{x})]
        need = u|frozenset(rng.sample(sorted(target),rng.randrange(3)))
        ban = v|frozenset(rng.sample(sorted(set(masks)-target),rng.randrange(4)))
        weights = {x:rng.randrange(1,15) for x in rng.sample(masks,rng.randrange(1,24))}
        exact = sum(1<<sum(weights.get(y,0) for y in t) for t in tops
                    if need<=t and not t&ban and x in t)
        a,_ = signed(6,terms,need,ban,weights)
        b,_ = signed(6,terms,need,ban,weights,True)
        check(a==b==exact>0,'wrong signed moment')
        hit += int(x in weights)
    check(hit>0,'no weighted cancellation')
    print('128 signed sums on 945 topologies, paid cancellation',hit)


def dual():
    rng = Random(3303)
    nonempty = 0
    for _ in range(128):
        bounds = [rng.choice([(0,1),(0,0),(1,1)]) for _ in range(6)]
        rows = [(tuple((j,rng.randrange(-3,4)) for j in range(6)),rng.randrange(-5,2))
                for _ in range(3)]
        p = SimpleNamespace(rows=rows,bits={x:x for x in (2,3,4,5)})
        coeff = {j:rng.randrange(1,10) for j in range(3)}
        h,w = conditioned(p,bounds,coeff)
        for x in product(*(range(a,b+1) for a,b in bounds)):
            if all(sum(x[i]*c for i,c in t)>=v for t,v in rows):
                check(sum(x[i]*c for i,c in w.items())>=h,'unsafe display test')
                nonempty += 1
    check(nonempty>0,'vacuous conditioning')
    print('conditioned dual, feasible points',nonempty)


def floors():
    rng = Random(3305)
    trees6 = [(t,frozenset(clades(t)[1]-{63})) for t in trees(range(6))]
    cols = {j:tuple(rng.randrange(2+j%3) for i in range(7)) for j in range(24)}
    floor = {j:len(set(c))-1 for j,c in cols.items()}
    bank = SimpleNamespace(proof=SimpleNamespace(floor=floor))
    layers = Layers(6,cols)
    answers = [(all_marks,tuple(excess(t,c) for c in cols.values())) for t,all_marks in trees6]
    tested = strict = 0
    for _ in range(48):
        marks,scores = rng.choice(answers)
        need = frozenset(rng.sample(sorted(marks),rng.randrange(2)))
        prior = layers.evaluate(need)
        for j in cols:
            lo = prior[j]-floor[j]
            paid = max(layers.evaluate(need|{m})[j]-floor[j] for m in marks-need)
            if paid>=scores[j]:
                continue
            kept,h = shrink(layers.sites,j,paid,need,marks-need,layers,bank)
            check(len(kept)>=2 and lo<=paid<h,'trivial display condition')
            strict += 1
            for other,x in answers:
                if need<=other:
                    check(x[j]>=lo+(h-lo)*(1-len(kept-other)),'invalid display floor')
                    tested += 1
    check(strict and tested,'vacuous display floor')
    print('display conditions',strict,'literal inequalities',tested)


def flows():
    rng = Random(3304)
    strict = 0
    def vertex():
        return Node((),frozenset(),frozenset(),rng.randrange(1,9),None,{})
    for _ in range(192):
        a,b = vertex(),vertex()
        c,d = vertex(),vertex()
        a.kids = (('r0',c),('r1',d))
        cols = {'L':rng.randrange(7),'R':rng.randrange(7)}
        cells = {((i,k),t):rng.randrange(4)
                 for i,k in ((1,'r'),(1,'r0'),(1,'r1'),(2,'r')) for t in cols}
        coarse,*_ = bound({1:a,2:b},cols,cells,0)
        fine,*_ = bound({1:a,2:b},cols,cells,1)
        best = 0
        for u,v,w,x,y,z in product(*(range(cells[(i,k),q]+1)
                                    for i,k in [(1,'r0'),(1,'r1'),(2,'r')] for q in cols)):
            if u+v>c.cap or w+x>d.cap or u+v+w+x>a.cap or y+z>b.cap:
                continue
            if u+w+y>cols['L'] or v+x+z>cols['R']:
                continue
            if u+w<=cells[(1,'r'),'L'] and v+x<=cells[(1,'r'),'R']:
                best = max(best,u+v+w+x+y+z)
        check(best==fine<=coarse,'incorrect nested cut')
        strict += fine<coarse
    check(strict,'vacuous nested capacities')
    print('192 nested tables, strict',strict)


if __name__=='__main__':
    growth()
    signed_cases()
    dual()
    floors()
    flows()
