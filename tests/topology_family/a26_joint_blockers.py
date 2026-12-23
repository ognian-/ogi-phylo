"""Charge optional grant failures against a two disjoint pools of receiver columns."""
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product

from a20_d2_once import forbids

from a23_joint_mixed import basis, local_masks
from a24_joint_exchange import residual
from a26_joint_profile import assignments, ACTIVE, DROPS, SWAPS, check


def compatible(x,y):
    return not x & y or not x & ~y or not y & ~x


@cache
def cover(edges):
    """Minimum number of columns above two changes, given pair obstructions."""
    if not edges:
        return 0
    i,j = min(edges)
    return 1+min(cover(frozenset(e for e in edges if v not in e)) for v in (i,j))


def paths(colors, cuts):
    """Count disjoint mixed paths, plus a possible path outside all of them."""
    best = 0
    for a,b in colors:
        mixed = {x for x in cuts if x & a and x & b}
        retained = [x for x in mixed if not any(x!=y and x&y==y for y in mixed)]
        check(all(not x&y for x,y in combinations(retained,2)), 'overlapping mixed paths')
        union = sum(retained)
        count = len(retained)+int(bool(a & ~union and b & ~union))
        best = max(best,count-2)
    return best


def options(masks,slots,split,cut):
    # Return one valid binary projection. Every one-change exterior must
    # separate the pure slots. Unmarked slots and the mixed side can go
    # to either side. An empty return makes no claim on the column.
    n = len(slots)-1
    full = (1 << len(slots))-1
    for q in range(1,8):
        a,b,_ = local_masks(masks,slots,q)
        if not (a & cut and b & cut):
            continue
        a &= ~cut
        b &= ~cut
        if min(a.bit_count(),b.bit_count())<2:
            continue
        free = full ^ (a|b|cut)
        if free.bit_count()>4:
            return set()
        out = set()
        sub = free
        while True:
            for t in (b | sub, b | sub | cut):
                v = t ^ full if t >> n else t
                out.add(sum(s for i,s in enumerate(slots) if v >> i & 1))
            if not sub:
                check(out == residual(slots,masks,split),'incomplete residual alternatives')
                return out
            sub = (sub-1)&free
    return set()


def verify(data,box,marks,secondary,ledger,active=False,bonus=None,standalone=False):
    """For every set of lost grants, cover its debit on ONE resolution.

    For a transfer we need to compensate only x=1,y=0. Full deletions
    require a debit whenever x=1. Choose one displayed trigger per such
    site. Pricing every compatible choice is sufficient for all trees.
    """
    drops = ACTIVE[box] if active else DROPS[box]
    if standalone:
        drops = ()
    transfers = {} if active else dict(SWAPS[box])
    pool = "old" if active else "unused"
    row,parent,_ = assignments(data,box,'00')
    sites = {s:(m,c) for s,m,c in row['probes']}
    order = [*drops,*transfers]
    check(len(order)==len(set(order)) and not set(order)&(marks|secondary),'reused grant')
    # An original grant can only lower its column charge from 2 to 1.
    # A price above 2 remains a valid debit when such a grant is used.
    # Use separate pools, and exclude mixed activations from both.
    original = {s for s,m,c in basis(data,box)[0]['probes'] if c}
    receivers = {s:m for s,(m,c) in sites.items() if s not in marks|secondary
                 and ((s in original) if active else not c)}
    check(not set(ACTIVE[box]) & (set(DROPS[box])|dict(SWAPS[box]).keys()),'repeated grant')
    check(set(transfers.values())<=receivers.keys(), 'overlapping receiver')
    children = dict(row['parts'])[parent]
    slots = children+[((1<<len(next(iter(receivers.values()))))-1)^parent]
    full = (1<<len(slots))-1
    colors = {s:[local_masks(m,slots,q)[:2]for q in range(1,8)] for s,m in receivers.items()}

    def trigger(i,split):
        x = sum(1<<j for j,t in enumerate(children) if t&split)
        check(sum(v for j,v in enumerate(children)if x>>j&1)==split,'partial trigger')
        if x.bit_count()>len(slots)//2:
            x ^= full
        hits = {}
        for s,m in receivers.items():
            opts = options(m,slots,split,x)
            if opts:
                hits[s] = opts
        if i in transfers:
            check(transfers[i] in hits, 'missing replacement event')
        edges = {(s,t)for s,t in combinations(sorted(hits),2)
                 if not any(compatible(y,z) for y in hits[s] for z in hits[t])}
        ledger['triggers'].append((box,pool,i,hex(x),transfers.get(i,'-'),
                                   ','.join(map(str,sorted(hits))) or '-',
                                   ','.join(f'{s}+{t}' for s,t in sorted(edges)) or '-'))
        return x,tuple(sorted(hits)),edges

    menu = [(i,[trigger(i,split) for split in sites[i][1]]) for i in order]
    check(all(v for _,v in menu),'empty trigger')
    @cache
    def forced(site,cuts):
        return paths(colors[site],cuts)
    counts = Counter()
    states = [((),frozenset(),0)]

    def visit(selected,rest):
        for k,(i,choices) in enumerate(rest):
            for item in choices:
                if any(not compatible(item[0],x[0]) for _,x in selected):
                    continue
                trial = selected+[(i,item)]
                # Different old grants may force the same receiver. Take
                # a maximum first, then count a disjoint cover on the rest.
                obligation = {transfers[j] for j,_ in trial if j in transfers}
                edges = set()
                at = defaultdict(set)
                for _,(cut,hit,conflicts) in trial:
                    edges.update(conflicts)
                    for site in hit:
                        at[site].add(cut)
                lower = {s:forced(s,tuple(sorted(cuts))) for s,cuts in at.items() if len(cuts)>1}
                base = sum(lower.values())
                more = len([s for s in obligation if not lower.get(s)])
                links = frozenset((s,t) for s,t in edges
                                  if s not in obligation and t not in obligation
                                  and not lower.get(s) and not lower.get(t))
                need = cover(links)
                check(base+more+need>=len(trial), 'uncovered grant tuple '+str([j for j,_ in trial]))
                counts[len(trial),base,more,need] += 1
                if bonus is not None:
                    states.append((tuple(u[0]for _,u in trial),frozenset(edges),base+more+need))
                visit(trial,rest[k+1:])
    visit([],menu)
    ledger['debits'].extend((box,pool,*q,t)for q,t in sorted(counts.items()))
    if bonus is not None:
        # A score-one observation forces one of a small number of cuts.
        # Charge its additional conflicts even when it earned a credit.
        check(box==107 and active,'wrong conditional pool')
        marks12 = assignments(data,box,'12')[2]
        check(marks12==assignments(data,box,'124')[2][:2],'different projected pair')
        offers = []
        for j,g in enumerate(marks12,1):
            branches = sorted(forbids(len(children),*g['mark'][1:]))
            offers.append([trigger(-j,sum(t for k,t in enumerate(children)if q>>k&1))
                           for q in branches])
        for a,b in product((False,True),repeat=2):
            costs = []
            for chosen in product(*(v for v,keep in zip(offers,(a,b)) if keep)):
                cuts = tuple(t[0]for t in chosen)
                if not all(compatible(x,y) for x,y in combinations(cuts,2)):
                    continue
                new = frozenset().union(*(t[2]for t in chosen))
                for old,edges,lower in states:
                    if all(compatible(x,y)for x in cuts for y in old):
                        costs.append(max(lower,cover(edges|new))-len(old))
            check(costs and min(costs)>=0,'missing conditional state')
            bonus[a,b] = min(costs)
    return sum(counts.values())
