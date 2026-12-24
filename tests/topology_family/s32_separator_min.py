"""Sharp four-tip counterexamples to combining optional marker marginals."""
from collections import Counter
from itertools import combinations, combinations_with_replacement

from optimal import brute, check
from s31_census import alphabet, save
from s31_census_core import World, alignment, ids


def kind(h):
    if not ((h[0] or h[1]) and (h[0] or h[2]) and (h[2] or h[3]) and (h[1] or h[3])):
        return None
    if h[0] and h[3] and not (h[1] or h[2]):
        return "together"
    if not h[0] and h[3]:
        return "never_both_missing"
    if h[0] and not h[3]:
        return "never_both_present"
    if not (h[0] or h[3]):
        return "exclusive"
    return "other"


def scan(dest):
    w = World(4)
    words = sorted(alphabet(4,4))
    markers = {sum(x << i for i,x in enumerate(z[1:])):j for j,z in enumerate(words)
               if max(z)==1 and 2<=sum(z)<=3}
    profiles = [w.vectors(c) for c in words]
    tally = Counter()
    best = {}
    for m,n in combinations(sorted(markers),2):
        if m & n and m & n not in (m,n):
            continue
        tests = [int(m in x)+2*int(n in x) for x in w.clades]
        for width in (2,3,4):
            for rest in combinations_with_replacement(range(len(words)),width-2):
                code = (markers[m],markers[n],*rest)
                states = 1+max(max(words[i]) for i in code)
                x,mask,_ = w.search([profiles[i] for i in code])
                counts = Counter(tests[j] for j in ids(mask))
                label = kind(counts)
                tally[width,states,label or "fixed"] += 1
                if label is None or label=="other":
                    continue
                rows = alignment([words[i] for i in code])
                key = (width,states,int(len(set(rows))<len(rows)),rows,m,n)
                if label not in best or key<best[label][0]:
                    best[label] = key,x,tuple(counts[i] for i in range(4))
    rec = []
    for label,(key,score,counts) in sorted(best.items()):
        width,colors,_,rows,m,n = key
        price,winners = brute(rows[0],rows[1:])
        H = Counter(int(m in t)+2*int(n in t) for t in winners)
        check(price==score and counts==tuple(H[i] for i in range(4)), "literal cut relation")
        rec.append((label,4,width,colors,rows[0],",".join(rows[1:]),m,n,price,*counts))
    check(sum(tally.values())==15*(1+51+51*52//2),"missing pair")
    save(dest/"s32-separator-census.tsv","sites alphabet predicate count",
         [(*k,x) for k,x in sorted(tally.items())])
    save(dest/"s32-separator-min.tsv",
         "predicate n sites alphabet ua tips mask1 mask2 optimum neither first second both",rec)
    w.close()
