"""Alternate frozen depth-three native proposals and named-clade exchange.

A research driver for a checked literal TREE. Each round retains the best
verified input even if a product cap prevents completing the joint chart.
"""

import argparse
import json
import os
import subprocess
from hashlib import sha256
from pathlib import Path
from time import monotonic

from paired_clades import Union

from tools.larch3_shared.adaptive_pairs import verify_tree


def pin(path):
    return {"path": str(path), "sha256": sha256(path.read_bytes()).hexdigest()}


def propose(driver, tree, out, scope, arm, loss_rows):
    path = out / f"{scope}-{arm}.pb"
    command = [driver, "--frozen-repair", tree, path, scope, arm, str(loss_rows)]
    run = subprocess.run(command, capture_output=True, text=True, check=False)
    path.with_suffix(".log").write_text(run.stdout + run.stderr)
    if run.returncode not in (0, 3):
        raise RuntimeError(f"producer failed, inspect {path.with_suffix('.log')}")
    header, *body = run.stdout.splitlines()
    report = dict(token.split("=", 1) for token in header.split())
    if report["verified"] == "1":
        score = dict(
            token.split("=", 1) for token in body[0].split(" output=")[0].split()
        )
        if int(score["TOTAL"]) >= int(report["old"]) or not path.is_file():
            raise ValueError("inconsistent strict offer")
        report.update(score, witness=pin(path))
    elif path.exists() or bool(int(report["complete"])) != (run.returncode == 0):
        raise ValueError("inconsistent completion")
    return report


def rejoin(paths, out, binary, cpu, seconds):
    grammar = Union()
    for path in paths:
        grammar.add(path)
    try:
        price, root, children = grammar.chart("clade")
    except RuntimeError as problem:
        if str(problem) not in {"unresolved product", "chart cap"}:
            raise
        return {"open": str(problem)}
    candidate = out / "candidate.pb"
    grammar.write(candidate, root, children)
    checked = verify_tree(
        binary,
        candidate,
        out / "verify",
        cpus=[cpu],
        seconds=seconds,
        memory_bytes=6 << 30,
    )
    if checked["status"] != "complete":
        return {"open": checked["status"]}
    if price != checked["score"]["TOTAL"]:
        raise ValueError("clade quote and independently assigned cost disagree")
    witness = out / "verify" / "witness.pb"
    grammar.add(witness)  # Recheck reference, names and observed states.
    return {**checked["score"], "witness": pin(witness)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "build", type=Path, help="private build with larch3 and test_plateau_producers"
    )
    parser.add_argument("tree", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--loss-rows", type=int, choices=(1, 2, 3), default=1)
    parser.add_argument("--cpu", type=int, default=min(os.sched_getaffinity(0)))
    parser.add_argument("--verify-seconds", type=int, default=240)
    args = parser.parse_args()
    if args.rounds < 1 or args.verify_seconds < 1:
        parser.error("limits must be positive")
    driver = (args.build / "test_plateau_producers").resolve(strict=True)
    binary = (args.build / "larch3").resolve(strict=True)
    tree = args.tree.resolve(strict=True)
    root = args.output.resolve()
    root.mkdir()
    start = monotonic()
    history = []
    summary = {"driver": pin(driver), "binary": pin(binary), "rounds": history}
    for i in range(1, args.rounds + 1):
        out = root / f"round-{i}"
        out.mkdir()
        reports = [
            propose(driver, tree, out, scope, arm, args.loss_rows)
            for scope in ("current", "wide")
            for arm in ("pairs", "portfolio")
        ]
        (old,) = {int(r["old"]) for r in reports}
        if i > 1 and old != summary["total"]:
            raise ValueError("previous witness changed")
        row = {"input": pin(tree), "old": old, "producers": reports}
        history.append(row)
        offers = [r for r in reports if "witness" in r]
        if len(offers) > 1:
            parents = [Path(r["witness"]["path"]) for r in offers]
            combined = rejoin(
                [*parents, tree], out, binary, args.cpu, args.verify_seconds
            )
            row["clade"] = combined
            if "witness" in combined:
                if int(combined["TOTAL"]) > min(int(r["TOTAL"]) for r in offers):
                    raise ValueError("clade chart lost a feasible donor")
                offers.append(combined)
        if offers:
            best = min(offers, key=lambda x: int(x["TOTAL"]))
            tree = Path(best["witness"]["path"])
            score, stop = int(best["TOTAL"]), "round_limit"
        else:
            score = old
            stop = (
                "flat_frozen_menu"
                if all(int(r["complete"]) for r in reports)
                else "unresolved"
            )
        row["best"] = score
        summary.update(
            total=score, witness=pin(tree), stop=stop, elapsed_s=monotonic() - start
        )
        (root / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
        print(f"round {i} from {old} to {score}", flush=True)
        if not offers:
            break


if __name__ == "__main__":
    main()
