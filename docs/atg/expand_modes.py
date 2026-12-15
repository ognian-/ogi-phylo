"""Offline rankings of the same additional FHB marks. Python 3.11+, no packages.

    python3 -B docs/atg/expand_modes.py seal --out /tmp/marks
    python3 -B docs/atg/expand_modes.py grade --out /tmp/marks
    python3 -B docs/atg/expand_modes.py native --out /tmp/marks --native /path/to/frozen/native/FHB

The seal reads only the first paid offers and incidence catalog. The grade
reads the archived misses separately. Native checks all positive caps supplied.
"""

import argparse
import csv
import hashlib
import json
from collections import Counter, defaultdict
from fractions import Fraction
from itertools import combinations
from math import comb, isqrt, lcm
from pathlib import Path

HISTORY = Path("atg-root.m5SE6Evt/history")
PINS = {
    "offers": (
        HISTORY / "final/repair/FHB/run/trace.json",
        "22d868371ae10798be014fb406bbb55c7144994e2e93ac0cefdd25612d22b536",
    ),
    "catalog": (
        "atg-d1.tuyBgAhJ/pilot/catalog.json",
        "ad9bb4fa703ed3290b2fad219759d3cb9960ea190ef8f1ad1d56361a656868c0",
    ),
    "misses": (
        HISTORY / "grade-expand/FHB/expand.json",
        "b4f5abb550a892bb0f2eb8c9fd077d78070bff2778b3fd02df673a0a1278f21e",
    ),
    "replay": (
        HISTORY / "expand/FHB/replay.json",
        "9fc404797b52e01b8ab057b7abfa2dbe5e14d8c4753db181f89abf3ad32b2e55",
    ),
}
SEED = 799403361


def require(test, reason):
    if not test:
        raise ValueError(reason)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(archive, key):
    rel, pin = PINS[key]
    path = archive / rel
    require(digest(path) == pin, f"changed pin {path}")
    return json.loads(path.read_text())


def table(path, rows):
    with path.open("x") as f:
        writer = csv.DictWriter(
            f, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)


def write(path, data):
    with path.open("x") as f:
        json.dump(data, f, indent=2)
        f.write("\n")


def splitmix(mark):
    mask = (1 << 64) - 1
    z = (SEED + mark + 0x9E3779B97F4A7C15) & mask
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & mask
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & mask
    return z ^ (z >> 31)


def lifted(triples, seeds):
    # Sparse rows indexed by candidate seed, columns by unordered co-mark pair.
    m = {i: Counter() for i in seeds}
    for t, value in triples.items():
        for i in t:
            m[i][tuple(j for j in t if i != j)] += value
    return m


def pairwise(triples, seeds):
    p = {i: Counter() for i in seeds}
    for t, value in triples.items():
        for i, j in combinations(t, 2):
            p[i][j] += value
            p[j][i] += value
    return p


def normalize(values):
    divisor = max(1, 1 + ((max(values.values()) - 1) >> 40))
    return {i: (x + divisor - 1) // divisor for i, x in values.items()}


def degree(m):
    return {i: sum(row.values()) for i, row in m.items()}


def step(m, h):
    y = Counter()
    for i, row in m.items():
        for k, w in row.items():
            y[k] += w * h[i]
    y = normalize(y)
    return normalize({i: sum(w * y[k] for k, w in row.items()) for i, row in m.items()})


def power(m):
    h = normalize(degree(m))
    for _ in range(6):
        h = step(m, h)
    return h


def trade():
    # A Pasch trade preserves every pair. A common fifth triple singles out
    # pair 12. Its other completion changes from 3 to 4 across the trade.
    matrices = []
    for terms in ("123 145 246 356", "124 135 236 456"):
        t = {tuple(map(int, s)): 1 for s in terms.split()}
        matrices.append(pairwise(t, range(1, 7)))
        for extension in (False, True):
            if extension:
                t[(1, 2, 7)] = 1
            m = lifted(t, range(1, 8))
            h = step(m, degree(m))
            require(
                (h[3], h[4]) == ((5, 4) if terms.startswith("123") else (4, 5))
                if extension
                else h[3] == h[4] == 4,
                "trade failure",
            )
    require(matrices[0] == matrices[1], "trade changed pair matrix")


def sparse_energy(t, p):
    """Same full-domain residual energy in linear sparse arithmetic.

    Compute the energy of the fitted part across all triples first. Only the
    correction term x^2 - 2*x*fit needs an observed triple. Never construct
    entries for missing pairs or triples. Negative intermediate terms matter.
    """
    n = len(p)
    d = degree(p)
    c = (3 * n - 6) * (2 * n - 6)
    total = sum(d.values())
    b = {i: (3 * n - 6) * d[i] - total for i in p}
    b1 = sum(b.values())
    b2 = sum(v * v for v in b.values())
    q, dot = {}, {}
    for i, row in p.items():
        # u_ij = c P_ij - b_i - b_j off the diagonal. Row sum s_i=(n-4)b_i.
        # q_i=sum_j u_ij², dot_i=sum_j u_ij s_j. Terms without P are dense
        # but depend only on b_i and the first two sums over b.
        q[i] = (
            (n - 4) * b[i] ** 2
            + 2 * b1 * b[i]
            + b2
            + sum(c * v * (c * v - 2 * (b[i] + b[j])) for j, v in row.items())
        )
        dot[i] = (n - 4) * (
            2 * b[i] ** 2 - b[i] * b1 - b2 + sum(c * v * b[j] for j, v in row.items())
        )
    half = sum(q.values()) // 2
    energy = {i: half + (n - 6) * q[i] + ((n - 4) * b[i]) ** 2 + 2 * dot[i] for i in p}
    for triple, v in t.items():
        x = c * (n - 4) * v
        fit = sum(c * p[i][j] - b[i] - b[j] for i, j in combinations(triple, 2))
        for i in triple:
            energy[i] += x * (x - 2 * fit)
    return energy


def residual(t, p):
    # Least squares over ALL distinct triples, including unobserved ones.
    # Fit theta_ij + theta_ik + theta_jk. Keep common integer denominator.
    n = len(p)
    d = degree(p)
    z = 3 * n - 6
    scale = z * (2 * n - 6)
    sums = {i: z * v - sum(d.values()) for i, v in d.items()}
    theta = {(i, j): scale * p[i][j] - sums[i] - sums[j] for i, j in combinations(p, 2)}
    r = {
        ijk: scale * (n - 4) * t[ijk] - sum(theta[ij] for ij in combinations(ijk, 2))
        for ijk in combinations(p, 3)
    }
    require(
        all(v == 0 for row in pairwise(r, p).values() for v in row.values()),
        "nonzero residual pair sum",
    )
    return lifted(r, p)


def gram_diagonals(m):
    # Signed residuals annihilate the all-ones vector. Compare row energy
    # with six applications to all coordinate starts, no sign convention.
    g = {
        i: {j: sum(v * other[k] for k, v in row.items()) for j, other in m.items()}
        for i, row in m.items()
    }
    a = g
    for _ in range(5):
        a = {i: {j: sum(a[i][k] * g[k][j] for k in g) for j in g} for i in g}
    return {i: g[i][i] for i in g}, {i: a[i][i] for i in g}


def check_energy():
    # Include the rank boundary n=5, sparse incidence, isolated seeds and
    # the complete domain. Compare exact sums with no floating tolerance.
    for n in range(5, 19):
        for density in (0, 1, 4, 8):
            t = Counter()
            for k, triple in enumerate(combinations(range(n), 3)):
                a = splitmix(k + 100 * n)
                if a % 8 < density:
                    t[triple] = 1 + a % 97
            p = pairwise(t, range(n))
            r = residual(t, p)
            direct = {i: sum(v * v for v in row.values()) for i, row in r.items()}
            require(sparse_energy(t, p) == direct, "energy identity failed")
            if n == 5:
                require(not any(direct.values()), "five seeds have no residual")


def modes(offers, seeds, pivot):
    triple = Counter()
    counts = Counter()
    frequency = Counter()
    for marks, gain in offers.items():
        frequency.update(marks)
        for t in combinations(marks, 3):
            triple[t] += gain
            counts[t] += 1
    m = lifted(triple, seeds)
    p = pairwise(triple, seeds)
    contraction = degree(m)
    require(
        degree(p) == {i: 2 * v for i, v in contraction.items()},
        "pair projection degree",
    )
    available = lifted(dict.fromkeys(triple, 1), seeds)
    r = residual(triple, p)
    energy, dominant = gram_diagonals(r)
    require(sparse_energy(triple, p) == energy, "compressed residual energy changed")
    return (
        {
            "direct": dict.fromkeys(seeds, 1),
            "frequency": frequency,
            "contraction": normalize(contraction),
            "pair": power(p),
            "spectral": power(m),
            "counts": power(lifted(counts, seeds)),
            "available": power(available),
            "normalized": {i: isqrt(d << 80) for i, d in contraction.items()},
            "residual": energy,
            "residual6": dominant,
            "pivot_pair": {i: p[i][pivot] for i in seeds},
            "pivot_residual": {
                i: sum(v * v for jk, v in r[i].items() if pivot in jk) for i in seeds
            },
        },
        len(triple),
        sum(map(len, m.values())),
    )


def incident(catalog, seeds):
    slots = defaultdict(list)
    children = defaultdict(list)
    for i in sorted(seeds):
        _, p, j, c, *_ = catalog[i]
        slots[p, j].append(i)
        children[c].append(i)
    return {
        i: (slots.get((p, j), []), children.get(c, []))
        for i, p, j, c, *_ in catalog
        if i not in seeds and ((p, j) in slots or c in children)
    }


def decode(weights, edges):
    links = {i: left + right for i, (left, right) in edges.items()}
    direct = {i: len(v) for i, v in links.items()}
    fan = Counter(
        (k, s) for sides in edges.values() for k, side in enumerate(sides) for s in side
    )
    scale = lcm(*fan.values())
    scores = {
        "uniform": dict.fromkeys(edges, 0),
        "random": {i: splitmix(i) for i in edges},
        "slot": {i: len(left) for i, (left, _) in edges.items()},
        "child": {i: len(right) for i, (_, right) in edges.items()},
    }
    for name, w in weights.items():
        scores[name] = {i: sum(w[s] for s in v) for i, v in links.items()}
        if name in ("direct", "pair", "spectral", "residual"):
            scores[name + "_fan"] = {
                i: sum(
                    w[s] * (scale // fan[k, s])
                    for k, side in enumerate(sides)
                    for s in side
                )
                for i, sides in edges.items()
            }
    rankings = {}
    for name, score in scores.items():
        rows = [{"id": i, "direct": direct[i], "score": v} for i, v in score.items()]
        rankings[name] = sorted(
            rows, key=lambda a: (-a["score"], -a["direct"], a["id"])
        )
    return rankings


def seal(args):
    trade()
    check_energy()
    trace = read(args.archive, "offers")
    catalog = read(args.archive, "catalog")
    require(all(k == e[0] for k, e in enumerate(catalog)), "catalog order")
    offers = {
        tuple(q["marks"]): trace["baseline"] - q["total"]
        for q in trace["offers"]
        if q["total"] is not None and q["total"] < trace["baseline"]
    }
    require(
        len(offers) == len(trace["offers"]) == 415 and trace["exact_row"] is None,
        "changed offer pool",
    )
    require(
        all(tuple(sorted(set(a))) == a for a in offers), "repeated or disordered marks"
    )
    seeds = sorted({i for a in offers for i in a})
    pairs = Counter(
        i
        for a, g in offers.items()
        if len(a) == 2 and g > sum(offers.get((s,), 0) for s in a)
        for i in a
    )
    pivot = min(pairs, key=lambda i: (-pairs[i], i))
    edges = incident(catalog, set(seeds))
    require(
        (len(seeds), len(edges), pivot) == (30, 47, 10572), "different neighborhood"
    )
    weights, triples, nnz = modes(offers, seeds, pivot)
    rankings = decode(weights, edges)
    args.out.mkdir(parents=True, exist_ok=True)
    seal_file = args.out / "sealed.json"
    write(
        seal_file,
        {
            "script_sha": digest(Path(__file__)),
            "input_sha": {k: PINS[k][1] for k in ("offers", "catalog")},
            "pivot": pivot,
            "seeds": seeds,
            "triples": triples,
            "nnz": nnz,
            "edges": edges,
            "weights": weights,
            "rankings": rankings,
        },
    )
    print("sealed", digest(seal_file))


def ties(rows, uniform):
    groups = defaultdict(list)
    for row in rows:
        key = 0 if uniform else (row["score"], row["direct"])
        groups[key].append(row["id"])
    positions = {}
    start = 0
    for ids in groups.values():
        for i in ids:
            positions[i] = (start, len(ids))
        start += len(ids)
    return positions, len(groups)


def evaluate(name, rows, needed):
    positions, groups = ties(rows, name == "uniform")
    rank = {r["id"]: i for i, r in enumerate(rows, 1)}
    last = []
    for subset in needed:
        end = max(positions[i] for i in subset)
        take = sum(positions[i] == end for i in subset)
        last.append((max(rank[i] for i in subset), *end, take))
    expected = sum(
        Fraction(start) + Fraction(take * (n + 1), take + 1)
        for _, start, n, take in last
    )
    observed = sum(x[0] for x in last)
    curve = []
    for k in range(len(rows) + 1):
        hits = sum(
            Fraction(comb(max(0, min(k - start, n)), take), comb(n, take))
            for _, start, n, take in last
        )
        curve.append(
            {
                "policy": name,
                "k": k,
                "expected": float(hits),
                "exact": str(hits),
                "by_id": sum(end <= k for end, *_ in last) if name != "uniform" else "",
            }
        )
    require(
        sum(len(needed) - Fraction(r["exact"]) for r in curve) == expected, "tail sum"
    )
    summary = {
        "policy": name,
        "tiesets": groups,
        "mean_rank": float(expected / len(last)),
        "by_id_mean": observed / len(last) if name != "uniform" else "",
    }
    for k in (1, 4, 8, 16, 24, 32, 47):
        summary[f"e{k}"] = curve[k]["expected"]
        summary[f"id{k}"] = curve[k]["by_id"]
    return summary, curve


def grade(args, data):
    missed = {tuple(s): v for s, v in read(args.archive, "misses")}
    replay = read(args.archive, "replay")
    old = {tuple(q["marks"]) for q in read(args.archive, "offers")["offers"]}
    require(
        {tuple(q["used"]): q["total"] for q in replay if tuple(q["used"]) not in old}
        == missed,
        "changed misses",
    )
    needed = [set(s) - set(data["seeds"]) for s in missed]
    edges = {int(i): sides for i, sides in data["edges"].items()}
    require(
        len(needed) == 39 and all(t and t <= edges.keys() for t in needed),
        "target changed",
    )
    summary = []
    curves = []
    for name, rows in data["rankings"].items():
        stats, curve = evaluate(name, rows, needed)
        summary.append(stats)
        curves.extend(curve)
    classes = defaultdict(list)
    for i, (left, right) in edges.items():
        classes[tuple(sorted(left + right))].append(i)
    counts = Counter(i for t in needed for i in t)
    table(
        args.out / "classes.tsv",
        [
            {
                "id": i,
                "slot": left,
                "child": right,
                "peers": classes[tuple(sorted(left + right))],
                "uses": counts[i],
            }
            for i, (left, right) in edges.items()
        ],
    )
    table(args.out / "summary.tsv", summary)
    table(args.out / "curves.tsv", curves)
    write(
        args.out / "grade.json",
        {
            "sealed_sha": digest(args.out / "sealed.json"),
            "labels_sha": {k: PINS[k][1] for k in ("misses", "replay")},
            "needed": Counter(map(len, needed)),
            "classes": len(classes),
            "typed": len({(tuple(a), tuple(b)) for a, b in edges.values()}),
        },
    )


def native(args, data):
    rows = []
    prior = read(args.archive, "offers")["offers"]
    replay = read(args.archive, "replay")
    missing = {tuple(t): value for t, value in read(args.archive, "misses")}
    for directory in args.native:
        for path in sorted(directory.glob("*/run/trace.json")):
            t = json.loads(path.read_text())
            x = t.get("expansion")
            if not x:
                continue
            policy = x["order"]
            k = x["added"]
            kind = "residual_fan" if policy == "residual" else policy
            if k == 0 and kind != "random":
                kind = "direct"
            receipt = json.loads((path.parent / "RESULT.json").read_text())
            require(
                receipt["verified"] and x["stop"] == "complete", f"unverified {path}"
            )
            require(t["offers"] == prior, f"different first pass {path}")
            require(
                x["seed_ids"] == data["seeds"] and x["pivot"] == data["pivot"],
                f"changed seeds at {path}",
            )
            require(x["menu"] == data["rankings"][kind], f"changed menu at {path}")
            allowed = set(data["seeds"]) | {r["id"] for r in data["rankings"][kind][:k]}
            expected = {
                tuple(r["used"]): (r["total"], r["ua"], r["root"])
                for r in replay
                if allowed.issuperset(r["used"])
            }
            actual = {
                tuple(r["marks"]): (r["total"], r["ua"], r["root"])
                for r in x["frontier"]
            }
            require(
                expected == actual and len(actual) == len(x["frontier"]),
                f"conditional frontier mismatch {path}",
            )
            rows.append(
                {
                    "panel": path.parents[3].parent.name,
                    "case": path.parents[1].name,
                    "policy": policy,
                    "added": k,
                    "length": len(x["menu"]),
                    "conditional": len(actual),
                    "additional": len(actual.keys() & missing.keys()),
                    "mode_work": x["mode_work"],
                    "selection_work": x["selection_work"],
                    "chart_work": x["chart_work"],
                    "work": receipt["work"],
                    "sha": digest(path),
                }
            )
    for policy in ("direct", "random", "contraction", "spectral"):
        require(
            any(r["policy"] == policy and r["added"] == 47 for r in rows),
            f"no full {policy} trace",
        )
    table(args.out / "native.tsv", rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("seal", "grade", "native"))
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument(
        "--archive",
        type=Path,
        default=Path(__file__).resolve().parents[3] / "ogi-phylo-results",
    )
    parser.add_argument("--native", type=Path, nargs="+")
    args = parser.parse_args()
    if args.phase == "seal":
        seal(args)
        return
    data = json.loads((args.out / "sealed.json").read_text())
    require(data["script_sha"] == digest(Path(__file__)), "script changed after seal")
    if args.phase == "grade":
        grade(args, data)
    else:
        require(args.native is not None, "--native required")
        native(args, data)


if __name__ == "__main__":
    main()
