"""Nested signed row capacities and intersections with alternative column assignments."""
from collections import Counter, defaultdict, deque

from a19_repack import check


def bound(nodes, columns, matrix, depth):
    """Match an integral allocation with a cut of the same capacity."""
    src,dst = 'source','sink'
    capacities = {}
    edges = defaultdict(list)

    def put(a,b,amount):
        check(amount>=0 and a!=b and (a,b) not in capacities and (b,a) not in capacities,
              'invalid flow edge')
        capacities[a,b] = amount
        edges[a].append(b)
        edges[b].append(a)

    def visit(a,path,node):
        if not node.upper():
            return
        k = a,path
        up = a,path[:-1]
        top = len(path)==1
        put(src if top else up,k,node.upper())
        kids = node.kids if len(path)<=depth else ()
        for b in columns:
            amount = matrix[k,b]
            # Split the available mass down the row tree once. For each
            # column separately it must pass back up all applicable gates.
            if not kids:
                put(k,(k,b),amount)
            put((k,b),b if top else (up,b),amount)
        for label,child in kids:
            visit(a,label,child)
    for a,node in nodes.items():
        visit(a,'r',node)
    for b,amount in columns.items():
        put(b,dst,amount)

    residual = Counter(capacities)
    total = steps = 0
    while True:
        parent = {src:None}
        todo = deque([src])
        while todo and dst not in parent:
            a = todo.popleft()
            for b in edges[a]:
                if b not in parent and residual[a,b]:
                    todo.append(b)
                    parent[b] = a
        if dst not in parent:
            break
        trail = []
        b = dst
        while b!=src:
            trail.append((parent[b],b))
            b = parent[b]
        add = min(residual[k] for k in trail)
        total += add
        steps += 1
        for a,b in trail:
            residual[a,b] -= add
            residual[b,a] += add
    balances = Counter()
    cut = 0
    for (a,b),v in capacities.items():
        place = v-residual[a,b]
        check(0<=place<=v,'invalid assigned count')
        balances[a] -= place
        balances[b] += place
        if a in parent and b not in parent:
            cut += v
    balances[src] += total
    balances[dst] -= total
    check(not any(balances.values()) and total==cut,'unverified minimum cut')
    return total,len(capacities),steps
