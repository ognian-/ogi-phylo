"""Debit each row's own terminal price and changes to whole-column palettes."""
from collections import Counter
from functools import cache,reduce
import json
from math import prod
from operator import or_

from a23_joint_mixed import basis,check


@cache
def palette(masks):
    return min(k.bit_count()-1 for k in range(1,16) if all(t&k for t in masks))


def union(rows):
    return reduce(or_,(m for p,m,t in rows))


def fees(data,out,b,ledger):
    row,_ = basis(data,b)
    menus = [[(p,int(m),v)for p,m,v in values]for values in
             json.loads((out/'choices'/f'{b}.json').read_text())]
    n = len(menus)
    check(prod(sum(t for p,m,t in r)for r in menus)==row['factor'],'different named factor')
    all_masks = list(map(union,menus))
    sizes = {(m.bit_length()+3)//4 for r in menus for p,m,v in r}
    check(len(sizes)==1 and n==len(row['probes'][0][1]),'bad terminal format')
    size = sizes.pop()
    def letter(v,i):
        return (v>>(4*(size-i)))&15
    marked = set()
    for i,masks,cuts in row['probes']:
        check([letter(v,i)for v in all_masks]==masks,'changed terminal masks')
        marked.add(i)
    # Reserve entire probe columns for the cut and price tests. Assign
    # every other varying coordinate to at most one terminal, since two
    # row-specific palette increases can describe the same lost letter.
    owner = {}
    increases = {}
    for j,r in enumerate(menus):
        if len(r)==1:
            continue
        masks = all_masks[j]
        varying = [i for i in range(1,size+1) if i not in marked and
                   any(letter(m,i)!=letter(masks,i) for p,m,t in r)]
        for i in varying:
            others = frozenset(letter(v,i)for k,v in enumerate(all_masks)if k!=j)
            before = palette(others|{letter(masks,i)})
            delta = [palette(others|{letter(m,i)})-before for p,m,t in r]
            check(min(delta)>=0,'shrinking palette cost')
            if max(delta):
                # Prefer the largest weighted expected increase.
                value = sum(k*t for k,(p,m,t)in zip(delta,r)),j
                if i not in owner or value>owner[i]:
                    owner[i] = value
                    increases[i] = delta
    dist = Counter({0:1})
    for j,r in enumerate(menus):
        low = min(p for p,m,v in r)
        previous,dist = dist,Counter()
        for k,(p,m,v)in enumerate(r):
            personal = p-low
            extra = {i:increases[i][k]for i,(_,a)in owner.items()if a==j and increases[i][k]}
            fee = personal+sum(extra.values())
            if fee:
                ledger.append((b,j,k,v,personal,','.join(f'{i}+{w}'for i,w in sorted(extra.items()))or '-',fee))
            for used,w in previous.items():
                dist[used+fee] += w*v
    check(sum(dist.values())==row['factor'],'lost multiplicity')
    return dist
