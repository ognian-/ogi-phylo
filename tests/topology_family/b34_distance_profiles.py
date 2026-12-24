"""Replay each local mixed class with four-letter Sankoff vectors.

One occurrence of every nonconstant column is preserved, including
duplicates. A common letter on all ports contributes zero on every tree.
"""
from collections import Counter,defaultdict
from functools import cache
from itertools import combinations, permutations
from pathlib import Path
from sys import argv

from b20_distance_report import check, records
from b21_distance_literal import trees
from b28_distance_report import numbers


@cache
def pool(n):
    check(2<=n<=6, 'invalid port arity')
    return trees(range(1,n))


@cache
def costs(n,column):
    """Charge the edge to a parent fixed to one of the four letters."""
    x = tuple((column>>(4*i))&15 for i in range(n))
    check(all(x) and not column>>(4*n),'invalid port mask')
    @cache
    def conditional(t):
        if isinstance(t,int):
            return tuple(int(not x[t]&bit) for bit in (1,2,4,8))
        right,left = map(conditional,t)
        c = [l+r for l,r in zip(left,right)]
        return tuple(min(v,1+min(c)) for v in c)
    ext = conditional(0)
    answers = tuple(min(l+r for l,r in zip(ext,conditional(t))) for t in pool(n))
    check(min(answers)>0,'variable column has common letter')
    single = all(v.bit_count()==1 for v in x)
    split = None
    if single and len(set(x))==2:
        code = sum(1<<j for j,v in enumerate(x) if v==x[0])
        if 2<=code.bit_count()<=n-2:
            split = code
    # A trivial split is present in every possible tree.
    trivial = any(all(m&bit for j,m in enumerate(x) if j!=h)
                  for bit in (1,2,4,8) for h in range(n))
    return answers,single,split,trivial


def evaluate(n,columns):
    idx = len(pool(n))
    totals,partial,strict = [[0]*idx for _ in range(3)]
    weights = Counter()
    ambiguous = relevant = 0
    for v in columns:
        q,single,split,trivial = costs(n,v)
        ambiguous += int(not single)
        low = min(q)
        relevant += int(low==1 and not trivial)
        for k,r in enumerate(q):
            totals[k] += r
            partial[k] += low + int(low==1 and r>1)
            strict[k] += low + int(split is not None and r>1)
        if split is not None:
            weights[split] += 1
    extra = sum(min(costs(n,v)[0])-1 for v in columns)
    links = defaultdict(set)
    edges = greedy = 0
    counts = weights.copy()
    for x,y in combinations(counts,2):
        groups = {(x>>i&1,y>>i&1) for i in range(n)}
        if len(groups)==4:
            edges += 1
            links[x].add(y); links[y].add(x)
            q = min(counts[x],counts[y])
            greedy += q
            counts[x] -= q
            counts[y] -= q
    def calls(active):
        if not active:
            return 1
        v=max(active,key=lambda a:sum(b in links[a] for b in active))
        if not links[v].intersection(active):
            return 1
        rest = [u for u in active if u!=v]
        return 1+calls(rest)+calls([u for u in rest if u not in links[v]])
    best = min(totals)
    return dict(extra=extra,subsets=15*ambiguous,splits=len(weights),calls=calls(list(weights)),relevant=relevant,
                probes=len(weights)*(len(weights)-1)//2,conflicts=edges,greedy=greedy,
                packed=min(strict)-len(columns)-extra,ambiguous=ambiguous,
                partial=min(partial),best=best,resolutions=idx,winners=totals.count(best),
                spectrum=Counter(totals))


def classes(path):
    previous = None
    rows = []
    for line in records(path/'conflicts.tsv'):
        r = numbers(line,'patterns')
        sites = () if line['patterns']=='-' else tuple(int(v,16) for v in line['patterns'].split(','))
        n = r['outer']+r['inner']
        check(0<=r['d']<=2 and 0<=r['h']<=2-r['d'] and
              1<=r['outer']<=2+r['d'] and 1<=r['inner']<=2+r['h']
              and sites==tuple(sorted(sites)) and r['base']+len(sites)<629
              and r['prices']>=r['cases']>0, 'incorrect survivor')
        label = r['outer'],r['inner'],r['base'],sites
        if label!=previous:
            check(r['profile']==len(rows) and (previous is None or label>previous),
                  'ambiguous sparse profile')
            previous = label
            q = evaluate(n,sites)
            rows.append(dict(profile=r['profile'],ports=n,base=r['base'],sites=len(sites),
                             masks=n*len(sites),patterns=sites,outer=r['outer'],**q,cases=0,prices=0))
        item = rows[-1]
        check(r['profile']==item['profile'] and all(r[k]==item[k] for k in
              ('extra','subsets','splits','probes','conflicts','greedy','packed','calls'))
              and r['calls']>0 and item['best']+r['base']==r['best']>=629
              and len(sites)+r['extra']+r['greedy']<=len(sites)+r['extra']+r['packed']
              <=item['partial']<=item['best'], 'inconsistent conflict price')
        item['cases'] += r['cases']
        item['prices'] += r['prices']
    return rows


@cache
def sizes(n):
    from math import comb
    # Number of distinct rooted subtrees on subsets of n-1 terminals.
    return sum(comb(n-1,k)*len(pool(k+1)) for k in range(1,n))


def receipts(step,branch,state,path,proof):
    data = classes(path)
    totals = Counter()
    witnesses = []
    sizes_by_arity = defaultdict(Counter)
    cache_masks = defaultdict(set)
    charges = Counter()
    for u,line in zip(data,records(path/'ports.tsv'),strict=True):
        p = numbers(line)
        n = u['ports']
        strict = u['base']+u['sites']+u['extra']+u['packed']
        joint = u['base']+u['partial'] if strict<629 else 0
        exact = u['base']+u['best'] if 0<joint<629 else 0
        check((u['profile'],n,strict,joint,exact)==tuple(p[k] for k in ('profile','ports','strict','joint','exact')),
              'incorrect native classification')
        if joint:
            table=cache_masks[n]
            new = len(set(u['patterns'])-table)
            check(p['built']==(0 if table else sizes(n))
                  and p['masks']==new*((1<<n)-1) and p['tested']==new*((1<<(n-1))-1)
                  and p['cached']==u['sites']-new and p['relevant']==u['relevant']
                  and 0<p['trees']<=u['resolutions'] and (joint<=u['base']+u['sites']+u['extra'] or p['trees']==u['resolutions'])
                  and 0<=p['tests']<=u['relevant']*p['trees']
                  and p['charged']==((sizes(n)-n+1+u['resolutions'])*u['sites'] if exact else 0),
                  'invalid native partial charges')
            table.update(u['patterns'])
        else:
            check(not sum(p[k] for k in ('built','masks','tested','cached','relevant','trees','tests','charged')),
                  'unexpected partial work')
        floor=u['base']+u['sites']+u['extra']
        stage=('site' if floor>=629 else 'greedy' if floor+u['greedy']>=629 else
               'cover' if strict>=629 else 'partial' if joint>=629 else 'full')
        for q in (totals,sizes_by_arity[n]):
            q['classes'] += 1
            q['cases'] += u['cases']
            q['prices'] += u['prices']
            q[stage+'_classes'] += 1
            q[stage+'_cases'] += u['cases']
            q[stage+'_prices'] += u['prices']
        charges['read_masks'] += 312*n*u['cases']
        charges['variable_masks'] += u['masks']*u['cases']
        charges['columns'] += u['sites']
        for k in ('subsets','probes','calls'):
            charges[k] += u[k]
        for k in ('built','masks','tested','cached','trees','tests','charged'):
            charges[k] += p[k]
        if joint or stage=='cover':
            raw = ','.join(f'{v:x}'[::-1] for v in u['patterns'])
            spectrum = ','.join(f'{k+u["base"]}={v}' for k,v in sorted(u['spectrum'].items()))
            witnesses.append(dict(step=step,branch=branch,state=state,profile=u['profile'],stage=stage,
                ports=n,outer=u['outer'],base=u['base'],columns=raw,ambiguous=u['ambiguous'],cases=u['cases'],
                prices=u['prices'],site=floor,greedy=floor+u['greedy'],cover=strict,joint=joint,
                best=u['base']+u['best'],resolutions=u['resolutions'],winners=u['winners'],spectrum=spectrum))

    check(totals['cases']==proof['remaining'] and totals['prices']==proof['resolved'],'missing mixed costs')
    def aggregate(q):
        return {k:q[k] for s in ('','site_','greedy_','cover_','partial_','full_')
                for k in (s+'classes',s+'cases',s+'prices')}
    def work(q):
        return {k:q[k] for k in ('read_masks','variable_masks','columns','subsets','probes','calls',
                                'built','masks','tested','cached','trees','tests','charged')}
    receipt = dict(step=step,branch=branch,state=state,trials=proof['open_trials'],**aggregate(totals))
    return receipt,work(charges),{n:aggregate(q) for n,q in sizes_by_arity.items()},witnesses


def example(witnesses):
    """Report the score allocations of the ambiguous six-port example."""
    words='441111,228222,441144,82a228,282888,288888'
    sample,=[v for v in witnesses if v['step']==2 and v['columns']==words and v['base']==621
             and v['outer']==4 and v['ports']==6]
    values=[costs(6,int(column[::-1],16))[0] for column in words.split(',')]
    allocations=Counter(q for q in zip(*values) if sum(q)+sample['base']==sample['best'])
    check(sum(allocations.values())==sample['winners']==9 and len(allocations)==3
          and sample['greedy']==sample['cover']==628 and sample['joint']==sample['best']==629,
          'wrong ambiguous port example')
    return [dict(step=sample['step'],state=sample['state'],profile=sample['profile'],columns=words,
                 scores=','.join(map(str,k)),base=sample['base'],best=sample['best'],resolutions=q)
            for k,q in sorted(allocations.items())]


@cache
def permutations_of_masks(n):
    maps=[]
    for order in permutations(range(n)):
        mapping=[0]
        for i in order:
            mapping.extend([m|(1<<i) for m in mapping])
        maps.append(mapping)
    return maps


@cache
def canonical(n,columns):
    # One permutation of the ports applies to every column. Within each
    # column the four names are immaterial, but membership in the same
    # allowed set must be preserved. Keep all duplicate columns.
    return min(tuple(sorted(tuple(sorted(m[x] for x in c)) for c in columns))
               for m in permutations_of_masks(n))


def ambiguity_pairs(r):
    """Pair columns whose allowed one-change splits always cross."""
    n=r['ports']
    full=(1<<n)-1
    supports={}
    scores={}
    counts=Counter()
    for i,word in enumerate(r['columns'].split(','),1):
        labels=[int(v,16) for v in word]
        common=[15]*(full+1)
        for mask in range(1,full+1):
            common[mask]=common[mask&(mask-1)]&labels[(mask&-mask).bit_length()-1]
        counts['subsets']+=full
        # Retain exactly one orientation of each split.
        options=[x for x in range(1,1<<(n-1)) if common[x] and common[x^full]]
        counts['splits']+=full>>1
        q,_,_,trivial=costs(n,int(word[::-1],16))
        check(bool(options)==(min(q)==1),'wrong one-change support')
        if options and not trivial:
            supports[i]=options
            scores[i]=q

    def crosses(i,j):
        for x in supports[i]:
            for y in supports[j]:
                counts['split_pairs']+=1
                if not x&y or not x&~y or not y&~x:
                    return False
        return True

    neighbors=defaultdict(set)
    for i,j in combinations(supports,2):
        counts['column_pairs']+=1
        edge=crosses(i,j)
        check(edge==all(a+b>2 for a,b in zip(scores[i],scores[j],strict=True)),
              'wrong pairwise compatibility')
        if edge:
            counts['conflicts']+=1
            neighbors[i].add(j)
            neighbors[j].add(i)
    pairs=[]
    while neighbors:
        def rank(i):
            return len(neighbors[i]),i
        x=min(neighbors,key=rank)
        y=min(neighbors[x],key=rank)
        pairs.append(f'{min(x,y)}-{max(x,y)}')
        for v in (x,y):
            neighbors.pop(v,None)
            for a in list(neighbors):
                neighbors[a].discard(v)
                if not neighbors[a]:
                    neighbors.pop(a)
    bound=r['site']+len(pairs)
    check(bound<=r['joint'],'inconsistent ambiguous conflicts')
    return dict(step=r['step'],profile=r['profile'],type_id=r['type_id'],cases=r['cases'],
                prices=r['prices'],**{k:counts[k] for k in ('subsets','splits','column_pairs',
                'split_pairs','conflicts')},pairs=','.join(pairs) or '-',site=r['site'],
                bound=bound,joint=r['joint'],best=r['best'])


def port_types(witnesses):
    groups={}
    for r in witnesses:
        r['type_id']='-'
        if not r['joint']:
            continue
        n=r['ports']
        base=r['base']
        columns=[]
        for word in r['columns'].split(','):
            masks=tuple(int(x,16) for x in word)
            c=tuple(sorted(sum(1<<j for j,x in enumerate(masks) if x&v) for v in (1,2,4,8)))
            if max(x.bit_count() for x in c)==n-1:
                # The pendant edge of the exceptional port suffices.
                base+=1
            else:
                columns.append(c)
        representative=canonical(n,tuple(sorted(columns)))
        key=(n,base,representative)
        evidence={k:r[k] for k in ('cover','joint','best','winners','spectrum')}
        if key not in groups:
            groups[key]=dict(type_id=len(groups),step=r['step'],profile=r['profile'],ports=n,
                base=base,columns=len(columns),profiles=0,cases=0,prices=0,**evidence)
        row=groups[key]
        check(all(row[k]==v for k,v in evidence.items()),'inconsistent relabeled profile')
        row['profiles']+=1
        row['cases']+=r['cases']
        row['prices']+=r['prices']
        r['type_id']=row['type_id']
    return list(groups.values())


if __name__=='__main__':
    from b20_distance_report import one
    for x in argv[1:]:
        p=Path(x)
        t=one(p/('literal.tsv' if (p/'literal.tsv').exists() else 'optional.tsv'))
        r,c,m,w=receipts(0,p.parent.name,p.name,p,t)
        print(r,c)
        if w:
            print(len(w),w[0])
