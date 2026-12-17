"""Reconcile shortlist, reset-batch, and autonomous trajectory costs."""

import argparse
import csv
import json
from pathlib import Path

from foundry_face import require
from foundry_signal import POLICIES, QUOTA
from memory_carry import digest

CASES = ("d3", "d4", "d7", "d10")


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def total(rows, k):
    return sum(float(row[k]) for row in rows)


def summary(root):
    folder = root / "signal"
    out = {"cases": {}, "held": {}, "value": {}}
    for case in ("d1", *CASES):
        src = folder / case
        seal = json.loads((src / "freeze.json").read_text())
        require(
            seal["picks"] == digest(src / "frames.tsv")
            and seal["source"] == digest(Path(__file__).with_name("foundry_signal.py")),
            "pin",
        )
        reset = read(src / "batches.tsv")
        for model in POLICIES:
            rows = [r for r in reset if r["policy"] == model]
            require(
                len(rows) == len(seal["frames"])
                and total(rows, "slots") == QUOTA * len(rows),
                "budget",
            )
            stats = {
                k: total(rows, k)
                for k in (
                    "hits",
                    "support",
                    "weight",
                    "all",
                    "hidden",
                    "found_hidden",
                    "gain",
                    "oracle_gain",
                    "improves",
                    "paid",
                    "hidden_paid",
                    "forecast_cpu",
                    "batch_cpu",
                    "prefix_cpu",
                )
            }
            stats["reset_cpu"] = (
                float(rows[0]["load_cpu"])
                + stats["prefix_cpu"]
                + stats["forecast_cpu"]
                + stats["batch_cpu"]
            )
            stats["frames"] = len(rows)
            out["cases"].setdefault(case, {})[model] = stats
            if case == "d1":
                continue
            frames = [r for r in read(src / "paths.tsv") if r["policy"] == model]
            require(
                len(frames) == 4
                and abs(float(rows[0]["gain"]) - float(frames[0]["gain"])) < 1e-6,
                "first refit",
            )
            stats.update(
                initial=float(frames[0]["before"]),
                end=float(frames[-1]["after"]),
                path_cpu=float(frames[0]["initial_cpu"])
                + float(frames[0]["load_cpu"])
                + total(frames, "prep_cpu")
                + total(frames, "refit_cpu"),
                active_cpu=float(frames[0]["initial_cpu"])
                + float(frames[0]["load_cpu"])
                + total(frames, "forecast_cpu")
                + total(frames, "refit_cpu"),
            )
            held = out["held"].setdefault(model, {})
            for k, v in stats.items():
                if k not in ("initial", "end", "gain", "oracle_gain"):
                    held[k] = held.get(k, 0) + v
        if not (src / "value.tsv").exists():
            continue
        rows = read(src / "value.tsv")
        for j in [0] if case == "d10" else [0, 4]:
            regime = f"{case}-{j}"
            batch = [r for r in rows if case == "d10" or j <= int(r["frame"]) < j + 4]
            out["value"][regime] = {}
            for model in ("contact", "history", "pivot", "blend"):
                subset = [r for r in batch if r["policy"] == model]
                out["value"][regime][model] = [
                    total(subset, k) for k in ("gain", "proposal_cpu", "refit_cpu")
                ]
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    dst = args.root / "signal" / "summary.json"
    text = json.dumps(summary(args.root), indent=2) + "\n"
    if not args.check:
        dst.write_text(text)
    require(text == dst.read_text(), "totals drift")
