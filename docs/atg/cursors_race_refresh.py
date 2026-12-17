"""Pay a final proof on the best literal if a previously blocked route now fits."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_native import MINIMUM, native
from cursors_panel_plan import LIVE_CAP
from directed_oracle import native as load_graph
from directed_oracle import parse_tree
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def run(w, check):
    root = w / "race/refresh"
    root.mkdir(exist_ok=True)
    prior = w / "race/intervene"
    pin(prior / "summary.json")
    pin(prior / "lock.json")
    files = [
        Path(__file__),
        Path(__file__).with_name("cursors_panel_native.py"),
        prior / "summary.json",
        w / "release/budget/bin/larch3",
    ]
    seal(root / "lock.json", files, check or (root / "lock.json").exists())
    specs = {r["case"]: r for r in read_rows(w / "panel/roster.tsv")}
    calls = {}
    settled = []
    by = defaultdict(list)
    for r in read_rows(prior / "receipts.tsv"):
        if r["rule"] != "defer":
            continue
        c = r["case"]
        used, score, lower = int(r["used"]), int(r["score"]), int(r["lower"])
        witness, proof = r["witness"], r["proof"]
        room = LIVE_CAP - used
        paid = None
        if int(r["eligible"]) and room >= MINIMUM:
            k = c, digest(Path(witness)), room
            if k not in calls:
                graph = load_graph(Path(specs[c]["source"]))
                basis = graph.reference, parse_tree(graph, literal=True)[0]
                spec = {**specs[c], "source": witness}
                folder = root / f"{len(calls):03d}-{c}"
                calls[k] = native(
                    w,
                    folder,
                    spec,
                    basis,
                    "literal",
                    "initial",
                    None,
                    room,
                    False,
                    {},
                    4,
                    check,
                )
            paid = calls[k]
            require(paid["jobs"] == 0 and paid["score"] == score, "changed literal")
            used += paid["work"]
            if paid["lower"] > lower:
                lower, proof = paid["lower"], paid["proof"]
        require(
            0 < lower <= score and used <= LIVE_CAP and Path(proof).is_file(),
            "lost proof or overrun",
        )
        report = {
            "case": c,
            "method": r["method"],
            "score": score,
            "lower": lower,
            "gain": lower - int(r["lower"]),
            "used": used,
            "extra": used - int(r["used"]),
            "called": int(bool(paid)),
            "proof": proof,
            "witness": witness,
            "folder": paid["folder"] if paid else "",
        }
        settled.append(report)
        by[r["method"]].append(report)
    totals = [
        {
            "method": m,
            **{
                k: sum(r[k] for r in batch)
                for k in ("lower", "score", "used", "extra", "gain", "called")
            },
            "peak": max(r["used"] for r in batch),
        }
        for m, batch in by.items()
    ]
    outputs = [root / "lock.json"]
    for name, batch in (
        ("calls", list(calls.values())),
        ("receipts", settled),
        ("totals", totals),
    ):
        path = root / f"{name}.tsv"
        table(path, batch, check=check or path.exists())
        outputs.append(path)
    for r in calls.values():
        outputs.extend([Path(r["folder"]) / "check.stdout", Path(r["witness"])])
        if r["proof"]:
            outputs.append(Path(r["proof"]))
    seal(root / "summary.json", outputs, check or (root / "summary.json").exists())
    print(len(calls), "terminal checks", len(settled), "routes")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.w.resolve(), args.check)
