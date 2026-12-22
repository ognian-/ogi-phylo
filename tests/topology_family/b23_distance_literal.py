"""Exact controls using all labelled trees and the rooted NNI graph."""
import argparse
import subprocess
from collections import Counter, deque
from pathlib import Path

from b20_distance_literal import encode, score
from b20_distance_report import check, records, one, emit
from b21_distance_literal import clades, trees, expansion


def literal(n, starts, masks):
    pool = trees(range(n))
    roots = [clades(t)[1] for t in starts]
    split = [clades(t)[1] for t in pool]
    check(len(pool) == {4:15, 5:105, 6:945}[n], 'topology enumeration')
    indices = [split.index(r) for r in roots]
    graph = [[j for j, b in enumerate(split) if len(a-b) == 1] for a in split]
    check(all(len(x)==2*(n-2) for x in graph), 'wrong degree')
    queue = deque(indices)
    dist = {i:0 for i in indices}
    while queue:
        v = queue.popleft()
        for w in graph[v]:
            if w not in dist:
                dist[w] = 1+dist[v]
                queue.append(w)
    check(len(dist)==len(pool), 'disconnected NNI graph')
    excess = [score(t,masks)-score(starts[0],masks) for t in pool]
    check(all(not excess[i] for i in indices), 'unequal starts')
    rf = [min(len(c-s) for s in roots) for c in split]
    stock = set.union(*roots)
    check(all(d <= dist[i] for i,d in enumerate(rf)), 'clade lower bound')
    prices = min(629+r for i,r in enumerate(excess) if rf[i]<=3)
    minimum = min(629+r for i,r in enumerate(excess) if dist[i]<=3)
    check(prices<=minimum, 'failed RF relaxation')
    # Both starts in the two-tree control are related by a symmetry of
    # the weighted characters and have identical stage counts.
    totals = []
    for origin in indices:
        frontier = [origin]
        table = []
        for k in range(1,4):
            add = []
            row = Counter()
            for v in frontier:
                for w in graph[v]:
                    row['oriented'] += 1
                    if dist[w]==0:
                        row['accepted'] += 1
                    elif dist[w]<k:
                        row['repaired'] += 1
                    else:
                        check(dist[w]==k, 'wrong distance')
                        add.append(w)
                        row['geodesic'] += 1
                        row['absent_proof'] += len(split[w]-stock)==k
                        row['strict'] += excess[w]<0
                        row['neutral'] += excess[w]==0
                        row['paid'] += excess[w]==1
                        row['higher'] += excess[w]>1
            row['best'] = min((629+excess[v] for v in add), default=2**32-1)
            table.append(row)
            frontier = add
        totals.append(table)
    check(all(tab==totals[0] for tab in totals), 'asymmetric control')
    return len(pool), prices, minimum, totals[0]


def run(args, name, starts, masks):
    tree = starts[0]
    n = clades(tree)[0].bit_count()
    pool_size, minimum, near, stages = literal(n, starts, masks)
    path = args.out/name
    path.mkdir()
    encode(path, tree, masks)
    grammar = path/'grammar.tsv'
    if len(starts)>1:
        expansion(args.expand, path, path)
        grammar = path/'two.tsv'
    shared = [path/'obs.txt', grammar, str(len(starts))]
    with (path/'rf.tsv').open('wb') as stream:
        subprocess.run([args.rf, *shared, '0', '629'],check=True,stdout=stream)
    with (path/'walks.tsv').open('wb') as stream:
        subprocess.run([args.paths, *shared, '1', str(n), path/'paths.tsv'],check=True,stdout=stream)
    row = one(path/'rf.tsv')
    check(row['best']==minimum and row['trees']==len(starts), f'{name} RF mismatch')
    found = records(path/'walks.tsv')
    check(len(found)==3, 'missing distance stage')
    for expected, observed in zip(stages, found):
        for k in observed:
            if k not in ('stage','search','dead'):
                check(int(observed[k])==expected[k], f'{name} {k} {observed[k]} versus {expected[k]}')
    return dict(case=name, tips=n, starts=len(starts), trees=pool_size, one=stages[0]['strict'],
                two=stages[1]['strict'], three=stages[2]['strict'], NNI=near, RF=minimum)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('rf','paths','expand','out'):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    a = (0, (1, (2, (3, 4))))
    b = ((0, 2), ((1, 4), 3))
    c = ((0, 4), ((1, 3), 2))
    t = (((0, 1), 2), 3)
    u = (((0, 2), 1), 3)
    tests = dict(chain=([a],(27,24,14,21)), fork=([b],(19,5,15,20,28,5,3)),
                 separated=([c],(14,18,19)), rf_only=([a],(30,27,23,23,17,15,24,18)),
                 rf_fork=([b],(5,20,5,9,9)), rf_balanced=([c],(10,3,17,7)),
                 mixed=([t,u],(3,5)), single=([t],(5,)), stable=([t],(3,7)),
                 six=([(((0,1),2),((3,4),5))],(3,21,33,42,59,61)))
    results = [run(args,name,starts,masks) for name,(starts,masks) in tests.items()]
    check(all(r['one']==r['two']==0 and r['three']>0 for r in results[:3]), 'missing strict third')
    check(all(r['RF'] < r['NNI']==629 for r in results[3:6]), 'missing RF-only case')
    emit(args.out/'literal.tsv',results)


if __name__ == '__main__':
    main()
