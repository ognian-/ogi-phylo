"""Frozen D1 role diagnostics. Run OUT, OUT labels, OUT grade with assertions enabled."""

import argparse
import json
from ast import literal_eval
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations, product
from pathlib import Path
from time import process_time

import numpy as np
from implicit_lift import (
    C,
    Deck,
    P,
    checked,
    compatible,
    conditional_cover,
    exact,
    fields,
    lift,
    marginal,
    mutation,
    scalar,
    select,
    subsets,
    triple_cover,
)
from paired import (
    LEFT,
    PAIR_IDX,
    PAIRS,
    RIGHT,
    TRIPLES,
    captures,
    cover12,
    evaluate,
    force_check,
    joint_paths,
    pairwise,
    predictions,
)


def dump(path, obj):
    path.write_text(json.dumps(obj, sort_keys=True, indent=1) + "\n")


def project_roles(d, keys, floor):
    # Unit-cost Sankoff with events carrying two chosen physical slots.
    # An unvisited role stays -1 through UA. Minimize each site separately.
    states = {}
    blank = (-1, -1)

    def minimize(t, k, row):
        t[k] = tuple(map(min, t[k], row)) if k in t else row

    for v in reversed(d.order):
        if not d.groups[v]:
            states[v] = {
                blank: tuple(int(a != b) for a in d.leaf_states[v] for b in range(4))
            }
            continue
        acc = {blank: (0,) * 48}
        for j, g in enumerate(d.groups[v]):
            opts = {}
            for c in g:
                for k, row in states[c].items():
                    mark = list(k)
                    if (v, j) in keys:
                        mark[keys.index((v, j))] = c
                    minimize(opts, tuple(mark), row)
            out = {}
            for (p, r), (q, s) in product(acc.items(), opts.items()):
                assert all(i == -1 or j == -1 for i, j in zip(p, q))
                minimize(out, tuple(map(max, p, q)), tuple(map(int.__add__, r, s)))
            acc = out
        states[v] = acc if v == d.root else {k: lift(row) for k, row in acc.items()}
    return {
        k: [row[4 * i + d.reference[i]] - floor[i] for i in P]
        for k, row in states[d.root].items()
    }


def label_masks(d):
    # Materialize historical bases only for projected coordinates.
    ids = {v: i for i, v in enumerate(d.wire_labels)}
    axes = {s: i for i, s in enumerate(d.columns)}
    edges = defaultdict(list)
    for tag, _, blob in fields(d.detail.read_bytes()):
        if tag == 1:
            row = list(fields(blob))
            u, v = (ids[scalar(row, j)] for j in (2, 4))
            edits = [mutation(b) for k, _, b in row if k == 5]
            edges[u].append(
                (v, [(axes[s], m.bit_length() - 1) for s, m in edits if s in axes])
            )
    labels = {d.root: d.reference}
    for v in d.order:
        for c, edits in edges[v]:
            b = list(labels[v])
            for i, x in edits:
                b[i] = x
            assert labels.setdefault(c, tuple(b)) == tuple(b)
    return labels


def prepare(path, name, kind, info):
    sites = select(info, kind)
    if not sites:
        return
    print(name, kind, flush=True)
    t0 = process_time()
    d = Deck(checked(info["source"]), sites)
    d.validate(Deck(checked(info["observations"]), sites))
    labels = label_masks(d)
    t1 = process_time()
    floor, groups, single, _ = marginal(d)
    old = compatible(d, single)
    # Choose distinct role response tables, by strongest immediate update.
    ordered = sorted(groups, key=lambda g: (-min(map(sum, groups[g])), g))
    selected = [ordered[0]]

    def sig(g):
        return sorted(set(groups[g]))

    selected.append(
        next((k for k in ordered if sig(k) != sig(selected[0])), ordered[1])
    )
    t2 = process_time()
    two = project_roles(d, selected, floor)
    for i, key in enumerate(selected):
        values = {}
        for actions, delta in two.items():
            a = actions[i]
            values[a] = (
                tuple(map(min, values[a], delta)) if a in values else tuple(delta)
            )
        assert sorted(values.values()) == sorted(groups[key])
    t3 = process_time()
    pair, forced = pairwise(d, floor)
    paths, _ = joint_paths(d, single, forced, pair)
    t4 = process_time()
    truth, _, _ = exact(d)
    values = subsets(tuple(x - y for x, y in zip(row, floor)) for row in truth)
    assert pair == tuple(values[(1 << i) + (1 << j)] for i, j in PAIRS)
    assert set(single) == set(forced)
    gain, e, p = max(
        (r[k] - max(pair[k], single[e][i] + single[e][j]), e, k)
        for e, r in forced.items()
        for k, (i, j) in enumerate(PAIRS)
    )
    force_check(d, e, PAIRS[p], forced[e][p] + sum(floor[i] for i in PAIRS[p]))
    t5 = process_time()
    roles = []
    for (v, j), rows in groups.items():
        children = d.groups[v][j]
        assert list(rows[: len(children)]) == [single[v, j, c] for c in children]
        roles.append(
            {
                "key": [v, j],
                "actions": list(children) + [-1] * (len(rows) - len(children)),
                "rows": rows,
                "bases": [labels[c] for c in children],
                "pair": [forced[v, j, c] for c in children],
            }
        )
    t_index = [sum(1 << i for i in triple) for triple in TRIPLES]
    dump(
        path / f"{name}-{kind}.json",
        {
            "name": name,
            "kind": kind,
            "sites": sites,
            "source": info["source"]["sha256"],
            "roles": roles,
            "selected": selected,
            "two": [[list(k), r] for k, r in sorted(two.items())],
            "floor": floor,
            "old": old,
            "paths": paths,
            "pair": pair,
            "exact": values[-1],
            "triples": [values[t] for t in t_index],
            "oracle": [e, p, gain, forced[e][p]],
            "cpu": [t1 - t0, t2 - t1, t3 - t2, t4 - t3, t5 - t4],
        },
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("owner", nargs="*")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    if not __debug__:
        raise RuntimeError("Enable assertions")
    if args.owner[:1] == ["labels"]:
        return label_controls(args.out, args.owner[1:])
    if args.owner == ["grade"]:
        return grade(args.out)
    for name, info in json.loads((C / "SOURCE-LOCK.json").read_text())[
        "frames"
    ].items():
        if not args.owner or name in args.owner:
            for k in ("historical", "witness", "label"):
                prepare(args.out, name, k, info)


def pricing(two):
    """Integer-scaled updates on two roles, then on their feasible joint actions."""
    actions = [tuple(a) for a, _ in two]
    raw = np.array([row for _, row in two], dtype=object)
    n = raw.shape[1]
    assert not raw.min(axis=0).any()

    def steps(order):
        values = raw.copy()
        den = 1
        series = []
        for g in order:
            key = [a if g == 2 else a[g] for a in actions]
            margin = {
                k: values[[i for i, v in enumerate(key) if k == v]].min(axis=0)
                for k in set(key)
            }
            low = values.min(axis=0)
            d = {k: r - low for k, r in margin.items()}
            gain = min(map(sum, d.values()))
            shift = np.array([sum(d[a]) - n * d[a] for a in key], dtype=object)
            assert not shift.sum(axis=1).any()
            values = n * values + shift
            den *= n
            assert np.array_equal(values.sum(axis=1), den * raw.sum(axis=1))
            now = sum(values.min(axis=0))
            assert now == n * (sum(low) + gain)
            series.append([now, den])
        return series

    seq = steps([0, 1] * 3)
    joint = steps([2])[0]
    assert joint[0] == joint[1] * min(raw.sum(axis=1))
    independent = [steps([g])[0][0] // n for g in (0, 1)]
    return {"single": independent, "sequence": seq, "joint": joint[0] // joint[1]}


def matrix(rows, t, positive=True):
    # All lifts, Gram identities and named moment sums use Python integers.
    q = 1 if t == 0 else 1 << max(map(max, rows))
    f = np.array(
        [[int(x == 0) if not t else q >> x for x in col] for col in rows], dtype=object
    ).T
    if not positive:
        f = f * f.shape[1] - f.sum(axis=1, keepdims=True)
        q *= f.shape[1]
    h = f[LEFT] * f[RIGHT]
    gram = f.T @ f
    sq = f * f
    hh = (gram * gram - sq.T @ sq) // 2
    assert np.array_equal(h.T @ h, hh)
    m = h @ f.T
    assert np.array_equal(m.T @ m, f @ hh @ f.T)
    # Stream one action at a time, retaining repeated singleton indices.
    direct = np.zeros(m.shape, dtype=object)
    for a in range(f.shape[1]):
        direct += f[LEFT, a, None] * f[RIGHT, a, None] * f[:, a]
    assert np.array_equal(m, direct)
    scale = q**3 * len(rows)
    return f, m, scale


def truncated(m):
    u, s, v = np.linalg.svd(m, full_matrices=False)
    keep = (s > 1e-12) & (s >= s[1] - 1e-10 * max(1, s[0]))
    return (u[:, keep] * s[keep]) @ v[keep]


def measurements(rows, t):
    f, m, scale = matrix(rows, t)
    if t == 0:
        bits = [sum(1 << a for a, x in enumerate(row) if x) for row in f]
        assert all(
            m[p, k] == (bits[i] & bits[j] & bits[k]).bit_count()
            for p, (i, j) in enumerate(PAIRS)
            for k in P
        )
    raw = np.array(m / scale, dtype=float)
    _, c, scale2 = matrix(rows, t, False)
    centered = np.array(c / scale2, dtype=float)
    available = np.array(f, dtype=float) / float(f.max())
    degree = available.mean(axis=1)
    pairs = (available[LEFT] * available[RIGHT]).mean(axis=1)
    return {
        "degree": 1 - degree[LEFT] * degree[RIGHT],
        "pair": 1 - pairs,
        "raw": 1 - raw.mean(axis=1),
        "rank2": 1 - truncated(raw).mean(axis=1),
        "center": (centered**2).sum(axis=1),
        "center2": (truncated(centered) ** 2).sum(axis=1),
    }


def diagnostics(data):
    counts = Counter()
    example = {}
    scores = defaultdict(lambda: np.zeros(len(PAIRS)))
    cache = {}
    for role in data["roles"]:
        key = role["key"]
        rows = role["rows"]
        counts["roles"] += 1
        counts["actions"] += len(rows)
        counts["bypass"] += int(-1 in role["actions"])
        unique = tuple(sorted(set(map(tuple, rows))))
        counts["aliases"] += len(rows) - len(unique)
        full = tuple(sorted(map(tuple, rows)))
        # Every recipient participates at its original physical multiplicity.
        for t in (0, 0.5):
            for r in (full, unique):
                if (r, t) not in cache:
                    cache[r, t] = measurements(r, t)
            for k, values in cache[full, t].items():
                scores[f"{k}-{t}"] += values
            scores[f"unique-{t}"] += cache[unique, t]["raw"]
        groups = defaultdict(list)
        for i in range(len(role["pair"])):
            groups[tuple(rows[i])].append(i)
        for g in groups.values():
            if len(g) < 2:
                continue
            outcomes = []
            for a, b in combinations(g, 2):
                counts["tied_pairs"] += 1
                different = role["bases"][a] != role["bases"][b]
                split = role["pair"][a] != role["pair"][b]
                counts["different_base"] += int(different)
                counts["split"] += int(split)
                counts["split_base"] += int(different and split)
                outcomes.append((different, split))
                if split and not example:
                    p = max(
                        range(len(PAIRS)),
                        key=lambda i: abs(role["pair"][a][i] - role["pair"][b][i]),
                    )
                    example = {
                        "key": key,
                        "children": [role["actions"][i] for i in (a, b)],
                        "sites": [data["sites"][i] for i in PAIRS[p]],
                        "row": rows[a],
                        "pair_excess": [role["pair"][i][p] for i in (a, b)],
                        "bases": [role["bases"][i] for i in (a, b)],
                    }
            counts["expected_split_base"] += (
                sum(x for x, _ in outcomes)
                * sum(y for _, y in outcomes)
                / len(outcomes)
            )
    counts["cached_tables"] = len(cache) // 2
    return scores, counts, example


def named_example(data):
    """Return original sites and each physical contribution to one large centered cell."""
    role = next(g for g in data["roles"] if g["key"] == data["selected"][0])
    rows = role["rows"]
    f, m, den = matrix(rows, 0.5, False)
    _, p, k = max(
        (abs(m[p, k]), p, k)
        for p, (i, j) in enumerate(PAIRS)
        for k in P
        if k not in (i, j)
    )
    i, j = PAIRS[p]
    weights = (f[i] * f[j] * f[k]).tolist()
    assert sum(weights) == m[p, k]
    return {
        "key": role["key"],
        "originals": [data["sites"][t] for t in (i, j, k)],
        "actions": role["actions"],
        "numerators": weights,
        "denominator": den,
    }


def controls():
    from lift_controls import matched_degrees, menu, parity, score, supports

    matched_degrees()
    parity()

    def side(n, b):
        a, b1, c, d = range(n, n + 4)
        return ((a, b1), c, d) if b else (a, b1, (c, d))

    two = []
    for a, b in product((0, 1), repeat=2):
        tree = (side(0, a), side(4, b), 8)
        row = [
            score(tree, list(map(int, word))) - 3 for word in ("001100111", "001111001")
        ]
        two.append(((a, b), row))
    switch = pricing(two)
    assert (
        switch["single"] == [0, 0]
        and switch["sequence"][-1][0] == 0
        and switch["joint"] == 1
    )
    # Two distinct root choices each admit two completions. A cherry is
    # available for each pattern in either branch, simultaneously only in B.
    costs = menu(2, supports(["1", "2", "12", ""]))
    branches = [list(zip(*costs))[start : start + 2] for start in (0, 2)]
    assert [tuple(map(min, zip(*branch))) for branch in branches] == [(0, 0)] * 2
    pairs = [2 + min(map(sum, branch)) for branch in branches]
    assert pairs == [3, 2]
    return {"switch": switch, "alias_pair_costs": pairs}


def record_check(data):
    if data["kind"] != "historical":
        return 0
    records = json.loads((C / (data["name"] + "-MARGINAL-GRADE.json")).read_text())
    roles = {tuple(g["key"]): g for g in data["roles"]}
    checked_rows = 0
    for positions, block in records["data"].items():
        sites = [data["sites"].index(i) for i in literal_eval(positions)]
        for rec in block["physical_proof_rows"]:
            g = roles[rec["node"], rec["group"]]
            costs = g["rows"]
            bypass = [10**12 - x for x in data["floor"]]
            if g["actions"][-1] == -1:
                costs, bypass = costs[:-1], costs[-1]
            assert [sum(r[i] for i in sites) for r in costs] == rec[
                "conditional_prod_gaps"
            ]
            assert [bypass[i] for i in sites] == rec["exact_absent_site_penalties"]
            checked_rows += 1
    return checked_rows


def grade(path):
    out = {}
    aggregate = defaultdict(lambda: np.zeros(4))
    totals = Counter()
    for f in sorted([*path.glob("startmat-*.json"), *path.glob("d4-*.json")]):
        start = process_time()
        data = json.loads(f.read_text())
        old, paths = [list(map(tuple, data[k])) for k in ("old", "paths")]
        pair = tuple(data["pair"])
        b = []
        c = []
        for triple in TRIPLES:
            p = [pair[PAIR_IDX[x]] for x in combinations(triple, 2)]
            b.append(conditional_cover(old, triple, *p))
            c.append(triple_cover(*p))
        b = np.array(b)
        targets = np.array(data["triples"])
        got = evaluate(paths, pair, TRIPLES)
        assert np.all(b <= got) and np.all(got <= targets)
        assert cover12(paths) == data["exact"]
        assert np.array_equal(
            evaluate(paths, pair, TRIPLES, np.zeros(len(PAIRS), bool)), b
        )
        # Replay every individual action ID, including any feasible bypass.
        for axis, key in enumerate(data["selected"]):
            role = next(g for g in data["roles"] if g["key"] == key)
            for action, row in zip(role["actions"], role["rows"], strict=True):
                matches = [r for choices, r in data["two"] if choices[axis] == action]
                assert matches and list(map(min, zip(*matches))) == row
        prices = pricing(data["two"])
        assert prices["joint"] <= data["exact"]
        scores, counts, example = diagnostics(data)
        counts["records"] = record_check(data)
        labels = json.loads((path / ("labels-" + f.name)).read_text())
        stats = labels["stats"]
        counts["label_actions"] = stats.pop("actions")
        counts.update(stats)
        assert counts["label_actions"] == counts["actions"] - counts["bypass"]
        penalty = np.array([v for _, v in labels["penalties"]])
        burden = penalty.sum(axis=0)
        scores["stored"] = burden[LEFT] + burden[RIGHT]
        scores["co-stored"] = (penalty[:, LEFT] * penalty[:, RIGHT]).sum(axis=0)
        scores["matched-null"] = np.asarray(labels["null_product"])
        scores["marginal-null"] = burden[LEFT] * burden[RIGHT]
        prior = predictions(pair, b, old)
        # Compare breaking ties in the strongest cheap predictor.
        for k, r in list(scores.items()):
            _, ordinal = np.unique(r.round(8), return_inverse=True)
            scores["gap+" + k] = np.array(pair) * 67 + ordinal
        ranking = captures(paths, pair, b, {**prior, **scores})
        for method, s in ranking.items():
            aggregate[method] += s
        details = [
            int(sum(targets - c)),
            int(sum(targets - b)),
            int(sum(targets - got)),
        ]
        totals.update(counts)
        totals.update(
            triples=len(targets), beyond=details[0], oldmiss=details[1], miss=details[2]
        )
        out[f.stem] = {
            "input": sha256(f.read_bytes()).hexdigest(),
            "labels": sha256((path / ("labels-" + f.name)).read_bytes()).hexdigest(),
            "diagnostics": counts,
            "named": named_example(data),
            "details": details,
            "alias": example,
            "prices": prices,
            "selected": data["selected"],
            "exact": data["exact"],
            "ranking": {k: r.tolist() for k, r in ranking.items()},
            "cpu": process_time() - start,
        }
        print(f.stem, details, prices, data["exact"], counts["split"], flush=True)
    assert (totals["triples"], totals["beyond"], totals["oldmiss"], totals["miss"]) == (
        2420,
        189,
        34,
        2,
    )
    assert totals["records"] == 168
    print(totals)
    for k, r in aggregate.items():
        print(k, *r.round(4))
    dump(
        path / "grade.json",
        {
            "totals": totals,
            "panels": out,
            "controls": controls(),
            "ranking": {k: v.tolist() for k, v in aggregate.items()},
        },
    )


def label_controls(path, owners):
    from implicit_lift import cheapest

    frames = json.loads((C / "SOURCE-LOCK.json").read_text())["frames"]
    for f in sorted([*path.glob("startmat-*.json"), *path.glob("d4-*.json")]):
        data = json.loads(f.read_text())
        if owners and data["name"] not in owners:
            continue
        print(f.stem, flush=True)
        d = Deck(checked(frames[data["name"]]["source"]), data["sites"])
        bases = label_masks(d)
        # Exact child partitions, each leaf a unique bit within this owner.
        below = {}
        inside = {}
        parts = {}
        covers = {}
        expected = {}
        for g in data["roles"]:
            for c, row in zip(g["actions"], g["rows"]):
                if c >= 0:
                    expected[(*g["key"], c)] = row
        for v in reversed(d.order):
            if not d.groups[v]:
                covers[v] = 1 << v
                below[v] = tuple(int(q != s) for q in bases[v] for s in range(4))
                continue
            parts[v] = tuple(sorted(covers[g[0]] for g in d.groups[v]))
            covers[v] = sum(parts[v])
            inside[v] = tuple(map(sum, zip(*(cheapest(below, g) for g in d.groups[v]))))
            below[v] = lift(inside[v])
        # Exact mean over permutations of projected historical labels among
        # alternative children with identical child partitions in this role.
        outside = {
            d.root: tuple(0 if s == q else 10**8 for q in d.reference for s in range(4))
        }
        stats = Counter()
        examples = []
        penalties = []
        null_product = np.zeros(len(PAIRS))
        for v in d.order:
            if not d.groups[v]:
                continue
            groups = d.groups[v]
            costs = [cheapest(below, g) for g in groups]
            combined = tuple(map(sum, zip(outside.pop(v), *costs)))
            for j, g in enumerate(groups):
                other = lift(tuple(map(int.__sub__, combined, costs[j])))
                for c in g:
                    if c not in parts:
                        continue
                    outside[c] = (
                        tuple(map(min, outside[c], other)) if c in outside else other
                    )
                    if len(g) == 1:
                        continue
                    stats["actions"] += 1
                    full = tuple(map(int.__add__, other, inside[c]))
                    minima = [min(full[4 * i : 4 * i + 4]) for i in P]
                    assert [x - y for x, y in zip(minima, data["floor"])] == expected[
                        v, j, c
                    ]
                    donor = [u for u in g if parts.get(u) == parts[c]]

                    def extras(u, full=full, bases=bases, minima=minima):
                        return [full[4 * i + bases[u][i]] - minima[i] for i in P]

                    extra = extras(c)
                    penalties.append(([v, j, c], extra))
                    shuffled = np.array([extras(u) for u in donor])
                    avg = int(shuffled.sum()) / len(donor)
                    null_product += (shuffled[:, LEFT] * shuffled[:, RIGHT]).mean(
                        axis=0
                    )
                    stats["free_loss"] += sum(extra)
                    stats["positive_cells"] += sum(x > 0 for x in extra)
                    stats["same_partition"] += len(donor) > 1
                    stats["shuffled_loss"] += avg
                    if any(bases[u] != bases[c] for u in donor):
                        stats["permutable"] += 1
                        if len(examples) < 3:
                            examples.append([v, j, c, donor, extra, avg])
        print(stats, flush=True)
        dump(
            path / ("labels-" + f.name),
            {
                "stats": stats,
                "examples": examples,
                "penalties": penalties,
                "null_product": null_product.tolist(),
            },
        )


if __name__ == "__main__":
    main()
