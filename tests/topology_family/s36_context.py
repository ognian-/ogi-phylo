"""All-exterior decision partitions for a four-tip, two-column caller.

An opening is the unordered split of the four physical names. The outside
consumes the returned Fitch message, then enforces a total score ceiling.
"""
from collections import Counter,defaultdict
from functools import cache
from itertools import product
from pathlib import Path
import sys
from optimal import check
from t29_live_open import save

FIELDS = ('feasible','openings','argmin','minimum','ties','by_opening','spectrum')
EXTERIORS = list(product(range(1,4),repeat=2))
ALPHABET = ((1,1),(1,2),(2,1),(2,2),(3,1),(3,3))
BANS = ((),(3,),(3,6),(3,12))
LIMITS = (1,2,3,4,8)


def join(u,v):
    x,y,a = u
    p,q,b = v
    return (x&p or x|p,y&q or y|q,a+b+int(not x&p)+int(not y&q))


def local(letters,ban):
    @cache
    def tree(mask):
        if mask in ban:
            return []
        if mask.bit_count()==1:
            return [(0,(*letters[mask.bit_length()-1],0))]
        rows = []
        a = (mask-1)&mask
        while a:
            b = mask^a
            if a<b:
                rows.extend((a,join(x,y))for (_,x),(_,y) in product(tree(a),tree(b)))
            a = (a-1)&mask
        return rows
    return tree(15)


def answers(rows,e):
    scores = Counter((join(z,(*e,0))[2],a) for a,z in rows)
    for bound in LIMITS:
        feasible = sorted((s,a,w) for (s,a),w in scores.items() if s<=bound)
        bill = feasible[0][0] if feasible else -1
        winners = tuple((a,n)for s,a,n in feasible if s==bill)
        yield bool(feasible),tuple(sorted({a for _,a,_ in feasible})),tuple(a for a,n in winners),\
              bill,sum(n for a,n in winners),winners,tuple(feasible)


def run(dest):
    groups = {k:{} for k in FIELDS}
    scopes = []
    for v in product(ALPHABET,repeat=4):
        for ban in BANS:
            z = local(v,ban)
            check(len(z)==15-len(ban)*3+int(ban==(3,12)),'wrong allowed mass')
            transcripts = [entry for e in EXTERIORS for entry in answers(z,e)]
            cells = []
            for name,column in zip(FIELDS,zip(*transcripts,strict=True),strict=True):
                group = groups[name]
                cells.append(group.setdefault(column,len(group)))
            scopes.append(('/'.join(str(x)+str(y) for x,y in v),','.join(map(str,ban)) or '-',
                           tuple(cells)))
    rows = []
    for i,x in enumerate(FIELDS):
        for j,y in enumerate(FIELDS):
            seen,split = {},set()
            example = None
            for k,(_,_,v) in enumerate(scopes):
                before = seen.setdefault(v[i],k)
                if scopes[before][2][j]!=v[j]:
                    split.add(v[i])
                    if example is None:
                        example = before,k
            witness = ['-']*7
            if example:
                l,r = (scopes[q] for q in example)
                signatures = list(groups[y])
                u,v = (signatures[z[2][j]] for z in (l,r))
                h = next(k for k,(a,b) in enumerate(zip(u,v,strict=True)) if a!=b)
                e,b = divmod(h,len(LIMITS))
                witness = [*l[:2],*r[:2],str(EXTERIORS[e])+'/'+str(LIMITS[b]),str(u[h]),str(v[h])]
            if x=='spectrum' or x==y or (y=='feasible' and x!='spectrum'):
                check(not split,'impossible refinement failure')
            rows.append(dict(observed=x,needed=y,instances=len(scopes),contexts=len(EXTERIORS)*len(LIMITS),
                        classes=len(groups[x]),target_classes=len(groups[y]),refines=int(not split),split=len(split),
                        **dict(zip(('input1','ban1','input2','ban2','outside','value1','value2'),witness,strict=True))))
    save(dest/'s36-context.tsv',rows)
    print({k:len(v)for k,v in groups.items()},flush=True)


if __name__=='__main__':
    run(Path(sys.argv[1]))
