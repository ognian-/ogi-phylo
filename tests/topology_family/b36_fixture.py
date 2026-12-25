"""Literal verification of the 14-tip control from the LII–LIII exchange."""
from collections import Counter, defaultdict
from functools import cache
from b35_reply_fixture import fixture


def physical():
    # One state per clade. Each tag is a permission for one named split.
    rules = defaultdict(set)
    root = frozenset(range(14))
    a, b = frozenset(range(4)), frozenset(range(6))

    def split(c, left, tag=0):
        right = c-left
        assert left and right and not left-c
        rules[c].add((min(left, right, key=min), max(left, right, key=min), tag))

    def one(c):
        if len(c) > 1:
            left = frozenset([max(c)])
            split(c, left)
            one(c-left)
        return c

    def ways(c, amount):
        for i in sorted(c)[:amount]:
            left = frozenset([i])
            split(c, left)
            one(c-left)
        return c

    # Active A inside mass one. Each dormant lower alternative adds one.
    split(a, one(frozenset([1, 2, 3])))
    for i in (1, 2, 3):
        left = one(frozenset([0, i]))
        one(a-left)
        split(a, left, i)
    # B's paid branch avoids A. Only lower 7 directly uses A.
    one(frozenset([1, 2, 3, 5]))
    split(b, one(frozenset([0, 4])))
    one(b-a)
    split(b, a, 7)
    for i, amount in ((1, 3), (2, 2)):
        left = ways(frozenset([0, i, 4]), amount)
        one(b-left)
        split(b, left, 7+i)
    for clade, start, base, weights in ((a, 6, 3, [1]*4), (b, 10, 9, [1, 1, 4, 6])):
        for j, mass in enumerate(weights):
            parent = clade | {start+j}
            split(root, parent)
            split(parent, clade, base+j if j else 0)
            if clade == a:
                one(root-parent)
            else:
                ways(root-parent, mass)

    @cache
    def enumerate_trees(c):
        if len(c) == 1:
            return [(min(c), frozenset())]
        trees = []
        for x, y, tag in rules[c]:
            for left, labels in enumerate_trees(x):
                for right, other in enumerate_trees(y):
                    trees.append(((left, right), labels | other | ({tag} if tag else set())))
        return trees

    universe = enumerate_trees(root)
    assert len(universe) == len({t for t, _ in universe}) == 136

    return rules, root, universe


if not __debug__:
    raise SystemExit("assertions required")
rules, root, trees = physical()
rows = fixture()
def bits(names):
    return sum(1 << (i-1) for i in names)

def names(x):
    return ','.join(str(i) for i in range(1,13) if x & bits([i])) or '-'

supports = [bits(r) for _,r in trees]
N = [sum(not (s & ~m) for s in supports) for m in range(4096)]
for m, count in enumerate(N):
    x = [int(bool(m & bits([i]))) for i in range(1,13)]
    a,b,c,d,e,f,g,h,i,j,k,l = x
    assert (1+a+b+c)*(1+d+e+f) + (1+g*(1+a+b+c)+3*h+2*i)*(1+j+4*k+6*l) == count

ordered = sorted(rules, key=len)
def test(base, delta, query):
    assert not (base & (delta|query)) and not (delta & query)
    enabled = base | delta | query
    values = {frozenset([t]): {0} for t in root}
    costs = [0,0,0]
    for v in ordered:
        flags = set()
        for x,y,tag in rules[v]:
            costs[0] += 1
            right = bits([tag]) if tag else 0
            if right & ~enabled:
                continue
            costs[1] += 1
            own = int(bool(delta & right)) + 2*int(bool(query & right))
            for a in values[x]:
                for b in values[y]:
                    costs[2] += 1
                    flags.add(a|b|own)
        values[v] = flags
    counts = [N[x] for x in (base,base|delta,base|query,enabled)]
    co = sum(not (s & ~enabled) and bool(s & delta) and bool(s & query) for s in supports)
    assert co == counts[3]-counts[1]-counts[2]+counts[0]
    assert (3 in values[root]) == (co > 0)
    return counts, co, costs

D = bits([1,2,4,5])
B = bits(range(7,13))
print('tips',len(root),'internal states',len(ordered),'productions',sum(map(len,rules.values())),
      'trees',len(trees),'masks',len(N),'B tie counts before and after A',rows[0][6],rows[1][6])
print('baseline Q N0 ND NQ NDQ mixed scans enabled flag_pairs')
for q in ([7,10],[8,11],[8,9,11,12],range(7,13)):
    counts, co, costs = test(0,D,bits(q))
    print('-',names(bits(q)),*counts,co,*costs)
coverage, present = Counter(), Counter()
cost = [0,0,0]
for j in range(1,64):
    Q = j << 6
    avail = 4095 & ~(D|Q)
    A = avail
    while True:
        counts, co, costs = test(A,D,Q)
        cost = [a+b for a,b in zip(cost,costs)]
        assert bool(co) == bool((Q & bits([7])) or (A & bits([7]) and Q & bits([10,11,12])))
        coverage['all'] += 1
        present['all'] += bool(co)
        if not A:
            coverage['empty'] += 1
            present['empty'] += bool(co)
            for k,kind in ((1,'cell'),(2,'rectangle')):
                if (j&7).bit_count() == (j>>3).bit_count() == k:
                    coverage[kind] += 1
                    present[kind] += bool(co)
            break
        A = (A-1)&avail
for label in ('all','empty','cell','rectangle'):
    print(label,'tests',coverage[label],'positive',present[label],'zero',coverage[label]-present[label])
print('disjoint totals for all tests, scans enabled flag_pairs',*cost)
assert coverage['all'] == 2660 and present['all'] == 1656

print('overlap_Q N0 ND NQ NDQ new_both duplicate net')
for query, expected in (([1,4,7],-2),([1,7],0)):
    q = bits(query)
    counts = [N[x] for x in (0,D,q,D|q)]
    new_both = sum(not (s & ~(D|q)) and bool(s & ~D) and bool(s & ~q) for s in supports)
    duplicate = N[D&q]-N[0]
    assert new_both == 1 and new_both-duplicate == counts[3]-counts[1]-counts[2]+counts[0] == expected
    print(names(q),*counts,new_both,duplicate,expected)
