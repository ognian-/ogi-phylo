"""Reconstruct conditional production costs and exact subset optima on four pinned Sources.

Run from the repository root against the trusted archive. Uses the original
projected Source reader and two new DPs. A frontier can be exponential outside
these twelve-coordinate probes. Never truncate a frontier for a proof.
"""

import json
import sys
from ast import literal_eval
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations, product
from pathlib import Path

BASE = Path(__file__).resolve().parents[3] / "ogi-phylo-results"
C = BASE / "hierarchical-spectral-3h/coherence"
for f, digest in (
    (
        C / "SOURCE-LOCK.json",
        "6a275914170de576b7a160df9eff2f3119b72c41891cf870261d4de9665e45cd",
    ),
    (
        C / "sourceblocks.py",
        "73e0e537fb3ce4b2951d5aacb0d112aff7a0c7c5888d1ef0338b61a65cd81357",
    ),
    (
        C / "freeze.py",
        "0e0baecb7ff174b8859ab9759a2d28e757af4c49f09f7fb845982759030b65d0",
    ),
    (
        BASE / "spr-chart-pilot.fy15dxgy/original-checker-v1/check.py",
        "1eee2fbf9ee1f50b3a4d36a501d58ead41511edf24f876470024f91c751eb17d",
    ),
):
    if sha256(f.read_bytes()).hexdigest() != digest:
        raise ValueError(f"unexpected archive file {f}")
sys.path.insert(0, str(C))
from sourceblocks import Deck, checked, fields, mutation, scalar, solve

STATES = range(4)
P = range(12)
ZERO = (0,) * 12


def read(name, tail):
    return json.loads((C / f"{name}-{tail}.json").read_text())


def lower(x, y):
    # For all states on the parent side of a unit edge, one pattern at a time.
    return all(
        a < b or (a == b and m | n == m) for (a, m), (b, n) in zip(x, y, strict=True)
    )


def prune(rows):
    keep = []
    for x in sorted(
        rows,
        key=lambda row: (sum(b for b, _ in row), -sum(m.bit_count() for b, m in row)),
    ):
        if not any(lower(y, x) for y in keep):
            keep.append(x)
    return keep


def join(args):
    out = []
    for i in P:
        votes = [0] * 4
        value = 0
        for row in args:
            k, m = row[i]
            value += k + 1
            for s in STATES:
                votes[s] += (m >> s) & 1
        best = max(votes)
        out.append((value - best, sum(1 << s for s in STATES if votes[s] == best)))
    return tuple(out)


def pareto(rows):
    keep = []
    for x in sorted(set(rows), key=lambda v: (sum(v), v)):
        if not any(all(a <= b for a, b in zip(y, x, strict=True)) for y in keep):
            keep.append(x)
    return keep


def exact(d):
    # Universal dominance is only for the numerical optimum, never for visitation.
    tbl = {}
    width = 0
    products = 0
    for v in reversed(d.order):
        gs = d.groups[v]
        if not gs:
            tbl[v] = [tuple((0, 1 << s) for s in d.leaf_states[v])]
            continue
        pools = [
            prune({x for c in g for x in tbl[c]}) if len(g) > 1 else tbl[g[0]]
            for g in gs
        ]
        if v == d.root:
            values = pareto(
                tuple(
                    b + int(not (m >> a & 1))
                    for (b, m), a in zip(x, d.reference, strict=True)
                )
                for x in pools[0]
            )
            return values, products, width
        size = 1
        for pool in pools:
            size *= len(pool)
        if size > 100000:
            raise RuntimeError("unpriced product")
        products += size
        tbl[v] = prune({join(x) for x in product(*pools)})
        width = max(width, len(tbl[v]))
    raise ValueError("no root")


def lift(x):
    # Include the single edge from a child to any external state, per site.
    out = []
    for k in range(0, len(x), 4):
        row = x[k : k + 4]
        cap = min(row) + 1
        out.extend(min(a, cap) for a in row)
    return tuple(out)


def marginal(d):
    # Recompute scalar Sankoff per coordinate from scratch. row[4*i+s]
    # prices site i conditioned on state s. Minima can use different parses.
    choices = {
        v: j
        for j, v in enumerate(
            v for v in d.order if any(len(g) > 1 for g in d.groups[v])
        )
    }
    reach = [0] * d.count
    below = {}
    for v in reversed(d.order):
        if not d.groups[v]:
            below[v] = tuple(int(q != s) for q in d.leaf_states[v] for s in STATES)
            continue
        if v in choices:
            reach[v] = 1 << choices[v]
        acc = [0] * 48
        for g in d.groups[v]:
            for c in g:
                reach[v] |= reach[c]
            b = cheapest(below, g)
            for k, val in enumerate(b):
                acc[k] += val
        below[v] = lift(acc) if v != d.root else acc
    floor = tuple(below[d.root][4 * i + d.reference[i]] for i in P)
    up = {d.root: tuple(0 if s == q else 10**8 for q in d.reference for s in STATES)}
    through = {}
    absent = {}
    for v in d.order:
        gs = d.groups[v]
        outer = up.pop(v)
        if not gs:
            continue
        group_costs = [cheapest(below, g) for g in gs]
        combined = tuple(map(sum, zip(outer, *group_costs, strict=True)))
        for j, g in enumerate(gs):
            if len(g) == 1 and not reach[g[0]] and not d.groups[g[0]]:
                up[g[0]] = ()  # No outside messages are consumed at a leaf.
                continue
            other = tuple(x - y for x, y in zip(combined, group_costs[j], strict=True))
            out = lift(other)
            active = 0
            for c in g:
                active |= reach[c]
            for c in g:
                up[c] = tuple(map(min, up[c], out)) if c in up else out
                if len(g) == 1:
                    continue
                total = tuple(x + y for x, y in zip(other, below[c], strict=True))
                delta = tuple(min(total[4 * i : 4 * i + 4]) - floor[i] for i in P)
                assert min(delta) >= 0
                through[v, j, c] = delta
                # Every parse that bypasses a reachable parent first chooses
                # an alternative losing access to it in the unique covering slot.
                lost = active & ~reach[c]
                while lost:
                    bit = lost & -lost
                    k = bit.bit_length() - 1
                    absent[k] = (
                        tuple(map(min, absent[k], delta)) if k in absent else delta
                    )
                    lost -= bit
    groups = {}
    for v, k in choices.items():
        for j, g in enumerate(d.groups[v]):
            if len(g) > 1:
                group = [through[v, j, c] for c in g]
                if k in absent:
                    group.append(absent[k])
                assert tuple(map(min, zip(*group, strict=True))) == ZERO
                groups[v, j] = group
    return floor, groups, through, len(absent)


def cheapest(below, g):
    if len(g) == 1:
        return below[g[0]]
    return tuple(map(min, zip(*(below[c] for c in g), strict=True)))


def compatible(d, through):
    # Lower relaxation holding the same production assignment across groups.
    mat = {}
    for v in reversed(d.order):
        acc = [ZERO]
        for j, g in enumerate(d.groups[v]):
            opts = (
                mat[g[0]]
                if len(g) == 1
                else pareto(
                    tuple(map(max, through[v, j, c], row)) for c in g for row in mat[c]
                )
            )
            if opts == [ZERO]:
                continue
            if acc == [ZERO]:
                acc = opts
            else:
                acc = pareto(tuple(map(max, a, b)) for a in acc for b in opts)
        mat[v] = acc
    return mat[d.root]


def block(rows, s):
    return min(sum(row[i] for i in s) for row in rows)


def triple_cover(a, b, c):
    return max(a, b, c, (a + b + c + 1) // 2)


def conditional_cover(paths, s, a, b, c):
    # Condition the pair inequalities on one vector of unavoidable excesses
    # BEFORE taking its total. Each residual pair has to be paid only once.
    i, j, k = s
    best = None
    for row in paths:
        x, y, z = row[i], row[j], row[k]
        lower = (
            x
            + y
            + z
            + triple_cover(max(0, a - x - y), max(0, b - x - z), max(0, c - y - z))
        )
        best = lower if best is None else min(best, lower)
    return best


def subsets(rows):
    # Map each nonempty subset of original columns to its best sum.
    result = None
    for row in rows:
        t = [0]
        for x in row:
            t += [a + x for a in t]
        if result is None:
            result = t
        else:
            result = list(map(min, result, t))
    return result


def select(info, kind):
    if kind == "historical":
        return info["selected_original_sites"]
    by_role = defaultdict(list)
    activity = Counter()
    for tag, _, blob in fields(
        checked(info["source" if kind == "label" else "witness"]).read_bytes()
    ):
        if tag != 1:
            continue
        row = list(fields(blob))
        entries = dict(mutation(v) for key, _, v in row if key == 5)
        if kind == "label":
            by_role[scalar(row, 2), scalar(row, 3)].append(entries)
        else:
            activity.update(entries.keys())
    # Count groups where outgoing mutation records differ on that site.
    # This is a feature of records. A redundant write can count as a difference.
    for opts in by_role.values():
        if len(opts) < 2:
            continue
        for i in set().union(*opts):
            activity[i] += int(len({row.get(i) for row in opts}) > 1)
    if sum(b > 0 for b in activity.values()) < 12:
        print("fewer than twelve varying coordinates")
        return None
    return sorted(activity, key=lambda i: (-activity[i], i))[:12]


def historical_checks(name, d, f, truth, groups, sites):
    assert list(f) == read(name, "SOURCE-PAIR-LOCK")["singleton_cost"]
    prior = read(name, "SOURCE-GRADE")
    for pos, value in prior["scores"].items():
        assert (
            block(truth, [sites.index(q) for q in literal_eval(pos)])
            == value["full"]["value"]
        )
    four = prior["four_block"]
    assert (
        block(truth, [sites.index(q) for q in four["fixed_reference_original_columns"]])
        == four["coherent"]["value"]
    )
    six = read(name, "WIDE-FACTOR-LOCK")["exact_reference_original_columns"]
    assert (
        block(truth, [sites.index(q) for q in six])
        == read(name, "WIDE-FACTOR-GRADE")["exact_fixed_block_value"]
    )

    seen = 0
    for pos, value in read(name, "MARGINAL-GRADE")["data"].items():
        indices = [sites.index(q) for q in literal_eval(pos)]
        for row in value["physical_proof_rows"]:
            v, j = row["node"], row["group"]
            g = groups[v, j]
            choices = len(d.groups[v][j])
            assert [sum(a[i] for i in indices) for a in g[:choices]] == row[
                "conditional_prod_gaps"
            ]
            assert (
                [g[-1][i] for i in indices]
                if len(g) > choices
                else [10**12 - f[i] for i in indices]
            ) == row["exact_absent_site_penalties"]
            seen += 1
    print(
        "checked_prior",
        len(prior["scores"]),
        "pairs plus four and six, conditional cards",
        seen,
    )


def compare(name, info, kind):
    sites = select(info, kind)
    if not sites:
        return
    print("sites", sites, flush=True)
    assert len(set(sites)) == len(P)
    d = Deck(checked(info["source"]), sites)
    d.validate(Deck(checked(info["observations"]), sites))
    truth, products, width = exact(d)
    f, groups, through, omitted = marginal(d)
    assert tuple(map(min, zip(*truth, strict=True))) == f
    if kind == "historical":
        historical_checks(name, d, f, truth, groups, sites)
    else:
        for t in ((0, 1, 2), (4, 7, 10)):
            assert block(truth, t) == solve(d, t)[0]["value"]
    costs = [tuple(a - b for a, b in zip(row, f, strict=True)) for row in truth]
    target = subsets(costs)
    # A decision contributes nothing to the lower bound if one branch
    # already attains all its singleton minima simultaneously in projection.
    informative = {tuple(sorted(pareto(g))) for g in groups.values() if ZERO not in g}
    one = [0] * (1 << 12)
    for g in informative:
        one = list(map(max, one, subsets(g)))
    paths = compatible(d, through)
    many = subsets(paths)
    for a, b, c in zip(one, many, target, strict=True):
        assert 0 <= a <= b <= c

    def ix(s):
        return sum(1 << i for i in s)

    print(
        name,
        "groups",
        len(groups),
        "arcs",
        len(through),
        "optional_parents",
        omitted,
        "distinct_nontrivial",
        len(informative),
        "products",
        products,
        "width",
        width,
        "root_vectors",
        len(truth),
        "max_vectors",
        len(paths),
    )
    print(
        "subset tested exact_positive one_positive common_positive one_tight common_tight exact_sum one_sum common_sum"
    )
    for k in [2, 3, 4, 6, 12]:
        I = [ix(s) for s in combinations(P, k)]
        positive = [m for m in I if target[m] > 0]
        print(
            k,
            len(I),
            len(positive),
            *[sum(x[m] > 0 for m in I) for x in (one, many)],
            *[sum(x[m] == target[m] for m in positive) for x in (one, many)],
            *[sum(x[m] for m in I) for x in (target, one, many)],
        )
    for k in [3, 4]:
        holes = [
            s
            for s in combinations(P, k)
            if target[ix(s)] and not any(target[ix(t)] for t in combinations(s, k - 1))
        ]
        print(
            "minimal",
            k,
            len(holes),
            "detected",
            sum(one[ix(s)] > 0 for s in holes),
            sum(many[ix(s)] > 0 for s in holes),
        )
    for k in (4, 12):
        m = (1 << k) - 1
        print("first", k, "base", sum(f[:k]), "gaps", one[m], many[m], target[m])
    # Compare against every exact pair inequality on the same originals.
    witness = None
    increment = Counter()
    conditioned = [0] * len(target)
    for s in combinations(P, 3):
        q = ix(s)
        a, b, c = (target[ix(t)] for t in combinations(s, 2))
        baseline = triple_cover(a, b, c)
        joint = conditional_cover(paths, s, a, b, c)
        conditioned[q] = joint
        assert max(baseline, many[q]) <= joint <= target[q]
        increment["joint"] += joint - baseline
        increment["tightened"] += joint > max(baseline, many[q])
        if baseline == target[q]:
            continue
        increment["stronger"] += 1
        increment["extra"] += target[q] - baseline
        increment["one"] += max(0, one[q] - baseline)
        increment["many"] += max(0, many[q] - baseline)
        if witness is None:
            witness = (
                [sites[i] for i in s],
                (a, b, c),
                baseline,
                one[q],
                many[q],
                target[q],
            )
        if kind == "historical" or increment["stronger"] == 1:
            assert block(truth, s) == solve(d, s)[0]["value"]
    print(
        "over_exact_pairs",
        *[increment[k] for k in ("stronger", "extra", "one", "many")],
        "example",
        witness,
    )
    print("conditional_cover", increment["joint"], "tightened", increment["tightened"])
    print(
        "local_triple_holes",
        sum(
            any(
                block(g, s) > 0 and all(block(g, t) == 0 for t in combinations(s, 2))
                for g in informative
            )
            for s in combinations(P, 3)
        ),
    )
    if "--rank" in sys.argv:
        from lift_rank import rank

        rank(name, kind, groups.values(), one, many, target, conditioned)
    print("end", name, kind, flush=True)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("enable assertions")
    for name, info in json.loads((C / "SOURCE-LOCK.json").read_text())[
        "frames"
    ].items():
        for kind in ("historical", "witness", "label"):
            filters = set(sys.argv[1:]) - {"--rank"}
            if filters and not {kind, name}.intersection(filters):
                continue
            print(name, kind, flush=True)
            compare(name, info, kind)
