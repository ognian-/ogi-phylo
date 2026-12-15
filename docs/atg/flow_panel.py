"""E3. Reuse the E0 prefix format while keeping future branches outside extraction."""

import argparse
import importlib
import io
import json
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import geo_panel as ep
import numpy as np
import survive_predict as sp
from directed_geometry import check
from geometry_forecast import BITS, support

PRIOR = "atg-geometry.ymScrxGV"
SEED = 7719304
TRAIN = 260
TEST = 120
MODULES = ("base", "profiles", "transport", "zigzag")
PROOF = (
    "before",
    "gain",
    "root0",
    "root1",
    "mean",
    "spread",
    "optimal",
    "new",
    "forced",
    "regret",
)
PLAN = {
    "cohort": "Train 7719301-3 on common arrival, one- and two-job advantages. Test seed 7719304.",
    "primary": "Compare temporal_tie to direct on final checked regret at four jobs. Lower regret wins.",
    "direct": "Standardized signed ridge, penalty 0.1, pooled 260 founders. Use job two for later jobs. Act above 0.5.",
    "temporal_tie": "Freeze direct hold and selected immediate prices. Break ties with a cross-fitted rank-one residual on all four ordered profiles, square and causal transport, zigzag age and deletion. Preserve candidate order for equal forecasts.",
    "uncertainty": "Resample whole founders 4000 times with seed 91281. Secondary comparisons descriptive.",
    "grid": "Offline study with common operators and the same forecast-time budget of measurements. No fresh-label selection.",
}


def build(run, jobs, verify):
    prior = run.parent / PRIOR
    old = ep.panel(prior)
    source = run / "fresh/physical"
    menus = (source / "test.jsonl").read_bytes()
    with ProcessPoolExecutor(jobs) as pool:
        new = list(
            pool.map(
                ep.capture, ((source, SEED, json.loads(s)) for s in menus.splitlines())
            )
        )
    check(len(old) == TRAIN and len(new) == TEST, "unexpected roster")
    for group, role in ((old, "train"), (new, "test")):
        for record in group:
            record["role"] = role
    rec = old + new
    for key in ("uid", "obs", "prefix_key"):
        check(len({r[key] for r in rec}) == len(rec), "overlap in " + key)
    # The first 200 menus have two jobs, the next 60 have four. Align by
    # completed job number even when terminal labels would be available.
    hist = sp.read_rows(prior / "panel/historical.tsv")
    path = prior / "fresh/actions/held.tsv"
    seal = json.loads((path.parent / "held/SUMMARY.json").read_bytes())
    check(ep.sha(path.read_bytes()) == seal["table"], "altered history")

    def put(uid, row, last):
        return {
            "uid": uid,
            "candidate_id": row["candidate_id"],
            **{k: row[k] for k in ("action", "arrival", "search1")},
            "search2": row[last],
        }

    labels = [put(r["uid"], r, "literal") for r in hist]
    labels.extend(put("7719303/" + r["case"], r, "search2") for r in sp.read_rows(path))
    keys = {(r["uid"], r["candidate_id"]) for r in labels}
    check(
        keys == {(r["uid"], a) for r in old for a in sp.ALL}
        and len(keys) == len(labels),
        "training coverage",
    )
    files = {
        "prefix.jsonl": b"".join(ep.encode(r) for r in rec),
        "historical.tsv": ep.tsv(labels),
        "plan.json": ep.encode(PLAN),
    }
    pin = {
        "inputs": {
            "fresh": ep.sha(menus),
            "history": ep.sha((prior / "panel/manifest.json").read_bytes()),
            "actions": seal["table"],
        },
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["manifest.json"] = ep.encode(pin)
    ep.publish(run / "panel", files, verify)
    print(
        "prefix",
        len(rec),
        "training actions",
        len(keys),
        ep.sha(files["manifest.json"]),
    )


def records(run):
    folder = run / "panel"
    info = json.loads((folder / "manifest.json").read_bytes())
    ep.require_pins(folder, info["files"])
    data = [
        json.loads(line) for line in (folder / "prefix.jsonl").read_bytes().splitlines()
    ]
    check([r["role"] for r in data] == ["train"] * TRAIN + ["test"] * TEST, "roles")
    return data


def triple_prices(x):
    """Fixed-reference projected floors conditional on each rooted cherry.

    For a topology take the sitewise maximum over all disjoint tip triples.
    Every original site is charged once. This is a feature of that restricted
    shape tuple, never an unconditional topology certificate.
    """

    def tip(s):
        return (
            np.frombuffer(s.encode(), "u1")[:, None] != np.frombuffer(b"ACGT", "u1")
        ).astype(int)

    def msg(v):
        return np.minimum(v, v.min(1, keepdims=True) + 1)

    ref = tip(x["reference"])
    leaf = {k: tip(v) for k, v in x["leaves"].items()}
    baseline = (np.stack([ref, *leaf.values()]).min(0) == 0).sum(1) - 1
    prices = []
    for group in x["groups"]:
        a, b, c = (leaf[k] for k in group)
        prices.append(
            np.stack([(ref + msg(a + b) + c).min(-1), (ref + msg(a + c) + b).min(-1)])
        )
    conditioned = np.stack([m[BITS[:, j]] for j, m in enumerate(prices)])
    return np.maximum(baseline, conditioned.max(0)).sum(1)


def proof(row, x, prefix, offers):
    floors = np.tile(triple_prices(x), 2)
    result = []
    for stage in row["stages"]:
        previous = [prefix[j] for j in stage["input"]]
        base = support(previous)
        before = floors[base].min()
        frame = []
        for a in sp.IDS:
            ids = support(previous + offers[a])
            gained = np.setdiff1d(ids, base)
            p = floors[ids]
            own = floors[support(offers[a])]
            frame.append(
                (
                    before,
                    before - p.min(),
                    *(before - p[ids // 256 == r].min() for r in range(2)),
                    p.mean() - before,
                    np.ptp(p),
                    (p == p.min()).mean(),
                    len(gained),
                    own.min() - before,
                    own.min() - p.min(),
                )
            )
        result.append(frame)
    return np.asarray(result, float)


def measure(pair):
    key, record = pair
    args = ep.decode(record)
    if key == "base":
        start = time.process_time_ns()
        d = sp.features(args[0])
        names = {"direct": list(d[0]), "proof": list(PROOF)}
        arrays = {
            "direct": np.array([list(r.values()) for r in d]),
            "proof": proof(*args),
        }
    else:
        mod = importlib.import_module("flow_" + key)
        start = time.process_time_ns()
        arrays = mod.series(*args) if key == "profiles" else mod.features(*args)
        names = {k: list(mod.NAMES[k]) for k in arrays}
    elapsed = time.process_time_ns() - start
    for k, m in arrays.items():
        n = len(names[k])
        size = (3, sp.H, n) if key == "profiles" or k == "proof" else (sp.H, n)
        check(
            n == len(set(names[k])) and m.shape == size and np.isfinite(m).all(),
            (k, m.shape, size),
        )
    return names, arrays, elapsed


def extract(run, key, jobs, verify):
    folder = run / "panel"
    rec = records(run)
    with ProcessPoolExecutor(jobs) as pool:
        data = list(pool.map(measure, ((key, r) for r in rec)))
    names = data[0][0]
    check(all(d[0] == names for d in data), "name drift")
    arrays = {k: np.round(np.stack([v[1][k] for v in data]), 8) for k in names}
    for v in arrays.values():
        v[v == 0] = 0
    buf = io.BytesIO()
    np.savez(buf, **arrays)
    raw = buf.getvalue()
    code = "flow_panel.py" if key == "base" else "flow_" + key + ".py"
    meta = {
        "names": names,
        "prefix": ep.sha((folder / "prefix.jsonl").read_bytes()),
        "code": ep.pins(ep.SOURCE, [code]),
        "digest": ep.sha(raw),
    }
    if verify:
        info = json.loads((folder / (key + ".json")).read_bytes())
        payload = (folder / (key + ".npz")).read_bytes()
        check(info["digest"] == ep.sha(payload), "tampered array")
        check(
            all(info[k] == meta[k] for k in ("names", "prefix", "code")),
            "different extraction",
        )
        with np.load(io.BytesIO(payload), allow_pickle=False) as archive:
            for k, arr in arrays.items():
                np.testing.assert_allclose(arr, archive[k], atol=1.1e-8, rtol=0)
    else:
        ep.publish(
            folder,
            {
                key + ".npz": raw,
                key + ".json": ep.encode(meta),
                key + "-time.tsv": ep.tsv(
                    [
                        {"uid": r["uid"], "cpu_ns": d[2]}
                        for r, d in zip(rec, data, strict=True)
                    ]
                ),
            },
        )
    print(
        key, {k: a.shape[-1] for k, a in arrays.items()}, sum(d[2] for d in data) * 1e-9
    )


def load(run):
    rec = records(run)
    folder = run / "panel"
    arrays = {}
    prefix = ep.sha((folder / "prefix.jsonl").read_bytes())
    for module in MODULES:
        info = json.loads((folder / (module + ".json")).read_bytes())
        ep.require_pins(ep.SOURCE, info["code"])
        raw = (folder / (module + ".npz")).read_bytes()
        check(
            info["prefix"] == prefix and ep.sha(raw) == info["digest"], "changed module"
        )
        with np.load(io.BytesIO(raw), allow_pickle=False) as data:
            for key in info["names"]:
                arrays[module + "." + key] = data[key]
    by = {
        (r["uid"], r["candidate_id"]): r
        for r in sp.read_rows(folder / "historical.tsv")
    }

    def gains(k):
        a = np.array([[float(by[r["uid"], i][k]) for i in sp.ALL] for r in rec[:TRAIN]])
        return a[:, [-1]] - a[:, : sp.H]

    check(
        np.array_equal(gains("action"), arrays["base.direct"][:TRAIN, :, 0]),
        "action price",
    )
    y = np.stack([gains(k) for k in ("arrival", "search1", "search2")], axis=-1)
    return rec, arrays, y


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("run", type=Path)
    p.add_argument("phase", choices=["build", *MODULES])
    p.add_argument("--workers", type=int, default=3)
    p.add_argument("--verify", action="store_true")
    args = p.parse_args()
    if args.phase == "build":
        build(args.run, args.workers, args.verify)
    else:
        extract(args.run, args.phase, args.workers, args.verify)
