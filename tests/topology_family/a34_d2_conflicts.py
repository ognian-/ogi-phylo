"""Incidence proof for the complete required edge set of an exchange leaf."""
from copy import deepcopy
from functools import cache
from itertools import combinations

from a27_joint_bans import DISPLACED, anchor
from a27_joint_edges import Oracle, compatible, events
from a28_d2 import bans
from a28_d2_exchange import clauses
from a29_d2_exchange import source, check
from a33_d2_conflicts import direct_cover


def render(nums):
    return ','.join(map(hex,sorted(nums))) or '-'


def force(p,yes,no,mixed,audit=False):
    """Enumerate all compatible pairs of distal sets at mixed edges."""
    _,a,b = p.axes[1]['mark']
    full = (1<<(p.n+1))-1
    check((a|b)==full and not a&b,'changed binary observation')
    families = {frozenset(yes)}
    if mixed:
        for x in sorted(yes):
            if not (x&a and x&b and a&~x and b&~x):
                continue
            if audit:
                ways = []
                for letter in (a,b):
                    required = {x}
                    for side in (x,x^full):
                        v = side&letter
                        if v.bit_count()>1:
                            required.add(v^full if v>>p.n else v)
                    ways.append(required)
            else:
                ways = [r for left,right,r in clauses(p.n,x,a,b)]
            families = {u.union(v) for u in families for v in ways}
    def legal(group):
        if group&no:
            return False
        for x,y in combinations(group,2):
            ok = ((x&y) in (0,x,y)) if audit else compatible(x,y)
            if not ok:
                return False
        return True
    return sorted(tuple(sorted(v)) for v in families if legal(v))


def assignments(data,tags,audit=False):
    p,plans = source(data)
    common = anchor(p.row,p.parent)
    banned = {y for _,y in bans(p)}
    for tag in sorted(tags):
        _,(need,absent,test,pairs) = plans[tag]
        for side in range(len(pairs)):
            for trigger in range(2):
                yes,no = set(need),set(absent)|banned
                if test:
                    (yes if side else no).add(test)
                (yes if trigger else no).add(common)
                for mixed in (0,1):
                    yield ((tag,side,trigger,mixed),yes,no,
                           force(p,yes,no,mixed,audit))


class Losses:
    def __init__(self,data,universe):
        p,_ = source(data)
        assigned = [s for k in sorted(set(''.join(p.jobs))) for s in p.axes[int(k)-1]['remove']]
        reserved = p.used|set(assigned)
        check(len(reserved)==len(p.used)+len(assigned) and DISPLACED<=set(p.drops),
              'repeated conditional sites')
        row = deepcopy(p.row)
        for j,x in enumerate(universe,1):
            split = sum(t for k,t in enumerate(p.children) if x>>k&1)
            row['probes'].append([-j,p.row['probes'][0][1],[split]])
            dict(row['events'])[p.parent].append((split,1))
        offers = events(row,p.parent,reserved|set(range(-len(universe),0)),p.swaps)
        self.graph = {x:frozenset().union(*offers[-j][0][1]) if -j in offers else frozenset()
                      for j,x in enumerate(universe,1)}
        order = set(p.drops)-DISPLACED|{i for i,j in p.swaps}
        self.real = {i:offers[i] for i in sorted(order)}
        self.splits = {x for group in self.real.values() for x,_,_ in group}

    def inputs(self,required,absent):
        graph = frozenset().union(*(self.graph[x] for x in required))
        real = {site:[v for v in choices if v[0] not in absent]
                for site,choices in self.real.items()}
        return graph,real

    @cache
    def solve(self,required,absent):
        # The synthetic ID seeds the graph. It does not get
        # counted as a real lost grant. Enumerate compatible
        # assignments once, recording the weakest surplus.
        graph,real = self.inputs(required,absent)
        for site,choices in real.items():
            real[site] = [v for v in choices if all(compatible(v[0],x) for x in required)]
        oracle = Oracle({**real,-1:[(0,(graph,set()),set())]})
        options = [oracle.packed[s] for s in sorted(real) if oracle.packed[s]]
        minimum,tests = 1000,0
        def visit(start,used,remaining,must):
            nonlocal minimum,tests
            tests += 1
            g = remaining
            for j,e in enumerate(oracle.forced):
                if must>>j&1:
                    g &= ~e
            paid = must.bit_count()+oracle.cover(g)
            minimum = min(minimum,paid-len(used))
            for j in range(start,len(options)):
                for x,e,t in options[j]:
                    if all(compatible(x,y) for y in used):
                        visit(j+1,used+(x,),remaining|e,must|t)
        visit(0,(),oracle.packed[-1][0][1],0)
        return minimum,tests


def proof(data,tags,receipt=None):
    """Return one debit per disjoint incidence class, plus its certificate."""
    audit = receipt is not None
    tests = list(assignments(data,tags,audit))
    universe = sorted({x for _,_,_,groups in tests for group in groups for x in group})
    charges = Losses(data,universe)
    verified = {}
    bounds = {}
    rows = []
    for key,yes,no,cases in tests:
        tag,side,trigger,mixed = key
        best = 4
        for required in cases or [None]:
            if required is None:
                demand,checked,edges = 4,0,'-'
            else:
                missing = frozenset(no&charges.splits)
                if audit:
                    target = int(receipt[len(rows)]['extra'])+2*trigger
                    k = required,missing,target
                    if k not in verified:
                        graph,options = charges.inputs(required,missing)
                        verified[k] = direct_cover(options,required,graph,target)
                    total,checked = target,verified[k]
                else:
                    total,checked = charges.solve(required,missing)
                # With the trigger present, allow both displaced
                # grants in full before spending any surplus.
                demand = min(4,total-2*trigger)
                check(demand>=0,'unpaid displaced grants')
                edges = render(required)
            best = min(best,demand)
            rows.append((*key,render(yes),render(no),edges,demand,checked))
        bounds[key] = best
    if audit:
        check([tuple(str(v) for v in row) for row in rows]==
              [tuple(r.values()) for r in receipt],'unverified conditional payments')
    return bounds,rows
