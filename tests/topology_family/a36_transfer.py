"""Verify the A35 bank and a common hidden-word extension from the observed columns."""
from collections import Counter
from functools import reduce
from itertools import product
from math import gcd

from a19_repack import check,records
from a19_repack_rows import parse_terms
from a33_grow import charge
from a34_projection import components
from a35_center import merger
from a35_colour import inequality

PAIRS=(((89,306,367,432,459,489),0,30),
       ((306,367,432,445,459,489),0,53),
       ((167,306,336,367,489,575),0,16))


def indices(n,mask):
    return tuple(i for i in range(n)if mask>>i&1)


def norm(values,bound):
    k=reduce(gcd,values.values(),bound)
    check(bound>0 and k>0 and min(values.values())>=0,'unlicensed global row')
    return tuple(sorted((i,h//k)for i,h in values.items()if h)),bound//k


def measured(words,selected):
    return len({tuple(w[i]for i in selected)for w in words})


def pair(bank,sites,a,b):
    # For no insertion use the original graph. Any beneficial insertion
    # changes a single letter of an observed word in at least one cut.
    # A letter absent from a column can only reach one clique.
    words=set(bank.proof.values(sites))
    cuts=[indices(len(sites),k)for k in (a,b)]
    start=sum(components(words,q)for q in cuts)
    floor=sum(measured(words,q)for q in cuts)
    best=start
    for x in product(*(set(col)for col in zip(*words))):
        if x not in words:
            best=min(best,sum(components(words|{x},q)for q in cuts))
    alpha=max(2*(start-best),start-floor)
    weights=Counter({i:alpha for i in sites})
    for q in cuts:
        for j in q:weights[sites[j]]+=2
    raw=2*(start-2)+alpha*(len(words)-1)
    bound=raw-sum(bank.proof.floor[i]*a for i,a in weights.items())
    return norm(weights,bound),(start,floor,start-best,alpha,raw)


def inherited(bank,source):
    known={(r['body'],r['rhs']):r for r in records(source/'d10-colour-rows.tsv')}
    keep=[]
    for q in records(source/'d10-transfer.tsv'):
        if int(q['integer']):continue
        row=tuple(parse_terms(q['body']).items()),int(q['rhs'])
        sites=tuple(map(int,q['sites'].split(',')))
        if q['kind']=='growth':
            test=(tuple((i,1)for i in sites),charge(bank,sites))
        else:
            rec=known[q['body'],q['rhs']]
            sites=tuple(map(int,rec['sites'].split(',')))
            cut=() if rec['removed']=='-' else tuple(map(int,rec['removed'].split(',')))
            words=set(bank.proof.values(sites))
            indices_=[sites.index(i)for i in cut]
            test=inequality(sites,cut,len(words),components(words,indices_),
                            measured(words,indices_),bank.proof.floor)
        check(row==test,'retained transfer does not follow from these sites')
        keep.append((q['kind'],row))
    check(len(keep)==len(set(keep))==70,'wrong retained list')
    sites=(163,306,336,489,575,600)
    fixed=(0,3,4)
    words=sorted(set(bank.proof.values(sites)))
    r=components(words,fixed)
    d=measured(words,fixed)
    z=merger(words,fixed,r)
    check((len(words),r,d,z)==(15,9,8,0),'wrong one-word transfer')
    weights=Counter(sites)
    for i in fixed:weights[sites[i]]+=2
    h=2*(r-1)+len(words)-1-sum(v*bank.proof.floor[i]for i,v in weights.items())
    check(h==14,'single floor')
    keep.append(('single',norm(weights,h)))
    for sites,a,b in PAIRS:
        row,certificate=pair(bank,sites,a,b)
        keep.append(('common',row))
    return keep
