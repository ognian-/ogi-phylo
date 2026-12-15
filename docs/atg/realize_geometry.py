"""Price physical installation options and forecast terminal checked score.

See realize_geometry.md for the two-phase reproducibility protocol.
No future menu or held result enters prediction. The coherent chart is
specific to the two-root, binary-triplet-star family in realize_trials.
"""

import argparse
import csv
import json
import sys
import time
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path

import frontier_geometry as fg
import frontier_trials as ft
import numpy as np
import realize_trials as rt
from directed_geometry import check
from frontier_geometry import digest, encoded, table

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from larch3_shared.geometry import _ALLELE, _decode

PLAN = {
    "primary": "Compare terminal checked literal TOTAL of spectral vs first, lower better. Paired by founder. Report all arm scores including anchor and hold, gap, work and immediate action diagnostics.",
    "menu": "At t=2 three proposed same-root partners with common anchor, each offered packed, split or graft. Primary nine choices per founder. Hold, anchor and cross are fixed comparison arms. Canonical controls choose packed if label-blind. Deterministic tie order packed, split, graft, then seeded partner hash.",
    "training": "Founder-centered within-menu utility minus terminal literal. Matched-founder ridge after training-only column scaling. Training actions only, no held labels. Fixed ridge 0.05. Bootstrap by held founder.",
    "controls": [
        "hold",
        "anchor",
        "cross",
        "random",
        "carry",
        "history",
        "temporal",
        "cheap",
        "greedy",
        "physical",
        "direct",
        "first",
        "spectral",
    ],
    "physical": "Cheap features from proposed packaging, labels, nearest genomes, full same-parent compatibility and literal costs. Greedy picks minimum exact current physical price. Physical learns with exact immediate features. Direct adds signed paths and W. First adds quadratic coefficient. Spectral adds residual resolvent after projection against first.",
    "geometry": "Two signed double covers on activation under a fixed top partition and full root genome. Match named rights and physical labels at t1 and t2, old inputs plus the same proposed package. Additional contacts are optional hypothetical slot activations. Price complete coherent assignments only. Compare against vertex-free permutation controls within founder, matched partner or packaging.",
    "ridge": 0.05,
    "seed": 9151093,
    "bootstrap": 4000,
    "nulls": 32,
    "tau": 1,
}

PACKS = ("packed", "split", "graft")
N = 8


def code(_root, i, v):
    """Slot right inside one fixed root. The root is stored in the key."""
    return 1 << (2 * i + v)


def rights(bits):
    return sum(code(None, i, (bits >> i) & 1) for i in range(N))


MASKS = np.array([rights(i) for i in range(1 << N)])


@dataclass
class Literal:
    r: int
    bits: int
    genome: bytes
    children: tuple
    cost: int

    @property
    def key(self):
        return self.r, self.genome


def literal(data, x):
    """Recover exact top partition, top genome and contact labels from TREE."""
    names, children, ua, reference, _ = _decode(data)
    check(reference == x["reference"].encode(), "reference")
    states = {ua: bytes(_ALLELE[c] for c in reference)}
    covers = {}
    cost = 0

    def visit(node):
        nonlocal cost
        if names[node]:
            name = names[node][0].decode()
            check(
                bytes(_ALLELE[c] for c in x["leaves"][name].encode()) == states[node],
                "leaf",
            )
            covers[node] = frozenset([name])
        else:
            c = set()
            for v, writes in children[node].values():
                row = bytearray(states[node])
                for i, a in writes.items():
                    cost += row[i] != a
                    row[i] = a
                states[v] = bytes(row)
                visit(v)
                c.update(covers[v])
            covers[node] = frozenset(c)

    visit(ua)
    ((top, _),) = children[ua].values()
    groups = {covers[v]: v for v, _ in children[top].values()}
    anchors = {g for g in groups if len(g) == 2}
    (root,) = [
        r
        for r, pairs in enumerate(x["anchors"])
        if set(map(frozenset, pairs)) == anchors
    ]
    bits = 0
    labels = []
    for i, (a, b, c) in enumerate(x["groups"]):
        v = groups[frozenset((a, b, c))]
        pairs = [covers[u] for u, _ in children[v].values() if len(covers[u]) == 2]
        check(len(pairs) == 1 and pairs[0] in ({a, b}, {a, c}), "triplet")
        bits |= int(c in pairs[0]) << i
        labels.append(states[v])
    return Literal(root, bits, states[top], tuple(labels), cost)


def pool(trees):
    by = defaultdict(int)
    for tree in trees:
        by[tree.key] |= rights(tree.bits)
    return dict(by)


class Oracle:
    """Only original observations and freely optimized UA-inclusive scores."""

    def __init__(self, x):
        self.labels = ft.names(x)
        self.costs = np.asarray(ft.scores(x))
        self.cache = {}
        self.lookups = 0
        self.trees = 0

    def minimum(self, r, mask, cap=np.inf):
        self.lookups += 1
        if (r, mask) not in self.cache:
            ids = np.flatnonzero(MASKS & ~mask == 0)
            self.trees += len(ids)
            self.cache[r, mask] = (
                self.costs[r, ids].min().item() if len(ids) else np.inf
            )
        return min(cap, self.cache[r, mask])

    def chart(self, inputs):
        return min(self.minimum(r, v) for (r, _), v in pool(inputs).items())

    def stage(self, old, key, donor_mask, actions, menu, before):
        """Counterfactual menu at one exact parent label.

        Keep all old rights. Install non-target slots of the offered
        siblings. A target slot not yet paid for is withheld. A different
        z is a hypothetical production at the same top label. Incomplete
        sibling sets are infeasible and leave the incumbent unchanged.
        """
        r, _ = key
        seeds = pool(old).get(key, 0) | donor_mask
        for z in actions:
            bit = code(*self.labels[z])
            check(not pool(old).get(key, 0) & bit, "target already installed")
            seeds &= ~bit
        ids = [code(*self.labels[z]) for z in menu]
        B = self.minimum(r, seeds, before)
        singles = [self.minimum(r, seeds | a, B) for a in ids]
        pairs = [
            [i, j, self.minimum(r, seeds | ids[i] | ids[j], B)]
            for i, j in combinations(range(len(ids)), 2)
        ]
        exact = self.minimum(r, pool(old).get(key, 0) | donor_mask, before)
        s = fg.snapshot(
            {
                "contacts": menu,
                "single": singles,
                "pairs": pairs,
                "installed": [],
                "B": B,
                "slot": [z.rsplit("/", 1)[0] for z in menu],
            }
        )
        return s, exact


def candidate_labels(x, prefix, donors, item):
    """Cheap packaging attributes, without optional menu pricing."""
    features = item["features"]
    check(min(t.cost for t in donors) == features["literal"], "donor literal")
    old = pool(prefix)
    groups = pool(donors)
    marks = ft.names(x)
    seen = matches = target_match = distance = 0
    together = 0
    for t in donors:
        others = [p for p in prefix if p.r == t.r]
        distance += min(
            sum(a != b for a, b in zip(t.genome, p.genome, strict=True)) for p in others
        )
        matches += t.key in old
        for i, k in enumerate(t.children):
            if any(
                k == p.children[i] and not ((t.bits ^ p.bits) >> i) & 1 for p in prefix
            ):
                seen += 1
        target_match += sum(
            t.key in old and bool(rights(t.bits) & code(*marks[z]))
            for z in item["installed"]
        )
    for m in groups.values():
        together += all(m & code(*marks[z]) for z in item["installed"])
    check(
        distance == features["root_hamming"] and matches == features["root_matches"],
        "alias features",
    )
    check(together <= 1, "unexpected overlapping donors")
    return {
        "graft": item["pack"] == "graft",
        "split": item["pack"] == "split",
        "literal": features["literal"],
        "min_hamming": distance,
        "max_literal": max(t.cost for t in donors),
        "matches": matches,
        "alias_groups": len(groups),
        "seen_child": seen,
        "coherent": together,
        "target_reattach": target_match,
        "slot_alternatives": sum(
            (old.get(k, 0) | m).bit_count() - N for k, m in groups.items()
        ),
    }


def at_pair(data, i, j, n, fields):
    return {f: np.broadcast_to(data[f], (n, n))[i, j] for f in fields}


def folded(stages, bill, x, y):
    """Folded price history and same-contact geometry at the current stage."""
    _old, now = stages
    n = len(now.names)
    i, j = now.index[x], now.index[y]
    history = fg.history(stages, now.names, {})
    vals = at_pair(history, i, j, n, history)
    seq = {}
    for graph in ("directed", "signed"):
        (d, _, _), _ = fg.geometry(stages, graph, bill)
        seq.update({graph + k: v for k, v in at_pair(d, i, j, n, d).items()})
    return vals, seq


def action_graph(oracle, prefixes, baselines, donors, item, now, bill):
    """One graph per exact root genome, no path between different keys."""
    groups = pool(donors)
    x, y = item["installed"]
    acts = {x, y}
    r = oracle.labels[x][0]
    totals = [[], []]
    direct = Counter()
    first = Counter()
    K = Counter()
    support = Counter()
    for key, donor_mask in groups.items():
        check(key[0] == r, "different parent")
        active = {z for z in acts if donor_mask & code(*oracle.labels[z])}
        menu = sorted(
            z
            for z in now.names
            if oracle.labels[z][0] == r and (z not in acts or z in active)
        )
        stages = []
        for t, (old, prior) in enumerate(zip(prefixes, baselines, strict=True)):
            s, price = oracle.stage(old, key, donor_mask, active, menu, prior)
            totals[t].append(price)
            stages.append(s)
            direct[f"bare_{t}"] += prior - s.f.level
            direct[f"gain_{t}"] += prior - price
            direct[f"support_{t}"] += key in pool(old)
        n = len(menu)
        for t, s in enumerate(stages):
            for mark, name in ((x, "x"), (y, "y")):
                if mark not in active:
                    continue
                i = menu.index(mark)
                direct[f"{name}_gain{t}"] += s.f.gain[i]
                direct[f"{name}_positive{t}"] += sum(s.f.interaction[i] > 0)
                direct[f"{name}_negative{t}"] += sum(s.f.interaction[i] < 0)
            if len(active) == 2:
                direct[f"joint{t}"] += s.f.interaction[menu.index(x), menu.index(y)]
        for kind in ("directed", "signed"):
            values, counts = fg.geometry(stages, kind, bill)
            support.update(
                {
                    kind + "_" + k: int(v)
                    for k, v in counts.items()
                    if not k.endswith("degree")
                }
            )
            for f, out in zip(values, (direct, first, K), strict=True):
                # Signed paths to or from the targets can remain informative
                # even where x and y came with incompatible top genomes.
                cols = (
                    ("time", "spatial1", "signed1")
                    if out is not direct
                    else (
                        "raw_time",
                        "raw_spatial1",
                        "raw_signed1",
                        "early",
                        "recent",
                        "pn1",
                        "np1",
                        "pp1",
                        "nn1",
                    )
                )
                for c in cols:
                    m = np.broadcast_to(f[c], (n, n))
                    base = kind + "_" + c
                    if x in active:
                        out[base + "_out"] += m[menu.index(x)].sum()
                    if y in active:
                        out[base + "_in"] += m[:, menu.index(y)].sum()
                    if len(active) == 2:
                        out[base + "_pair"] += m[menu.index(x), menu.index(y)]
    check(min(totals[1]) == item["physical"]["after"], "coherent installed price")
    return direct, first, K, support


def case_features(folder, row, bill):
    start = time.process_time_ns()
    case = row["case"]
    x = rt.data(case)
    cache = {}

    def read(rel):
        raw = (folder / rel).read_bytes()
        pin = digest(raw)
        if pin not in cache:
            cache[pin] = literal(raw, x)
        return cache[pin]

    prefix = [read(p) for p in row["prefix"]]
    prefixes = [[prefix[j] for j in s["input"]] for s in row["stages"][-2:]]
    stages = [fg.snapshot(s) for s in row["stages"][-2:]]
    items = [c for c in row["candidates"] if c["pack"] in PACKS]
    check(len(items) == 9, "expected three partner triplets")
    donors = {c["id"]: [read(p) for p in c["paths"]] for c in items}
    bill["decode_ns"] += time.process_time_ns() - start
    start = time.process_time_ns()
    cheap = {c["id"]: candidate_labels(x, prefix, donors[c["id"]], c) for c in items}
    bill["cheap_ns"] += time.process_time_ns() - start
    start = time.process_time_ns()
    oracle = Oracle(x)
    prior = [oracle.chart(old) for old in prefixes]
    bill["chart_init_ns"] += time.process_time_ns() - start
    folded_cache = {}
    for c in items:
        idx = c["id"]
        a, b = c["installed"]
        check(a == c["anchor"] and b == c["partner"], "target mismatch")
        if b not in folded_cache:
            start = time.process_time_ns()
            folded_cache[b] = folded(stages, bill, a, b)
            bill["folded_ns"] += time.process_time_ns() - start
        history, temporal = folded_cache[b]
        physical = c["physical"]
        start = time.process_time_ns()
        actual = oracle.chart(prefix + donors[idx])
        check(
            actual == physical["after"] and prior[-1] == physical["before"],
            "action chart",
        )
        folded_now = stages[1].f.level - history["single_x1"] - history["g1"]
        check(folded_now == physical["folded"], "folded price")
        exact = {
            "gain": prior[-1] - actual,
            "alias_penalty": actual - folded_now,
            "excess": c["features"]["assignment_excess"],
            "support": c["features"]["new_support"],
        }
        bill["chart_action_ns"] += time.process_time_ns() - start
        start = time.process_time_ns()
        d, f, k, counts = action_graph(
            oracle, prefixes, prior, donors[idx], c, stages[1], bill
        )
        bill["activation_ns"] += time.process_time_ns() - start
        meta = {
            "case": case,
            "split": row["split"],
            "candidate_id": idx,
            "anchor": a,
            "partner": b,
            "pack": c["pack"],
            "before": prior[-1],
            "after": actual,
            "folded": physical["folded"],
            "coherent": cheap[idx]["coherent"],
            **counts,
        }
        yield (
            meta,
            {
                "history": history,
                "temporal": temporal,
                "cheap": cheap[idx],
                "physical": exact,
                "direct": d,
                "first": f,
                "filter": k,
            },
        )
    bill.update(
        chart_lookups=oracle.lookups,
        chart_masks=len(oracle.cache),
        admissible_trees=oracle.trees,
        literals=len(cache),
    )


def extract_case(task):
    path, row = task
    bill = Counter()
    values = []
    for meta, features in case_features(path, row, bill):
        features = {
            k: {name: float(v) for name, v in vals.items()}
            for k, vals in features.items()
        }
        values.append({"meta": meta, "features": features})
    return values, dict(bill)


def extract(root, workers, verify):
    from concurrent.futures import ProcessPoolExecutor

    area = root / "physical"
    cases = [
        json.loads(line) for line in (area / "series.jsonl").read_text().splitlines()
    ]
    names = [r["case"] for r in cases]
    check(len(set(names)) == len(names), "shared founder")
    tasks = [(area, r) for r in cases if r["split"] != "pilot"]
    values = []
    bill = Counter()
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for i, (items, times) in enumerate(pool.map(extract_case, tasks)):
            bill.update(times)
            values.extend(items)
            if (i + 1) % 20 == 0:
                print(i + 1, flush=True)
    dest = root / "geometry"
    dest.mkdir(exist_ok=True)
    raw = b"".join(
        json.dumps(fg.previous.clean(v), separators=(",", ":"), sort_keys=True).encode()
        + b"\n"
        for v in values
    )
    if verify:
        check(raw == (dest / "prefix.jsonl").read_bytes(), "changed prices")
    else:
        with (dest / "prefix.jsonl").open("xb") as f:
            f.write(raw)
        (dest / "timings.json").write_bytes(encoded(dict(bill)))


def load_actions(root, which):
    source = root / "actions" / (which + ".tsv")
    with source.open() as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    check(all(r["ok"] == "1" for r in rows), "unresolved physical submission")
    by = {(r["case"], r["candidate_id"]): r for r in rows}
    check(len(by) == len(rows), "duplicate action")
    return by


def centered(z):
    grouped = z.reshape(-1, 9, z.shape[1])
    return (grouped - grouped.mean(1, keepdims=True)).reshape(z.shape)


def scale(z, n):
    x = centered(z)
    sd = np.sqrt(np.mean(x[:n] ** 2, axis=0))
    return x / np.where(sd > 1e-7, sd, np.inf)


def ridge(z, y):
    n = len(y)
    train = z[:n]
    return z @ np.linalg.solve(
        train.T @ train + n * PLAN["ridge"] * np.eye(z.shape[1]), train.T @ y
    )


def train_models(rows, labels):
    meta = [row["meta"] for row in rows]
    n = sum(d["split"] == "train" for d in meta)
    check(
        n == 720
        and len(rows) == 1260
        and all(
            d["split"] == ("train" if i < n else "test") for i, d in enumerate(meta)
        ),
        "split",
    )
    for start in range(0, len(meta), 9):
        chunk = meta[start : start + 9]
        check(
            len({d["case"] for d in chunk}) == 1
            and len({(d["pack"], d["partner"]) for d in chunk}) == 9,
            "unmatched candidates",
        )
        for i in range(3):
            block = chunk[3 * i : 3 * i + 3]
            check(
                [d["pack"] for d in block] == list(PACKS)
                and len({d["partner"] for d in block}) == 1,
                "pack",
            )
    check(
        {d["case"] for d in meta[:n]}.isdisjoint(d["case"] for d in meta[n:]),
        "cross-founder leakage",
    )
    for d in meta[:n]:
        check(
            int(labels[d["case"], d["candidate_id"]]["action"]) == d["after"],
            "action projection",
        )
    y = np.array(
        [-int(labels[d["case"], d["candidate_id"]]["literal"]) for d in meta[:n]],
        dtype=float,
    )
    y = centered(y[:, None])[:, 0]
    columns = {}
    features = {}
    for group in rows[0]["features"]:
        columns[group] = sorted({k for r in rows[:n] for k in r["features"][group]})
        features[group] = np.array(
            [[r["features"][group].get(k, 0) for k in columns[group]] for r in rows]
        )
    designs = {
        "history": ["history"],
        "temporal": ["history", "temporal"],
        "cheap": ["history", "cheap"],
        "physical": ["history", "cheap", "physical"],
        "direct": ["history", "cheap", "physical", "temporal", "direct"],
        "first": ["history", "cheap", "physical", "temporal", "direct", "first"],
    }
    pred = {
        "carry": np.array([-m["folded"] for m in meta]),
        "greedy": np.array([-m["after"] for m in meta]),
        "random": np.array(
            [
                int(fg.key(PLAN["seed"], m["case"], m["candidate_id"])[:12], 16) / 2**48
                for m in meta
            ]
        ),
    }
    for model, groups in designs.items():
        z = scale(np.column_stack([features[k] for k in groups]), n)
        pred[model] = ridge(z, y)
    # Independent residual of the filter over the first correction. Fit
    # the projection and all scales exclusively on the training founders.
    first = scale(np.column_stack([features[k] for k in designs["first"]]), n)
    projection = np.linalg.pinv(first[:n], rcond=1e-8)

    def extra(k):
        a = scale(k, n)
        residual = a - first @ (projection @ a[:n])
        energy = float((residual[:n] ** 2).sum() / max(1, (a[:n] ** 2).sum()))
        return pred["first"] + ridge(scale(residual, n), y - pred["first"][:n]), energy

    K = features["filter"]
    pred["spectral"], energy = extra(K)
    for i in range(PLAN["nulls"]):
        rng = np.random.default_rng(PLAN["seed"] + i)
        order = np.arange(len(K)).reshape(-1, 3, 3)
        kind = "pack" if i % 2 else "partner"
        # Preserve packaging or preserve the chosen partner.
        order = rng.permuted(order, axis=1 if kind == "pack" else 2).reshape(-1)
        pred[f"null_{kind}_{i:02}"], _ = extra(K[order])
    check(all(np.isfinite(v).all() for v in pred.values()), "fit")
    return (
        pred,
        meta,
        n,
        {
            "columns": columns,
            "designs": designs,
            "residual_energy": energy,
            "prefix_filter_nonzero": int(
                np.count_nonzero(np.any(np.abs(K[n:]) > 1.0e-9, axis=1))
            ),
        },
    )


def choose(meta, pred, n):
    choices = []
    nulls = []
    by_pack = []

    def best(ids, values):
        value = max(values[i] for i in ids)
        return min(
            (i for i in ids if values[i] >= value - 1.0e-8),
            key=lambda j: (
                PACKS.index(meta[j]["pack"]),
                fg.key(PLAN["seed"], meta[j]["case"], meta[j]["partner"]),
            ),
        )

    for start in range(n, len(meta), 9):
        case = meta[start]["case"]
        ids = list(range(start, start + 9))
        for fixed in ("hold", "anchor", "cross"):
            choices.append({"case": case, "model": fixed, "candidate_id": fixed})
        for name, v in pred.items():
            idx = best(ids, v)
            row = {
                "case": case,
                "model": name,
                "candidate_id": meta[idx]["candidate_id"],
            }
            if name.startswith("null_"):
                nulls.append(row)
                continue
            choices.append(row)
            for pack in PACKS:
                j = best([i for i in ids if meta[i]["pack"] == pack], v)
                by_pack.append(
                    {**row, "candidate_id": meta[j]["candidate_id"], "pack": pack}
                )
    check({row["model"] for row in choices} == set(PLAN["controls"]), "model list")
    return choices, by_pack, nulls


def freeze(root, verify):
    dest = root / "geometry"
    plan = dest / "PLAN.json"
    if not verify and not plan.exists():
        plan.write_bytes(encoded(PLAN))
    check(json.loads(plan.read_text()) == PLAN, "plan changed")
    path = dest / "prefix.jsonl"
    labels = load_actions(root, "train")
    rows = list(map(json.loads, path.read_text().splitlines()))
    pred, meta, n, information = train_models(rows, labels)
    choices, packs, nulls = choose(meta, pred, n)
    outputs = {
        "choices.tsv": table(choices),
        "pack_choices.tsv": table(packs),
        "null_choices.tsv": table(nulls),
        "model.json": encoded(information),
    }
    manifest = {
        "train_sha256": digest((root / "actions/train.tsv").read_bytes()),
        "prefix_sha256": digest(path.read_bytes()),
        "plancode": digest(encoded(PLAN)),
        "choices_sha256": digest(outputs["choices.tsv"]),
        "products": {k: digest(v) for k, v in outputs.items()},
    }
    outputs["freeze.json"] = encoded(manifest)
    for name, value in outputs.items():
        if verify:
            check((dest / name).read_bytes() == value, f"unmatched {name}")
        else:
            with (dest / name).open("xb") as f:
                f.write(value)
    print(
        "locked",
        manifest["choices_sha256"],
        "residual",
        information["residual_energy"],
        flush=True,
    )
    # Report extrapolation separately from the locked decision. Only
    # prefix predictions enter this diagnostic, even for the held founders.
    scales = []
    for arm in (
        "history",
        "temporal",
        "cheap",
        "physical",
        "direct",
        "first",
        "spectral",
    ):
        for split, v in (("train", pred[arm][:n]), ("test", pred[arm][n:])):
            scales.append(
                {
                    "model": arm,
                    "split": split,
                    "rms": np.sqrt(np.mean(v**2)),
                    "p95_abs": np.quantile(np.abs(v), 0.95),
                    "max_abs": np.abs(v).max(),
                }
            )
    return choices, packs, nulls, meta[n:], scales


ENDPOINTS = (
    "prefix",
    "action",
    "arrival",
    "search1",
    "literal",
    "floor",
    "upper",
    "gap",
    "work",
    "donors",
    "chart_action_work",
)


def selected(choice, labels):
    key = choice["case"], choice["candidate_id"]
    row = labels[key]
    return {
        **choice,
        "pack": row["pack"],
        "anchor": row["anchor"],
        "partner": row["partner"],
        **{name: int(row[name]) for name in ENDPOINTS},
    }


def totals(rows, group=("model",)):
    groups = defaultdict(list)
    for r in rows:
        groups[tuple(r[k] for k in group)].append(r)
    result = []
    for keys, part in groups.items():
        check(
            len(part) == len({r["case"] for r in part}) == 60, "incomplete held policy"
        )
        counts = Counter(r["pack"] for r in part)
        result.append(
            {
                **dict(zip(group, keys, strict=True)),
                **{k: sum(r[k] for r in part) for k in ENDPOINTS},
                **{k + "_n": counts[k] for k in PACKS},
            }
        )
    return result


def compare(rows, contrasts=None):
    by = defaultdict(dict)
    for r in rows:
        by[r["model"]][r["case"]] = r
    cases = sorted(next(iter(by.values())))
    draws = np.random.default_rng(PLAN["seed"]).integers(
        len(cases), size=(PLAN["bootstrap"], len(cases))
    )
    table = []
    for a, b in contrasts or (
        ("spectral", "first"),
        ("first", "direct"),
        ("direct", "physical"),
        ("physical", "cheap"),
        ("cheap", "history"),
        ("temporal", "history"),
        ("history", "carry"),
        ("greedy", "carry"),
        ("spectral", "carry"),
        ("spectral", "history"),
        ("spectral", "direct"),
        ("spectral", "greedy"),
        ("spectral", "cheap"),
        ("direct", "carry"),
        ("cheap", "carry"),
        ("physical", "carry"),
        ("physical", "greedy"),
        ("carry", "hold"),
        ("greedy", "hold"),
    ):
        pairs = [(by[a][c], by[b][c]) for c in cases]
        stats = {
            "a": a,
            "b": b,
            "different": sum(x["candidate_id"] != y["candidate_id"] for x, y in pairs),
            "partner_changed": sum(x["partner"] != y["partner"] for x, y in pairs),
            "pack_changed": sum(x["pack"] != y["pack"] for x, y in pairs),
        }
        for k in ("action", "arrival", "literal", "gap", "work"):
            delta = np.array([x[k] - y[k] for x, y in pairs])
            lower, upper = np.quantile(delta[draws].sum(1), [0.025, 0.975])
            stats[k] = int(delta.sum())
            stats[k + "_low"] = float(lower)
            stats[k + "_high"] = float(upper)
            if k == "literal":
                stats.update(
                    better=int((delta < 0).sum()),
                    equal=int((delta == 0).sum()),
                    worse=int((delta > 0).sum()),
                    omit_min=int(delta.sum() - delta.max()),
                    omit_max=int(delta.sum() - delta.min()),
                )
        table.append(stats)
    return table


def packaging_checks(matched):
    # Descriptive comparison after primary scoring. Fix the partner
    # originally picked by each policy and change only the packing.
    groups = defaultdict(list)
    for r in matched:
        groups[r["model"]].append({**r, "model": r["pack"]})
    return [
        {"policy": name, **contrast}
        for name, group in groups.items()
        for contrast in compare(group, (("graft", "packed"), ("split", "packed")))
    ]


def score(root, choices, packs, nulls, meta, scales, verify):
    labels = load_actions(root, "held")
    check(len(labels) == 720, "missing held slate")
    for d in meta:
        row = labels[d["case"], d["candidate_id"]]
        check(
            (int(row["action"]), int(row["prefix"]), int(row["folded"]))
            == (d["after"], d["before"], d["folded"]),
            "physical or folded oracle",
        )
    rows = [selected(q, labels) for q in choices]
    active = totals(rows)
    scores = {r["model"]: r for r in active}
    constrained = totals([selected(q, labels) for q in packs], ("model", "pack"))
    null_table = totals([selected(q, labels) for q in nulls])
    # Post hoc packaging sensitivity for the *same* nominated contact pair.
    matched = []
    for item in choices:
        tag = item["candidate_id"]
        if tag in {"anchor", "hold", "cross"}:
            continue
        for pack in PACKS:
            proposal = {**item, "candidate_id": tag.split("-")[0] + "-" + pack}
            matched.append(selected(proposal, labels))
    swaps = totals(matched, ("model", "pack"))
    controls = {}
    for kind in ("pack", "partner"):
        subset = [r for r in null_table if r["model"].split("_")[1] == kind]
        val = np.array([r["literal"] for r in subset])
        controls[kind] = {
            "as_good": int((val <= scores["spectral"]["literal"]).sum()),
            "range": np.quantile(val, [0, 0.5, 1]).tolist(),
        }
    cases = sorted({r["case"] for r in rows})
    raw = {
        c: [labels[c, d["candidate_id"]] for d in meta if d["case"] == c] for c in cases
    }
    oracle = {
        "term": sum(
            min(int(r["literal"]) for r in options) for options in raw.values()
        ),
        "action": sum(
            min(int(r["action"]) for r in options) for options in raw.values()
        ),
    }
    check(scores["greedy"]["action"] == oracle["action"], "unmatched greedy control")
    contrasts = compare(rows)
    stats = {}
    for pack in PACKS:
        group = [d for d in meta if d["pack"] == pack]
        stats[pack] = {
            "count": len(group),
            "coherent": sum(d["coherent"] for d in group),
            "alias_loss": sum(d["after"] - d["folded"] for d in group),
            "strict_folded": sum(d["folded"] < d["before"] for d in group),
            "strict_action": sum(d["after"] < d["before"] for d in group),
        }
        for k in (
            "directed_blocks",
            "signed_blocks",
            "directed_products",
            "signed_products",
            "signed_changed_multi",
            "directed_changed_multi",
            "directed_persist_response",
            "signed_persist_response",
        ):
            stats[pack][k] = sum(d[k] for d in group)
    summary = {
        "counts": stats,
        "nulls": controls,
        "hindsight": oracle,
        "comparison": contrasts[0],
        "held_sha256": digest((root / "actions/held.tsv").read_bytes()),
        "choices_sha256": digest(table(choices)),
    }
    files = {
        "prediction_scale.tsv": table(scales),
        "policies.tsv": table(rows),
        "totals.tsv": table(active),
        "contrasts.tsv": table(contrasts),
        "restricted.tsv": table(constrained),
        "same_partner.tsv": table(swaps),
        "packaging_checks.tsv": table(packaging_checks(matched)),
        "nulls.tsv": table(null_table),
        "summary.json": encoded(summary),
    }
    for name, value in files.items():
        path = root / "geometry" / name
        if verify:
            check(path.read_bytes() == value, f"unmatched {name}")
        else:
            with path.open("xb") as f:
                f.write(value)
    print(json.dumps(summary["comparison"]))


def test(root):
    """Check the indexed menu against explicit sibling products on pilot donors."""
    from itertools import product

    pilot = root / "physical/pilot.jsonl"
    n = 0
    for d in map(json.loads, pilot.read_text().splitlines()):
        x = rt.data(d["case"])
        solver = Oracle(x)
        trees = [literal((root / "physical" / f).read_bytes(), x) for f in d["prefix"]]
        for c in d["candidates"]:
            inputs = trees + [
                literal((root / "physical" / f).read_bytes(), x) for f in c["paths"]
            ]
            by = defaultdict(list)
            for tree in inputs:
                by[tree.key].append(tree)
            terms = []
            for (r, _), group in by.items():
                options = [{(t.bits >> i) & 1 for t in group} for i in range(N)]
                for assignment in product(*options):
                    code = sum(b << i for i, b in enumerate(assignment))
                    terms.append(solver.costs[r, code])
            check(
                min(terms) == solver.chart(inputs) == c["physical"]["after"],
                "sibling product",
            )
            check(solver.minimum(0, 0b11, 999) == 999, "incomplete slots")
            n += 1
    print(n, "pilot products checked")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("step", choices=("test", "prefix", "freeze", "score", "check"))
    parser.add_argument("--workers", type=int, default=1)
    args = parser.parse_args()
    root = args.root
    if args.step in ("test", "check"):
        test(root)
    if args.step in ("prefix", "check"):
        extract(root, args.workers, args.step == "check")
    if args.step in ("freeze", "score", "check"):
        proposals = freeze(root, args.step != "freeze")
        if args.step != "freeze":
            score(root, *proposals, verify=args.step == "check")


if __name__ == "__main__":
    main()
