"""Alternative row reconstruction for the A28 integer replay.

Price acquisition uses a27_events.coupling. Here crossings use the inverted
clade-to-tip incidence matrix and grant exclusions are transposed by column.
"""
from collections import defaultdict
from functools import lru_cache

from a19_repack import check
from a27_entropy import Price


def install(bank):
    n = bank.proof.n
    tips = [0]*n
    for x,label in bank.bit.items():
        while x:
            t = x&-x
            tips[t.bit_length()-1] |= label
            x -= t
    entire = (1<<n)-1

    @lru_cache(maxsize=65536)
    def rule(x):
        check(0<x<=entire,'foreign clade')
        # A crossing y contains a tip of x, misses a tip of x and
        # contains a tip outside x. Compute these predicates for all y.
        inside = x
        touches = 0
        contains = -1
        while inside:
            t = inside&-inside
            col = tips[t.bit_length()-1]
            touches |= col
            contains &= col
            inside -= t
        possible = touches&~contains
        outside = entire^x
        beyond = 0
        while outside and possible&~beyond:
            t = outside&-outside
            beyond |= tips[t.bit_length()-1]
            outside -= t
        return possible&beyond

    bank.rule = rule


def verify_rows(s):
    p = Price(s.b,s.panel[s.k][0][:2])
    ix = {i:j for j,i in enumerate(s.b.copies)}
    for j in sorted(s.active):
        s.license(len(s.b.rows)+j)
        body,rhs = s.cuts[j]
        p.rows.append((tuple((ix[i],a) for i,a in body),rhs))
    events = 0
    mask = sum(s.b.bit[x] for x in p.bits)
    for j,group in sorted(s.atlas.groups.items()):
        a,b = s.atlas.event(j)
        if j in s.c.raised or sum(s.c.paid.get(i,0)*v for i,v in a)>b:
            continue
        choices = {(o&mask,s.atlas.kills(o)&mask) for o in group if not o&s.c.drop}
        if not choices or len(choices)>16 or (0,0) in choices:
            continue
        yes,no = defaultdict(list),defaultdict(list)
        events += 1
        grant = []
        for pos,neg in sorted(choices):
            col = len(p.bounds)
            p.bounds.append((0,1))
            grant.append(col)
            for x in s.atlas.decode(pos):
                yes[p.bits[x]].append((col,-1))
            for x in s.atlas.decode(neg):
                no[p.bits[x]].append((col,-1))
        p.rows.append((tuple((ix[i],v) for i,v in a)+tuple((t,1) for t in grant),b+1))
        p.rows.append((tuple((t,-1) for t in grant),-1))
        for i in sorted(yes.keys()|no.keys()):
            if i in yes:
                p.rows.append((((i,1),*yes[i]),0))
            if i in no:
                p.rows.append((((i,-1),*no[i]),-1))
    return p,events
