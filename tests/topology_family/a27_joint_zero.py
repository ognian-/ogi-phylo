"""Close a box by conditioning the conflict graph on every remaining support."""
from collections import Counter

from a15_d2_report import table
from a23_joint_mixed import basis,check
from a24_joint_exchange import replace
from a26_joint_blockers import compatible
from a26_joint_profile import remodel
from a27_joint_edges import Oracle,events

DROPS = (1057,1120,577,418,214,926,340,322,655,382,41,58,550,475,817,
         352,85,562,1048,661,154,337,218,1135,574,121)
SWAPS = ((424,862),(427,845))


def supports(sites,target):
    """Enumerate one displayed edge for each of target distinct sites."""
    def visit(items,selected):
        if len(selected)==target:
            yield selected
            return
        for j,(i,choices) in enumerate(items):
            if len(items)-j+len(selected)<target:
                break
            for x in choices:
                if all(compatible(x,y) for _,y in selected):
                    yield from visit(items[j+1:],selected+((i,x),))
    return visit(sorted(sites.items()),())


def maximum(sites):
    """Independent check by branching on edges, preserving duplicate site grants."""
    from functools import cache
    grants = Counter()
    for j,cuts in enumerate(sites.values()):
        for c in cuts:
            grants[c] |= 1<<j
    cuts = list(grants)
    hits = [grants[x] for x in cuts]
    conflicts = [sum(1<<j for j,y in enumerate(cuts)if not compatible(x,y) or x==y)
                 for x in cuts]
    @cache
    def future(mask):
        if not mask:
            return 0
        i = mask.bit_length()-1
        return hits[i] | future(mask^(1<<i))
    @cache
    def best(mask,live):
        if not mask:
            return 0
        i = mask.bit_length()-1
        left,right = mask^(1<<i),mask&~conflicts[i]
        return max(best(left,live&future(left)),
                   (hits[i]&~live).bit_count()+best(right,(live|hits[i])&future(right)))
    return best((1<<len(cuts))-1,0)


def pack(edges):
    return ','.join(f'{i}+{j}' for i,j in sorted(edges)) or '-'


def verify(data,out):
    row,groups = basis(data,107)
    parent = groups[0]['mark'][0]
    target = row['target']
    check(target==12 and len(row['parts'])==1 and
          dict(row['parts'])[parent]==[1<<i for i in range(88)],'changed 107 anchor')
    shifted = replace(row,groups[:1],SWAPS)
    changed,_ = remodel(shifted,parent,DROPS,(),0)
    paid = events(row,parent,set(),SWAPS)
    ordinary = events(row,parent,set())
    order = [*DROPS,*(i for i,j in SWAPS)]
    failure,steps,ledger = Oracle(paid).prove(order)
    check(failure is None,'uncovered 107 loss '+str(failure))
    table(out/'d2-107-losses.tsv','losses forced cover assignments',
          [(*q,v)for q,v in sorted(ledger.items())])
    triggers = [(i,hex(x),pack(g[0]),pack(g[1]),','.join(map(str,sorted(q))) or '-')
                for i in sorted(paid) for x,g,q in paid[i]]
    table(out/'d2-107-edges.tsv','site side inside outside receiver',triggers)
    retained = {i:c for i,m,c in changed['probes'] if c}
    check(maximum(retained)==target and not any(supports(retained,target+1)),
          'credit above the last layer')
    cases = []
    for selection in supports(retained,target):
        chosen = dict(selection)
        # When a replacement already contributes a credit there is no
        # corresponding loss to pay. Every other displayed trigger must
        # be compatible with every edge in the selected support.
        possible = {}
        for i in order:
            if i in chosen:
                continue
            live = [t for t in paid[i] if all(compatible(t[0],x) for x in chosen.values())]
            if live:
                possible[i] = live
        required = {e for i,x in selection if i not in dict(SWAPS)
                    for y,graphs,_ in ordinary.get(i,()) if y==x for g in graphs for e in g}
        # A synthetic unconditional demand asks for one extra unit beyond
        # every compatible choice of lost grants, including no loss at all.
        possible[-1] = [(0,[required],set())]
        failure,count,charges = Oracle(possible).prove(sorted(possible))
        check(failure is None,'uncovered last layer '+str(failure))
        low = min(f+c-k+1 for k,f,c in charges)
        check(low>=1,'insufficient extra charge')
        cases.append((','.join(map(str,sorted(retained.keys()-chosen.keys()))),
                      ','.join(f'{i}={hex(x)}'for i,x in selection),pack(required),
                      len(possible)-1,count))
    check(len(cases)==24,'unexpected support count')
    table(out/'d2-107.tsv','omitted support additional_edges live checks',cases)
    print('107 closed',steps,'loss assignments',len(cases),'supports',
          sum(r[-1]for r in cases),'conditional checks',flush=True)
    return 0


if __name__=='__main__':
    from pathlib import Path
    import sys
    verify(*map(Path,sys.argv[1:]))
