"""Secondary forecasts. Original branch selection and launch remain frozen."""

import argparse
from pathlib import Path
from unittest.mock import patch

import memory_temporal as mt
from frontier_actions import digest, read, require, table, write
from survive_predict import read_rows

BLOCK = (
    "rights_neutral",
    "rights_child",
    "joint_neutral",
    "joint_child",
    "single_neutral",
    "single_child",
    "changed_blocks",
    "largest_change",
    "gap0",
    "gap1",
    "gap2",
    "gap_change",
)
REPLY = (
    "paths",
    "distinct",
    "replies",
    "reply_keys",
    "reuse",
    "reuse_mass",
    "rare",
    "overlap",
    "new",
    "reply_sum",
    "new_potential",
)
MODES = {
    "physical": ("direct", "spectral", "residual"),
    "no-block": ("direct",),
    "no-reply": ("direct",),
    "static": ("direct",),
}


def replace(rows, alts, version):
    data = {(r["case"], r["parent"]): r for r in alts}
    for r in rows:
        new = r.copy()
        if version == "physical":
            values = data[r["case"], r["parent"]]
            for field in (*BLOCK, "log_growth_neutral", "log_growth_child"):
                new[field] = values[field]
        elif version in ("no-block", "no-reply"):
            for field in BLOCK if version == "no-block" else REPLY:
                new[field] = 0
        yield new


def run(m, check):
    root = m / "temporal"
    files = [
        root / f
        for f in ("prior.tsv", "features.tsv", "physical-prior.tsv", "physical.tsv")
    ]
    train, test, old, fresh = map(read_rows, files)
    cases = sorted({r["case"] for r in test})
    records = []
    baseline = mt.vector
    for v, modes in MODES.items():
        training = list(replace(train, old, v))
        held = list(replace(test, fresh, v))
        vector = (
            (lambda row, early, cap: baseline(row, 0, 1)) if v == "static" else baseline
        )
        with patch.multiple(mt, vector=vector, METHODS=modes):
            rows, _ = mt.predictions(cases, held, mt.train(m.parent / mt.OLD, training))
        for r in rows:
            r["method"] = v + "-" + r["method"]
        records.extend(rows)
    dest = root / "variant-forecasts.tsv"
    table(dest, records, check)
    pins = [
        *files,
        dest,
        root / "physical-plan.json",
        root / "lock.json",
        Path(__file__).resolve(),
        Path(__file__).resolve().with_name("memory_temporal_physical.py"),
    ]
    doc = {str(f): digest(f) for f in pins}
    target = root / "variant-lock.json"
    if check:
        require(read(target) == doc, "variant inputs")
    else:
        write(target, doc)
    print(len(records), digest(target))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.m.resolve(), a.check)
