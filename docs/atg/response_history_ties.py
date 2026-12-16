"""Restrict a gate to the price boundary, including two new donor paths."""

import argparse
import json
from pathlib import Path

import numpy as np
from d1_contacts import ARCHIVE, digest
from flow_natural import Frame, dump, price
from qualify_joint import require, table
from response_history import (
    PATHS,
    answers,
    lock,
    menus,
    policies,
    predict,
    record,
    training,
    uniform_top,
)
from response_history_frames import paths
from response_history_stress import ARRIVALS
from response_history_stress import paths as stress_paths

FROZEN = "e4add4cf9c9fee2b5bbead7ecac9b0cf89b1cd6fb56ca18beb06cd70da62dbad"


def discount(now, a, b):
    # Apply one common discount to an entire root, under both decisions.
    hold = np.array([price(r, (a,)) for r in now.rows.values()])
    take = np.array([price(r, (a, b)) for r in now.rows.values()])
    # A root discount of d leaves every other candidate price fixed.
    offset = np.arange(1, 4)[:, None]
    return np.minimum(hold.min(), hold - offset) - np.minimum(take.min(), take - offset)


def boundary(priority, secondary, cap):
    # Current integer differences are primary. A secondary score in [0,1]
    # splits only the marginal tie even at its two extreme values.
    require(np.max(secondary) <= 1 and np.min(secondary) >= 0, "score outside [0,1]")
    sel = uniform_top(2 * priority + secondary, cap)
    require(
        abs(sel @ priority - uniform_top(priority, cap) @ priority) < 1e-8,
        "price changed",
    )
    return sel


def mark(out, now, before, t, lane, train):
    x = menus(before, now)
    scores = predict(train, x)
    record(out, lane, t, x, scores)
    base = np.array([v - now.g1.get(a, 0) for a, v in x])
    k = (len(base) + 3) // 4
    shortlist = {}
    for name, p, prob, choice in policies(x, scores):
        shortlist[name] = (
            uniform_top(p, k),
            boundary(base, prob, k),
            [uniform_top(row, 1) for row in choice],
        )
    probes = [
        np.stack([discount(now, a, b) for b, f in rows]) for (a, v), rows in x.items()
    ]
    for rule in ("hit", "gain"):
        test = [p > 0 if rule == "hit" else p for p in probes]
        best = [p.mean(axis=(1, 2)) for p in test]
        pooled = np.array([v.max() for v in best])
        priority = pooled / max(1.0, pooled.max())
        shortlist["discount_" + rule] = (
            uniform_top(pooled, k),
            boundary(base, priority, k),
            [uniform_top(row, 1) for row in best],
        )
    dump(
        out / f"{lane}{t}-locked.json",
        {
            m: [u.tolist(), b.tolist(), [v.tolist() for v in c]]
            for m, (u, b, c) in shortlist.items()
        },
    )
    return x, shortlist


def independent(now, nxt, x, y):
    # Enumerate relevant sparse labels directly in target coordinates.
    # This avoids using the old ordinals and the price() helper.
    by_mark = {key: i for i, key in enumerate(now.edges)}
    index = {i: by_mark[k] for i, k in enumerate(nxt.edges) if k in by_mark}
    benefit = {}
    for row in nxt.rows.values():
        for t, s in row.items():
            if all(i in index for i in t):
                key = frozenset(index[i] for i in t)
                benefit[key] = max(benefit.get(key, 0), nxt.base - s)
    for ((a, v), partners), gain in zip(x.items(), y, strict=True):
        base = benefit.get(frozenset((a,)), 0)
        for (b, f), g in zip(partners, gain, strict=True):
            pair = max(
                base, benefit.get(frozenset((b,)), 0), benefit.get(frozenset((a, b)), 0)
            )
            require(pair - base == g, "sparse label disagreement")


def run(base, out):
    require(
        digest(base / "lock.json") == FROZEN
        and json.loads((base / "lock.json").read_text())
        == json.loads(json.dumps(lock())),
        "frozen model mismatch",
    )
    out.mkdir()
    dump(
        out / "plan.json",
        {
            "model": FROZEN,
            "code": digest(Path(__file__)),
            "additional": ARRIVALS,
            "criterion": "Top ceil(n/4) useful selections with current price before secondary gate. Same frozen model and held partner tie rule throughout.",
        },
    )
    train = list(training())
    rows = []
    for lane, arrivals in (PATHS | ARRIVALS).items():

        def load(t, lane=lane):
            d = json.loads((base / "frames" / lane / f"{lane}{t}.json").read_text())
            series = paths if lane in PATHS else stress_paths
            actual = {str(p.relative_to(ARCHIVE)): digest(p) for p in series(lane, t)}
            require(
                d["inputs"] == actual and d["name"] == f"{lane}{t}", "changed exposure"
            )
            return Frame(d)

        before, now = load(0), load(1)
        for t in range(1, len(arrivals)):
            x, shortlist = mark(out, now, before, t, lane, train)
            if lane in PATHS:
                require(
                    digest(out / f"{lane}{t}.json")
                    == digest(base / f"report/{lane}frozen{t}.json"),
                    "changed held forecasts",
                )
            nxt = load(t + 1)
            y = answers(x, now, nxt)
            independent(now, nxt, x, y)
            truth = np.array([v.max() for v in y])
            for name, (plain, preserve, choice) in shortlist.items():
                hit = np.array([s @ (v > 0) for s, v in zip(choice, y, strict=True)])
                gain = np.array([s @ v for s, v in zip(choice, y, strict=True)])
                k = (len(x) + 3) // 4
                rows.append(
                    {
                        "lane": lane,
                        "step": t,
                        "before": now.base,
                        "following": nxt.base,
                        "method": name,
                        "offers": sum(map(len, y)),
                        "menus": len(x),
                        "ties": sum(len(v) > 1 for v in y),
                        "variable": sum(v.min() != v.max() for v in y),
                        "quota": k,
                        "positive": int((truth > 0).sum()),
                        "limit": min(k, int((truth > 0).sum())),
                        "untied_hit": plain @ hit,
                        "untied_gain": plain @ gain,
                        "boundary_useful": preserve @ (truth > 0),
                        "boundary_hit": preserve @ hit,
                        "boundary_gain": preserve @ gain,
                        "always_hit": hit.sum(),
                        "always_gain": gain.sum(),
                        "oracle_gain": np.sort(truth)[-k:].sum(),
                    }
                )
            before, now = now, nxt
    table(out / "details.tsv", rows)
    summary = []
    for scope in ("AB", "CD"):
        for method in sorted({r["method"] for r in rows}):
            subset = [r for r in rows if r["lane"] in scope and r["method"] == method]
            summary.append(
                dict(
                    scope=scope,
                    method=method,
                    **{k: sum(r[k] for r in subset) for k in list(rows[0])[5:]},
                )
            )
    table(out / "summary.tsv", summary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    run(args.archive, args.out or args.archive / "boundary")


if __name__ == "__main__":
    main()
