"""One real grant changes an unpaid winner while the paid middle stays fixed."""
from functools import lru_cache

from b29_reply_verify import emit


# Each entry lists one daughter per alternative. The other is its complement.
# Unspecified clades have the unique split separating the first name.
ROOT = 'ABCDEXYZ'
MID = 'ABCDE'
PAID = {
    ROOT: (MID, 'ABCDEX', 'ABCDEY', 'ABCDEZ', 'ABDE', 'ACDE', 'BCDE', 'CDE'),
    MID: ('D',),
    'ABCDEX': ('D',), 'ABCDEY': ('D',), 'ABCDEZ': ('D',),
    'ABDE': ('A', 'B'), 'BDE': ('B', 'D', 'E'), 'ADE': ('A', 'D'),
    'ACDE': ('C',), 'BCDE': ('BC',), 'CDE': ('C', 'D', 'E'),
}
GRANT = ('BCDE', 'B')
LOWER = ((MID, 'C'), (MID, 'B'), (MID, 'A'))
UPPER = tuple((MID + x, MID) for x in 'XYZ')


def other(clade, child):
    assert set(child) < set(clade)
    return ''.join(x for x in clade if x not in child)


def grammar(rights):
    """Count by enumerating complete bracketed trees with unordered daughters."""
    @lru_cache(maxsize=None)
    def trees(clade):
        if len(clade) == 1:
            return frozenset([clade])
        values = set()
        for a in (*PAID.get(clade, (clade[0],)), *(d for p, d in rights if p == clade)):
            b = other(clade, a)
            for x in trees(a):
                for y in trees(b):
                    tree = '(' + ','.join(sorted((x, y))) + ')'
                    assert tree not in values
                    values.add(tree)
        return frozenset(values)
    return trees


def evidence():
    # The intact pairs are the three diagonals. The first crossed tie is
    # (0,1). Its eligible second must avoid both purchased names and (0,0).
    paths = [((0, 0), (1, 1)), ((0, 0), (2, 2)), ((0, 1), (2, 2))]
    memberships = []
    for expanded in (False, True):
        base = (GRANT,) if expanded else ()
        enum = grammar(base)
        originals = enum(ROOT)
        inside = len(enum(MID))
        # Count actual occurrences of the paid middle in complete trees.
        through = sum(any(t in tree for t in enum(MID)) for tree in originals)
        assert through == inside == 1
        outside = through // inside
        lower = [len(enum(d)) * len(enum(other(p, d))) for p, d in LOWER]
        assert lower == [5, 2, 4 if expanded else 1]
        for (p, d), n in zip(LOWER, lower, strict=True):
            assert len(grammar((*base, (p, d)))(ROOT) - originals) == outside * n
        for up in UPPER:
            assert len(grammar((*base, up))(ROOT) - originals) == inside

        def gain(offer):
            rules = [q for i, j in offer for q in (LOWER[i], UPPER[j])]
            all_trees = grammar((*base, *rules))(ROOT)
            assert originals <= all_trees
            value = len(all_trees - originals)
            assert value == (inside + sum(lower[i] for i, _ in offer)) * (outside + len(offer)) - through
            return value

        direct, cross = (gain((pair,)) for pair in ((0, 0), (0, 1)))
        assert direct == cross == 11
        scores = [gain(route) for route in paths]
        winners = [j for j, v in enumerate(scores) if v == max(scores)]
        assert scores == ([23, 29, 29] if expanded else [23, 20, 20])
        assert winners == ([1, 2] if expanded else [0])
        memberships.append(originals)
        yield [('after' if expanded else 'before'), len(originals), inside, outside,
               *lower, direct, cross, *scores, ','.join(map(str, winners)), max(scores)-scores[0]]
    assert memberships[0] < memberships[1] and len(memberships[1] - memberships[0]) == 3


def fixture(work, check):
    emit(work / 'reply-obstruction.tsv',
         ('stage paid inside outside lower0 lower1 lower2 intact crossed '
          'direct1 direct2 crossed2 winners stale_loss').split(), evidence(), check)
