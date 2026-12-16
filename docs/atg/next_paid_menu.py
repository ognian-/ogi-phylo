"""Profile-ordered common-donor forecasts and one-group release probes."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from itertools import chain
from pathlib import Path

import numpy as np

import adapt_spectrum_ties as ties
import flow_predict
import geo_panel as ep
import response_intervene_bits as packed
import survive_predict as sp
from directed_geometry import check
from response_intervene_grade import decode_scenario

PRIOR = (("atg-response.ipIBLdJA", 7719307, 32), ("atg-adapt.WyorJsxv", 7719309, 48))
TEST = (7719310, 64)
TRAIN = 80
LEDGER = "schedule/producer/actions/held.tsv"
SOURCES = [
    "next_paid_menu.py",
    "adapt_spectrum_ties.py",
    "diverge_donor.py",
    "diverge_exact.py",
    "diverge_labels_prefix.py",
    "response_intervene_bits.py",
    "frontier_trials.py",
    "geo_panel.py",
    "geo_hull.py",
    "geometry_forecast.py",
    "response_intervene_grade.py",
    "realize_geometry.py",
    "survive_predict.py",
    "flow_predict.py",
]


def features(x, codes):
    calc = packed.packed(x)
    keys, inverse = np.unique(codes, return_inverse=True)
    table = []
    for key in keys:
        roots = packed.tree(x, *divmod(int(key), 256))
        messages = list(map(calc, roots))
        offset = sum(row[2] for row in messages)
        base = {1 << j: m[:2] for j, m in enumerate(messages)}
        groups = set()
        path = []
        for step in range(9):
            if step == 4:
                saved = groups.copy()
            score, new = packed.refine(base, groups)
            path.append(score + offset)
            if not new:
                if step < 4:
                    saved = groups.copy()
                path.extend([path[-1]] * (8 - step))
                break
            groups.update(new)
        releases = []
        for g in sorted(saved):
            alt = saved - {g}
            scores = []
            for _ in range(3):
                score, new = packed.refine(base, alt)
                scores.append(score + offset)
                if not new:
                    scores.extend([scores[-1]] * (3 - len(scores)))
                    break
                alt.update(new)
            releases.append(scores)
        p = path[4]
        r = np.array(releases or [[p] * 3])
        prices = r[:, 0] - p
        gains = np.maximum(p - r[:, 2], 0)
        table.append(
            [
                *path,
                offset,
                len(saved),
                prices.min(),
                prices.mean(),
                prices.max(),
                *np.maximum(0, p - r.min(0)),
                gains.mean(),
                (gains > 0).mean(),
                gains.std(),
            ]
        )
    return np.array(table)[inverse.ravel()].reshape(*codes.shape, -1)


def measure(job):
    source, seed, raw, historical = job
    rec = ep.capture((source, seed, raw))
    w, c = ties.outcomes(rec)
    path = features(rec["data"], c)
    row = {
        "seed": seed,
        "case": raw["case"],
        **{k: rec[k] for k in ("uid", "obs", "prefix_key")},
        "literals": ep.sha(ep.encode(rec["literals"])),
    }
    if historical:
        suffix = (source / "inputs" / row["case"] / "4.pb").read_bytes()
        idx = decode_scenario(rec, suffix, False)
        check((c[idx] == c[idx[0]]).all(), "duplicate scenarios")
        row.update(donor=ep.sha(suffix), scenario=idx[0])
    return row, w, c, path


def label(folder, n):
    raw = sp.read_rows(folder / LEDGER)
    by = {(r["case"], r["candidate_id"]): r for r in raw}
    order = [(f"test-{c:03}", a) for c in range(n) for a in sp.ALL]
    check(len(raw) == len(by) == len(order) and set(order) == set(by), "coverage")
    check(
        all(
            r["score"] == r["literal"] == r["search4"]
            and r["producers"].split(",")[:4] == ["pure"] * 4
            for r in raw
        ),
        "receipt",
    )
    return np.array(
        [
            [
                int(by[k][j])
                for j in ("arrival", "search1", "search2", "search3", "search4")
            ]
            for k in order
        ]
    ).reshape(n, 12, 5)


def capture(q, historical, verify):
    panels = [(q.parent / f, s, n) for f, s, n in PRIOR] if historical else [(q, *TEST)]
    pins = {}

    def tasks(folder, seed, n):
        name = "fresh/physical/test.jsonl"
        raw = (folder / name).read_bytes()
        pins[folder.name] = ep.pins(folder, [name, LEDGER] if historical else [name])
        rows = [json.loads(line) for line in raw.splitlines()[:n]]
        check(
            [r["case"] for r in rows] == [f"test-{i:03}" for i in range(n)], "founders"
        )
        return [(folder / "fresh/physical", seed, r, historical) for r in rows]

    with ProcessPoolExecutor(2) as pool:
        out = list(pool.map(measure, chain.from_iterable(tasks(*p) for p in panels)))
    rows = [r[0] for r in out]
    arrays = {
        k: np.stack([r[i] for r in out])
        for i, k in enumerate(("weights", "codes", "path"), 1)
    }
    if historical:
        y = np.concatenate([label(folder, n) for folder, _, n in panels])
        ix = np.array([r["scenario"] for r in rows])
        path = arrays["path"][np.arange(TRAIN), ix]
        check(np.array_equal(path[:, :, [0, 2, 4]], y[:, :, :3]), "pure mismatch")
        arrays.update(y=y, ix=ix)
    files = {"cases.tsv": ep.tsv(rows), "features.npz": flow_predict.binary(**arrays)}
    files["manifest.json"] = ep.encode(
        {
            "inputs": pins,
            "files": {k: ep.sha(v) for k, v in files.items()},
            "source": ep.pins(ep.SOURCE, SOURCES),
        }
    )
    ep.publish(q / "paid" / ("history" if historical else "held"), files, verify)
    print(ep.sha(files["manifest.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--history", action="store_true")
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    capture(args.q.resolve(), args.history, args.verify)
