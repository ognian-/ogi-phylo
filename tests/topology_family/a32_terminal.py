"""Exploratory read of the unresolved A32 terminal. No branch credit."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path

from a19_repack import check, pin, records
from a19_repack_rows import parse_terms, terms
from a28_reprice import key
from a31_frontier import model
from a31_grid import pairs, triples

ROW = (471, 489, 570, 585, 600, 653)


def receipt(s, root):
    path = root/'carry/points.tsv'
    pin(path, '2a9ebd23c40736785c8b98c0db8f76b98de3412fc6e0fae29e667a4110fdbfb5')
    s.setup(374)
    r = [r for r in records(path) if r['rank']=='374'][-1]
    check(key(r)==s.k and r['wave']=='6' and r['branch']=='0LLLRLRRRLRRRLRLRLLLL',
          'wrong terminal')
    vector = parse_terms(r['vector'])
    return {i:vector.get(j,0) for j,i in enumerate(s.b.copies)}


def verify(bank, point):
    """Use original column values and the charged reference, independently of bit masks."""
    p = bank.proof
    for size in range(1,len(ROW)+1):
        for sites in combinations(ROW,size):
            distinct = len(set(p.values(sites)))
            floor = sum(p.floor[i] for i in sites)
            paid = sum(point[i] for i in sites)
            if sites==ROW:
                check((distinct,floor,paid)==(17,9,6),'wrong obstruction')
            else:
                check(distinct<=1+floor+paid,'smaller obstruction')
    print('rank 374, carry wave 6, 62 proper nonempty subsets pass')
    print('17 charged cells, 9 base changes, 6 paid excesses')
    print(terms({i:1 for i in ROW}),'rhs',7)


def discover(bank, point):
    """Grow every eligible triple by two zero-excess sites, then one positive site."""
    masks = bank.patterns
    cost = {i:bank.proof.floor[i]+v for i,v in point.items()}
    active = [i for i,v in point.items() if v]
    zero = [i for i,v in point.items() if not v]
    hits = set()

    def extend(cells,i):
        return [v for u in cells for w in masks[i] if (v:=u&w)]

    def cells(sites):
        current = [-1]
        for i in sites:
            current = extend(current,i)
        return current

    seeds = [g for g,h in triples(bank,pairs(bank))
             if all(point[i] for i in g) and sum(point[i] for i in g)==h]
    for g,f in combinations(seeds,2):
        joined = set(g)|set(f)
        check(len(cells(joined))<=1+sum(cost[i] for i in joined),'pair union conflict')
    singles = double = trials = 0
    for g in seeds:
        c = cells(g)
        check(len(c)==1+sum(cost[i] for i in g),'not tight')
        tight = []
        for i in zero:
            nxt = extend(c,i)
            slack = len(c)+cost[i]-len(nxt)
            check(slack>=0,'one-site extension already sufficient')
            if not slack:
                tight.append((i,nxt))
        singles += len(tight)
        for (i,d),(j,_) in combinations(tight,2):
            c2 = extend(d,j)
            slack = len(d)+cost[j]-len(c2)
            check(slack>=0,'two-site extension already sufficient')
            if slack:
                continue
            double += 1
            for k in active:
                if k in g:
                    continue
                trials += 1
                if len(extend(c2,k))>len(c2)+cost[k]:
                    hits.add(tuple(sorted((*g,i,j,k))))
    check(hits=={ROW} and (len(seeds),singles,double,trials)==(68,3276,76906,9536344),
          'changed six-site search')
    print(len(seeds),'seeds,',singles,'tight additions,',double,'tight pairs,',trials,
          'final extensions,',len(hits),'distinct failures')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--search',action='store_true')
    a = cli.parse_args()
    state = model(a.data)
    excess = receipt(state,a.out)
    verify(state.b,excess)
    if a.search:
        discover(state.b,excess)
