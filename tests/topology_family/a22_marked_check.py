"""Small literal Sankoff controls and independent Hamming witness checks."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path
from random import Random
from a15_marked_oracle import sides, trees
from a21_marked import check, read
from a21_marked_control import score
from a22_marked import samples
from a22_marked_prices import low_pair


def tiny(engine):
    rng = Random(22)
    edges = {3:2,5:4,24:1,40:1,15:3,39:2,31:2,56:1}
    parts = {63:tuple(1<<j for j in range(6))}
    pairs = []
    queries = {}
    for j in range(10):
        left = tuple(rng.randint(1,3) for _ in range(7))
        right = tuple((1 if x!=1 else 2) if i==j%7 else x for i,x in enumerate(left))
        union = tuple(x|y for x,y in zip(left,right))
        pairs.append((left,right,union))
        for x in (left,right,union):
            queries[len(queries)] = x
    for bans in (set(),{6,48,23}):
        named = [(t,sum(v for s,v in edges.items() if s in sides(t)[1]))
                 for t in trees(63) if not bans.intersection(sides(t)[1])]
        expected = [Counter((score(t,x),w) for t,w in named) for x in queries.values()]
        for terminal in (0,3,6):
            for ids,values in samples(parts,edges,bans,queries,terminal,4,engine):
                check(all(expected[j]==values for j in ids),'literal mismatch')
        for j,(left,right,union) in enumerate(pairs):
            def bins(dist):
                return [sum(v for (s,w),v in dist.items() if max(s-2,0)==k) for k in range(3)]
            predicted = low_pair(len(named),*(bins(dist) for dist in expected[j*3:j*3+3]))
            actual = Counter((max(0,score(t,left)-2),max(0,score(t,right)-2)) for t,w in named)
            check(predicted==actual,'joint low score mismatch')
    try:
        low_pair(1,[0]*3,[0]*3,[1,0,0])
    except AssertionError:
        pass
    else:
        raise AssertionError('accepted impossible union')


def audit(root,output):
    columns = {(r['box'],r['class']):r for r in read(root/'packing','columns.tsv')}
    used = defaultdict(set)
    checked = 0
    for g in read(output,'d6-groups.tsv'):
        key = (g['box'],g['class'])
        row = columns[key]
        labels = int(row['labels'])
        sites = g['sites'].split(',')
        group = (*key,g['menu'])
        check(not used[group].intersection(sites) and len(set(sites))==len(sites),'overlapping sites')
        used[group].update(sites)
        masks = {s:int(m) for s,m in (p.split('/') for p in row['sites'].split(','))}
        words = {sum(((masks[s]>>i)&1)<<j for j,s in enumerate(sites)) for i in range(labels)}
        check(len(words)==int(g['distinct']) and len(words)-1-2*len(sites)==int(g['rank']),
              'changed partition rank')
        # Form components by repeatedly joining adjacent labels. Chosen
        # component representatives must have no pair within distance two
        # across their full components.
        owner = {x:x for x in words}
        for u,v in combinations(words,2):
            if (u^v).bit_count()==1:
                a,b = owner[u],owner[v]
                owner = {t:a if c==b else c for t,c in owner.items()}
        selected = [] if g['isolated']=='-' else list(map(int,g['isolated'].split(',')))
        labels = {owner[v] for v in selected}
        check(len(labels)==len(selected) and (not labels or len(set(owner.values()))>1),
              'nonseparated components')
        for u,v in combinations(words,2):
            if owner[u]!=owner[v] and owner[u] in labels and owner[v] in labels:
                check((u^v).bit_count()>=3,'shared neighbor')
        check(int(g['gain'])==len(labels)+int(g['rank']),'wrong Steiner charge')
        checked += 1
    print('verified groups',checked)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--engine',type=Path)
    a = p.parse_args()
    tiny(a.engine)
    audit(a.source,a.output)
