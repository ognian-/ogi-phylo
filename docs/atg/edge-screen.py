"""Read-only replay of the archived rooted NNI panel, Python 3.11+.

Run with python3 -B docs/atg/edge-screen.py [path/to/ogi-phylo-results].
The reference scripts and scientific inputs are pinned before use.
"""

import hashlib
import json
import runpy
import sys
from collections import Counter
from pathlib import Path


def verified(path, expected):
    if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        raise ValueError(f"Digest mismatch for {path}")
    return path


def mismatch(x, y, full):
    """Bitset of original sites with a unit penalty across this edge."""
    return full ^ ((x[0] & y[0]) | (x[1] & y[1]) | (x[2] & y[2]) | (x[3] & y[3]))


def capacity(old, new, opposite, baseline, full):
    # q = mismatch(new, opposite) - baseline + 1[new minus old nonempty].
    # q is 0, 1 or 2. Store threshold bitsets rather than integer vectors.
    after = mismatch(new, opposite, full)
    added = 0
    for a, b in zip(old, new):
        added |= b & ~a
    positive = (after & ~baseline) | (added & ~(baseline & ~after))
    double = after & ~baseline & added
    return positive, double, after


def replay(tree, prepare, nni, sparse_support, best_additive, control):
    w = tree.score(tree.profiles[tree.root], tree.reference)
    exteriors, _, _, _, edits = prepare(tree, nni)
    disjoint, nested, _ = sparse_support(edits, tree)
    separate = {(i, j) for i, j, *_ in disjoint}
    stronger = best_additive(tree, edits, separate, w)["score"]
    counts = Counter()
    # Data used by the screens are functions of one singleton and one fixed cut.
    # No joint lookup is needed. A two-sided price is computed for validation.
    singles = {}
    projected = set()

    def edge(cut, edit, inside, outside):
        key = (cut, edit.id, inside)
        if key in singles:
            return singles[key]
        old_inside, old_outside = tree.profiles[cut], exteriors[cut]
        x, y = (old_inside, old_outside) if inside else (old_outside, old_inside)
        if inside:
            new = edit.changes[cut]
        elif outside is None:
            new = edit.new_exteriors[cut]
        else:
            parent = tree.parent[cut]
            new = tree.fold_profiles(
                [exteriors[parent]]
                + [
                    edit.changes[k] if k == outside else tree.profiles[k]
                    for k in tree.children[parent]
                    if k != cut
                ]
            )
            counts["projected_exteriors"] += 1
        assert tree.score(new, y) == edit.q
        old_penalty = mismatch(x[1], y[1], tree.full)
        result = new, old_penalty, capacity(x[1], new[1], y[1], old_penalty, tree.full)
        singles[key] = result
        return result

    def audit(cut, a, b, overlap, expected, outside=None):
        x1, p00, (u1, u2, p10) = edge(cut, a, True, None)
        additive = a.q + b.q - w
        margin = additive - min(a.q, b.q, w)
        if outside is not None:
            # First bound at the two original children, before any projection.
            _, _, (r1, r2, _) = edge(outside, b, True, None)
            direct = (u1 & r1).bit_count() + (u2 & r2).bit_count()
            if direct > margin:
                projected.add((cut, b.id))
        y1, _, (v1, v2, p01) = edge(cut, b, False, outside)
        # Changes made on only one side contribute exactly zero.
        active = changed_sites(x1, tree.profiles[cut]) & changed_sites(y1, exteriors[cut])
        assert active.bit_count() <= overlap
        cap = (u1 & v1).bit_count() + (u2 & v2).bit_count()
        if outside is None:
            direct = cap
        signed = (
            (p10 & active).bit_count() + (p01 & active).bit_count() - (p00 & active).bit_count()
        )
        # Exact two-sided check, held back from the screens.
        p11 = mismatch(x1[1], y1[1], tree.full)
        gain = signed - (p11 & active).bit_count()
        assert additive - gain == expected == tree.score(x1, y1)
        assert gain <= direct <= 2 * overlap
        assert gain <= min(cap, signed) <= cap <= 2 * active.bit_count()
        counts["direct"] += direct > margin
        counts["intersect"] += direct > 0
        counts["entries"] += direct
        counts["old_entries"] += overlap
        counts["hybrid"] += min(cap, signed, direct) > margin
        counts["stronger_old"] += 2 * overlap > additive - stronger
        counts["stronger_direct"] += direct > additive - stronger
        counts["stronger_hybrid"] += min(cap, signed, direct) > additive - stronger
        counts["stronger_win"] += expected < stronger
        counts["support"] += 1
        counts["old"] += 2 * overlap > margin
        counts["edge"] += 2 * active.bit_count() > margin
        counts["positive"] += cap > margin
        counts["signed"] += signed > margin
        counts["both"] += min(cap, signed) > margin
        counts["strict"] += gain > margin
        counts["joint_only"] += expected < w <= min(a.q, b.q)

    for (i, j, parent, da, db), overlap in disjoint.items():
        a, b = edits[i], edits[j]
        if da not in a.changes:
            da, db = db, da
        # The old sparse index uses two child masks at a junction.
        # Move the separator to the child of the lower numbered edit.
        assert da in a.changes and db in b.changes
        changed = {da: a.changes[da], db: b.changes[db]}
        reference = tree.fold_profiles(
            [changed.get(k, tree.profiles[k]) for k in tree.children[parent]]
        )
        audit(da, a, b, overlap, tree.score(reference, exteriors[parent]), db)
    for (i, j, donor), overlap in nested.items():
        a, b = edits[j], edits[i]
        audit(donor, a, b, overlap, tree.score(a.changes[donor], b.new_exteriors[donor]))
    ref = control["groups"]["all"]
    assert w == control["baseline"] and counts["support"] == ref["support"]
    assert counts["old_entries"] == ref["support_sites"]
    assert counts["old"] == ref["nonadditive_bound_leaves_price_open"]
    assert counts["joint_only"] == ref["pure_joint"]
    assert counts["strict"] == control["groups"]["overlap"]["gain_beyond_singletons"]
    counts["needed"] = len(projected)
    return counts


def changed_sites(x, y):
    diff = 0
    for a, b in zip(x[1], y[1]):
        diff |= a ^ b
    return diff


def small_check():
    """Exhaustively check all 15^4 nonempty mask quadruples at one edge."""
    from itertools import product

    def planes(mask):
        return tuple((mask >> bit) & 1 for bit in range(4))

    for x, x1, y, y1 in product(map(planes, range(1, 16)), repeat=4):
        p00 = mismatch(x, y, 1)
        u1, u2, p10 = capacity(x, x1, y, p00, 1)
        v1, v2, p01 = capacity(y, y1, x, p00, 1)
        gain = p10 + p01 - p00 - mismatch(x1, y1, 1)
        assert gain <= (u1 & v1) + (u2 & v2)
        assert not u2 or u1
        assert not v2 or v1


def main(root):
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    small_check()
    if root is None:
        print("All 50,625 one-edge mask checks passed")
        return
    studies = root / "grammar-adaptive-strategy.lPckYhw3"
    plan = json.loads(
        verified(
            studies / "interaction-plan.json",
            "8fbdd4add1234801ece3781abda786f5a5ee1c0443681d1eaf27ee1ca9917ba7",
        ).read_bytes()
    )
    controls = json.loads(
        verified(
            studies / "interaction-results.json",
            "ba9e5b572f2b06687db45f815ea85bb7a5b535713adda27131367f422ea34ac3",
        ).read_bytes()
    )

    def archive(item):
        return verified(
            root / Path(item["path"]).relative_to("/home/ogi-agent/github/ogi-phylo-results"),
            item["sha256"],
        )

    archive(plan["script"])
    sparse = runpy.run_path(
        str(
            verified(
                studies / "interaction-sparse.py",
                "d2acbf488cb6f3e14a8bb9c788313038d61e5eaedd52b43c718135bee3f865d2",
            )
        )
    )
    scout = runpy.run_path(str(archive(plan["scout"])))
    native = runpy.run_path(str(archive(plan["checker"])))["Native"]
    fields = [
        "support",
        "old",
        "direct",
        "edge",
        "positive",
        "signed",
        "both",
        "hybrid",
        "strict",
        "joint_only",
        "projected_exteriors",
        "needed",
        "intersect",
        "old_entries",
        "entries",
        "stronger_old",
        "stronger_direct",
        "stronger_hybrid",
        "stronger_win",
    ]
    print("dataset stage", *fields)
    overall = Counter()
    for entry, control in zip(plan["starts"], controls["runs"], strict=True):
        assert all(entry[k] == control[k] for k in ("dataset", "stage"))
        observations = native(archive(entry["observations"]))
        graph = native(
            archive(entry["witness"]),
            names=observations.names,
            reference=observations.ref,
            refid=observations.refid,
        )
        assert graph.leaves == observations.leaves and not graph.record_differences()
        counts = replay(
            scout["Tree"](graph),
            sparse["MODULE"]["prepare"],
            scout["NNI"],
            sparse["local_support"],
            sparse["best_additive"],
            control,
        )
        print(entry["dataset"], entry["stage"], *(counts[k] for k in fields), flush=True)
        overall.update(counts)
    print("total all", *(overall[k] for k in fields))


if __name__ == "__main__":
    directory = (
        Path(sys.argv[1])
        if len(sys.argv) > 1
        else Path(__file__).resolve().parents[3] / "ogi-phylo-results"
    )
    main(None if sys.argv[1:] == ["--small"] else directory)
