"""Common corrupted tips under the full named clade and rooted triple bank.

A necessary agreement after a three-tip edit and two erasures is agreement
of the original trees outside at most five tips. Cover a conflict triple
recursively. For each eligible erasure set, the surviving moved tips have
to be a clade with a prescribed sibling. Check every possible attachment.
"""
from collections import Counter
from functools import lru_cache
from itertools import combinations
from pathlib import Path
import sys
from optimal import check
from t29_live_open import save
from u38_gather import FOREST,LEAVES,MASK,VISITS,EDITS,direct


def bits(x):
    while x:
        v=x&-x
        yield v
        x^=v


def restrict(tree,gone):
    return frozenset(w for v in tree if (w:=v&~gone).bit_count()>1)


def covers(a,b,limit):
    found=set()
    seen=set()
    def visit(h):
        if h in seen or any(x&h==x for x in found):return
        seen.add(h)
        x,y=restrict(a,h),restrict(b,h)
        if x==y:
            found.add(h)
            return
        if h.bit_count()==limit:return
        # Conflicting clades supply a rooted triple on which the two
        # restrictions differ. Agreement requires deleting a member.
        p=min(x-y)
        q=min(t for t in y if t&p and p&~t and t&~p)
        i,j,k=(v&-v for v in (p&q,p&~q,q&~p))
        check(direct(a,[(i,j,k)])==1 and direct(b,[(i,k,j)])==1,'invalid separator')
        for v in (i,j,k):visit(h|v)
    visit(0)
    return sorted(m for m in found if all(q==m or q&m!=q for q in found))


def sets(cuts,room):
    # Every union of the three edited tips and all hidden tips has
    # size between three and 3+room. Keep each such set just once.
    possible=set()
    for c in cuts:
        for i in range(max(0,3-c.bit_count()),4+room-c.bit_count()):
            possible.update(c|sum(v)for v in combinations(bits(MASK^c),i))
    return sorted(possible)


@lru_cache(maxsize=256)
def core(source,moved):
    return tuple(dict.fromkeys(r for v in VISITS[source] if (r:=v&~moved)))


def phase(tree,moved,pair):
    cherry=next((moved^v for v in bits(moved) if moved^v in tree),None)
    return 0 if cherry is None else 3 if cherry!=pair else 1 if moved in tree else 2


def attach(residual,moved,pair,edge):
    return frozenset({pair,moved,edge|moved} | {v|moved if edge!=v and edge&v==edge else v
                                  for v in residual if v.bit_count()>1})


def placements(i,j,union,hidden,steps):
    live=union^hidden
    tree=FOREST[j]
    smallest=min((v for v in tree if v&live==live),key=int.bit_count) if live.bit_count()>1 else live
    if smallest&~union:return
    steps['clusters']+=1
    # In the restricted target the first proper ancestor of the moved
    # clade is its joining node. Its opposite daughter fixes the slot.
    sibling=min((v for v in tree if v&live==live and v&~union),key=int.bit_count)&~union
    for overlap in combinations(bits(hidden),3-live.bit_count()):
        moved=live|sum(overlap)
        residual=core(i,moved)
        check(len(residual)==183,'bad sites')
        steps['sets']+=1
        for e,w in enumerate(residual):
            # A hidden attachment can collapse. Ascend to the first
            # surviving descendant set on its path to the root.
            other=w&~hidden
            if not other:
                other=next(v&~hidden for v in residual[e+1:] if v&w==w and v&~hidden)
            if other!=sibling:continue
            for v in bits(moved):
                pair=moved^v
                if not overlap and pair not in restrict(tree,hidden):continue
                yield moved,pair,e,attach(residual,moved,pair,w)


def trial(i,j,hidden_size,cuts,examples,warm,failures):
    stats=Counter()
    for union in sets(cuts,hidden_size):
        stats['unions']+=1
        check(restrict(FOREST[i],union)==restrict(FOREST[j],union),'lost agreement')
        for q in combinations(bits(union),hidden_size):
            hidden=sum(q)
            stats['splits']+=1
            for moved,pair,e,new in placements(i,j,union,hidden,stats):
                check(restrict(new,hidden)==restrict(FOREST[j],hidden),'false triple collision')
                if new in FOREST:
                    stats['excluded']+=1
                    continue
                all_clades=all(hidden&v for v in new^FOREST[j])
                kind=phase(FOREST[i],moved,pair)
                stats['triples']+=1
                stats['both']+=int(all_clades)
                key=(hidden_size,i,j,kind,moved,pair,e)
                warm.setdefault(key,False)
                warm[key]|=all_clades
                examples.setdefault((hidden_size,i,j,kind,all_clades),dict(
                    hidden=hidden_size,source=i,target=j,edit=EDITS[kind],all_clades=int(all_clades),
                    erased=hex(hidden),moved=hex(moved),pair=hex(pair),slot=e))
                if all_clades:
                    failures.append(dict(source=i,target=j,edit=EDITS[kind],
                        erased=hex(hidden),moved=hex(moved),pair=hex(pair),slot=e))
    return dict(hidden=hidden_size,source=i,target=j,
                **{k:stats[k]for k in 'unions splits clusters sets excluded triples both'.split()})


def run(dest):
    pairs=[]
    rows=[]
    examples={}
    warm={}
    failures=[]
    for i,j in combinations(range(len(FOREST)),2):
        cuts=covers(FOREST[i],FOREST[j],5)
        check(not any(d.bit_count()<=2 for d in cuts),'original ambiguity')
        count=Counter(x.bit_count()for x in cuts)
        pairs.append(dict(left=i,right=j,three=count[3],four=count[4],five=count[5],
                          cuts=','.join(map(hex,cuts))or '-'))
        for source,target in ((i,j),(j,i)):
            for h in range(3):
                rows.append(trial(source,target,h,cuts,examples,warm,failures))
    save(dest/'damage-agreement.tsv',pairs)
    save(dest/'damage-projection.tsv',rows)
    save(dest/'damage-first.tsv',list(examples.values()))
    save(dest/'damage-failures.tsv',failures)
    totals=[]
    for h in range(3):
        for kind,name in enumerate(EDITS):
            which={k:v for k,v in warm.items()if k[0]==h and k[3]==kind}
            total=lambda items:len({(k[1],*k[4:])for k,v in items})
            totals.append(dict(hidden=h,edit=name,opponents=len(which),triple=total(which.items()),
                        both=total((k,v)for k,v in which.items()if v)))
    save(dest/'damage-summary.tsv',totals)


if __name__=='__main__':
    run(Path(sys.argv[1]))
