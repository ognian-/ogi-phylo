"""Independently resolve changed mixed trials on the exposed six ports."""
from collections import Counter
from functools import cache, reduce
from itertools import combinations
from operator import and_, or_

from b20_distance_report import check, records
from b21_distance_literal import trees


def letters(words,width):
    # First site is in the low nibble of each displayed 64-bit word.
    seq = tuple(int(c,16) for w in words for c in w.zfill(16)[::-1])
    check(len(seq)==320 and all(seq),'invalid response port')
    return seq[:width]


def forced_sites(tips,mask):
    rows = [v for i,v in enumerate(tips[1:]) if mask>>i & 1]
    columns = list(zip(*rows))
    forced = [reduce(or_,(a for a in c if a.bit_count()==1),0) for c in columns]
    used = set()
    for i,a in enumerate(forced):
        if i in used or a.bit_count()!=2:
            continue
        for j in range(i+1,len(forced)):
            if j in used or forced[j].bit_count()!=2:
                continue
            pairs = {(x,y) for x,y in zip(columns[i],columns[j]) if x.bit_count()==y.bit_count()==1}
            if len(pairs)==4:
                used.update((i,j))
                break
    return forced,len(used)//2


@cache
def column_cost(required,*ports):
    return min(m.bit_count()-1 for m in range(1,16) if m&required==required and all(m&p for p in ports))


def exterior(path,tips,mask):
    forced,bonus = forced_sites(tips,mask)
    terms = {int(r['id']):letters(r['words'].split(','),len(forced)) for r in records(path/'profiles.tsv')}
    for j,r in enumerate(records(path/'exterior.tsv')):
        if int(r['budget'])!=1:
            continue
        ports = tuple(terms[int(k)] for k in r['ports'].split(','))
        base = 149+int(r['charge'])
        if base+bonus+sum(map(column_cost,forced,*ports))<629:
            yield j,ports,base,tuple(reduce(and_,s) for s in zip(*ports))


def histogram(ports,prior):
    # Keep one branch fixed and enumerate every binary resolution of the
    # others. Use a parent-conditioned Sankoff cost for each port mask.
    pool = trees(range(1,len(ports)))
    values = [prior]*len(pool)
    for column,mult in Counter(zip(*ports)).items():
        @cache
        def price(t):
            if isinstance(t,int):
                return tuple(int(not column[t]&bit) for bit in (1,2,4,8))
            a,b = map(price,t)
            charged = [x+y for x,y in zip(a,b)]
            other = min(charged)+1
            return tuple(min(x,other) for x in charged)
        outside = price(0)
        for i,tree in enumerate(pool):
            values[i] += mult*min(x+y for x,y in zip(outside,price(tree)))
    return Counter(values)


def conflict_bound(ports,floor):
    # Two singleton binary columns with all four ordered pairs present
    # cannot both change just once on a common tree. Charge each at
    # most once, even if several conflicts share a column.
    sites = {j:c for j,c in enumerate(zip(*ports)) if not reduce(and_,c)}
    binary = {j:c for j,c in sites.items() if len(set(c))==2 and all(v.bit_count()==1 for v in c)}
    edges = [(i,j) for i,j in combinations(binary,2) if len(set(zip(binary[i],binary[j])))==4]
    taken = set()
    for i,j in edges:
        if i not in taken and j not in taken:
            taken.update((i,j))
    return dict(sites=','.join(f'{j}=' + ''.join(f'{v:x}' for v in c) for j,c in sites.items()),
                conflicts=','.join(f'{i}/{j}' for i,j in edges),packed=floor+len(taken)//2)


def residual(path,state,tips,mask,cells):
    changed = records(path/'changed.tsv')
    if not changed:
        check(not sum(v['tested'] for v in cells),'unreported change')
        return [],[]
    cell, = [v for v in cells if v['outer_budget']==v['inner_budget']==1]
    check(all(int(c['budget'])==1 and c['other_price']=='-' for c in changed)
          and all(v['tested']==0 for v in cells if v!=cell),'unexpected change away from one plus one')
    exposed = list(exterior(path,tips,mask))
    check(len(exposed)==cell['new_exterior']==cell['old_exterior'],'wrong exposed count')
    report,details = [],[]
    for side in ('old','fresh'):
        added = 0
        count = 0
        for j,c in enumerate(changed):
            if c['side']!=side:
                continue
            added += 1
            inner = tuple(letters([p[k:k+16] for k in range(0,320,16)],len(tips[0]))
                          for p in c['profiles'].split(','))
            intersection = tuple(reduce(and_,s) for s in zip(*inner))
            for k,ports,prior,outer in exposed:
                base = prior+int(c['price'])
                floor = base+sum(not x&y for x,y in zip(outer,intersection))
                if floor>=629:
                    continue
                count += 1
                hist = histogram(ports+inner,base)
                bound = conflict_bound(ports+inner,floor)
                check(629<=bound['packed']<=min(hist),'unresolved changed ports')
                details.append(dict(state=state,side=side,exterior_index=k,interior_index=j,
                                    outer_ports=len(ports),inner_ports=len(inner),
                                    exterior=prior-149,interior=int(c['price']),private=149,
                                    ports=len(ports+inner),base=base,bound=floor,**bound,best=min(hist),
                                    resolutions=sum(hist.values()),ties=hist[629],
                                    histogram=','.join(f'{k}={v}' for k,v in sorted(hist.items()))))
        trials = added*len(exposed)
        check(trials==cell['old_pairs' if side=='old' else 'pairs']-cell['transferred']
              and (side=='old' or count==cell['survived']),'mixed difference')
        report.append(dict(state=state,side=side,interiors=added,exteriors=len(exposed),pairs=trials,survivors=count))
    return report,details
