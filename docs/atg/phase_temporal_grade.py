"""Grade every saved depth prediction against independently checked branch results."""

import argparse
import json
from pathlib import Path
from unittest.mock import patch

import numpy as np

import diverge_grade as dg
import geo_panel as ep
import next_paid_grade as grade
import phase_temporal as phase
from directed_geometry import check
from next_paid_grade import A, I, J, N, data, sp

METHODS = (*phase.f.METHODS, "quartet", "depth")


def load(q):
    base = q / "temporal"
    frozen = (base / "freeze.json").read_bytes()
    lock = json.loads(frozen)
    check(
        lock["plan"] == phase.PLAN
        and lock["actions"] == sp.ALL
        and lock["methods"] == list(METHODS),
        "forecast mismatch",
    )
    ep.require_pins(base, lock["files"])
    ep.require_pins(q.parent / phase.HISTORY, lock["prior"])
    ep.require_pins(ep.SOURCE, lock["sources"])
    launch = json.loads((q / "schedule/producer/start.json").read_bytes())
    check(launch[str(base / "freeze.json")] == ep.sha(frozen), "unsealed forecast")
    check(
        lock["manifest"] == ep.sha((q / "fresh/physical/test.jsonl").read_bytes()),
        "changed manifest",
    )
    out = phase.f.base.read(base / "prices.npz")
    check(phase.choices(out) == (base / "choices.tsv").read_bytes(), "changed choices")
    return out


def observed(q, out):
    # Reuse the earlier donor, witness and receipt audit on this roster.
    old = sp.read_rows

    def rows(path):
        if path == q / "paid/held/cases.tsv":
            return old(q / "temporal/held/cases.tsv")
        return old(path)

    with patch.object(data, "TEST", phase.TEST), patch.object(sp, "read_rows", rows):
        y, ix, proof = grade.observed(q, out)
    check(
        np.array_equal(out["pure"][A, ix][:, :, [0, 2, 4]], y[:, :, :3]),
        "wrong pure alignment",
    )
    for pos, r in enumerate(proof):
        i, j = divmod(pos, 12)
        k = ix[i]
        r.update(
            code=int(out["codes"][i, k, j]),
            nonbinary=int(out["nonbinary"][i, k, j]),
            ties=int(out["alternatives"][i, k, j, 3]),
            depth_gain=int(out["depth_gain"][i, k, j]),
            depth=int(out["depth"][i, k, j]),
        )
    return y, ix, proof


def response(out, y, ix):
    values = out["quartet_path"][A, ix]
    err = np.abs(values[..., 4] - y[..., 4])
    deep = np.abs(out["depth"][A, ix] - y[..., 4])
    ambiguous = out["alternatives"][A, ix, :, 0] != out["alternatives"][A, ix, :, 1]
    unresolved = out["nonbinary"][A, ix]
    stalled = (values[..., 2] == values[..., 3]) & ~unresolved
    changes = out["depth_gain"][A, ix] > 0
    check((~changes | stalled).all(), "unstalled fallback")
    panels = {
        "all": np.ones_like(changes),
        "stalled": stalled,
        "changed": changes,
        "tied": out["alternatives"][A, ix, :, 3] > 1,
        "ambiguous": ambiguous,
        "unresolved": unresolved,
    }
    rows = []
    for group, mask in panels.items():
        rows.append(
            {
                "group": group,
                "branches": int(mask.sum()),
                "founders": int(mask.any(axis=1).sum()),
                "words": sum(
                    len(np.unique(row[m]))
                    for row, m in zip(out["codes"][A, ix], mask, strict=True)
                ),
                "wrong6": int((values[..., 3] != y[..., 3])[mask].sum()),
                "wrong8": int((err[mask] > 0).sum()),
                "wrong_depth": int((deep[mask] > 0).sum()),
                "abs_error": int(err[mask].sum()),
                "abs_depth": int(deep[mask].sum()),
            }
        )
    diff = (err - deep).mean(axis=1)
    draws = np.random.default_rng(491635).integers(N, size=(5000, N))
    interval = np.quantile(diff[draws].mean(axis=1), [0.025, 0.975])
    return rows, {
        "old": err.mean(),
        "new": deep.mean(),
        "saving": diff.mean(),
        "interval": interval.tolist(),
        "won": int((diff > 0).sum()),
        "lost": int((diff < 0).sum()),
    }


def run(q, verify):
    out = load(q)
    y, ix, proof = observed(q, out)

    def array(key):
        return np.array([int(r[key] or -1) for r in proof]).reshape(N, 12)

    work, floor = array("work"), array("floor")
    truth = grade.reversal(y[:, :, 2], y[:, :, 4])
    slices, primary = response(out, y, ix)
    rows = []
    stats = {}
    summary = []
    for m in METHODS:
        s, p = grade.metrics(out, m, y, ix, work, floor)
        stats[m] = s
        for i in A:
            b = s["b"][i]
            rows.append(
                {
                    "model": m,
                    "case": f"test-{i:03}",
                    "single": sp.ALL[s["a"][i]],
                    "first": sp.ALL[I[b]],
                    "second": sp.ALL[J[b]],
                    **{k: v[i] for k, v in s.items() if k not in ("a", "b")},
                }
            )
        summary.append(
            {
                "model": m,
                **{
                    k: (v.mean() if k in grade.MEANS else v.sum())
                    for k, v in s.items()
                    if k not in ("a", "b")
                },
                "auc": dg.auc(truth.ravel(), p.ravel()),
                "expected_flip": p.sum(),
            }
        )
    with patch.object(grade, "PAIRS", tuple(("depth", k) for k in METHODS[:-1])):
        paired = grade.paired(stats)
        for r in paired:
            r["primary"] = 0
    files = {
        k + ".tsv": ep.tsv(v)
        for k, v in [
            ("audit", proof),
            ("groups", slices),
            ("founders", rows),
            ("summary", summary),
            ("paired", paired),
        ]
    }
    info = {
        "hold": int(y[:, -1, -1].sum()),
        "optimum": int(y[:, :, -1].min(1).sum()),
        "reversals": int(truth.sum()),
        "primary": primary,
        "inputs": ep.pins(
            q, ["temporal/freeze.json", "schedule/producer/start.json", data.LEDGER]
        ),
        "source": ep.pins(ep.SOURCE, ["phase_temporal_grade.py"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["report.json"] = ep.encode(info)
    ep.publish(q / "temporal/grade", files, verify)
    print(primary)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
