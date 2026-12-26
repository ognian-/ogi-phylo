"""Independent named-tree and deletion tests for all four-site midpoints.

Permute sites, keeping word zero as the reference. Each other observed
word has one distinct name. A physical column is never permuted across
a test boundary without transforming its budget at the same time.
"""
from collections import Counter
from functools import cache
from itertools import permutations
from math import prod
from pathlib import Path
import sys
from optimal import check
from a38_vectors import direct,fits,string
from s38_floors import bits
from t29_live_open import save
from u30_run import rows


def parse(s):
    return tuple(map(int,s.split(',')))


def permute(order,x):
    return tuple(x[j]for j in order)


def image(order,word):
    return sum((word>>j&1)<<i for i,j in enumerate(order))


def representative(w,b):
    return min((sum(1<<image(p,i)for i in bits(w)),permute(p,b),p)for p in permutations(range(4)))


@cache
def counts(w):
    result=Counter(direct(w))
    check(result.total()==prod(range(1,2*(w.bit_count()-1)-2,2)),'incomplete named census')
    return result


@cache
def tests(w,b):
    prices=counts(w)
    minimum=min(map(sum,prices))
    winners=sum(num for v,num in prices.items()if sum(v)==minimum)
    check(not any(fits(q,b)for q in prices),'admitted allocation')
    drop_site=[]
    for i in range(4):
        drop_site.append(sum(n for q,n in prices.items()if all(q[j]<=b[j]for j in range(4)if j!=i)))
    check(min(drop_site)>0,'proper failure')
    drop_word={i:sum(n for v,n in counts(w^(1<<i)).items()if fits(v,b))for i in bits(w-1)}
    return minimum,winners,tuple(drop_site),drop_word


def run(out):
    original=rows(out/'s38-sites-midpoints.tsv')
    keys={(int(r['support']),parse(r['caps']))for r in original}
    check(len(keys)==len(original)==291,'different census')
    orbits=Counter()
    records=[]
    for r in original:
        w,b=int(r['support']),parse(r['caps'])
        root,cap,order=representative(w,b)
        check((root,cap)in keys,'orbit not closed')
        orbits[root,cap]+=1
        minimum,winners,sites,removed=tests(root,cap)
        prices=counts(root)
        a,c=[permute(order,parse(r[name]))for name in ('left','right')]
        check(prices[a]and prices[c]and all(x+y==2*t for x,y,t in zip(a,c,cap,strict=True)),
              'missing endpoint')
        original_sites=[sites[order.index(i)]for i in range(4)]
        words=list(bits(w-1))
        repairs=[removed[image(order,i)]for i in words]
        for i,n in zip(words,repairs,strict=True):
            check((n==0)==((w^(1<<i),b)in keys),'deletion and cube disagree')
        records.append(dict(support=w,caps=string(b),representative=root,budget=string(cap),order=string(order),
                            names=prices.total(),price=minimum,winners=winners,left=prices[a],right=prices[c],
                            site_deletions=string(original_sites),words=string(words),word_deletions=string(repairs),
                            minimal=int(all(repairs))))
    groups=[]
    for (w,cap),num in sorted(orbits.items()):
        minimum,winners,sites,removed=tests(w,cap)
        group={(sum(1<<image(p,i)for i in bits(w)),permute(p,cap))for p in permutations(range(4))}
        check(len(group)==num and group<=keys,'orbit size')
        groups.append(dict(representative=w,caps=string(cap),tips=w.bit_count()-1,cases=num,names=counts(w).total(),
                           price=minimum,winners=winners,retained=sum(not v for v in removed.values()),
                           minimal=int(all(removed.values()))))
    save(out/'s38-sites-orbits.tsv',groups)
    save(out/'s38-sites-deletions.tsv',records)
    print('Direct midpoint tests',len(groups),'orbits',sum(r['minimal']for r in records),'minimal cases')


def physical(raw,columns):
    # A word disappears only on deleting its final copy. The reference
    # is retained even if every matching observation were removed.
    known={(int(r['support']),r['caps']):r for r in rows(raw/'symbolic/s38-sites-deletions.tsv')}
    result=[]
    examples={q['index']for q in rows(raw/'scores/s38-sites-allocations.tsv')
              if q['score']=='628'and q['type']=='separated'}
    for r in rows(raw/'scores/s38-sites-instances.tsv'):
        if r['index']not in examples:continue
        info=known[int(r['support']),r['caps']]
        words=parse(info['words'])
        patterns=zip(*(columns[i]for i in parse(r['sites'])),strict=True)
        amount=Counter(int(''.join(reversed(t)),2)for t in patterns)
        check(set(amount)=={0,*words}and info['minimal']=='1','wrong physical support')
        cost=min(amount[w]for w in words)
        singles=[i for i,t in enumerate(zip(*(columns[h]for h in parse(r['sites'])),strict=True))
                 if (word:=int(''.join(reversed(t)),2)) and amount[word]==1]
        result.append(dict(index=r['index'],sites=r['sites'],support=r['support'],caps=r['caps'],
                           zero_tips=amount[0]-1,words=string(words),copies=string(amount[w]for w in words),
                           least_removals=cost,cheapest=string(w for w in words if amount[w]==cost),
                           single_tip_indices=string(singles)or'-',
                           names=info['names'],left=info['left'],right=info['right'],
                           site_deletions=info['site_deletions'],word_deletions=info['word_deletions']))
    check(len(result)==2,'missing obstruction')
    return result


if __name__=='__main__':run(Path(sys.argv[1]))
