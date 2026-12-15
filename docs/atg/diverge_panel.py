"""E4.1 and E4.2 paired decision panel. The test suffix is never opened here."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import diverge_donor as donor
import diverge_exact
import diverge_labels_prefix as simulated
import diverge_spectrum as spectral
import flow_panel
import flow_predict
import geo_grade
import geo_panel as ep
import numpy as np
import survive_predict as sp
from directed_geometry import check

PRIOR = "atg-flow.32u9r9gL"
SEED = 7719306
TRAIN = 180
TEST = 240
N = len(sp.ALL)
I, J = np.triu_indices(N, 1)
STAGES = ("action", "arrival", "search1", "search2", "search3", "search4")
SOURCES = [
    "diverge_panel.py",
    "diverge_donor.py",
    "diverge_exact.py",
    "realize_trials.py",
    "diverge_labels_prefix.py",
    "diverge_spectrum.py",
    "flow_panel.py",
    "geo_panel.py",
    "survive_predict.py",
    "geo_hull.py",
    "realize_geometry.py",
]


def measure(r):
    row, x, prefix, offers = ep.decode(r)
    actions = sp.features(row)
    quotes = simulated.forecast(r)
    raw = np.array([list(u.values()) for u in actions])
    # Explicit hold has no donor or signed gain. Its role cannot alias an
    # observed zero-gain offer.
    direct = np.column_stack(
        (np.vstack((raw, np.zeros(raw.shape[1]))), np.arange(N) == sp.H)
    )
    prices = np.array([quotes[a]["cost"] for a in sp.ALL])
    check(
        np.array_equal(prices[-1] - prices, direct[:, 0]), "unreconciled prefix price"
    )
    codes = np.array([quotes[a]["code"] for a in sp.ALL])
    names = {
        "direct": [*actions[0], "hold"],
        "instant": ["different", "bit_distance", "root_diff"],
        "code": ["code"],
        "exact": ["native_divergence"],
        **donor.NAMES,
        **spectral.NAMES,
    }
    diff = codes[I] ^ codes[J]
    data = {
        "direct": direct,
        "code": codes[:, None],
        "exact": diverge_exact.chances(r)[:, None],
        "instant": np.column_stack(
            (diff != 0, [int(x).bit_count() for x in diff], diff >= 256)
        ),
        **donor.features(row, x, prefix, offers),
        **spectral.features(row, x, prefix, offers),
    }
    for k, m in data.items():
        rows = (
            N if k in ("direct", "partners", "spectral", "shuffle", "code") else len(I)
        )
        check(m.shape == (rows, len(names[k])) and np.isfinite(m).all(), k)
    return names, data


def labels(q, part, records, early):
    table = q / "labels" / (part + ".tsv")
    meta = json.loads(table.with_suffix(".json").read_bytes())
    check(meta["sha256"] == ep.sha(table.read_bytes()), "changed labels")
    keys = [(r["uid"], i) for r in records for i in sp.ALL]
    by = geo_grade.keyed(sp.read_rows(table), ("uid", "candidate_id"), keys)

    def matrix(k, typ=int):
        return np.array([by[x][k] for x in keys], dtype=typ).reshape(len(records), N)

    d = {k: matrix(k) for k in (*STAGES, "prefix", "literal", "upper", "floor", "work")}
    check(
        np.all(d["prefix"] == d["prefix"][:, [-1]])
        and np.array_equal(d["prefix"] - d["action"], early),
        "physical action",
    )
    check(
        np.array_equal(d["literal"], d["search4"])
        and np.array_equal(d["literal"], d["upper"])
        and np.all(d["floor"] <= d["upper"]),
        "verified endpoints",
    )
    for k in ("topology", "action_topology"):
        m = matrix(k, str)
        check(np.all(np.char.str_len(m) == 64), "missing topology")
        d[k] = m[:, I] != m[:, J]
    return d


def build(q, jobs, verify):
    old = flow_panel.records(q.parent / PRIOR)[-TRAIN:]
    source = q / "fresh/physical"
    manifest = (source / "test.jsonl").read_bytes()
    with ProcessPoolExecutor(jobs) as pool:
        fresh = list(
            pool.map(
                ep.capture,
                ((source, SEED, json.loads(s)) for s in manifest.splitlines()),
                chunksize=3,
            )
        )
        rec = old + fresh
        check(
            len(fresh) == TEST
            and all(
                len({r[k] for r in rec}) == len(rec)
                for k in ("uid", "obs", "prefix_key")
            ),
            "overlap",
        )
        check(
            [r["uid"].split("/")[0] for r in rec]
            == ["7719303"] * 60 + ["7719304"] * 120 + [str(SEED)] * TEST,
            "unexpected roster",
        )
        output = list(pool.map(measure, rec, chunksize=3))
    names = output[0][0]
    check(all(r[0] == names for r in output), "changing schema")
    arrays = {k: np.round(np.stack([v[k] for _, v in output]), 10) for k in names}
    for v in arrays.values():
        v[v == 0] = 0
    labels(q, "train", old, arrays["direct"][:TRAIN, :, 0])
    roster = [
        {
            **{k: r[k] for k in ("uid", "obs", "ref", "prefix_key")},
            "case": r["row"]["case"],
            "role": "train" if i < TRAIN else "test",
        }
        for i, r in enumerate(rec)
    ]
    data = {"roster.tsv": ep.tsv(roster), "prefix.npz": flow_predict.binary(**arrays)}
    info = {
        "names": names,
        "files": {k: ep.sha(v) for k, v in data.items()},
        "source": ep.pins(ep.SOURCE, SOURCES),
        "test": ep.sha(manifest),
        "train": ep.pins(q, ["labels/train.tsv", "labels/train.json"]),
        "history": ep.pins(q.parent / PRIOR, ["panel/manifest.json"]),
    }
    data["manifest.json"] = ep.encode(info)
    ep.publish(q / "panel", data, verify)
    print(
        "Panel",
        len(rec),
        "cases",
        len(rec) * len(I),
        "pairs",
        ep.sha(data["manifest.json"]),
    )


def load(q):
    folder = q / "panel"
    info = json.loads((folder / "manifest.json").read_bytes())
    ep.require_pins(folder, info["files"])
    ep.require_pins(ep.SOURCE, info["source"])
    ep.require_pins(q, info["train"])
    ep.require_pins(q.parent / PRIOR, info["history"])
    check(
        ep.sha((q / "fresh/physical/test.jsonl").read_bytes()) == info["test"],
        "changed menu",
    )
    records = sp.read_rows(folder / "roster.tsv")
    with np.load(folder / "prefix.npz", allow_pickle=False) as data:
        a = dict(data)
    train = labels(q, "train", records[:TRAIN], a["direct"][:TRAIN, :, 0])
    return records, a, train


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--workers", type=int, default=4)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    build(args.q, args.workers, args.verify)
