"""Seal forecasts from one- or two-mark root prices, before reading larger-menu truth."""

from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations


@lru_cache(None)
def axis(key):
    return tuple(map(int, key.split(",")))


def combine(contexts, check, pairs):
    """Expand compatible branch-local packages through degree four."""
    base = min(g["base"] for g in contexts)
    best = {}
    estimates = {}
    tested = 0
    for g in contexts:
        gains = {k: v for k, v in g["gains"].items() if pairs or len(axis(k)) == 1}
        adj = defaultdict(set)
        if check:
            for a, b in g["compatible"]:
                if a in gains and b in gains:
                    adj[a].add(b)
                    adj[b].add(a)
        tax = g["base"] - base
        root = g["root"]
        ordered = sorted(gains, key=lambda k: (len(axis(k)), axis(k)))

        def expand(todo, chosen, used, total, gains=gains, tax=tax, root=root, adj=adj):
            nonlocal tested
            for i, tag in enumerate(todo):
                word = axis(tag)
                if len(used) + len(word) > 4:
                    break
                if any(c in used for c in word):
                    continue
                tested += 1
                seen = tuple(sorted(used + word))
                price = total + gains[tag]
                group = chosen + (tag,)
                if price > tax and price - tax > best.get(seen, 0):
                    best[seen] = price - tax
                    estimates[seen] = (root, group)
                if len(seen) < 4:
                    avail = todo[i + 1 :]
                    if check:
                        avail = [n for n in avail if n in adj[tag]]
                    expand(avail, group, seen, price)

        expand(ordered, (), (), 0)
    return best, estimates, tested


def proper(best, s):
    return max(
        (best.get(child, 0) for i in range(1, len(s)) for child in combinations(s, i)),
        default=0,
    )


def variants(contexts):
    from time import process_time

    result = {}
    for mode, pairs in (
        ("blind", True),
        ("single", False),
        ("disjoint", True),
        ("relocate", True),
    ):
        start = process_time()
        used = contexts
        if mode == "relocate":
            used = [{**x, "compatible": x["reattach"]} for x in contexts]
        best, plans, tested = combine(used, mode != "blind", pairs)
        strict = {s: g for s, g in best.items() if proper(best, s) < g}
        flat = {s for s in strict if not proper(best, s)}
        result[mode] = {
            "supports": [
                (s, g, s in flat, *plans[s]) for s, g in sorted(strict.items())
            ],
            "combinations": tested,
            "cpu": process_time() - start,
        }
    return result


def unfold(candidates, values):
    import numpy as np

    # Distinct-axis unfolding. Only the declared menu is weighted.
    n = len(candidates[0])
    ids = sorted(set().union(*candidates))
    cols = {a: i for i, a in enumerate(ids)}
    fibers = [
        [(s[:j] + s[j + 1 :], cols[a]) for j, a in enumerate(s)] for s in candidates
    ]
    rows = {
        s: i for i, s in enumerate(sorted({k for group in fibers for k, _ in group}))
    }
    m = np.zeros((len(rows), len(cols)))
    for group, w in zip(fibers, values, strict=True):
        for r, c in group:
            m[rows[r], c] = w
    u, s, v = np.linalg.svd(m, full_matrices=False)
    keep = (s > 1e-12) & (s >= s[1] - 1e-10 * max(1, s[0]))
    z = (u[:, keep] * s[keep]) @ v[keep]
    projected = [float(sum(z[rows[r], c] for r, c in group) / n) for group in fibers]
    degree = m.sum(axis=0)
    degrees = [float(sum(degree[c] for _, c in group)) for group in fibers]
    return (
        {
            "rank": int(keep.sum()),
            "singular": s.tolist(),
            "energy": float((s[keep] ** 2).sum() / max(1e-20, (s**2).sum())),
        },
        projected,
        degrees,
    )


def ranking(trial, variants, pilot, traces):
    scores = {"uniform": [0] * len(trial)}
    spectra = {}

    def add(name, values):
        # Normalize before converting potentially thousands of bits to binary64.
        m = max(values) or 1
        f = [x / m for x in values]
        spectra[name], projected, degrees = unfold(trial, f)
        scores[name] = values
        scores[name + "-degree"] = [round(x, 10) for x in degrees]
        scores[name + "-svd"] = [round(x, 10) for x in projected]

    from fractions import Fraction

    for name in ("single", "disjoint", "relocate"):
        selected = {tuple(s) for s, _, flat, *_ in variants[name]["supports"] if flat}
        add(name, [int(t in selected) for t in trial])
    frequency = Counter(a for r in traces for a in r)
    scores["trace_frequency"] = [sum(frequency[i] for i in t) for t in trial]
    add("trace_co_use", [sum(set(t) <= r for r in traces) for t in trial])
    add("feasibility", [int(pilot[t][1] > 0) for t in trial])
    add("multiplicity", [pilot[t][1] for t in trial])
    add("saving", [pilot[t][0] for t in trial])
    add(
        "mean",
        [Fraction(w, c) if c else Fraction() for w, c in (pilot[t] for t in trial)],
    )
    rank = {}
    for k, row in scores.items():
        levels = {w: i for i, w in enumerate(sorted(set(row), reverse=True))}
        rank[k] = [levels[w] for w in row]
    return {"spectra": spectra, "orders": rank, "trial": trial}


def main():
    import argparse
    import json
    from pathlib import Path
    from time import process_time

    from d1_contacts import DIGESTS, digest, dump

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    base = args.base
    out = args.out
    paths = [
        base / "pilot/sealed.json",
        out / "context-2.json",
        out / "pilot-options.json",
        out / "pilot-prices.json",
    ]
    traces, contexts, options, pilot = [json.loads(path.read_text()) for path in paths]
    assert tuple(traces["inputs"]) == tuple(contexts["inputs"]) == DIGESTS
    assert (
        traces["catalog_sha256"]
        == contexts["catalog_sha256"]
        == digest(base / "pilot/catalog.json")
    )
    assert options["context"] == digest(paths[1]) and pilot["options"] == digest(
        paths[2]
    )
    t = process_time()
    menus = variants(contexts["contexts"])
    at = process_time()
    coeffs = {tuple(s): (w, n) for s, w, n in pilot["rows"]}
    control = [set(r["contacts"]) for r in traces["proposals"]]
    ranks = {}
    for degree in (3, 4):
        trial = sorted(
            s
            for s, _, flat, *_ in menus["blind"]["supports"]
            if flat and len(s) == degree
        )
        assert set(trial) == {s for s in coeffs if len(s) == degree}
        ranks[degree] = ranking(trial, menus, coeffs, control)
        print(degree, len(trial), flush=True)
    file = out / "sealed.json"
    dump(
        file,
        {
            "inputs": DIGESTS,
            "sources": {p.name: digest(p) for p in paths},
            "quota": [8, 20, 64, 128, 256],
            "menus": menus,
            "ranks": ranks,
            "direct_cpu": at - t,
            "forecast_cpu": process_time() - at,
        },
    )
    print("sealed", digest(file), flush=True)


if __name__ == "__main__":
    main()
