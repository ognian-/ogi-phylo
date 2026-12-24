"""When both displaced grants are present, test the remaining edges of leaf 11."""
from functools import cache
from itertools import combinations

from a27_joint_bans import anchor
from a27_joint_edges import compatible
from a28_d2 import bans, routed
from a28_d2_exchange import clauses
from a29_d2_exchange import source, check
from a33_d2 import problem as exchange
from a33_d2_conflicts import direct_cover
from a34_d2_conflicts import Losses, render


def forcing(p,yes,no,flag,audit):
    _,a,b = p.axes[0]['mark']
    full = (1<<(p.n+1))-1
    check((a|b)^full==1<<11 and not (a&b),'wrong 574 ambiguity')
    possible = set()
    # Resolve the ambiguous attachment in either direction.
    # The fixed reading requires the second color at 574.
    for bit in (0,1) if flag else (0,):
        marks = [(a|2048,b) if bit else (a,b|2048)]
        marks += [tuple(m['mark'][1:]) for m in p.axes[1:]]
        groups = {frozenset(yes)}
        for x in sorted(yes):
            for r,s in marks:
                check(r|s==full and not r&s,'unresolved mark')
                if not (r&x and s&x and r&~x and s&~x):
                    continue
                if audit:
                    ways = []
                    for letter in (r,s):
                        required = set()
                        for side in (x,x^full):
                            z = side&letter
                            if z.bit_count()>1:
                                required.add(z^full if z>>p.n else z)
                        ways.append(required)
                else:
                    ways = [need for i,j,need in clauses(p.n,x,r,s)]
                groups = {g|k for g in groups for k in ways}
        for g in groups:
            if g&no:
                continue
            if all(((i&j) in (0,i,j)) if audit else compatible(i,j)
                   for i,j in combinations(g,2)):
                possible.add(g)
    return sorted(tuple(sorted(v)) for v in possible)


def edges(p,data):
    raw = exchange(data,None,'91-j11-1')[2]
    fields = list(map(int,raw.split()))
    for j in range(12+p.n,len(fields),4):
        x = fields[j]<<64|fields[j+1]
        yield routed(x,(p.n,55,None))


def survey(data,receipt=None):
    audit = receipt is not None
    p,plans = source(data)
    _,(need,absent,test,pairs) = plans['11']
    yes = set(need)|{anchor(p.row,p.parent)}
    no = set(absent)|{test}|{y for x,y in bans(p)}
    probes = {}
    for z in sorted(edges(p,data)):
        if z in yes|no or not all(compatible(z,y) for y in yes):
            continue
        for flag in (0,1):
            probes[z,flag] = forcing(p,yes|{z},no,flag,audit)
    universe = sorted({x for cases in probes.values() for g in cases for x in g})
    charges = Losses(data,universe)
    blocked = [set(),set()]
    ledger = []
    verified = {}
    missing = frozenset(no&charges.splits)
    for (x,flag),cases in probes.items():
        enough = True
        for group in cases or [None]:
            if group is None:
                demand,checks,clades = 1,0,'-'
            else:
                if audit:
                    amount = int(receipt[len(ledger)]['extra'])+2
                    if (group,amount) not in verified:
                        graph,real = charges.inputs(group,missing)
                        verified[group,amount] = direct_cover(real,group,graph,amount)
                    checks = verified[group,amount]
                else:
                    amount,checks = charges.solve(group,missing)
                check(amount>=2,'uncovered trigger')
                demand,clades = min(1,amount-2),render(group)
            enough &= demand>0
            ledger.append((hex(x),flag,clades,demand,checks))
        if enough:
            blocked[flag].add(x)
    if audit:
        check([tuple(str(v) for v in row) for row in ledger]==
              [tuple(r.values()) for r in receipt],'unverified triggered exclusions')
    return blocked,ledger


@cache
def exclusions(data):
    return survey(data)


def filtered(data,out,arm):
    flag = int(arm=='v11')
    check(arm in ('u11','v11'),'unexpected triggered exclusion')
    mode,floor,raw,free,earned,miss = exchange(data,out,'91-'+'jk'[flag]+'11-1')
    fields = list(map(int,raw.split()))
    n = fields[3]
    blocked = exclusions(data)[0][flag].copy()
    check(blocked,'empty triggered test')
    for j in range(12+n,len(fields),4):
        x = routed((fields[j]<<64)|fields[j+1],(n,55,None))
        if x in blocked:
            fields[j+3] = 255
            blocked.remove(x)
    check(not blocked,'missing edge')
    return mode,floor,' '.join(map(str,fields))+'\n',free,earned,miss
