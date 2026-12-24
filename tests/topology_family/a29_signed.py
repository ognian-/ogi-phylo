"""Reexpress each shared-required signed sum by decisions on forbidden clades."""
from collections import Counter, defaultdict
from a19_repack import check, crosses


def partition(poly):
    grouped = defaultdict(Counter)
    for z,_,need,ban in poly:
        grouped[need][ban] += z
    out = []
    visited = 0

    def split(need,ban,weights):
        nonlocal visited
        visited += 1
        check(visited<=100000,'signed partition too large')
        # A taboo crossed by a required clade is redundant. Equal residual
        # regions can have opposite signs and are combined before splitting.
        weights = {s:z for s,z in weights.items() if z}
        if not weights:
            return
        fixed = frozenset.intersection(*weights)
        ban = ban|fixed
        weights = {s-fixed:z for s,z in weights.items()}
        if len(weights)==1:
            z = next(iter(weights.values()))
            out.append((z,need,ban))
            return
        freq = Counter(x for s in weights for x in s)
        # Expose short clauses first. The present branch can release every
        # further prohibition crossed by the freshly required mark.
        candidates = min((s for s in weights if s),key=lambda s:(len(s),sorted(s)))
        x = max(candidates,key=lambda u:(freq[u],sum(bool(crosses(u,y)) for y in freq),u))
        omit,keep = Counter(),Counter()
        for s,z in weights.items():
            omit[s-{x}] += z
            if x not in s:
                keep[frozenset(y for y in s if not crosses(x,y))] += z
        split(need,ban|{x},omit)
        split(need|{x},frozenset(y for y in ban if not crosses(x,y)),keep)

    for need,rows in grouped.items():
        clear = Counter()
        for s,z in rows.items():
            if not s&need:
                clear[frozenset(y for y in s if not any(crosses(x,y) for x in need))] += z
        split(need,frozenset(),clear)
    return visited,out
