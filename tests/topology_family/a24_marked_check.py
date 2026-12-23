"""Literal binary trees, transport and a second signed indicator basis."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a15_marked_oracle import trees,sides
from a21_marked import check,read
from a21_marked_control import score
from a23_marked_prices import labels
from a24_marked_axis import extreme
from a24_marked_engine import decode,raw
from a24_marked_union import distribution


def tiny(engine):
    n = 6
    tips = (1,1,2,2,1,2,1)
    red,blue = (sum(1<<j for j,t in enumerate(tips[:-1]) if t==i) for i in (1,2))
    hits = 0
    for bans in ((),(6,48,23)):
        awards = {3:1,5:4,24:2,40:1,15:3,39:2,31:2,56:1,7:5,12:8,28:8}
        terms = tuple(sorted({**awards,**{s:0 for s in bans}}.items()))
        expected = Counter()
        for tree in trees(63):
            present = set(sides(tree)[1])
            if present.intersection(bans):continue
            bits = total = 0
            for side,q in awards.items():
                if side in present:
                    bits |= q
                    total += q.bit_count()
            hits += int(total>bits.bit_count())
            expected[0,score(tree,tips),bits.bit_count()] += 1
        (actual,_), = raw(engine,(n,terms),((red,blue,tips[-1]),),4)
        check(actual==expected,'literal OR/score mismatch')
        for shift in (True,False):
            row,_ = distribution(n,terms,reverse=shift,shifted=shift)
            check(Counter({w:v for w,v in enumerate(row)})==
                  Counter({w:sum(z for (m,t,j),z in expected.items() if w==j) for w in range(5)}),
                  'literal OR mismatch')
    check(hits>0,'missing simultaneous grants')
    # Enumerate feasible couplings given W >= C - g.
    from itertools import permutations
    u = [0,1,1,2,3,3]
    v = [0,1,2,2,3,4]
    low = [1,0,1,1,0,0]
    for k in range(-1,4):
        values = [sum(a for a,c in zip(low,t) if c>=k+1) for t in permutations(v)
                  if all(w>=c-1 for w,c in zip(u,t))]
        got = [extreme((1,2,1,2),(1,1,1,0),(1,1,2,1,1),1,k,p) for p in (0,1)]
        check(got==[min(values),max(values)],'wrong transport endpoint')
    print('literal tests',len(trees(63)),'overlapping credits',hits,flush=True)


def audit(folder):
    checked = 0
    for r in read(folder,'programs.tsv'):
        n,j = int(r['n']),int(r['id'])
        if n>18 and j not in (0,4,7):continue
        row, = read(folder,f'hist-{j}.tsv')
        # Deficit indicators instead of success indicators. The opposite
        # ordering is used for small programs and both large junctions.
        actual,_ = distribution(n,decode(r['clades']),reverse=j!=0,shifted=True)
        check(actual==labels(row['histogram']),('shifted basis mismatch',j))
        checked += 1
    print('second basis',checked)


def incidence(root):
    # Reconstruct the mandatory lower and every qualifying cut without
    # using the proposer. Compare incidences up to grant-bit permutation.
    from collections import defaultdict
    from a15_marked import explanations
    from a24_marked_panel import load
    from a23_marked_prices import key
    folder = root/'exact'
    sites = {}
    for q in read(folder,'grants.tsv'):
        tag = key(q),int(q['site'])
        check(tag not in sites,'duplicate grant')
        sites[tag] = q
    rules = {int(r['id']):(int(r['n']),decode(r['clades'])) for r in read(folder,'programs.tsv')}
    owners = defaultdict(dict)
    for r in read(folder,'junctions.tsv'):
        owners[key(r)][int(r['mask'])] = int(r['id'])
    observed = 0
    for ref,ids in owners.items():
        parts,columns,bans = load(root/'panel',*ref)
        expected = defaultdict(lambda:defaultdict(set))
        for i,masks in columns.items():
            edges,_ = explanations(masks,parts,bans)
            for v,s in edges:
                if s>>len(parts[v]):s ^= (2<<len(parts[v]))-1
                expected[v][i].add(s)
            if (ref,i) not in sites:continue
            rule = sites[ref,i]
            cut = int(rule['cut'])
            active = set(labels(rule['variable']))
            tests = set(labels(rule['tests']))
            check(not edges and 0<cut<8 and len(active)>=2 and tests<=active and
                  len(active)+len(tests)-2==int(rule['gain']),'invalid baseline')
            for v in active:
                slots = parts[v]
                n = len(slots)
                red = blue = 0
                for j,s in enumerate((*slots,max(parts)+1)):
                    if s.bit_count()!=1 or (j==n and v!=max(parts)): continue
                    mask = masks[s.bit_length()-1]
                    if not (mask&cut):blue |= 1<<j
                    if not (mask&~cut):red |= 1<<j
                check(red and blue,'not variable')
                if v not in tests:continue
                check(min(red.bit_count(),blue.bit_count())>=2,'trivial edge')
                full = (2<<n)-1
                wild = full^red^blue
                sub = wild
                while True:
                    side = red|sub
                    if side>>n:side ^= full
                    clade = sum(s for j,s in enumerate(slots) if side>>j&1)
                    if clade not in bans:expected[v][i].add(side)
                    if not sub:break
                    sub = (sub-1)&wild
            observed += 1
        for v,slots in parts.items():
            n,row = rules[ids[v]]
            check(n==len(slots),'wrong arity')
            bits = defaultdict(set)
            for side,q in row:
                if not q:
                    check(sum(s for j,s in enumerate(slots) if side>>j&1) in bans,'unlicensed ban')
                for j in range(q.bit_length()):
                    if q>>j&1:bits[j].add(side)
            check(Counter(map(frozenset,bits.values()))==Counter(map(frozenset,expected[v].values())),
                  ('changed eligibility',ref,v))
    check(observed==len(sites),'unused grants')
    print('reconstructed branch charges',observed,flush=True)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('engine',type=Path)
    a = p.parse_args()
    tiny(a.engine)
    incidence(a.source)
    audit(a.source/'exact')
