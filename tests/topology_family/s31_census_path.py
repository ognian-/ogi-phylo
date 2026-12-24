"""Sharp minimum-tip family for a false positive under q-rule projections.

All tips are named by the one-based indices of the returned sequences.
The outermost module touches the UA. L has order C,A, G has order A,C,
and X places those two leaves in a cherry. Any G allows a transition.
"""
from optimal import check
from u29_region import pair


def path(q, copies=2, distinct=True):
    """Return (UA, tip1, ..., tip_{2q+3}). The UA has the all-A word."""
    check(q >= 1 and copies >= 1, "need a nonempty marked path")
    m = q+1
    n = 2*m+1
    def word(i):
        base = "C" if i % 2 else "A"
        for j in range(1, m):
            base += ("C" if i > 2*j else "A")*copies
        if distinct:
            base += ("C" if i == 2 else "A")+("C" if i == n else "A")
        return base
    return tuple(word(i) for i in range(n+1))


def topology(word):
    """A U29 tree, one of L, G or X per module starting nearest the UA."""
    check(len(word) > 1 and set(word) <= set("LGX"), "invalid module word")
    t = (1 << (2*len(word)),)
    for i in reversed(range(len(word))):
        c, a = (1 << (2*i),), (1 << (2*i+1),)
        if word[i] == "G":
            t = pair(a, pair(c, t))
        elif word[i] == "L":
            t = pair(c, pair(a, t))
        else:
            t = pair(pair(c, a), t)
    return t


def relations(s):
    """Multiplicity of each *set* of feasible port-color pairs at the floor.

    Bit 2u+v is a possible entry u and exit v, with A=0 and C=1.
    A named segment may admit more than one such pair. It is counted once.
    """
    if s == 1:
        return {9:1, 11:1, 13:1}
    return {1:8*s-13, 2:8*s-13, 4:8*s-13, 8:8*s-13,
            3:1, 12:1, 5:1, 10:1}


def step(state, relation):
    return ((relation & 3) if state & 1 else 0) | ((relation >> 2) if state & 2 else 0)


def sizes(n, copies):
    # Number of accepting continuations of a remaining length and a SET
    # of possible colors. At the end only an exit containing C succeeds.
    result = [[0,0,1,1]]
    for m in range(1, n+1):
        next_row = [0]*4
        for s in range(1, (m if copies == 1 else 1)+1):
            for r,count in relations(s).items():
                for state in (1,2,3):
                    next_row[state] += count*result[m-s][step(state,r)]
        result.append(next_row)
    return result


def path_count(q, copies=2):
    check(q >= 1 and copies >= 1, "need a nonempty marked path")
    return sizes(q+1, copies)[-1][1]


def sides(s, pivot, color, entry, exit_):
    """All rooted side trees consistent with a possible pivot."""
    def leaf(j):
        return (1 << (2*j + 1-color),)

    def fold(items):
        t = items[0]
        for x in items[1:]:
            t = pair(t,x)
        return t

    prefix = ([(1 << (2*s+1),)] if entry == color else [])+[leaf(j) for j in range(pivot)]
    suffix = ([(1 << (2*s),)] if exit_ == color else [])+[leaf(j) for j in reversed(range(pivot+1,s))]
    blocks = [leaf(pivot)]
    if prefix:
        blocks.append(fold(prefix))
    if suffix:
        blocks.append(fold(suffix))
    if len(blocks) == 2:
        return [pair(*blocks)]
    return [pair(blocks[i],pair(blocks[i-1],blocks[i-2])) for i in range(3)]


def orient(a, b, port):
    """Read the unrooted pair of sides away from the incoming port."""
    if not a[0] & port:
        return orient(b, a, port)
    if a[0] == port:
        return b
    x,y = a[1:]
    if y[0] & port:
        x,y = y,x
    return orient(x, pair(y,b), port)


def templates(s):
    """Compile each local tree once and retain all feasible colors."""
    if s == 1:
        return {9:[pair((3,(1,),(2,)),(4,))], 11:[pair((2,),pair((1,), (4,)))],
                13:[pair((1,),pair((2,), (4,)))]}
    assignments = {}
    for entry in (0,1):
        for exit_ in (0,1):
            for pivot in range(s):
                for a in sides(s,pivot,0,entry,exit_):
                    for b in sides(s,pivot,1,entry,exit_):
                        t = orient(a, b, 1 << (2*s+1))
                        assignments[t] = assignments.get(t,0) | (1 << (2*entry+exit_))
    result = {}
    for tree, r in sorted(assignments.items()):
        result.setdefault(r, []).append(tree)
    check({r:len(ts) for r,ts in result.items()} == relations(s), "segment language mismatch")
    return result


def graft(head, tail):
    port = 1 << (head[0].bit_length()-1)

    def join(t):
        if not t[0] & port:
            return t
        if t[0] == port:
            return tail
        return pair(join(t[1]), join(t[2]))
    return join(head)


def shift(t, delta):
    if len(t) == 1:
        return (t[0] << delta if delta >= 0 else t[0] >> (-delta),)
    return pair(shift(t[1],delta), shift(t[2],delta))


class Family:
    """A small, directly indexable grammar, even with one copy per marker."""
    def __init__(self, q, copies=2):
        check(q >= 1 and copies >= 1, "need a nonempty marked path")
        self.m = q+1
        self.copies = copies
        self.sizes = sizes(self.m, copies)
        self.count = self.sizes[-1][1]
        self.bank = {}

    def menu(self, m, state):
        for s in range(1, (m if self.copies == 1 else 1)+1):
            for r,count in relations(s).items():
                next_state = step(state,r)
                ways = self.sizes[m-s][next_state]
                if ways:
                    yield s,r,next_state,ways,count*ways

    def segment(self, s):
        if s not in self.bank:
            self.bank[s] = templates(s)
        return self.bank[s]

    def unrank(self, rank):
        check(0 <= rank < self.count, "rank out of range")

        def select(m, state, j):
            for s,r,next_state,ways,subtotal in self.menu(m,state):
                if j >= subtotal:
                    j -= subtotal
                    continue
                i, remainder = divmod(j, ways)
                t = self.segment(s)[r][i]
                if m == s:
                    return t
                return graft(t, shift(select(m-s,next_state,remainder), 2*s))
            raise AssertionError("exhausted grammar")
        return select(self.m,1,rank)

    def rank(self, tree):
        """Recover the first displayed marker, its segment and the suffix."""
        def read(m, state, t):
            all_ = (1 << (2*m+1))-1
            check(t[0] == all_, "incomplete path")
            sub = t
            branches = {t[0]:t}
            while len(sub) == 3:
                sub = sub[2]  # highest bit belongs to the rightmost port
                branches[sub[0]] = sub
            s = next(j for j in range(1,m+1) if all_+1-(1 << (2*j)) in branches)
            tail = branches[all_+1-(1 << (2*s))]

            def contract(x):
                if not x[0] & tail[0]:
                    return x
                if x == tail:
                    return (1 << (2*s),)
                return pair(contract(x[1]),contract(x[2]))

            head = contract(t)
            ix = 0
            for z,r,next_state,ways,total in self.menu(m,state):
                if z == s and head in self.segment(s)[r]:
                    k = self.segment(s)[r].index(head)
                    suffix = read(m-s,next_state,shift(tail,-2*s)) if m != s else 0
                    return ix+k*ways+suffix
                ix += total
            raise ValueError("outside the optimal family")
        return read(self.m,1,tree)


def fast_count(q, copies=2):
    """Count in logarithmically many integer operations by polynomial reduction.

    With one copy, the accepting generating function in m = q+1 is
    (z+z^2+z^3-4z^4)/(1-9z+21z^2-23z^3+28z^4-20z^5).
    Reduce x^m modulo the corresponding degree-five characteristic
    polynomial, then apply those coefficients to the first five terms.
    """
    check(q >= 1 and copies >= 1, "need a nonempty marked path")
    m = q+1
    if copies > 1:
        return 3**m-2**m

    def multiply(left, right):
        z = [0]*9
        for i,a in enumerate(left):
            for j,b in enumerate(right):
                z[i+j] += a*b
        for i in range(8,4,-1):
            for j,a in enumerate((20,-28,23,-21,9)):
                z[i+j-5] += z[i]*a
        return z[:5]

    result, x = [1,0,0,0,0], [0,1,0,0,0]
    while m:
        if m & 1:
            result = multiply(result,x)
        x = multiply(x,x)
        m >>= 1
    return sum(a*t for a,t in zip(result,(0,1,10,70,439),strict=True))
