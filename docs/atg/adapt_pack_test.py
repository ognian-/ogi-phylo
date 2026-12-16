"""Two independent four-cell triangles close a fractional packing gap."""

import sys
import tempfile
from fractions import Fraction
from pathlib import Path
from types import SimpleNamespace

import adapt_pack as pack
from repl import binary_shapes, load_fixture, receipt, require, score_tree
from shell_replay import invoke, verify


def reference_conflict():
    """Only UA supplies AA, and the extra named observation introduces G."""
    obs = {"0": b"AC", "1": b"CA", "2": b"CC", "3": b"GG"}
    x = SimpleNamespace(
        leaves=4, static=[("1 3", "1 2 2 2 3 4"), ("1 3", "0 2 2 2 3 4")]
    )
    columns = pack.masks(x)
    rows = {}
    pack.separate(columns, x.leaves, rows, {}, 101, 2, pairs=True)
    key = "q", ((0, 1, 2, 3), ((1, 1), (2, 1)))
    require(rows == {key: ({1: 1, 2: 1}, 1)}, rows)
    best = min(score_tree(t, obs, b"AA")[0] for t in binary_shapes(tuple(obs)))
    require(best == 5, best)
    covered = {}
    pack.separate(columns, x.leaves, covered, {1: 0.5, 2: 0.5}, 101, 2, pairs=True)
    require(not covered, covered)


def check(binary, path):
    ref = b"AAAAAA"
    obs = [b"CCAAAA", b"CACAAA", b"ACCAAA", b"AAACCA", b"AAACAC", b"AAAACC"]
    leaves = {str(i): row for i, row in enumerate(obs)}
    trees = list(binary_shapes(tuple(leaves)))
    best = min(score_tree(t, leaves, ref)[0] for t in trees)
    require(len(trees) == 945 and best == 10, best)
    load_fixture(path / "source.pb", ref, leaves, [tuple(leaves)])
    raw, _ = invoke(binary, path, "certify", "topology_certify(S,50000,67108864,10000)")
    static = [
        ("1 2", " ".join(f"{r} 2" for r, b in enumerate(col) if b == ord("C")))
        for col in zip(*obs, strict=True)
    ]
    x = SimpleNamespace(base=6, leaves=6, static=static)
    bank = {}
    cliques = pack.separate(pack.masks(x), x.leaves, bank, {}, 101, 2)
    require(sorted(cliques) == [[1, 2, 3], [4, 5, 6]], cliques)
    for kind, mass, count, value in [
        ("q", Fraction(1, 2), 6, 9),
        ("g", Fraction(1), 2, 10),
    ]:
        masses = {k: mass for k in bank if k[0] == kind}
        require(len(masses) == count, masses)
        # 1/2 paid per site is feasible on every edge alone, and misses each triangle.
        for k in masses:
            a, h = bank[k]
            require((sum(a.values()) == 2 * h) == (kind == "q"), (a, h))
        obj = pack.proposal(x, bank, masses, value)
        frame = pack.native_hybrid.attach(raw, obj)
        (path / "proof.txt").write_text(frame)
        h, _ = receipt(frame)
        result, _ = verify(binary, path, proof="proof.txt", name=kind)
        audited = pack.response_proof.audit(path / "source.pb", path / "proof.txt")
        require(
            h["hybrid_lower"] == value
            and result["lower_bound"] == audited["lower"] <= best,
            h,
        )
        require(int(audited["total"]) == value, audited)
        print(kind, value, "full bound", audited["lower"], "optimum", best)
    require(pack.prove_point(bank, x.base, {1: 1, 2: 1, 4: 1, 5: 1}) == best, bank)
    try:
        pack.prove_point(bank, x.base, {1: 1, 4: 1, 5: 1})
    except ValueError:
        return
    raise AssertionError("infeasible integer witness accepted")


if __name__ == "__main__":
    reference_conflict()
    with tempfile.TemporaryDirectory() as d:
        check(Path(sys.argv[1]).resolve(), Path(d))
