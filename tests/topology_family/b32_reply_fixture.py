"""A currently untied menu cannot in general be retired. Seven tips suffice."""
from functools import cache
from itertools import product

from b29_reply_verify import emit
from b31_reply_fixture import other


MID, ROOT = 'ABCD', 'ABCDXYZ'
# One named unambiguous grammar state per clade. Each listed child fixes
# its complement. The default split separates the first named leaf.
PAID = {
    ROOT: (MID, 'ABCDX', 'ABCDY', 'ABCDZ', 'ABCDXY', 'ABCDXZ', 'ABCDYZ', 'BCD'),
    MID: ('AB',), 'BCD': ('B',), 'ACD': ('A', 'C'), 'ABD': ('A', 'B', 'D'),
    'ABCDXY': ('ABCDY',), 'ABCDXZ': ('ABCDZ',), 'ABCDYZ': ('ABCDZ',),
}
EXTRA = ('BCD', 'C')
LOWER = {i: (MID, x) for i, x in enumerate('ABC', 1)}
UPPER = {i: (MID+x, MID) for i, x in enumerate('XYZ', 4)}
INTACT = ((1, 4), (2, 5), (3, 6))


@cache
def enumerate_named(rights, mask=ROOT):
    if len(mask) == 1:
        return frozenset({mask})
    names = set()
    alternatives = list(PAID.get(mask, (mask[0],)))
    alternatives.extend(x for m, x in rights if m == mask)
    for x in alternatives:
        y = other(mask, x)
        for a, b in product(enumerate_named(rights, x), enumerate_named(rights, y)):
            tree = '(' + ','.join(sorted((a, b))) + ')'
            assert tree not in names
            names.add(tree)
    return frozenset(names)


def evidence(quote):
    for paid in ((), (EXTRA,)):
        original = enumerate_named(paid)
        interior = enumerate_named(paid, MID)
        through = sum(any(x in tree for x in interior) for tree in original)
        assert through == len(interior) == 1

        def gain(*ops):
            enlarged = enumerate_named(paid + ops)
            assert original <= enlarged
            return len(enlarged - original)

        lower = {r: (gain(op),) for r, op in LOWER.items()}
        upper = {r: (gain(op),) for r, op in UPPER.items()}
        assert list(lower.values()) == [(2 if paid else 1,), (2,), (3,)]
        assert list(upper.values()) == [(1,), (2,), (3,)]
        model = quote((1,), (1,), lower, upper, INTACT)
        for (x, y), price in model.prices.items():
            assert price == gain(LOWER[x], UPPER[y])
        expected = {}
        if paid:
            assert model.leads == ((2, 5), (1, 5)) and len(model.ties) == 2
            for j, (x, y) in enumerate(model.leads):
                for a, b in INTACT:
                    if x != a and y != b and (a, b) != model.leads[0]:
                        expected[j, (a, b)] = gain(LOWER[x], UPPER[y], LOWER[a], UPPER[b])
            assert expected == {(0, (3, 6)): 35, (0, (1, 4)): 19, (1, (3, 6)): 35}
            assert model.best == ((0, (3, 6)), (1, (3, 6)))
        else:
            assert not model.leads and not model.ties and not model.best
        assert model.joint == expected
        yield ('after' if paid else 'before', len(original), len(interior), through,
               *(x for (x,) in (*lower.values(), *upper.values())),
               ','.join(str(v) for v in model.prices.values()), len(model.ties),
               len(expected), len(model.best), max(expected.values(), default=0))
    assert len(enumerate_named((EXTRA,)) - enumerate_named(())) == 1


def fixture(work, check, quote):
    emit(work / 'reply-obstruction.tsv',
         'stage paid inside outside lower1 lower2 lower3 upper1 upper2 upper3 prices ties paths best gain'.split(),
         evidence(quote), check)
