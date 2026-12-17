"""Audit all static paired starts and compare the added sparse intervention by founder."""

import argparse
from pathlib import Path

import numpy as np

from bundles_paired import SEED, digest, native, read_rows, require, table
from bundles_paired_live import ledger, read, verify_pins
from reach_policy_language import grammar
from response_schedule import save


def measure(values):
    z = np.array(values, dtype=np.int64)
    rng = np.random.default_rng(SEED)
    sums = rng.choice(z, size=(5000, len(z)), replace=True).sum(axis=1)
    lo, hi = np.percentile(sums, [2.5, 97.5])
    return {
        "sum": int(z.sum()),
        "n": len(z),
        "low": float(lo),
        "high": float(hi),
        "negative": int((z < 0).sum()),
        "equal": int((z == 0).sum()),
        "positive": int((z > 0).sum()),
    }


def run(archive, check):
    root = archive / "paired"
    panel = archive / "panel"
    verify_pins(root / "lock.json")
    verify_pins(root / "cuts/dispatch.json")
    specs = {(r["case"], r["method"]): r for r in read_rows(root / "offers.tsv")}
    stages = {
        (r["case"], r["parent"], int(r["stage"])): r
        for r in read_rows(root / "stages.tsv")
    }
    paid = read_rows(panel / "prefix.tsv")
    expected = {"shared", "compensation", "natural"}
    records = []
    for r in paid:
        case, method = r["case"], r["arm"]
        if method not in expected:
            continue
        spec = specs[case, method]
        path = Path(r["folder"])
        require(digest(path / "check.stdout") == r["receipt"], "wrong receipt")
        run = path / "run"
        commits = [e for e in ledger(run) if e["event"] == "commit" and not e["jobs"]]
        require(
            len(commits) == 3 and commits[2]["total"] == int(r["arrival"]),
            "unexpected delivery",
        )
        for i, k in enumerate(["neutral_sha", "child_sha"]):
            require(digest(run / f"donor-{i:06d}.pb") == spec[k], "wrong file")
        for i, e in enumerate(commits):
            pred = stages[case, spec["parent"], i]
            folder = run / e["snapshot"]
            require(i == 0 or e["accepted"], "rejected")
            count = grammar(native(folder / "source.pb")).paths
            exact = read(folder / "RESULT.json")["terminal_chart_exact"]
            require(digest(folder / "source.pb") == e["source_sha256"], "wrong owner")
            require(
                exact
                and (count, e["nodes"], e["edges"], e["total"])
                == (
                    int(pred["count"]),
                    int(pred["physical_nodes"]) + 28,
                    int(pred["edges"]),
                    int(pred["best"]),
                ),
                "different grammar",
            )
            records.append(
                {
                    "case": case,
                    "method": method,
                    "stage": i,
                    "total": e["total"],
                    "paths": count,
                    "nodes": e["nodes"],
                    "edges": e["edges"],
                    "source_sha256": e["source_sha256"],
                }
            )
    require(len(records) == 576, "missing openings")
    uptake = root / "uptake.tsv"
    table(uptake, records, check=check or uptake.exists())
    sparse = read_rows(root / "cuts/native.tsv")
    matches = {}
    for arm in sorted(expected | {"none"}):
        refs = {r["case"]: r for r in paid if r["arm"] == arm}
        require(len(sparse) == len(refs) == 64, "incomplete panel")
        report = {}
        for left, right in [
            ("admission", "arrival"),
            ("job2", "score"),
            ("work", "work"),
            ("retained", "proof"),
        ]:
            ds = [
                int(v[left]) - int(refs[v["case"]][right])
                for v in sparse
                if v[left] and refs[v["case"]][right]
            ]
            report[left] = measure(ds)
        matches[arm] = report
    save(root / "cuts/paired.json", matches, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
