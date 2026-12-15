"""Forecast delayed partner gains with signed double covers on changing menus.

python3 -B docs/atg/frontier_geometry.py freeze SERIES.jsonl OUT
python3 -B docs/atg/frontier_geometry.py score SERIES.jsonl OUT
python3 -B docs/atg/frontier_geometry.py check SERIES.jsonl OUT

Freeze exports choices for a separate, prospective donor test. Scoring
rebuilds the frozen choices and checks their digest before using held
labels. Scores describe current candidates after a later menu change.
A missing action can trigger a predefined fallback or abstention, never
a zero training label. Only observed prices and installed contacts supply
labels. The path operators are advisory and cannot authorize a tree.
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
from types import SimpleNamespace

import numpy as np
import overlap_geometry as previous
from directed_geometry import Graph, block, check

PLAN = {
    "scope": "Two-window delayed partner prediction, held by founder. Train on observed conditional gain only. Separate end-to-end entry via independent native test.",
    "target": "C(x)-C(xy) at t+1. Installed x gives the singleton gain of y, installed y gives zero if x is available. Absent is unmeasured.",
    "primary": "Compare top-1 partner regret of spectral vs first. For predictions whose nominated pair is unavailable, take the common seeded fallback partner for x, then abstain. Oracle is best available prefix partner or abstain. Include every prefix x. Score RMSE only on observed labels. Count unavailable, installed, and new better alternatives.",
    "windows": [1, 2],
    "candidates": "All ordered pairs open now, including arrivals. Historical features use masks. Candidate rankings use only t-1 and t. Export one common anchor per held case and stage chosen by minimum seeded digest from at least three old open contacts when possible, else all currently open.",
    "models": ["random", "carry", "history", "direct", "first", "spectral"],
    "geometry": "Two signed double covers on flat-enabled or fully-suppressed arrows and all signed interactions, temporal equal-name links for common open contacts. Direct degree and path counts and signed W. Add first coefficient, then training-residualized K(1). Vertex and within-motif relabeling as shape controls.",
    "estimator": "Train founder-balanced ridge on corrections to latest observed gain. Distinct test founders. Resolve ties by fixed seeded digest. Paired percentile bootstrap by founder. Earlier t=1 predicts t=2 and t=2 predicts t=3.",
    "seed": 788039,
    "ridge": 0.001,
    "tau": 1,
    "max_contacts": 24,
    "max_degree": 48,
    "max_products_per_vertex": 4096,
    "nulls": 32,
    "bootstrap": 4000,
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def key(*parts):
    return digest("|".join(map(str, (PLAN["seed"], *parts))).encode())


def encoded(obj):
    return (json.dumps(previous.clean(obj), sort_keys=True, indent=2) + "\n").encode()


def table(rows):
    stream = io.StringIO()
    w = csv.DictWriter(
        stream, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n"
    )
    w.writeheader()
    w.writerows(map(previous.clean, rows))
    return stream.getvalue().encode()


@dataclass
class Snapshot:
    raw: dict
    f: previous.Frame
    index: dict
    installed: set

    @property
    def names(self):
        return self.f.names


def snapshot(s):
    names = tuple(sorted(s["contacts"]))
    installed = set(s["installed"])
    check(
        not installed.intersection(names) and 2 <= len(names) <= PLAN["max_contacts"],
        "contact identity",
    )
    f = previous.frame(s, names)
    return Snapshot(s, f, {x: i for i, x in enumerate(names)}, installed)


def extend(values, stage, names):
    """Align values by identity. Missing coordinates have explicit feature masks."""
    matrix = np.broadcast_to(values, (len(stage.names),) * 2)
    result = np.zeros((len(names),) * 2)
    common = [x for x in names if x in stage.index]
    pos = [names.index(x) for x in common]
    orig = [stage.index[x] for x in common]
    result[np.ix_(pos, pos)] = matrix[np.ix_(orig, orig)]
    return result


def history(stages, names, stats):
    old, new = stages
    rows = {}
    known = np.array([x in old.index for x in names])
    matched = known[:, None] & known
    for name, val in (
        ("matched", known),
        ("installed", np.array([x in old.installed for x in names])),
    ):
        rows[name + "_x"] = val[:, None]
        rows[name + "_y"] = val
    rows["pair_known"] = matched
    rows["prior_count"] = len(old.names)
    rows["current_count"] = len(new.names)
    winners = []
    for t, snap in enumerate(stages):
        d = snap.f
        raw = snap.raw
        roots = raw["roots"]
        winners.append({r["root"] for r in roots if r["B"] == d.level})
        check(winners[-1], "no envelope root")
        # A local contact belongs to one root on these inputs. Encode the
        # nearest eligible root's margin and quoted gain, never its label.
        n = len(snap.names)
        idx = [raw["contacts"].index(x) for x in snap.names]
        eligible = np.zeros(n)
        margin = np.full(n, np.inf)
        local = np.zeros(n)
        for root in roots:
            for i, k in enumerate(idx):
                p = root["single"][k]
                if p is None:
                    continue
                gap = root["B"] - d.level
                check(gap >= 0 and p <= root["B"], "root price")
                eligible[i] += 1
                if margin[i] > gap:
                    margin[i] = gap
                    local[i] = root["B"] - p
        check(np.all(eligible <= 1), "multi-root contact")
        margin[~np.isfinite(margin)] = 0
        base = {
            "I": d.interaction,
            "pos": d.interaction > 0,
            "neg": d.interaction < 0,
            "g": d.conditional,
            "rev": d.conditional.T,
            "slot": d.slot,
            "shared": d.root,
            "base": d.level,
            "g_pos": d.conditional > 0,
        }
        for field, val in (
            ("single", d.gain),
            ("flat", d.gain == 0),
            ("eligible", eligible),
            ("margin", margin),
            ("local", local),
            ("won", margin == 0),
            ("mean", d.conditional.mean(1)),
            ("peak", d.conditional.max(1)),
            ("compete", (d.conditional > 0).sum(1)),
        ):
            base[field + "_x"] = val[:, None]
            base[field + "_y"] = val
        for field, data in base.items():
            rows[f"{field}{t}"] = extend(data, snap, names)
    for field in ("I", "g", "rev", "margin_x", "margin_y", "single_x", "single_y"):
        delta = (rows[field + "1"] - rows[field + "0"]) * matched
        rows[field + "_delta"] = delta
        rows[field + "_abs"] = np.abs(delta)
    stats["root_turn"] = int(not winners[0] & winners[1])
    rows["root_turn"] = stats["root_turn"]
    rows["new_to_menu"] = ~known
    return rows


def adjacency(frame, directed):
    if directed:
        # Positive arrows enable an otherwise flat target. Negative arrows
        # remove the target's entire standalone saving. Both use optional prices.
        sy = frame.gain
        G = frame.conditional
        edges = ((sy == 0) & (G > 0)).astype(int) - ((sy > 0) & (G == 0)).astype(int)
        np.fill_diagonal(edges, 0)
        return edges
    return np.sign(frame.interaction).astype(int)


def lift(stages, arcs):
    """Opposite sheets are joined by negative spatial arrows only."""
    spatial = set()
    for t, (snap, m) in enumerate(zip(stages, arcs, strict=True)):
        for i, j in zip(*np.nonzero(m), strict=True):
            for sheet in range(2):
                opposite = int(m[i, j] < 0)
                spatial.add(
                    ((t, snap.names[i], sheet), (t, snap.names[j], sheet ^ opposite))
                )
    common = set(stages[0].names) & set(stages[1].names)
    spatial.update(((0, x, s), (1, x, s)) for x in common for s in range(2))
    return Graph(spatial)


def response(stages, arcs, bill, sheet=0):
    """Sum same-sheet minus opposite-sheet coefficients at each marked vertex.

    The deck symmetry makes one representative per vertex sufficient. A
    negative interaction carries a sign change between contact sheets.
    All inversions are ordinary positive-definite solves on the unsigned lift.
    """
    now = stages[1]
    n = len(now.names)
    common = set(stages[0].names) & set(now.names)
    g = lift(stages, arcs)
    out = np.zeros((3, 3, n, n))
    stats = {"blocks": 0, "max_degree": 0, "products": 0, "cubes": 0, "rhs": 0}
    for t, snap in enumerate(stages):
        for v in snap.names:
            vertex = t, v, sheet
            k = len(g.rev[vertex])
            size = k + len(g.adj[vertex])
            if not k or size == k:
                continue
            paths = g.products(vertex)
            check(
                size <= PLAN["max_degree"] and paths <= PLAN["max_products_per_vertex"],
                "local cap",
            )
            stats["blocks"] += 1
            stats["max_degree"] = max(stats["max_degree"], size)
            stats["products"] += paths
            stats["cubes"] += size**3
            stats["rhs"] += size * size * k
            start = time.process_time_ns()
            b = block(g, vertex, None)
            bill["block_ns"] += time.process_time_ns() - start
            start = time.process_time_ns()
            eye = np.eye(size)
            tau = PLAN["tau"]
            b.filtered = np.linalg.solve(eye + tau * b.lap, eye[:, :k])[k:] / tau
            bill["solve_ns"] += time.process_time_ns() - start
            start = time.process_time_ns()
            for i, (p, x, a) in enumerate(b.incoming):
                for j, (q, y, c) in enumerate(b.outgoing):
                    if x == y or x not in now.index or y not in now.index:
                        continue
                    if p != q and not (x in common and y in common):
                        continue
                    sign = 1 if a == c else -1
                    if p != q and t == 0:
                        sign = -sign
                    pos = p + 1 if p == q else 0
                    out[:, pos, now.index[x], now.index[y]] += sign * np.array(
                        [b.raw[j, i], b.first[j, i], b.filtered[j, i]]
                    )
            bill["contract_ns"] += time.process_time_ns() - start
    return out, stats


def geometry(stages, kind, bill):
    old, new = stages
    names = new.names
    measured = np.array([x in old.index for x in names])
    pairs = measured[:, None] & measured
    arcs = [adjacency(s.f, kind == "directed") for s in stages]
    prior = extend(arcs[0], old, names)
    latest = arcs[1]
    values, stats = response(stages, arcs, bill)
    raw, L, K = values
    expected = (latest - prior) * pairs
    check(np.allclose(raw[0], expected, atol=1e-10, rtol=0), "signed temporal response")
    active = (prior != 0) | (latest != 0)
    degree = (active | active.T).sum(1)
    multi = active & ((degree > 1) | (degree[:, None] > 1)) & pairs
    stats.update(
        prior_positive=int((arcs[0] > 0).sum()),
        prior_negative=int((arcs[0] < 0).sum()),
        positive=int((latest > 0).sum()),
        negative=int((latest < 0).sum()),
        flips=int(((prior * latest) < 0).sum()),
        moves=np.count_nonzero(expected),
        multi=int(multi.sum()),
        changed_multi=np.count_nonzero(multi & (expected != 0)),
        persist_response=np.count_nonzero((expected == 0) & (np.abs(K[0]) > 1e-10)),
    )
    d = {
        "multi": multi,
        "early": prior,
        "recent": latest,
        "early_rev": prior.T,
        "recent_rev": latest.T,
        "flip": prior * latest < 0,
        "mixed": prior * latest,
        "move": np.abs(expected),
    }
    for t, (m, snap) in enumerate(zip(arcs, stages, strict=True)):
        P = (m > 0).astype(float)
        N = (m < 0).astype(float)
        for name, val in (("pos", P), ("neg", N)):
            d[f"{name}_in{t}"] = extend(val.sum(0), snap, names)
            d[f"{name}_out{t}"] = extend(val.sum(1)[:, None], snap, names)
        for name, val in (
            ("pp", P @ P),
            ("pn", P @ N),
            ("np", N @ P),
            ("nn", N @ N),
            ("source", m.T @ m),
            ("target", m @ m.T),
        ):
            d[f"{name}{t}"] = extend(val, snap, names)

    def terms(data):
        r, a, b = data
        return {
            "time": r,
            "reverse_time": r.T,
            "time_in": r.sum(0),
            "time_out": r.sum(1)[:, None],
            "spatial0": a,
            "spatial1": b,
            "signed0": a - a.T,
            "signed1": b - b.T,
        }

    d.update({"raw_" + name: v for name, v in terms(raw).items()})
    return (d, terms(L), terms(K)), stats


def features(stages, bill):
    old, new = stages
    n = len(new.names)
    x, y = np.nonzero(~np.eye(n, dtype=bool))
    common = set(old.names) & set(new.names)
    stats = {
        "contacts": n,
        "persistent": len(common),
        "arrivals": n - len(common),
        "lost": len(set(old.names) - common - new.installed),
        "installed": len(set(old.names) & new.installed),
    }
    groups = {"history": history(stages, new.names, stats)}
    for kind in ("directed", "signed"):
        values, counts = geometry(stages, kind, bill)
        stats.update({kind + "_" + k: v for k, v in counts.items()})
        for label, f in zip(("direct", "first", "filter"), values, strict=True):
            groups[kind + "_" + label] = f
    arrays = {
        name: np.column_stack(
            [np.broadcast_to(z, (n, n))[x, y] for z in f.values()]
        ).astype(float)
        for name, f in groups.items()
    }
    return arrays, {name: list(d) for name, d in groups.items()}, stats


def state(stage, x):
    if x in stage.index:
        return "open"
    if x in stage.installed:
        return "installed"
    return "absent"


def label(stage, x, y):
    # Installed actions are in every optional menu. An unavailable
    # antecedent makes the entire conditional query unmeasured.
    sx, sy = state(stage, x), state(stage, y)
    if "absent" in (sx, sy):
        return np.nan
    if sy == "installed":
        return 0.0
    if sx == "installed":
        return stage.f.gain[stage.index[y]]
    return stage.f.conditional[stage.index[x], stage.index[y]]


@dataclass
class Query:
    case: str
    t: int
    anchor: str
    partners: tuple
    start: int
    fallback: int
    tie: tuple
    selected: bool
    test: bool
    menu: dict

    @property
    def where(self):
        return slice(self.start, self.start + len(self.partners))

    def winner(self, values):
        v = values[self.where]
        best = max(v)
        return min(
            (i for i, z in enumerate(v) if z >= best - 1.0e-8), key=self.tie.__getitem__
        )


def prefix_records(records):
    """Discard the last held stage and omit the pilot before feature extraction."""
    out = []
    seen = set()
    for r in records:
        check(
            r["case"] not in seen and r["split"] in ("train", "pilot", "test"),
            "founder split",
        )
        seen.add(r["case"])
        if r["split"] == "pilot":
            continue
        keep = 4 if r["split"] == "train" else 3
        stages = r["stages"][:keep]
        check(len(stages) == keep, "short prefix")
        out.append({"case": r["case"], "split": r["split"], "stages": stages})
    return out


def panel_data(records, bill):
    matrices = defaultdict(list)
    carry = []
    episodes = []
    samples = []
    columns = None
    coverage = []
    random = []
    train_labels = []
    for r in records:
        case = r["case"]
        held = r["split"] == "test"
        for t in PLAN["windows"]:
            old, new = stages = [snapshot(s) for s in r["stages"][t - 1 : t + 1]]
            next_stage = None if held else snapshot(r["stages"][t + 1])
            f, cols, stats = features(stages, bill)
            check(columns is None or columns == cols, "feature identity")
            columns = cols
            coverage.append({"case": case, "split": r["split"], "t": t, **stats})
            for k, values in f.items():
                matrices[k].append(values)
            names = new.names
            matched = sorted(set(old.names) & set(names))
            shortlist = matched if len(matched) >= 3 else names
            xstar = min(shortlist, key=lambda x: key(case, t, "anchor", x))
            local = {n: i for i, n in enumerate(new.raw["contacts"])}
            episodes.append(
                (case, t, len(carry), names, [x in old.index for x in names])
            )
            for i, x in enumerate(names):
                others = tuple(y for y in names if y != x)
                fallback = min(
                    range(len(others)),
                    key=lambda j: key(case, t, "fallback", x, others[j]),
                )
                tie = tuple(key(case, t, "tie", x, y) for y in others)
                samples.append(
                    Query(
                        case,
                        t,
                        x,
                        others,
                        len(carry),
                        fallback,
                        tie,
                        x == xstar,
                        held,
                        local,
                    )
                )
                for y in others:
                    j = new.index[y]
                    carry.append(new.f.conditional[i, j])
                    random.append(int(key(case, t, "random", x, y)[:12], 16) / 2**48)
                    train_labels.append(
                        label(next_stage, x, y) if next_stage else np.nan
                    )
    w = np.zeros(len(carry))
    train_labels = np.array(train_labels)
    observed = np.isfinite(train_labels)
    found = Counter(q.case for q in samples if observed[q.where].any())
    for q in samples:
        ok = observed[q.where]
        if ok.any():
            check(not q.test, "held label leakage")
            w[q.where] = ok / (ok.sum() * found[q.case])
    check(w.sum() > 0 and any(q.test for q in samples), "no training or test data")
    return SimpleNamespace(
        rows=samples,
        episodes=episodes,
        carry=np.array(carry),
        features={k: np.vstack(m) for k, m in matrices.items()},
        columns=columns,
        target=np.nan_to_num(train_labels),
        weights=w / w.sum(),
        observed=observed,
        coverage=coverage,
        random=np.array(random),
    )


def predict(panel, bill):
    check(previous.PLAN["ridge"] == PLAN["ridge"], "ridge settings")
    start = time.process_time_ns()
    model = {"random": panel.random, "carry": panel.carry}
    F = panel.features
    history = F["history"]
    direct = np.column_stack([history, F["directed_direct"], F["signed_direct"]])
    first = np.column_stack([direct, F["directed_first"], F["signed_first"]])
    K = np.column_stack([F["directed_filter"], F["signed_filter"]])
    w = panel.weights
    model["history"] = panel.carry + previous.ridge(
        previous.scale(history, w), panel.target - panel.carry, w
    )
    model["direct"] = panel.carry + previous.ridge(
        previous.scale(direct, w), panel.target - panel.carry, w
    )
    model["first"], expand = previous.residual_model(panel, first)
    model["spectral"], energy = expand(K)
    bill["fit_ns"] += time.process_time_ns() - start
    check(all(np.isfinite(v).all() for v in model.values()), "nonfinite output")
    return model, K, expand, energy


def choices(panel, model):
    rows = []
    for q in panel.rows:
        if not q.test:
            continue
        for arm in PLAN["models"]:
            chosen = q.winner(model[arm])
            y = q.partners[chosen]
            fallback = q.partners[q.fallback]
            rows.append(
                {
                    "case": q.case,
                    "t": q.t,
                    "model": arm,
                    "anchor": q.anchor,
                    "partner": y,
                    "fallback_partner": fallback,
                    "anchor_id": q.menu[q.anchor],
                    "partner_id": q.menu[y],
                    "fallback_partner_id": q.menu[fallback],
                    "selected": int(q.selected),
                }
            )
    return rows


def freeze(records, panel, model, out, verify):
    rows = choices(panel, model)
    proposals = table([r for r in rows if r["selected"]])
    all_proposals = table(rows)
    pins = {
        "choices_sha256": digest(proposals),
        "rankings_sha256": digest(all_proposals),
        "train_and_prefix_sha256": digest(encoded(records)),
        "plan_sha256": digest(encoded(PLAN)),
        "training_founders": sum(r["split"] == "train" for r in records),
        "held_founders": sum(r["split"] == "test" for r in records),
    }
    for name, value in (
        ("choices.tsv", proposals),
        ("rankings.tsv", all_proposals),
        ("freeze.json", encoded(pins)),
    ):
        if verify:
            check((out / name).read_bytes() == value, f"freeze mismatch {name}")
        else:
            with (out / name).open("xb") as f:
                f.write(value)
    return pins


def forecast_file(path, out, verify):
    if not verify:
        out.mkdir(exist_ok=True, parents=True)
        if not (out / "PLAN.json").exists():
            (out / "PLAN.json").write_bytes(encoded(PLAN))
    check(json.loads((out / "PLAN.json").read_text()) == PLAN, "protocol change")
    records = prefix_records(json.loads(line) for line in path.read_text().splitlines())
    bill = Counter()
    start = time.process_time_ns()
    panel = panel_data(records, bill)
    bill["prepare_ns"] = time.process_time_ns() - start
    model, K, expand, energy = predict(panel, bill)
    pins = freeze(records, panel, model, out, verify)
    print(json.dumps(pins))
    return panel, model, K, expand, energy, bill


def perm_groups(panel):
    F = panel.features
    # Hold the signs and oriented roles of the same candidate fixed, then
    # permute the additional response *within* each anchor and motif.
    motifs = np.zeros(len(panel.carry), dtype=int)
    for group, names in (
        ("directed_direct", ("early", "recent", "early_rev", "recent_rev")),
        ("signed_direct", ("early", "recent")),
    ):
        for name in names:
            idx = panel.columns[group].index(name)
            motifs = 3 * motifs + F[group][:, idx].astype(int) + 1
    for case, t, offset, names, common in panel.episodes:
        n = len(names)
        x, y = np.nonzero(~np.eye(n, dtype=bool))
        vertices = defaultdict(list)
        pairs = defaultdict(list)
        for i, old in enumerate(common):
            vertices[old].append(i)
        for j, (u, v) in enumerate(zip(x, y, strict=True)):
            pairs[u, common[v], motifs[offset + j]].append(offset + j)
        yield (
            case,
            t,
            offset,
            n,
            x,
            y,
            list(vertices.values()),
            [g for g in pairs.values() if len(g) > 1],
        )


def shuffled(groups, k, i):
    index = np.arange(len(k))
    for case, t, offset, n, x, y, vertices, pairs in groups:
        rng = np.random.default_rng(int(key(case, t, "null", i)[:16], 16))
        if i % 2 == 0:
            # One relabeling on both layers, preserving presence masks.
            a = np.arange(n)
            for ids in vertices:
                a[ids] = rng.permutation(ids)
            index[offset : offset + len(x)] = (
                offset + a[x] * (n - 1) + a[y] - (a[y] > a[x])
            )
        else:
            for ids in pairs:
                index[ids] = rng.permutation(ids)
    check(np.array_equal(np.sort(index), np.arange(len(index))), "permutation")
    return k[index]


def outcomes(path, panel):
    """Only invoked after verifying exact equality to frozen predictions."""
    test = {
        r["case"]: r["stages"]
        for r in map(json.loads, path.read_text().splitlines())
        if r["split"] == "test"
    }
    result = []
    actual = []
    cache = {}
    for q in panel.rows:
        if not q.test:
            continue
        if (q.case, q.t) not in cache:
            sequence = test[q.case]
            old = snapshot(sequence[q.t])
            now = snapshot(sequence[q.t + 1])

            def winners(s):
                return {r["root"] for r in s.raw["roots"] if r["B"] == s.f.level}

            cache[q.case, q.t] = now, int(not winners(old) & winners(now))
        stage, switch = cache[q.case, q.t]
        x = q.anchor
        truth = np.array([label(stage, x, y) for y in q.partners])
        valid = np.isfinite(truth)
        best = np.max(truth[valid], initial=0)
        new = [y for y in stage.names if y not in q.menu]
        extra = (
            max([best] + [v for y in new if np.isfinite(v := label(stage, x, y))])
            - best
        )
        result.append(
            {
                "case": q.case,
                "t": q.t,
                "x": x,
                "selected": int(q.selected),
                "switch": switch,
                "anchor": state(stage, x),
                "n": len(q.partners),
                "known": int(valid.sum()),
                "absent": int((~valid).sum()),
                "installed": sum(
                    valid[i] and "installed" in (state(stage, x), state(stage, y))
                    for i, y in enumerate(q.partners)
                ),
                "oracle": best,
                "new_better": extra,
            }
        )
        actual.append((q, truth, valid, best))
    return result, actual


def assess(values, actual, queries, name=None):
    pooled = defaultdict(list)
    for i, (q, truth, valid, best) in enumerate(actual):
        j = q.winner(values)
        unknown = not valid[j]
        pick = q.fallback if unknown else j
        available = valid[pick]
        utility = truth[pick] if available else 0
        # The zero above values the no-action outcome. It is not a price
        # assigned to a missing pair. Only measured entries enter SSE.
        error = values[q.where][valid] - truth[valid]
        row = {
            "regret": best - utility,
            "hit": float(utility == best),
            "unknown": int(unknown),
            "fallback": int(unknown and available),
            "abstain": int(not available),
            "sse": float(error @ error),
            "measured": len(error),
        }
        pooled[q.case].append(row)
        if name is not None:
            queries[i].update(
                {name + "_" + k: v for k, v in row.items() if k != "measured"}
            )
    return {
        case: {
            **{
                k: np.mean([r[k] for r in part])
                for k in ("regret", "hit", "unknown", "fallback", "abstain")
            },
            "mse": sum(r["sse"] for r in part) / sum(r["measured"] for r in part),
        }
        for case, part in pooled.items()
    }


def totals(by_case):
    out = {
        k: float(np.mean([d[k] for d in by_case.values()]))
        for k in next(iter(by_case.values()))
    }
    out["rmse"] = np.sqrt(out.pop("mse"))
    return out


def compare(scores):
    names = sorted(scores["carry"])
    draws = np.random.default_rng(PLAN["seed"] + 1).integers(
        len(names), size=(PLAN["bootstrap"], len(names))
    )
    out = {}
    for a, b in (
        ("history", "carry"),
        ("direct", "history"),
        ("first", "direct"),
        ("spectral", "first"),
        ("spectral", "direct"),
        ("spectral", "history"),
    ):
        result = {}
        for metric in ("regret", "mse"):
            x, y = [
                np.array([scores[arm][case][metric] for case in names])
                for arm in (a, b)
            ]
            if metric == "regret":
                d = x - y
                result["better_equal_worse"] = [
                    int(z.sum()) for z in (d < -1e-9, np.abs(d) <= 1e-9, d > 1.0e-9)
                ]
                delta = d.mean()
                trials = d[draws].mean(1)
            else:
                metric = "rmse"
                delta = np.sqrt(x.mean()) - np.sqrt(y.mean())
                trials = np.sqrt(x[draws].mean(1)) - np.sqrt(y[draws].mean(1))
            result[metric] = [delta, *np.quantile(trials, [0.025, 0.975])]
        out[a + "-" + b] = result
    return out


def describe(queries):
    out = {}
    for label, group in (
        ("all", queries),
        ("new_root", [r for r in queries if r["switch"]]),
        ("t1", [r for r in queries if r["t"] == 1]),
        ("t2", [r for r in queries if r["t"] == 2]),
        ("selected_t2", [r for r in queries if r["t"] == 2 and r["selected"]]),
    ):
        if not group:
            continue
        out[label] = {
            "queries": len(group),
            "anchors": dict(Counter(r["anchor"] for r in group)),
            "arrival_count": sum(r["new_better"] > 0 for r in group),
            "arrival_gap": sum(r["new_better"] for r in group),
            **{
                k: sum(r[k] for r in group)
                for k in ("n", "known", "absent", "installed", "oracle")
            },
            "models": {
                m: {
                    k: sum(r[m + "_" + k] for r in group)
                    for k in ("regret", "unknown", "fallback", "abstain")
                }
                for m in PLAN["models"]
            },
        }
    return out


def score(path, out, panel, model, K, expand, energy, bill, verify):
    queries, actual = outcomes(path, panel)
    by_case = {m: assess(v, actual, queries, m) for m, v in model.items()}
    models = {m: totals(q) for m, q in by_case.items()}
    # The random arm provides an ordering only.
    models["random"].pop("rmse")
    start = time.process_time_ns()
    groups = list(perm_groups(panel))
    nulls = []
    for i in range(PLAN["nulls"]):
        noise = shuffled(groups, K, i)
        pred, _ = expand(noise)
        nulls.append(
            {
                "i": i,
                "kind": "motif" if i % 2 else "vertex",
                "changed": float((np.abs(noise - K) > 1e-10).any(1).mean()),
                **totals(assess(pred, actual, queries)),
            }
        )
    bill["null_ns"] += time.process_time_ns() - start
    placebo = {}
    for kind in ("vertex", "motif"):
        group = [r for r in nulls if r["kind"] == kind]
        placebo[kind] = {}
        for metric in ("regret", "rmse"):
            values = np.array([r[metric] for r in group])
            placebo[kind][metric] = {
                "min_med_max": np.quantile(values, [0, 0.5, 1]).tolist(),
                "as_good_as_spectral": int(
                    (values <= models["spectral"][metric] + 1e-9).sum()
                ),
            }
    coverage = {}
    for split in ("train", "test"):
        rows = [r for r in panel.coverage if r["split"] == split]
        coverage[split] = {"windows": len(rows)}
        for k in rows[0]:
            if k in ("case", "split", "t"):
                continue
            values = [int(r[k]) for r in rows]
            coverage[split][k] = max(values) if "max_degree" in k else sum(values)
            if k.endswith(("_changed_multi", "_persist_response")):
                coverage[split][k + "_windows"] = sum(v > 0 for v in values)
    summary = {
        "series_sha256": digest(path.read_bytes()),
        "train_measured": int(panel.observed.sum()),
        "coverage": coverage,
        "scores": models,
        "comparisons": compare(by_case),
        "labels": describe(queries),
        "residual_filter_energy": energy,
        "nulls": placebo,
        "columns": panel.columns,
    }
    founders = [
        {"case": c, "model": m, **v}
        for m, rows in by_case.items()
        for c, v in rows.items()
    ]
    outputs = {
        "summary.json": encoded(summary),
        "queries.tsv": table(queries),
        "prefixes.tsv": table(panel.coverage),
        "founders.tsv": table(founders),
        "nulls.tsv": table(nulls),
    }
    if not verify:
        outputs["timings.json"] = encoded(dict(bill))
    for name, value in outputs.items():
        p = out / name
        if verify:
            check(p.read_bytes() == value, f"replay {name}")
        else:
            with p.open("xb") as f:
                f.write(value)
    print(json.dumps(previous.clean(summary["comparisons"]["spectral-first"])))


def test(path):
    """Use only the pilot to exercise label isolation and the lifted signs."""
    records = [
        r
        for r in map(json.loads, path.read_text().splitlines())
        if r["split"] == "pilot"
    ]
    check(len(records) >= 4, "need pilot")
    for i, r in enumerate(records):
        r["split"] = "train" if i < len(records) // 2 else "test"
    bill = Counter()

    def fit():
        panel = panel_data(prefix_records(records), bill)
        model, _, _, _ = predict(panel, bill)
        return choices(panel, model)

    original = fit()
    # Hold the first two snapshots fixed and replace all later menus.
    for r in records:
        if r["split"] == "test":
            r["stages"][2:] = r["stages"][3:] + r["stages"][2:3]
    altered = fit()
    check(
        [r for r in original if r["t"] == 1] == [r for r in altered if r["t"] == 1],
        "first prefix leak",
    )
    for r in records:
        if r["split"] == "test":
            r["stages"][3] = None
    check(altered == fit(), "last-stage leak")
    stages = [snapshot(s) for s in records[0]["stages"][:2]]
    for directed in (True, False):
        arcs = [adjacency(s.f, directed) for s in stages]
        f, _ = response(stages, arcs, bill)
        g, _ = response(stages, arcs, bill, sheet=1)
        check(np.allclose(f, g, atol=1e-10, rtol=0), "deck transformation")
    s = stages[0]
    installed = min(s.installed)
    x = s.names[0]
    check(
        label(s, installed, x) == s.f.gain[0]
        and label(s, x, installed) == 0
        and np.isnan(label(s, x, "absent")),
        "installed vs absent",
    )
    print(
        "ok: pilot future price and membership isolation, deck symmetry, installed status"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("freeze", "score", "check", "test"))
    parser.add_argument("series", type=Path)
    parser.add_argument("out", nargs="?", type=Path)
    args = parser.parse_args()
    if args.action == "test":
        test(args.series)
        return
    if not args.out:
        parser.error("output required")
    state = forecast_file(args.series, args.out, args.action != "freeze")
    if args.action != "freeze":
        score(args.series, args.out, *state, verify=args.action == "check")


if __name__ == "__main__":
    main()
