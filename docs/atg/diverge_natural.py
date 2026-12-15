"""Partial histories of losing-root pair support on the earlier natural panel.

Rebuild the prefix predictions and compressed views before loading any labels.
The budgeted memory experiment retains chosen columns of each binary symmetric
support matrix. It uses no value imputed for a contact absent from the archive.
"""

import argparse
import csv
import hashlib
import json
from collections import Counter
from fractions import Fraction
from itertools import combinations, permutations
from pathlib import Path

import numpy as np
from flow_natural import CASES, Frame, forecast, ids, price, roster
from geo_natural import expected
from qualify_joint import table

PIN = "994151cfa20258ab6283e9b82d25e080600aeb2a9525411c79e4c43b6d4e528d"
JOBS = [
    ("H", "FH", "FHB", "flat"),
    ("H", "HB", "FHB", "direct"),
    ("H", "FH", "FHB", "live"),
    ("H", "HB", "FHB", "live"),
    ("FH", "FHB", "FHBX", "live"),
    ("HB", "FHB", "FHBX", "live"),
    ("FHB", "FHBX", "FHBXY", "live"),
]
BUDGETS = (2, 4, 8, 16)
SEEDS = 8


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(base, name, pins):
    path = base / name
    if digest(path) != pins[name]:
        raise ValueError(f"changed {name}")
    return path.read_text()


def matrix(graph):
    labels = sorted({i for t in graph.strict for i in t})
    index = {a: j for j, a in enumerate(labels)}
    v = np.zeros((len(graph.rows), len(index), len(index)), bool)
    for k, node in enumerate(sorted(graph.rows)):
        for t in graph.rows[node]:
            if len(t) == 2:
                a, b = map(index.get, t)
                v[k, a, b] = v[k, b, a] = True
    assert all(
        v.any(axis=0).sum(axis=1)[i] == graph.degree[a] for a, i in index.items()
    )
    return index, v


def top(values, k):
    """Keep the entire boundary eigenspace, rejecting numerical zeros."""
    a = np.abs(values)
    cut = np.sort(a)[-min(k, len(a))]
    return (a > 1e-9) & (a >= cut - 1e-9)


def low_rank(a, k):
    w, u = np.linalg.eigh(a.astype(float))
    valid = top(w, k)
    return (u[:, valid] * w[valid]) @ u[:, valid].T


def retain(a):
    """All selection uses the old graph alone, in old mark order."""
    n = a.shape[1]
    aggregate = a.any(axis=0)
    by_degree = np.argsort(-aggregate.sum(axis=1), kind="stable")
    uncovered = aggregate.copy()
    by_cover = []
    while uncovered.any():
        i = int(np.argmax(uncovered.sum(axis=1)))
        by_cover.append(i)
        uncovered[i, :] = False
        uncovered[:, i] = False
    complete = by_cover + [i for i in by_degree if i not in by_cover]
    x = a.transpose(1, 0, 2).reshape(n, -1).astype(float)
    gram = x @ x.T
    w, u = np.linalg.eigh(gram)
    yield "ids", []
    yield "bits", []
    for k in BUDGETS:
        leverage = np.sum(u[:, top(w, k)] ** 2, axis=1)
        yield "degree", list(by_degree[:k])
        yield "cover", complete[:k]
        yield "leverage", list(np.argsort(-np.round(leverage, 10), kind="stable")[:k])
        for seed in range(SEEDS):
            yield (
                f"random{seed}",
                list(np.random.default_rng(81490 + seed).permutation(n)[:k]),
            )
    yield "full_cover", by_cover


def compress(a, selected):
    """Columns plus active vertices of the unobserved induced graph."""
    keep = np.zeros(a.shape[1], bool)
    keep[selected] = True
    measured = keep[None, :] | keep[:, None]
    columns = a & measured
    residual = a & ~measured
    active = residual.any(axis=2)
    return columns, active


def restore(columns, active, selected):
    """Hard interval and a heuristic Nyström point within it."""
    n = columns.shape[1]
    possible = (active[:, :, None] & active[:, None, :]) & ~np.eye(n, dtype=bool)
    lo = columns | (possible & (active.sum(axis=1)[:, None, None] == 2))
    hi = columns | possible
    estimate = lo.copy()
    if selected:
        c = columns[:, :, selected].astype(float)
        w = c[:, selected, :]
        approximated = (
            c @ np.linalg.pinv(w, rcond=1e-10, hermitian=True) @ c.transpose(0, 2, 1)
        )
        assert np.allclose(approximated, approximated.transpose(0, 2, 1))
        estimate |= hi & (np.round(approximated, 10) > 0.5)
    return lo, hi, estimate


def estimate_rows(prev, cur, roster_pairs):
    """Price only wholly comparable live pairs. No future eligibility filter."""
    index, a = matrix(prev)
    old = sorted(prev.rows)
    union = sorted(set(prev.rows) & set(cur.rows))
    roots = [old.index(k) for k in union]
    # The all-zero sentinel is for a known, inactive mark only.
    current = []
    prior = []
    positions = []
    for j, (t, r) in enumerate(roster_pairs):
        matched = prev.match(cur, t)
        if matched is None:
            continue
        i, k = matched
        prior.append((index.get(i, len(index)), index.get(k, len(index))))
        active = cur.response(t).m
        current.append([key in active for key in union])
        positions.append(j)
    if not positions:
        return
    i, j = np.array(prior).T
    now = np.array(current, dtype=bool)

    def query(b):
        return np.pad(b, ((0, 0), (0, 1), (0, 1)))[np.array(roots)[:, None], i, j].T

    exact = (now ^ query(a)).sum(axis=1)
    assert exact.tolist() == [roster_pairs[k][1]["turnover"] for k in positions]
    marks = list(index)
    r, n, _ = a.shape
    bits = (n - 1).bit_length()
    sparse = len(prev.strict) * (2 * bits + r)
    for rule, chosen in retain(a):
        k = len(chosen)
        columns, residual = compress(a, chosen)
        if rule == "ids":
            # The active-ID set is common side information in all designs.
            residual[:] = True
        low, high, guess = restore(columns, residual, chosen)
        assert not np.any((low & ~a) | (a & ~high) | (low & ~guess) | (guess & ~high))
        lo, hi, g = map(query, [low, high, guess])
        mandatory = ((now & ~hi) | (~now & lo)).sum(axis=1)
        permitted = ((now & ~lo) | (~now & hi)).sum(axis=1)
        estimated = (now ^ g).sum(axis=1)
        assert np.all(
            (mandatory <= exact)
            & (exact <= permitted)
            & (mandatory <= estimated)
            & (estimated <= permitted)
        )
        if rule == "full_cover":
            assert np.array_equal(low, a) and np.array_equal(high, a)
        # One bit per residual vertex per root and cross-column incidence;
        # skip diagonals, mirrored cells, selected residual flags.
        packed = k * bits + r * ((n - k) + k * (n - k) + k * (k - 1) // 2)
        yield {
            "rule": rule,
            "k": k,
            "marks": ids(marks[c] for c in chosen),
            "vertices": n,
            "roots": r,
            "edges": len(prev.strict),
            "sparse_bits": sparse,
            "packed_bits": 0 if rule == "ids" else packed,
            "dictionary_bits": n * (len(prev.edges) - 1).bit_length(),
            "false_positive": int((guess & ~a).sum() // 2),
            "false_negative": int((~guess & a).sum() // 2),
            "positions": positions,
            "exact": exact.tolist(),
            "lower": mandatory.tolist(),
            "upper": permitted.tolist(),
            "midpoint": (permitted + mandatory).tolist(),
            "nystrom": estimated.tolist(),
        }


def profile(a):
    # A packed root mask per neighbor. Skip the queried contacts themselves.
    assert len(a) <= 8
    return np.packbits(a, axis=0, bitorder="little")[0]


def classes(cur, t, index, b, classes):
    """Canonical integer context, invariant to endpoint and partner names."""
    prices = []
    degree = []
    contextual = []
    rooted = []
    for order in permutations(t):
        values = tuple(
            tuple(r.get((i,), r[()]) for i in order)
            + tuple(price(r, p) for p in combinations(order, 2))
            for _, r in sorted(cur.rows.items())
        )
        count = tuple(cur.degree[i] for i in order)
        partners = tuple(
            sorted(
                tuple(int(b[index[i], j]) if i in index else 0 for i in order)
                for p, j in index.items()
                if p not in t
            )
        )
        prices.append(values)
        degree.append((values, count))
        per_root = tuple(
            tuple(int(((b[index[i]] >> k) & 1).sum()) for k in range(len(cur.rows)))
            if i in index
            else ()
            for i in order
        )
        rooted.append((values, count, per_root))
        contextual.append((values, count, per_root, partners))
    signatures = [
        min(prices),
        (min(prices), sum(cur.degree[i] for i in t)),
        min(degree),
        min(rooted),
        min(contextual),
    ]
    return [d.setdefault(s, len(d)) for d, s in zip(classes, signatures, strict=True)]


def twins(cur):
    """Transposition automorphisms of all root-wise optional prices to degree two."""
    contacts = sorted(cur.singles | cur.degree.keys())
    singles = {
        i: tuple(row.get((i,), row[()]) for row in cur.rows.values()) for i in contacts
    }
    paths = {i: {} for i in contacts}
    for r, row in cur.rows.items():
        for pair, value in row.items():
            if len(pair) == 2:
                a, b = pair
                paths[a][r, b] = value
                paths[b][r, a] = value
    classes = {}
    for i in contacts:
        classes[i] = i
        for j in contacts:
            if j == i:
                break
            if singles[i] != singles[j]:
                continue
            if {key: v for key, v in paths[i].items() if key[1] != j} == {
                key: v for key, v in paths[j].items() if key[1] != i
            }:
                classes[i] = classes[j]
                break
    return classes


def factors(prev, cur, mode):
    index, a = matrix(cur)
    b = profile(a)
    projections = [np.stack([low_rank(v, k) for v in a]) for k in (2, 4)]
    prior_index, prior_a = matrix(prev)
    old_active = prior_a.any(axis=2)
    before = sorted(prev.rows)
    following = sorted(cur.rows)
    prior_neighbor = [cur.edges[i] in prev.keys for i in index]
    groups = [{} for _ in range(5)]
    classes_by_mark = twins(cur)
    result = []
    for t in roster(cur, mode):
        row = forecast(prev, cur, t)
        old = {i: prev.keys[cur.edges[i]] for i in t if cur.edges[i] in prev.keys}
        old_active_ids = [i for i in old.values() if i in prior_index]
        node = cur.response(t)
        valid = [j for j, k in enumerate(following) if k in node.m]
        pair, mixed, epochs, rooted, context = classes(cur, t, index, b, groups)
        # Empty neighborhoods have no strict co-supporting root.
        raw = novel = supply = 0
        for j in valid:
            q = a[j, [index[i] for i in t]]
            extra = q.all(axis=0)
            raw += int(extra.sum())
            novel += int((extra & ~np.array(prior_neighbor)).sum())
            supply += int(q.sum())
        scores = []
        for projection in projections:
            p = max(
                (
                    min(
                        projection[j, index[i], index[k]] for i, k in combinations(t, 2)
                    )
                    for j in valid
                ),
                default=0.0,
            )
            scores.append(round(float(p), 10))
        hits = (
            sum(
                bool(
                    k in prev.rows
                    and len(old) == len(old_active_ids)
                    and all(
                        old_active[before.index(k), prior_index[v]]
                        for v in old_active_ids
                    )
                )
                for k in node.m
            )
            if old_active_ids
            else 0
        )
        row.update(
            known=len(old),
            new=len(t) - len(old),
            partial=int(0 < len(old) < len(t)),
            active=len(old_active_ids),
            surviving=hits,
            covers_known=int(len(old) > 0 and len(old) == len(old_active_ids)),
            common=raw,
            novel=novel,
            supply=supply,
            rare=-supply,
            spec2=scores[0],
            spec4=scores[1],
            residual2=-scores[0],
            residual4=-scores[1],
            pair_class=pair,
            sum_class=mixed,
            degree_class=epochs,
            root_class=rooted,
            context_class=context,
            spectral_class=ids([context])
            + "/"
            + "/".join(str(round(v, 9) + 0.0) for v in scores),
            twin_class=ids(classes_by_mark[i] for i in t),
            inactive=len(old) - len(old_active_ids),
        )
        result.append((t, row))
    return result


def static(rows, tag):
    keys = [
        "",
        "votes",
        "repeated",
        "sum_gains",
        "degree",
        "sparse",
        "directed",
        "common",
        "rare",
        "repeated sparse",
        "repeated degree",
        "repeated rare",
        "repeated common",
        "repeated supply",
        "repeated spec2",
        "repeated spec4",
        "repeated residual2",
        "repeated residual4",
        "repeated sparse spec2",
        "repeated sparse residual2",
        "repeated sparse common",
        "votes sparse",
        "votes directed",
        "votes spec2",
        "votes residual2",
        "votes common",
        "votes broad_margin",
        "partial",
        "inactive",
        "repeated inactive",
        "repeated active",
        "known",
        "new",
        "surviving",
        "repeated novel",
        "repeated partial",
        "repeated sparse partial",
    ]
    for criterion in keys:
        yield {"job": tag, **expected(rows, criterion.split())}


def aliases(rows, tag):
    for r in rows:
        r["active_context"] = (r["context_class"], r["known"], r["active"])
    for layer in [
        "pair_class",
        "sum_class",
        "degree_class",
        "root_class",
        "context_class",
        "spectral_class",
        "active_context",
        "twin_class",
    ]:
        counts = Counter(r[layer] for r in rows)
        wins = Counter(r[layer] for r in rows if r["extensions"])
        purity = [
            {
                "rate": Fraction(wins[r[layer]], counts[r[layer]]),
                "extensions": r["extensions"],
            }
            for r in rows
        ]
        result = expected(purity, ["rate"])
        yield {
            "job": tag,
            "layer": layer,
            "classes": len(counts),
            "mixed": sum(0 < wins[c] < n for c, n in counts.items()),
            "tied_contrasts": sum(wins[c] * (n - wins[c]) for c, n in counts.items()),
            "ceiling": result["auc"],
            "at10": result["at10"],
            "at64": result["at64"],
        }


def reconstruction(key, rows, view):
    fields = ["exact", "lower", "upper", "midpoint", "nystrom"]
    features = {k: v for k, v in view.items() if k not in fields + ["positions"]}
    sample = []
    for j, k in enumerate(view["positions"]):
        row = rows[k]
        if row["extensions"] is None:
            continue
        sample.append(
            {**{f: view[f][j] for f in fields}, "extensions": row["extensions"]}
        )
    if not sample:
        return
    for field in fields:
        result = expected(sample, [field])
        cert = sum(r["upper"] == r["lower"] for r in sample)
        errors = sum(
            r[field] != r["exact"] * (2 if field == "midpoint" else 1) for r in sample
        )
        yield {"job": key, **features, "certified": cert, "errors": errors, **result}


def assemble(base, out, pins):
    def load(tag):
        return json.loads(read(base, tag + ".json", pins))

    frames = {}
    feature = []
    view = []
    dseries = []
    for case in CASES:
        snapshots = load(case)
        assert len(snapshots) == 16
        graphs = [Frame(x) for x in snapshots]
        dseries.append(
            {
                "case": case,
                "steps": len(graphs),
                "commits": len({s["commit"] for s in snapshots}),
                "marks": max(len(g.edges) for g in graphs),
                "roots": max(len(g.rows) for g in graphs),
                "singletons": sum(len(g.singles) for g in graphs),
                "pairs": sum(len(g.strict) for g in graphs),
            }
        )
    table(out / "dseries.tsv", dseries)
    for a, b, c, mode in JOBS:
        for name in [a, b]:
            if name not in frames:
                frames[name] = Frame(load(name))
        prev, cur = frames[a], frames[b]
        data = factors(prev, cur, mode)
        tag = f"{a}-{b}-{c}-{mode}"
        feature.append((tag, [r for t, r in data]))
        if mode == "live":
            view.append((tag, list(estimate_rows(prev, cur, data))))
    for filename, collection in [("prefix.json", feature), ("memory.json", view)]:
        with (out / filename).open("x") as f:
            json.dump(
                dict(collection),
                f,
                separators=(",", ":"),
                sort_keys=True,
                allow_nan=False,
            )
    return dict(feature), dict(view)


def run(base, out):
    if digest(base / "SHA256SUMS") != PIN:
        raise ValueError("unrecognized historical archive")
    pins = {
        name: h
        for h, name in (
            r.split("  ", 1) for r in (base / "SHA256SUMS").read_text().splitlines()
        )
    }
    out.mkdir(exist_ok=True, parents=True)
    data, views = assemble(base, out, pins)
    # Archived outcomes are keyed by both prefix and target, never by row position.
    reference = csv.DictReader(
        read(base, "report/predictions.tsv", pins).splitlines(), delimiter="\t"
    )
    lookup = {
        ("-".join(r[k] for k in ["before", "source", "target", "mode"]), r["marks"]): r
        for r in reference
    }
    static_rows = []
    alias_rows = []
    memory = []
    masks = []
    for tag, raw in data.items():
        for r in raw:
            trial = lookup.pop((tag, r["marks"]))
            for field in ["degree", "votes", "history", "turnover", "price_owners"]:
                assert trial[field] == ("" if r[field] is None else str(r[field]))
            r["extensions"] = (
                int(trial["extensions"])
                if trial["target_status"] == "available"
                else None
            )
        for n in sorted({r["known"] for r in raw}):
            linked = [r for r in raw if r["known"] == n]
            masks.append(
                {
                    "job": tag,
                    "previous_endpoints": n,
                    "forecast": len(linked),
                    "available": sum(r["extensions"] is not None for r in linked),
                    "positive": sum(bool(r["extensions"]) for r in linked),
                }
            )
        rows = [r for r in raw if r["extensions"] is not None]
        static_rows.extend(static(rows, tag))
        alias_rows.extend(aliases(rows, tag))
        for obs in views.get(tag, []):
            memory.extend(reconstruction(tag, raw, obs))
    assert not lookup
    for key, rows in [
        ("masks", masks),
        ("static", static_rows),
        ("aliases", alias_rows),
        ("retention", memory),
    ]:
        table(out / (key + ".tsv"), rows)


def test():
    # Exhaust every four-vertex graph and retained landmark set.
    n = 4
    edges = list(combinations(range(n), 2))
    for mask in range(1 << len(edges)):
        v = np.zeros((1, n, n), bool)
        for i, (a, b) in enumerate(edges):
            if (mask >> i) & 1:
                v[0, a, b] = v[0, b, a] = True
        for m in range(1 << n):
            selected = [i for i in range(n) if (m >> i) & 1]
            lower, upper, estimate = restore(*compress(v, selected), selected)
            assert not np.any(
                (lower & ~v) | (v & ~upper) | (lower & ~estimate) | (estimate & ~upper)
            )
            if len(selected) >= n - 2:
                assert np.array_equal(lower, upper)
    assert np.allclose(low_rank(np.array([[0, 1], [1, 0]]), 1), [[0, 1], [1, 0]])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, nargs="?")
    parser.add_argument("out", type=Path, nargs="?")
    args = parser.parse_args()
    test()
    if args.archive or args.out:
        if not (args.archive and args.out):
            parser.error("provide both archive and output")
        run(args.archive, args.out)


if __name__ == "__main__":
    main()
