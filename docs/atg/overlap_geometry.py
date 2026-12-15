"""Predict delayed conditional gains on matched donor menus.

python3 -B docs/atg/overlap_geometry.py --test
python3 -B docs/atg/overlap_geometry.py SERIES.jsonl OUT [--check]

Uses NumPy and directed_geometry.py. OUT can be empty or contain the locked
PLAN.json. Inputs are exact optional prices on missing contacts. Candidate
pairs and features are frozen using two successive snapshots. A third
snapshot supplies only labels, remeasurement masks and arrival counts.
Ranking is conditional on x and does not change the grammar. Nothing here
certifies a global score, measures a native speedup or executes an action.
"""

import argparse
import csv
import hashlib
import io
import json
import time
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from directed_geometry import Graph, block, check, layers

PLAN = {
    "scope": "advisory. Nested donor menu prices. No credited admission or proof.",
    "primary": "Compare top-1 regret of direct plus first correction plus resolvent against direct plus first correction. Secondary next-conditional-gain RMSE.",
    "candidate": "for every x, choose y != x from contacts with known optional prices at t-1 and t. Predict C(x)-C(xy) at t+1. Retain flat and tied cases. Score only completely remeasured menus and count missing and newly better options separately.",
    "controls": [
        "carry",
        "price",
        "direct",
        "first",
        "filtered",
        "both",
        "shape permutations",
    ],
    "features": "Two time points, signed prices, competition, available slot/root features. Directed arrows with flat target and positive conditional gain. Complementary second graph with positive pair interaction. Direct geometry uses degree, shared neighbors, temporal events, raw W. Add signed first coefficient or K at tau=1 or both. Shape null relabels filtered response, retains direct and first.",
    "model": "Fit residual over carry by founder-balanced training ridge after training-fold scaling. Separate all related prefixes by founder split. No pilot in evaluation. Resolve top ties by expected value. Bootstrap held founders in pairs.",
    "ridge": 0.001,
    "tau": 1,
    "nulls": 32,
    "bootstrap": 4000,
    "seed": 340787,
    "max_contacts": 24,
    "max_degree": 48,
    "max_products_per_vertex": 4096,
}


@dataclass
class Frame:
    names: tuple
    gain: np.ndarray
    pair: np.ndarray
    conditional: np.ndarray
    interaction: np.ndarray
    slot: np.ndarray
    root: np.ndarray
    level: int
    available: int


def frame(stage, names):
    full = stage["contacts"]
    check(
        len(set(full)) == len(full) == len(stage["single"]),
        "duplicate or incomplete contacts",
    )
    idx = np.array([full.index(k) for k in names])
    n = len(full)
    single = np.asarray(stage["single"], dtype=float)
    B = stage["B"]
    check(np.all((single >= 0) & (single <= B)), "invalid optional singleton")
    costs = np.full((n, n), np.nan)
    np.fill_diagonal(costs, single)
    for i, j, c in stage["pairs"]:
        check(
            0 <= i < j < n
            and np.isnan(costs[i, j])
            and 0 <= c <= min(single[i], single[j]),
            "invalid optional pair",
        )
        costs[i, j] = costs[j, i] = c
    check(np.isfinite(costs).all(), "incomplete optional pairs")
    slots = np.asarray(stage.get("slot", full))[idx]
    common = np.zeros((n, n))
    for root in stage.get("roots", []):
        check(len(root["single"]) == n, "unaligned root")
        for i, j, _ in root["pairs"]:
            common[i, j] += 1
            common[j, i] += 1
    s = B - single[idx]
    p = B - costs[np.ix_(idx, idx)]
    I = p - s[:, None] - s[None, :]
    np.fill_diagonal(I, 0)
    return Frame(
        names,
        s,
        p,
        p - s[:, None],
        I,
        slots[:, None] == slots[None, :],
        common[np.ix_(idx, idx)],
        B,
        n,
    )


def price_features(before, now):
    f = {}
    for t, d in enumerate((before, now)):
        s, g, I = d.gain, d.conditional, d.interaction
        fields = (
            d.level,
            d.available,
            s[:, None],
            s,
            s > 0,
            s[:, None] > 0,
            g,
            I,
            I > 0,
            I < 0,
            d.slot,
            d.root,
            g.mean(0),
            g.max(0),
            g.max(1)[:, None],
            g.mean(1)[:, None],
            ((g > 0).sum(1))[:, None],
            (g > 0).sum(0),
            (I > 0).sum(1)[:, None],
            (I > 0).sum(0),
            np.abs(I).mean(0),
            np.abs(I).mean(1)[:, None],
        )
        labels = [
            "base",
            "menu",
            "sx",
            "sy",
            "sy_pos",
            "sx_pos",
            "g",
            "I",
            "plus",
            "minus",
            "slot",
            "roots",
            "mean_in",
            "max_in",
            "max_out",
            "mean_out",
            "pos_out",
            "pos_in",
            "comp_out",
            "comp_in",
            "abs_in",
            "abs_out",
        ]
        for name, val in zip(labels, fields, strict=True):
            f[f"{name}_{t}"] = val
    for name in ("sx", "sy", "g", "I"):
        delta = np.subtract(f[name + "_1"], f[name + "_0"])
        f[name + "_abs"] = np.abs(delta)
        f[name + "_changed"] = delta != 0
    f["I_only"] = f["I_changed"] & ~f["sx_changed"] & ~f["sy_changed"]
    return f


def adjacency(d, kind):
    if kind == "flat":
        return (d.gain == 0) & (d.conditional > 0)
    return d.interaction > 0


def solve(prefix, kind, bill):
    """Apply one marked block at each active vertex in the two-layer graph.

    A time square contributes late minus early. For a spatial source/target
    pair sum all two-step contributions in its layer, preserving orientation.
    Both use exactly the same local operator on the full layered graph.
    """
    t0 = time.process_time_ns()
    E0, E1 = (adjacency(d, kind) for d in prefix)
    n = len(E0)
    active = E0 | E1
    degree = (active | active.T).sum(0)
    multi = active & ((degree[:, None] > 1) | (degree > 1))
    touched = multi & (E0 != E1)
    neighbors = np.logical_or(E0 != E1, (E0 != E1).T).any(0)
    counts = {
        "edges0": int(E0.sum()),
        "edges1": int(E1.sum()),
        "births": int((E1 & ~E0).sum()),
        "deaths": int((E0 & ~E1).sum()),
        "multi": int(multi.sum()),
        "changed_multi": int(touched.sum()),
        "near_changed": int((multi & (neighbors[:, None] | neighbors)).sum()),
        "blocks": 0,
        "products": 0,
        "max_degree": 0,
        "cubes": 0,
        "triangular_rhs": 0,
    }
    g = Graph(
        layers(range(n), *(set(zip(*np.nonzero(e), strict=True)) for e in (E0, E1)))
    )
    direct = {}
    for t, e in enumerate((E0, E1)):
        m = e.astype(float)
        d = {
            "edge": m,
            "reverse": m.T,
            "return": e & e.T,
            "in": m.sum(0),
            "out": m.sum(1),
            "product": m @ m,
            "common_in": m.T @ m,
            "common_out": m @ m.T,
        }
        for name, v in d.items():
            if v.ndim == 1:
                direct[f"{name}_x{t}"] = v[:, None]
                direct[f"{name}_y{t}"] = v
            else:
                direct[f"{name}{t}"] = v
    direct["overlap"] = multi
    direct["birth"] = E1 & ~E0
    direct["death"] = E0 & ~E1
    direct["opposite"] = active & active.T
    direct["multiplicity"] = E0.astype(float) + E1
    # Fields hold temporal and the two spatial response matrices.
    response = np.zeros((3, 3, n, n))
    bill["graph_ns"] += time.process_time_ns() - t0
    for t in (0, 1):
        for v in range(n):
            key = t, v
            if not g.adj[key] or not g.rev[key]:
                continue
            m = len(g.adj[key]) + len(g.rev[key])
            products = g.products(key)
            check(
                m <= PLAN["max_degree"] and products <= PLAN["max_products_per_vertex"],
                "bounded block",
            )
            counts["blocks"] += 1
            counts["products"] += products
            counts["max_degree"] = max(m, counts["max_degree"])
            counts["cubes"] += m**3
            counts["triangular_rhs"] += m * m * len(g.rev[key])
            t0 = time.process_time_ns()
            b = block(g, key, None)
            bill["block_ns"] += time.process_time_ns() - t0
            t0 = time.process_time_ns()
            eye = np.eye(m)
            k = len(b.incoming)
            tau = PLAN["tau"]
            b.filtered = np.linalg.solve(eye + tau * b.lap, eye[:, :k])[k:] / tau
            bill["resolvent_ns"] += time.process_time_ns() - t0
            t0 = time.process_time_ns()
            for i, (s, x) in enumerate(b.incoming):
                for j, (u, y) in enumerate(b.outgoing):
                    if x == y:
                        continue
                    values = np.array([b.raw[j, i], b.first[j, i], b.filtered[j, i]])
                    if s == u:
                        response[:, 1 + s, x, y] += values
                    else:
                        response[:, 0, x, y] += values if t else -values
            bill["contraction_ns"] += time.process_time_ns() - t0
    W, L, K = response
    check(np.array_equal(W[0], E1.astype(float) - E0), "raw temporal identity")
    # Compare against a deliberately simple lookup by reciprocal motif.
    isolated = np.where(active & active.T, 4, 3)
    counts["shape_departures"] = int(
        np.count_nonzero(np.abs(K[0] - W[0] / isolated) > 1e-10)
    )
    counts["new_on_persist"] = int(np.count_nonzero((E0 & E1) & (np.abs(K[0]) > 1e-10)))
    counts["spatial_pairs"] = int(
        np.count_nonzero(np.any(np.abs(K[1:]) > 1e-10, axis=0))
    )
    counts["signed_spatial"] = int(
        np.count_nonzero(
            np.any(np.abs(K[1:] - K[1:].transpose(0, 2, 1)) > 1e-10, axis=0)
        )
    )
    direct["isolated"] = W[0] / isolated

    def terms(values):
        r, a, b = values
        return {
            "time": r,
            "reverse_time": r.T,
            "out": r.sum(1)[:, None],
            "in": r.sum(0),
            "spatial0": a,
            "spatial1": b,
            "signed0": a - a.T,
            "signed1": b - b.T,
        }

    direct.update({"raw_" + name: value for name, value in terms(W).items()})
    return (direct, terms(L), terms(K)), counts


def prefix_features(stages, bill):
    old, new = stages
    names = tuple(sorted(set(old["contacts"]) & set(new["contacts"])))
    n = len(names)
    check(2 <= n <= PLAN["max_contacts"], "contact support")
    x, y = np.nonzero(~np.eye(n, dtype=bool))
    t0 = time.process_time_ns()
    a, b = (frame(s, names) for s in stages)
    features = {"price": price_features(a, b)}
    coverage = {"contacts": n, "ordered": len(x), "flat": int((b.gain == 0).sum())}
    bill["price_ns"] += time.process_time_ns() - t0
    for kind in ("flat", "synergy"):
        groups, counts = solve((a, b), kind, bill)
        for group, values in zip(("direct", "first", "filter"), groups, strict=True):
            features[f"{kind}_{group}"] = values
        coverage.update({kind + "_" + k: v for k, v in counts.items()})
    data = {}
    for group, f in features.items():
        data[group] = np.column_stack(
            [np.broadcast_to(z, (n, n))[x, y] for z in f.values()]
        ).astype(float)
    cols = {group: list(f) for group, f in features.items()}
    return names, b.conditional[x, y], data, cols, coverage


@dataclass
class Panel:
    rows: list
    prefixes: list
    episodes: list
    features: dict
    columns: dict
    carry: np.ndarray
    target: np.ndarray
    starts: np.ndarray
    widths: np.ndarray
    train: np.ndarray
    weights: np.ndarray


def samples(records, bill):
    rows = []
    prefixes = []
    episodes = []
    matrices = defaultdict(list)
    carry = []
    labels = []
    seen = set()
    offset = 0
    columns = None
    for d in records:
        case, split = d["case"], d["split"]
        check(case not in seen and split in ("train", "test", "pilot"), "founder split")
        seen.add(case)
        if split == "pilot":
            continue
        stages = d["stages"]
        check(len(stages) >= 3, "short trajectory")
        for t in range(1, len(stages) - 1):
            names, current, f, cols, cov = prefix_features(stages[t - 1 : t + 1], bill)
            check(columns is None or columns == cols, "feature identity")
            columns = cols
            n = len(names)
            info = {"case": case, "split": split, "t": t}
            nxt = stages[t + 1]
            missing = len(set(names) - set(nxt["contacts"]))
            prefixes.append({**info, **cov, "missing_next": missing})
            if missing:
                # The candidate set is fixed before checking remeasurement.
                # Never remove just the unpriced partners from a ranking.
                continue
            future = frame(nxt, names)
            xi, yi = np.nonzero(~np.eye(n, dtype=bool))
            truth = future.conditional[xi, yi]
            all_names = tuple(nxt["contacts"])
            future_all = frame(nxt, all_names)
            for x, name in enumerate(names):
                target = truth[xi == x]
                rows.append(
                    {
                        **info,
                        "x": name,
                        "size": n - 1,
                        "changed": int(np.any(target != current[xi == x])),
                        "nonflat": int(np.ptp(target) > 0),
                        "best": int(target.max()),
                        "arrival": int(
                            future_all.conditional[all_names.index(name)].max()
                            - target.max()
                        ),
                    }
                )
            for k, values in f.items():
                matrices[k].append(values)
            carry.append(current)
            labels.append(truth)
            episodes.append((case, offset, n))
            offset += len(truth)
    widths = np.array([r["size"] for r in rows])
    starts = widths.cumsum() - widths
    train = np.repeat([r["split"] == "train" for r in rows], widths)
    cases = Counter(r["case"] for r in rows)
    # Equal weight per founder, then per query, then per available partner.
    w = np.repeat([1 / cases[r["case"]] / r["size"] for r in rows], widths)
    w[~train] = 0
    check(w.sum() > 0 and np.any(~train), "need train and held queries")
    return Panel(
        rows,
        prefixes,
        episodes,
        {k: np.vstack(a) for k, a in matrices.items()},
        columns,
        np.concatenate(carry),
        np.concatenate(labels),
        starts,
        widths,
        train,
        w / w.sum(),
    )


def scale(data, weights):
    centered = data - weights @ data
    spread = np.sqrt(weights @ (centered**2))
    return centered / np.where(spread > 1e-9, spread, np.inf)


def ridge(z, y, w):
    """Solve the weighted training loss with standardized columns."""
    response = y - w @ y
    left = z.T * w
    coef = np.linalg.solve(
        left @ z + PLAN["ridge"] * np.eye(z.shape[1]), left @ response
    )
    return z @ coef + w @ y


def residual_model(panel, control):
    """Keep earlier forecasts fixed when extra columns carry no novel information.

    Subtract the training projection of each new channel on the baseline
    and apply a fixed ridge penalty to these residuals. The same transform
    is applied to held rows. Exact duplicate columns collapse to zero.
    """
    w = panel.weights
    y = panel.target - panel.carry
    base = scale(control, w)
    ref = ridge(base, y, w)
    left = base.T * w
    project = np.linalg.pinv(left @ base, hermitian=True, rcond=1e-10) @ left

    def apply(extra):
        x = scale(extra, w)
        dx = x - base @ (project @ x)
        pred = ref + ridge(scale(dx, w), y - ref, w)
        energy = float(w @ (dx**2).sum(1)) / max(1, float(w @ (x**2).sum(1)))
        return panel.carry + pred, energy

    return panel.carry + ref, apply


def permutation(panel, kind, rng):
    """Displace the response while preserving the geometry of the null.

    A vertex permutation preserves every directed relation up to relabeling.
    The second control shuffles within each x and temporal motif preserving
    W, reciprocal flags, and positive interaction flags for the ordered pair.
    """
    maps = {}
    out = np.arange(len(panel.carry))
    if kind == "motif":
        bits = []
        for graph, names in (
            ("flat", ("edge0", "edge1", "reverse0", "reverse1")),
            ("synergy", ("edge0", "edge1")),
        ):
            key = graph + "_direct"
            bits.extend(
                panel.features[key][:, panel.columns[key].index(name)] for name in names
            )
        motif = sum(b.astype(int) << i for i, b in enumerate(bits))
    for case, offset, n in panel.episodes:
        if kind == "vertex":
            if (case, n) not in maps:
                maps[case, n] = rng.permutation(n)
            perm = maps[case, n]
            x, y = np.nonzero(~np.eye(n, dtype=bool))
            out[offset : offset + len(x)] = (
                offset + perm[x] * (n - 1) + perm[y] - (perm[y] > perm[x])
            )
        else:
            width = n - 1
            by_shape = defaultdict(list)
            for j in range(width * n):
                by_shape[j // width, int(motif[offset + j])].append(offset + j)
            for ids in by_shape.values():
                if len(ids) > 1:
                    out[ids] = rng.permutation(ids)
    check(
        np.array_equal(np.sort(out), np.arange(len(out)))
        and np.array_equal(panel.train[out], panel.train),
        "permutation",
    )
    return out


def forecasts(panel, bill):
    t0 = time.process_time_ns()
    model = {"carry": panel.carry}
    F = panel.features
    price = F["price"]
    direct = np.column_stack([price, F["flat_direct"], F["synergy_direct"]])
    first = np.column_stack([direct, F["flat_first"], F["synergy_first"]])
    K = np.column_stack([F["flat_filter"], F["synergy_filter"]])
    w = panel.weights
    model["price"] = panel.carry + ridge(scale(price, w), panel.target - panel.carry, w)
    model["direct"], without = residual_model(panel, direct)
    model["first"], with_first = residual_model(panel, first)
    model["filtered"], e0 = without(K)
    model["both"], e1 = with_first(K)
    bill["fit_ns"] += time.process_time_ns() - t0
    diag = {"residual_energy_after_direct": e0, "residual_energy_after_first": e1}
    t0 = time.process_time_ns()
    rng = np.random.default_rng(PLAN["seed"])
    for i in range(PLAN["nulls"]):
        kind = "vertex" if i % 2 == 0 else "motif"
        idx = permutation(panel, kind, rng)
        model[f"{kind}_{i:02}"], _ = with_first(K[idx])
        diag.setdefault(kind + "_displaced", []).append(
            float(np.mean(np.any(K[idx] != K, axis=1)))
        )
    bill["null_ns"] += time.process_time_ns() - t0
    return model, diag


def metric(panel, pred):
    """Average future price over all maximizers of the prefix forecast."""
    starts, widths = panel.starts, panel.widths
    target = panel.target
    check(np.isfinite(pred).all(), "invalid predictor")
    best = np.maximum.reduceat(target, starts)
    top = np.maximum.reduceat(pred, starts)
    win = np.abs(pred - np.repeat(top, widths)) <= 1e-8
    ties = np.add.reduceat(win, starts)
    picked = np.add.reduceat(win * target, starts) / ties
    hit = np.add.reduceat(win & (target == np.repeat(best, widths)), starts) / ties
    mse = np.add.reduceat((pred - target) ** 2, starts) / widths
    return {"regret": best - picked, "hit": hit, "ties": ties, "mse": mse}


def mean_stats(r):
    return {
        "regret": r["regret"].mean(),
        "hit": r["hit"].mean(),
        "ties": r["ties"].mean(),
        "rmse": np.sqrt(r["mse"].mean()),
    }


def results(panel, model):
    held = [i for i, r in enumerate(panel.rows) if r["split"] == "test"]
    cases = sorted({panel.rows[i]["case"] for i in held})
    rng = np.random.default_rng(PLAN["seed"] + 1)
    draws = rng.integers(len(cases), size=(PLAN["bootstrap"], len(cases)))
    groups = defaultdict(list)
    for i in held:
        groups[panel.rows[i]["case"]].append(i)
    founder = []
    queries = [panel.rows[i].copy() for i in held]
    stats = {}
    summary = {}
    for name, pred in model.items():
        scores = metric(panel, pred)
        stats[name] = {
            k: np.array([np.mean(v[groups[c]]) for c in cases])
            for k, v in scores.items()
        }
        agg = mean_stats(stats[name])
        for group in ("nonflat", "changed"):
            subset = [[i for i in groups[c] if panel.rows[i][group]] for c in cases]
            values = [scores["regret"][ids].mean() for ids in subset if ids]
            agg["regret_" + group] = np.mean(values) if values else None
        summary[name] = agg
        if "_" not in name:
            for j, c in enumerate(cases):
                founder.append(
                    {
                        "case": c,
                        "model": name,
                        **{k: v[j] for k, v in stats[name].items()},
                    }
                )
            for row, i in zip(queries, held, strict=True):
                row.update({name + "_" + k: v[i] for k, v in scores.items()})
    contrasts = {}
    for a, b in (
        ("price", "carry"),
        ("direct", "price"),
        ("first", "direct"),
        ("filtered", "direct"),
        ("both", "first"),
        ("both", "carry"),
    ):
        contrasts[a + "-" + b] = {}
        for field in ("regret", "rmse"):

            def value(k, idx, key=field):
                if key == "regret":
                    return stats[k][key][idx].mean(axis=-1)
                return np.sqrt(stats[k]["mse"][idx].mean(axis=-1))

            delta = value(a, draws) - value(b, draws)
            diff = summary[a][field] - summary[b][field]
            contrasts[a + "-" + b][field] = [diff, *np.quantile(delta, [0.025, 0.975])]
        d = stats[a]["regret"] - stats[b]["regret"]
        contrasts[a + "-" + b]["better_equal_worse"] = [
            int(np.sum(z)) for z in (d < -1e-9, np.abs(d) <= 1e-9, d > 1e-9)
        ]
    nulls = {}
    for kind in ("vertex", "motif"):
        nulls[kind] = {}
        for field in ("regret", "rmse"):
            v = np.array(
                [a[field] for k, a in summary.items() if k.startswith(kind + "_")]
            )
            nulls[kind][field] = {
                "min_med_max": np.quantile(v, [0, 0.5, 1]).tolist(),
                "as_good_as_both": int((v <= summary["both"][field] + 1e-9).sum()),
            }
    return (
        queries,
        founder,
        {
            "founders": len(cases),
            "scores": summary,
            "contrasts": contrasts,
            "shape_nulls": nulls,
        },
    )


def coverage(panel, part):
    rows = [r for r in panel.rows if r["split"] == part]
    prefixes = [r for r in panel.prefixes if r["split"] == part]
    out = {
        "founders": len({r["case"] for r in prefixes}),
        "prefixes": len(prefixes),
        "queries": len(rows),
        "changed_queries": sum(r["changed"] for r in rows),
        "informative": sum(r["nonflat"] for r in rows),
        "zero_only": sum(not r["best"] for r in rows),
        "new_better": sum(r["arrival"] > 0 for r in rows),
        "observable_gain": sum(r["best"] for r in rows),
    }
    for k in prefixes[0]:
        if k not in ("case", "split", "t"):
            vals = [r[k] for r in prefixes]
            out[k] = max(vals) if k.endswith("_max_degree") else sum(vals)
            if k.endswith(("_changed_multi", "_shape_departures", "_new_on_persist")):
                out[k + "_prefixes"] = sum(v > 0 for v in vals)
    return out


def evaluate(source):
    bill = Counter()
    records = [json.loads(line) for line in source.read_text().splitlines()]
    t0 = time.process_time_ns()
    panel = samples(records, bill)
    bill["sample_ns"] = time.process_time_ns() - t0
    model, diagnostics = forecasts(panel, bill)
    queries, founders, summary = results(panel, model)
    summary.update(
        source=hashlib.sha256(source.read_bytes()).hexdigest(),
        pilot=sum(r["split"] == "pilot" for r in records),
        coverage={part: coverage(panel, part) for part in ("train", "test")},
        diagnostics=diagnostics,
        columns=panel.columns,
    )
    return (
        {"queries": queries, "founders": founders, "prefixes": panel.prefixes},
        summary,
        bill,
    )


def test():
    def stage(k):
        n = 5
        s = np.array([0, 2, 0, k % 2, 0])
        pairs = []
        for i in range(n):
            for j in range(i + 1, n):
                gain = (i + j + k) % 4 == 0 or (3 * i + 2 * j + k) % 7 == 0
                pairs.append([i, j, int(10 - s[i] - s[j] - gain)])
        return {
            "contacts": list("abcde"),
            "B": 10,
            "single": (10 - s).tolist(),
            "pairs": pairs,
        }

    bill = Counter()
    train = [
        {
            "case": str(k),
            "split": "train" if k < 4 else "test",
            "stages": [stage(t + k) for t in range(4)],
        }
        for k in range(6)
    ]
    p = samples(train, bill)
    models, _ = forecasts(p, bill)
    ties = metric(p, np.zeros_like(p.target))
    for j, start in enumerate(p.starts):
        y = p.target[start : start + p.widths[j]]
        check(abs(ties["regret"][j] - (y.max() - y.mean())) < 1e-10, "tie average")
    p.target[~p.train] += 11
    trial, _ = forecasts(p, bill)
    check(
        all(np.array_equal(a, trial[k]) for k, a in models.items()),
        "held label leakage",
    )
    # Local order is irrelevant once contact names are matched.
    q = stage(0)
    rev = {
        **q,
        "contacts": q["contacts"][::-1],
        "single": q["single"][::-1],
        "pairs": [[4 - j, 4 - i, c] for i, j, c in q["pairs"]],
    }
    F = prefix_features([q, stage(1)], bill)[2]
    G = prefix_features([rev, stage(1)], bill)[2]
    check(all(np.allclose(F[k], G[k]) for k in F), "local order")
    # Do not silently drop a future partner while ranking the remaining set.
    train[-1]["stages"][-1]["contacts"][0] = "unseen"
    masked = samples(train, bill)
    check(
        masked.prefixes[-1]["missing_next"] == 1
        and len(masked.rows) == len(p.rows) - 5,
        "mask",
    )
    check(any(r["flat_changed_multi"] for r in p.prefixes), "overlap")
    print("ok: label isolation, scrambled local IDs, menu loss, ties, active overlap")


def clean(x):
    if isinstance(x, dict):
        return {k: clean(v) for k, v in x.items()}
    if isinstance(x, list):
        return [clean(v) for v in x]
    if isinstance(x, (float, np.floating)):
        check(np.isfinite(x), "nonfinite")
        return round(float(x), 10)
    if isinstance(x, np.integer):
        return int(x)
    return x


def save(out, tables, summary, bill, verify):
    if not verify:
        out.mkdir(parents=True, exist_ok=True)

    def write(name, data):
        path = out / name
        if verify:
            check(path.read_bytes() == data.encode(), f"mismatch {name}")
        else:
            with path.open("x") as f:
                f.write(data)

    if (out / "PLAN.json").exists():
        check(json.loads((out / "PLAN.json").read_text()) == PLAN, "protocol change")
    else:
        write("PLAN.json", json.dumps(PLAN, indent=2) + "\n")
    for name, rows in tables.items():
        stream = io.StringIO()
        writer = csv.DictWriter(
            stream, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(map(clean, rows))
        write(name + ".tsv", stream.getvalue())
    write("summary.json", json.dumps(clean(summary), sort_keys=True, indent=2) + "\n")
    if not verify:
        write("timings.json", json.dumps(dict(bill), sort_keys=True, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("series", type=Path, nargs="?")
    parser.add_argument("out", type=Path, nargs="?")
    parser.add_argument("--test", action="store_true")
    parser.add_argument(
        "--check",
        action="store_true",
        help="verify deterministic output apart from CPU timings",
    )
    args = parser.parse_args()
    if args.test:
        test()
        if not args.series:
            return
    if not args.series or not args.out:
        parser.error("specify SERIES.jsonl OUT")
    tables, summary, bill = evaluate(args.series)
    save(args.out, tables, summary, bill, args.check)
    print(json.dumps(clean(summary["contrasts"]["both-first"])))


if __name__ == "__main__":
    main()
