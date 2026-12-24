"""Simultaneous loss certificates from incompatibilities on BOTH sides of a cut."""
from collections import Counter
from functools import cache, lru_cache
from itertools import combinations

from a23_joint_mixed import local_masks, check
from a24_joint_exchange import residual
from a26_joint_blockers import compatible


def completions(n,side,a,b):
    # A and B have representatives on both sides. A one-change component
    # on this side separates its pure terminals by an actual edge.
    a,b = a & side,b & side
    free = side ^ (a|b)
    if min(a.bit_count(),b.bit_count())<2 or free.bit_count()>7:
        return set()
    full = (1<<(n+1))-1
    sub,out = free,set()
    while True:
        for x in (a|sub,b|sub):
            out.add(x^full if x>>n else x)
        if not sub:
            return out
        sub = (sub-1)&free


def events(row,parent,reserved,transfers=()):
    sites = {s:(m,c)for s,m,c in row['probes']}
    children = dict(row['parts'])[parent]
    n = len(children)
    slots = children+[((1<<len(next(iter(sites.values()))[0]))-1)^parent]
    full = (1<<(n+1))-1
    offers = set(dict(dict(row['events'])[parent]))
    # A site can be a receiver even if it is itself a grant. Its old
    # cost is at most two. Exclude every separately measured increment.
    colors = {}
    for i,(m,_) in sites.items():
        if i not in reserved:
            colors[i] = {local_masks(m,slots,q)[:2]for q in range(1,8)}
    receivers = dict(transfers)
    check(set(receivers.values())<=colors.keys(),'reserved exchange')
    @cache
    def examine(split):
        x = sum(1<<j for j,t in enumerate(children)if t&split)
        check(sum(v for j,v in enumerate(children)if x>>j&1)==split,'partial trigger')
        graphs = []
        for side in (x,x^full):
            choices = []
            for s,palette in colors.items():
                for a,b in palette:
                    if a&x and b&x and a&~x and b&~x:
                        options = completions(n,side,a,b)
                        if options:
                            choices.append((s,options))
            edges = frozenset((min(s,t),max(s,t))for (s,v),(t,w)in combinations(choices,2)
                              if not any(compatible(y,z)for y in v for z in w))
            graphs.append(edges)
        return x,tuple(graphs)
    results = {}
    for s,(m,cuts)in sites.items():
        if not cuts or not set(cuts)<=offers:
            continue
        options = []
        for split in cuts:
            x,edges = examine(split)
            forced = set()
            if s in receivers:
                t = receivers[s]
                check(residual(slots,sites[t][0],split),'missing exchange')
                forced.add(t)
            options.append((x,edges,forced))
        if all(any(v) or w for x,v,w in options):
            results[s] = options
    return results


def bits(x):
    while x:
        b = x&-x
        yield b.bit_length()-1
        x ^= b


class Oracle:
    """Minimum vertex cover with integer incidence words and forced vertices."""
    def __init__(self,offers):
        self.offers = offers
        edges = sorted({e for values in offers.values()for x,g,q in values for side in g for e in side})
        forced = sorted({i for values in offers.values()for x,g,q in values for i in q})
        index = {e:1<<j for j,e in enumerate(edges)}
        incident = Counter()
        for e,w in index.items():
            for i in set(e):
                incident[i] |= w
        self.left = [incident[i]for i,j in edges]
        self.right = [incident[j]for i,j in edges]
        self.forced = [incident[i]for i in forced]
        self.packed = {i:[(x,sum(index[e]for e in set.union(*map(set,g))),
                           sum(1<<forced.index(s)for s in q))for x,g,q in options]
                       for i,options in offers.items()}
        @lru_cache(maxsize=240000)
        def cover(graph):
            if not graph:
                return 0
            e = (graph&-graph).bit_length()-1
            a,b = graph & ~self.left[e], graph & ~self.right[e]
            if a&b==a:
                return 1+cover(a)
            if a&b==b:
                return 1+cover(b)
            return 1+min(cover(a),cover(b))
        self.cover = cover

    def prove(self,order,limit=250000):
        """Examine all compatible choices of one lost trigger per site."""
        ledger = Counter()
        steps = 0
        check(len(set(order))==len(order) and set(order)<=self.packed.keys(),'unknown trigger')
        def visit(used,cuts,available,graph,must):
            nonlocal steps
            for k in range(available,len(order)):
                i = order[k]
                for x,e,t in self.packed[i]:
                    if not all(compatible(x,y) for y in cuts):
                        continue
                    steps += 1
                    if steps>limit:
                        return 'limit'
                    forced = must|t
                    remaining = graph|e
                    for j in bits(forced):
                        remaining &= ~self.forced[j]
                    lower = self.cover(remaining)
                    expense = forced.bit_count()
                    if lower+expense<=len(used):
                        return tuple(used+[i])
                    ledger[len(used)+1,expense,lower] += 1
                    failure = visit(used+[i],cuts+[x],k+1,remaining,forced)
                    if failure:
                        return failure
            return None
        failure = visit([],[],0,0,0)
        return failure,steps,ledger
