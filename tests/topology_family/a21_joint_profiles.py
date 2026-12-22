"""Exact labeled binary tree distributions on a six-state, two-mark Fitch alphabet.

Profiles are in order **, *B, B*, AB, BA, BB. The unobserved AA,
A* and *A are closed out by the Fitch join. A common deterministic
color flip maps both d2 experiments into this alphabet.
"""
from collections import Counter
from functools import cache, lru_cache
from itertools import product
from math import comb

from a18_d2 import check, trees


STATES = ((3, 3), (3, 2), (2, 3), (1, 2), (2, 1), (2, 2))
BITS = (1, 256, 65536, 1 << 24, 1 << 32, 1 << 40)
ZERO = (0, 0, 0, 0, 0)


def join(x, y):
    a, b = x
    c, d = y
    return (a & c or a | c, b & d or b | d), int(not a & c), int(not b & d)


def unit(x):
    return tuple(int(t == x) for t in STATES[1:])


def scale(i, j):
    return 1 << max(i+j-1, 0)


@cache
def series(m, a, b):
    """Integer-scaled Laurent polynomial, R_m = sqrt(1 - 2*sum_{q>=m} x_q).

    Ignore terminal **, which can later be inserted freely. Zero scores
    require a nonempty common mask. Invert the sum over containing masks.
    For a positive degree, isolate the term with unchanged degree and
    unchanged mask. Its multiplier on the left is precisely R_m.
    """
    poly = Counter()
    if a+b == 0:
        for h in STATES:
            if all(x & y == y for x, y in zip(h, m)):
                sign = (-1)**(h.count(3)-m.count(3))
                poly[ZERO] += sign
                poly[unit(h)] -= sign
        return {k: v for k, v in poly.items() if v}
    inv = unit(m)
    for h, k in product(STATES, repeat=2):
        target, da, db = join(h, k)
        if target != m or da > a or db > b:
            continue
        for u, v in product(range(a-da+1), range(b-db+1)):
            f = h, u, v
            g = k, a-da-u, b-db-v
            if (m, a, b) in (f, g) or f > g:
                continue
            denom = scale(*f[1:])*scale(*g[1:])*(1+(f == g))
            mul, rem = divmod(scale(a, b), denom)
            check(not rem, "nonintegral degree scale")
            for x, c in series(*f).items():
                i, j, t, r, s = (w-q for w, q in zip(x, inv))
                for (d, e, z, y, w), p in series(*g).items():
                    poly[i+d, j+e, t+z, r+y, s+w] += mul*c*p
    return {k: v for k, v in poly.items() if v}


@cache
def diff(power, degree):
    # derivative at zero of (1-2x)^(power/2)
    if not degree:
        return 1
    return (2*degree-2-power)*diff(power, degree-1)


@lru_cache(maxsize=300000)
def coupled(d, e, p, q, r):
    # D appears only in R_D,R_A,R_C and E only in R_E,R_B,R_C.
    # After crisp differentiation, R_D and R_A have the same argument,
    # likewise for R_E and R_B. The remaining factors have three powers.
    return sum(comb(d, j)*comb(e, k)*diff(p, d-j)*diff(q, e-k)*diff(r, j+k)
               for j, k in product(range(d+1), range(e+1)))


@lru_cache(maxsize=2048)
def terms(m, i, j, a, b, c):
    out = Counter()
    for (p, q, x, y, z), k in series(m, i, j).items():
        v = k*diff(x, a)*diff(y, b)*diff(z, c)
        if v:
            out[p+x-2*a, q+y-2*b, z-2*c] += v
    return [(e, v) for e, v in out.items() if v]


@cache
def counts(code, i, j):
    f, d, e, a, b, c = ((code >> (8*k)) & 255 for k in range(6))
    n = d+e+a+b+c
    if not n:
        return [(0, trees(f))] if not i+j else []
    if (i == 0 and a and b+c+e) or (j == 0 and b and a+c+d):
        return []
    if i > min(a, b+c+e) or j > min(b, a+c+d):
        return []
    more = trees(n+f)//trees(n)
    out = []
    for h, m in enumerate(STATES):
        v = sum(k*coupled(d, e, *p) for p, k in terms(m, i, j, a, b, c))
        if v:
            value, rem = divmod(v, scale(i, j))
            check(not rem and value > 0, "invalid integral joint count")
            out.append((h, value*more))
    return out


@cache
def response(code, hi, hj):
    return [(m, i, j, v) for i in range(hi+1) for j in range(hj+1) for m, v in counts(code, i, j)]


def local(left, right, index):
    return 1 if left >> index & 1 else 2 if right >> index & 1 else 3


def colors(n, marks):
    """Reverse a binary palette only. No terminal is discarded."""
    for first, second in product((False, True), repeat=2):
        u, v = [mark[::-1] if flip else mark for mark, flip in zip(marks, (first, second))]
        pattern = [(local(*u, i), local(*v, i)) for i in range(n+1)]
        if all(z in STATES for z in pattern):
            return [STATES.index(z) for z in pattern]
    raise ValueError("outside the joint six-state closure")
