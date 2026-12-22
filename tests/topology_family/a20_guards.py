"""Small signed counterexamples for the projection and price verification paths."""
from types import SimpleNamespace
from a19_repack import check, crosses
from a19_repack_check import verify
from a19_repack_rows import DEN, pack, terms
from a20_crossprice import Atlas
from a20_coherence import find, literal
from a20_separate import UNIT, cut, triangles, verify_primal


def rejects(run, label):
    try:
        run()
    except AssertionError:
        return
    raise AssertionError("accepted "+label)


def example():
    # Clades ab, ac, ad cross. cd is compatible with ab. Row 1 can
    # initially use cd; a signed ban leaves only ac.
    bit = {3: 1, 5: 2, 9: 4, 12: 8}
    b = SimpleNamespace(base=627, copies={1: 2, 2: 1, 3: 1},
                        rows=[(((1, 1),), 0), (((1, 1), (2, 1)), 0), (((3, 1),), 0)],
                        rule=lambda m: sum(v for x, v in bit.items() if crosses(x, m)))
    a = Atlas.__new__(Atlas)
    a.b, a.offset = b, 3
    a.groups, a.masks = {0: [1], 1: [2, 8], 2: [4]}, {v: x for x, v in bit.items()}
    a.indices, a.sources = {3: (0, 1)}, [0, 1]
    b.rows.append(a.combined(0, 1))
    cond = SimpleNamespace(need=set(), ban=set(), drop=0, raised=set(), paid={}, perfect=set())
    check(not a.transfer(cond) and not a.prove(cond, 3), "missed compatible option")
    cond.ban, cond.drop = {12}, 8
    check(a.transfer(cond) == 1 and a.prove(cond, 3), "missed ban")
    check(b.rows[3] == (((1, 2), (2, 1)), 0), "shared site was charged once")
    verify_primal(b, cond, terms({1: UNIT//2}))
    for bad in ["-", terms({1: UNIT//2-1}), terms({1: UNIT//2+1}), terms({4: UNIT})]:
        rejects(lambda: verify_primal(b, cond, bad), "altered weak point")
    edges = [(0, 1), (0, 2), (1, 2)]
    check(not triangles(edges[:2]) and triangles(edges) == [(0, 1, 2)], "clique test")
    check(all(a.conflict(cond, *e) for e in edges), "invalid triangle")
    face = cut(a, (0, 1, 2))
    check(face == (((1, 2), (2, 1), (3, 1)), 2), "bad triangle")
    num, den = pack(b, cond, {4: DEN}, [face])
    row = dict(numerator=num, denominator=den, strict=1, packing=terms({4: DEN}))
    check(verify(b, cond, row, 4, [face]), "missing strict verdict")
    for bad in [dict(numerator=num+1), dict(denominator=den-1), dict(strict=0),
                dict(packing=terms({4: DEN+1})), dict(packing="4=1,4=1")]:
        rejects(lambda: verify(b, cond, row | bad, 4, [face]), "altered price")
    rejects(lambda: verify(b, cond, row, 4), "missing clique")
    # The exact endpoint is insufficient to exclude.
    equal = dict(numerator=628*DEN, denominator=DEN, strict=0, packing=terms({3: DEN}))
    check(not verify(b, cond, equal, 4), "non-strict exclusion")
    rejects(lambda: verify(b, cond, equal, 3), "projection used in control")
    cond.ban, cond.drop, cond.raised = set(), 0, set()
    rejects(lambda: verify(b, cond, equal, 4), "expired ban")
    check(not a.prove(cond, 3), "literal cache survived a sign change")
    # Every two events share a choice, but no common triple exists.
    # Adding ab to the third event restores a common choice.
    other = Atlas.__new__(Atlas)
    other.b, other.masks = b, a.masks
    other.groups = {0: [1, 2], 1: [1, 4], 2: [2, 4]}
    check(find(other, cond, {})[0] == [(0, 1, 2)], "missed triple")
    literal(other, cond, (0, 1, 2))
    other.groups[2].append(1)
    check(not find(other, cond, {})[0], "missed shared support")
    print("Signed options, shared capacity, triple, strict boundary and twelve mutations passed")


if __name__ == "__main__":
    example()
