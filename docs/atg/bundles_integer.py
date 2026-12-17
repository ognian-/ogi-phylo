"""Reconstruct the full d10 relaxation and search for an exact integer split proof."""

import argparse
import json
from collections import Counter
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

import active_parity as ap
import construct_records_bank as banks
import memory_parity_exchange as export
import memory_parity_merge as wire
import numpy as np
import reach_records as rr
from active_parity_project import Study, incidence
from active_parity_survivor import strengthen
from construct_records import encode, require, sha
from foundry_parity_round import round_pairs
from scipy.sparse import vstack

UNIT = 10**11
ORIGIN = "atg-foundry.uqqJNBeF/parity"


def problem(root, label=None):
    results = root.resolve().parents[1]
    old = results / ORIGIN
    path, label = (Path(label).parent, Path(label).name) if label else (old, "join")
    args = SimpleNamespace(
        work=results / "atg-active.yHXtlBEJ/parity/retest-follow",
        results=results,
        binary=None,
    )
    s = Study(args)
    extra = json.loads((path / (label + ".json")).read_text())
    s.append([tuple(j) for j, v in extra], np.array([v for j, v in extra]))
    s.B = np.load(path / (label + ".npz"))["B"].copy()
    require(
        s.A.shape == (len(s.B), 1441) and s.bank.base == 375 and s.bank.sites == 667,
        "snapshot columns",
    )

    labels = strengthen(s)
    k = len(s.B)
    recipes = json.loads((path / (label + "-round.json")).read_text())
    _, p, k0 = wire.parse(s.path)
    require(k >= 251491 and len(recipes) >= 250, "bank prefix")
    for terms in recipes:
        require(
            terms
            and terms == sorted(set(terms))
            and all(0 <= i < k and not len(p) <= i < len(p) + len(k0) for i in terms),
            "parity recipe",
        )
    mat, rhs = round_pairs(s.A, s.B, incidence(recipes, k))
    A = vstack([s.A, mat], format="csr")
    B = np.r_[s.B, rhs]
    d = np.load(path / (label + "-round.npz"))
    require(np.array_equal(B, d["B"]), "rounded equality")
    require(
        A.dtype == np.int64
        and B.dtype == np.int64
        and A.sorted_indices().has_canonical_format,
        "integer coordinates",
    )
    bank = banks.Bank(s.bank.sites, s.bank.base, A, B, labels)
    if path == old and label == "join":
        prior = banks.decode((old / "join-623.point").read_bytes(), b"POINTS2")
        require(
            len(B) == 251741 and bank.verify(prior).tolist() == [623], "old ceiling"
        )
    return bank, s, recipes, d


def branch(b, goal, active, root_split=None, seconds=240):
    """Use LP proposals for a tree of strict bounds on all integer boxes."""
    h = ap.model(b)
    require(0 < seconds < np.inf, "positive solver budget")
    h.setOptionValue("time_limit", float(seconds))
    ap.add(h, b.rows[active], b.rhs[active])
    t = monotonic()
    lo = np.zeros(b.columns, dtype=np.int64)
    hi = np.full(b.columns, np.inf)

    def visit(path):
        nonlocal active
        for step in range(120):
            v, x, y = ap.solve(h, b)
            if v > goal + 1e-5:
                break
            gap = b.rhs - b.rows @ x
            ids = np.flatnonzero(gap > 1e-6)
            if not len(ids):
                break
            ids = ids[np.argsort(-gap[ids])[:96]]
            active = np.r_[active, ids]
            ap.add(h, b.rows[ids], b.rhs[ids])
        else:
            raise RuntimeError("separation budget exhausted")
        print(
            "solve",
            path,
            round(float(v), 8),
            step,
            len(active),
            round(monotonic() - t, 2),
            flush=True,
        )
        if v > goal + 1e-5:
            return sorted(
                [int(i), round(float(w) * UNIT)]
                for i, w in zip(active, y, strict=True)
                if w > 1.0e-11
            )
        frac = np.flatnonzero(abs(x - np.round(x)) > 1.0e-6)
        if not len(frac):
            pt = np.rint(x).astype(np.int64)
            require(b.verify(pt[None, :])[0] <= goal, "unresolved LP")
            raise Survivor(pt)
        j = int(min(frac, key=lambda j: abs(x[j] - int(x[j]) - 0.5)))
        if not path and root_split is not None:
            j = root_split
            require(j in frac, "root split")
        k = int(np.floor(x[j]))
        before = lo[j], hi[j]
        require(before[0] <= k < before[1], "split inside current domain")
        result = [j, k]
        for side in range(2):
            lo[j], hi[j] = (before[0], k) if not side else (k + 1, before[1])
            h.changeColBounds(j, lo[j], hi[j])
            result.append(visit(path + [(j, k, side)]))
            lo[j], hi[j] = before
            h.changeColBounds(j, *before)
        return result

    return visit([])


class Survivor(Exception):
    """A full-bank integer assignment found during branching."""


def terms(tree):
    if type(tree[0]) is int:
        return terms(tree[2]) | terms(tree[3])
    return {i for i, n in tree}


def assess(b, goal, tree):
    """Exact integer arithmetic independent of the dual simplex search."""
    cap = goal - b.base
    require(cap >= 0, "target")
    # Site sum <= cap implies every site <= cap. Each non-site coordinate
    # occurs negatively in a structural bridge summing a subset of sites.
    occurrence = set()
    for i in range(len(b.rhs)):
        a, z = b.rows.indptr[i : i + 2]
        js = b.rows.indices[a:z]
        vs = b.rows.data[a:z]
        if (
            len(js)
            and js[-1] >= b.sites
            and b.rhs[i] >= 0
            and (vs[js < b.sites] <= 1).all()
            and (vs[js >= b.sites] < 0).all()
        ):
            occurrence.update(map(int, js[js >= b.sites]))
        if len(occurrence) == b.columns - b.sites:
            break
    require(len(occurrence) == b.columns - b.sites, "occurrence bound")
    leaves = []

    def visit(t, path, low, high):
        if type(t[0]) is int:
            j, k, l, r = t
            require(
                0 <= j < b.columns and low.get(j, 0) <= k < high.get(j, cap), "split"
            )
            visit(l, path + "L", low, {**high, j: k})
            visit(r, path + "R", {**low, j: k + 1}, high)
            return
        load = Counter()
        total = b.base * UNIT
        indices = set()
        for i, n in t:
            require(0 <= i < len(b.rhs) and n > 0 and i not in indices, "weights")
            indices.add(i)
            total += int(b.rhs[i]) * n
            start, end = b.rows.indptr[i : i + 2]
            for k in range(start, end):
                load[int(b.rows.indices[k])] += int(b.rows.data[k]) * n
        credit = 0
        for j in range(b.columns):
            price = int(j < b.sites) * UNIT - load[j]
            credit += price * (low.get(j, 0) if price > 0 else high.get(j, cap))
        require(total + credit > goal * UNIT, "insufficient rational margin")
        leaves.append(
            {
                "route": path,
                "terms": len(t),
                "total": total,
                "credit": credit,
                "n": total + credit,
                "d": UNIT,
            }
        )

    visit(tree, "", {}, {})
    return leaves


def describe(recipe):
    op, d, count, *rest = recipe.split()
    if op == b"P":
        kind = "wcbmq"[int(d)]
        index = int(count)
        pairs = rest[1:]
        require(len(pairs) == 2 * int(rest[0]), "primitive width")
    else:
        require(op == b"K" and len(rest) == 2 * int(count), "cut width")
        kind = "g"
        index = int(d)
        pairs = rest
    out = f"kind={kind} index={index} n=0 d=1"
    if pairs:
        out += " terms=" + ",".join(
            f"{int(i)}:{int(m)}" for i, m in zip(pairs[::2], pairs[1::2], strict=True)
        )
    return out


def render(prior, prim, cuts, tree, index, goal):
    rows = [describe(t) for r, t in prim + cuts]
    n = len(rows)

    def visit(t):
        if type(t[0]) is int:
            j, k, left, right = t
            rows.append(f"kind=split index={j} k={k}")
            visit(left)
            visit(right)
        else:
            body = ",".join(f"{i}:{v}" for i, v in sorted((index[j], q) for j, q in t))
            rows.append(f"kind=leaf d={UNIT} terms={body}")

    visit(tree)
    lines = prior.splitlines(True)
    (begin,) = [i for i, l in enumerate(lines) if l.startswith("topology_certify S ")]
    (end,) = [i for i, l in enumerate(lines) if l.startswith("topology_certify_end S ")]
    h = dict(w.split("=", 1) for w in lines[begin].split()[2:])
    lower = goal + 1
    gap = int(h["upper_bound"]) - lower
    require(h["proof_version"] == "3" and gap >= 0, "prior")
    h.update(
        proof_version=6,
        hybrid_prior=h["lower_bound"],
        hybrid_lower=lower,
        hybrid_rows=len(rows),
        hybrid_nodes=len(rows) - n,
        lower_bound=lower,
        gap=gap,
        globally_optimal=int(gap == 0),
        status="bounded" if gap else "optimal",
    )
    lines[begin] = (
        "topology_certify S " + " ".join(f"{k}={v}" for k, v in h.items()) + "\n"
    )
    lines[end:end] = [
        f"topology_certify_hybrid S ordinal={i} {r}\n" for i, r in enumerate(rows)
    ]
    return "".join(lines)


def compact(root, out, b, s, recipes, tree, goal):
    h, prim, cuts = wire.parse(s.path)
    start = len(prim)
    old = start + len(cuts)
    end = len(b.rhs) - len(recipes)
    q = terms(tree)
    keep = {i for i in q if i < start or old <= i < end}
    groups = {}
    for i in sorted(q - keep):
        if i < old:
            recipe = cuts[i - start][1]
        else:
            ids = recipes[i - end]
            recipe = f"K 2 {len(ids)} ".encode() + b" ".join(
                f"{j} 1".encode() for j in ids
            )
        keep.update(map(int, recipe.split()[3::2]))
        groups[i] = recipe
    origin = ap.inputs(root.resolve().parents[1])
    raw = (origin / "prior.txt").read_text()
    n = int(raw.split(" weight_rows=")[1].split()[0])
    update = {}
    items = []
    rounded = []
    order = sorted(keep) + list(groups)
    index = {i: j for j, i in enumerate(order)}
    for i in sorted(keep):
        debit = int(b.rhs[i])
        if i < start and not prim[i][1].startswith(b"P 5 "):
            require(int(prim[i][0].split()[1]) == debit, "legacy debit")
            items.append(prim[i])
            continue
        support = s.keys[i]
        require(support not in update, "duplicate projection")
        weight = n + len(update)
        update[support] = debit
        items.append(
            (
                rr.record(dict.fromkeys(support, 1), debit).encode(),
                f"P 0 {weight} 0".encode(),
            )
        )
    for i, recipe in groups.items():
        row = b.rows[i]
        coeff = dict(zip(map(int, row.indices), map(int, row.data), strict=True))
        rounded.append(
            (rr.record(coeff, int(b.rhs[i])).encode(), wire.remap(recipe, index))
        )
    out.mkdir(exist_ok=True, parents=True)
    bank = out / "bank.txt"
    bank.write_bytes(export.encode(h, items, rounded))
    reduced = banks.load(bank)
    require(
        (reduced.rows - b.rows[order]).nnz == 0
        and np.array_equal(reduced.rhs, b.rhs[order]),
        "projection mismatch",
    )
    prior = rr.attach_weights(raw, update, n)
    (out / "prior.txt").write_text(prior)
    (out / "source.pb").write_bytes((origin / "source.pb").read_bytes())
    proof = render(prior, items, rounded, tree, index, goal)
    (out / "proof.txt").write_text(proof)
    (out / "mapping.json").write_bytes(
        encode(
            {
                "basis": order,
                "ordinary": len(items),
                "cuts": len(rounded),
                "added": len(update),
                "proof": sha(proof.encode()),
            }
        )
    )
    print(
        "prepared",
        len(items),
        len(rounded),
        len(update),
        sha(proof.encode()),
        flush=True,
    )


def run(a):
    b, s, recipes, d = problem(a.root, a.label)
    if a.points:
        results = []
        for path in a.points:
            pts = banks.decode(path.read_bytes(), b"POINTS2")
            slack = b.evaluate(pts)
            results.append(
                {
                    "path": path.name,
                    "sha256": sha(path.read_bytes()),
                    "cost": b.objective(pts).tolist(),
                    "rows": len(b.rhs),
                    "missed": (slack < 0).sum(axis=0).tolist(),
                    "minimum": slack.min(axis=0).tolist(),
                }
            )
        (a.root / (a.name + "-points.json")).write_bytes(encode(results))
        print(results, flush=True)
        return
    tree = a.root / (a.name + ".json")
    if a.tree:
        obj = json.loads(a.tree.read_bytes())
    else:
        try:
            obj = branch(b, a.goal, d["active"], a.split, a.seconds)
        except Survivor as found:
            (a.root / (a.name + ".point")).write_bytes(
                banks.wire(found.args[0][None, :])
            )
            print("full survivor", a.goal, flush=True)
            return
    leaves = assess(b, a.goal, obj)
    print("exact", leaves, flush=True)
    tree.write_bytes(encode(obj))
    (a.root / (a.name + "-bounds.json")).write_bytes(encode(leaves))
    compact(a.root, a.root / a.name, b, s, recipes, obj, a.goal)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--label")
    cli.add_argument("--name", default="compact")
    cli.add_argument("--goal", type=int, default=622)
    cli.add_argument("--split", type=int)
    cli.add_argument(
        "--seconds", type=float, default=240, help="Cumulative LP time limit"
    )
    cli.add_argument("--tree", type=Path)
    cli.add_argument(
        "--points",
        type=Path,
        nargs="+",
        help="Only check the listed POINTS2 vectors against the entire bank.",
    )
    run(cli.parse_args())
