"""Audit prospective joint actions and proof utility against verified branches."""

import argparse
import json
from pathlib import Path

import numpy as np

from frontier_actions import digest, read, require, table, write
from next_policy_choice import fixed
from next_policy_grade import contrast, outcome, summarize
from phase_policy import ALL, CASES, STRATEGIES, TAGS
from phase_policy_choice import audit, decide, parse
from phase_policy_feedback import feedback, reject_old, write_once


def allocations(exe, root, cases):
    logs, rows, forecasts = [], [], []
    for i, (
        case,
        item,
        branches,
        scores,
        proofs,
        slots,
        work,
        donor,
        sites,
        file,
    ) in enumerate(cases):

        def add(
            key,
            ids,
            total=0,
            events=(),
            ties=(0, 0, 0),
            work=work,
            sites=sites,
            case=case,
            branches=branches,
        ):
            row = outcome(
                case, key, ids, branches, work if total else None, total, events
            )
            row.update(
                covered=int(row["lower"] is not None),
                excess=max(0, (row["lower"] or 0) - sites),
                excess_ceiling=max(0, (row["best_lower"] or 0) - sites),
                choice_ties=ties[0],
                proof_informative=ties[1],
                risk_informative=ties[2],
            )
            rows.append(row)

        add("hold", [ALL.index("hold")])
        predicted = {}
        for tag in TAGS:
            model = root / tag / (case + ".model")
            p = parse(model)
            require(p.paths == item["paths"], "action literals")
            if tag == "depth":
                reject_old(exe, model, file)
            if tag in ("coverage", "probability", "proof"):
                scale = 1000 if tag == "proof" else 100000
                predicted[tag] = (
                    p.weight @ p.proof / p.weight.sum() / scale,
                    p.proof[donor] / scale,
                )
            if not p.joint:
                for which, ids in zip(("single", "fixed_pair"), fixed(p), strict=True):
                    add(tag + "-" + which, ids)
            for strategy in STRATEGIES:
                events, ties = decide(p, scores, slots, proofs, strategy)
                total, raw = audit(exe, model, file, strategy, p.joint, events)
                key = tag + "-" + strategy
                logs.append({"case": case, "policy": key, "receipts": raw})
                add(key, [e["action"] for e in events], total, events, ties)

        for j, (a, row) in enumerate(zip(ALL, branches, strict=True)):
            forecasts.append(
                {
                    "case": case,
                    "candidate_id": a,
                    "present": int(proofs[j]),
                    "excess": max(0, int(row["floor"] or 0) - sites),
                    **{k: float(v[0][j]) for k, v in predicted.items()},
                    **{
                        k + "_conditional": float(v[1][j]) for k, v in predicted.items()
                    },
                }
            )
        if i % 16 == 15:
            print("native", case, len(logs), flush=True)
    return rows, logs, forecasts


def comparisons():
    primary = "spectral-bellman2"
    yield "depth-bellman2", primary
    for other in (
        "hold",
        "depth-single",
        "depth-fixed_pair",
        "spectral-greedy2",
        "spectral-bellman3i",
    ):
        yield other, primary
    for mode in STRATEGIES:
        for tag in TAGS:
            if tag != "depth":
                yield "depth-" + mode, tag + "-" + mode
            if tag != "spectral":
                yield tag + "-" + mode, "spectral-" + mode
        yield "coverage-" + mode, "proof-" + mode
        yield "probability-" + mode, "proof-" + mode


def paired(data, draw, old, new):
    row = contrast(data, draw, old, new)
    for k in ("covered", "excess"):
        delta = np.array(
            [b[k] - a[k] for a, b in zip(data[old], data[new], strict=True)]
        )
        lo, hi = np.quantile(delta[draw].sum(axis=1), [0.025, 0.975])
        row[k + "_change"] = int(delta.sum())
        row[k + "_lo"] = round(float(lo), 3)
        row[k + "_hi"] = round(float(hi), 3)
    return row


def grade(q, check):
    root = q / "policy"
    exe = q / "final/install/bin/larch3"
    cases = feedback(q, check)
    rows, logs, forecasts = allocations(exe, root, cases)
    grouped = {}
    for row in rows:
        grouped.setdefault(row["policy"], []).append(row)
    summary = [summarize(k, v) for k, v in grouped.items()]
    draw = np.random.default_rng(27093).integers(len(CASES), size=(5000, len(CASES)))
    pairs = [paired(grouped, draw, *item) for item in dict.fromkeys(comparisons())]
    print(pairs[0], flush=True)

    file = root / "receipts.jsonl"
    write_once(file, "".join(json.dumps(r, sort_keys=True) + "\n" for r in logs), check)
    outputs = [file, root / "observations.tsv"]
    for k, v in (
        ("summary", summary),
        ("paired", pairs),
        ("allocations", rows),
        ("proof_forecasts", forecasts),
    ):
        path = root / (k + ".tsv")
        table(path, v, check=check or path.exists())
        outputs.append(path)
    stamp = {
        "binary": digest(exe),
        "inputs": {
            str(p): digest(p)
            for p in (
                root / "freeze.json",
                q / "slots/native.tsv",
                q / "schedule/producer/actions/held.tsv",
                q / "schedule/producer/start.json",
            )
        },
        "outputs": {f.name: digest(f) for f in outputs},
        "source": {
            k: digest(Path(__file__).with_name(k + ".py"))
            for k in (
                "phase_policy_grade",
                "phase_policy_choice",
                "phase_policy_feedback",
                "next_policy_choice",
                "next_policy_feedback",
                "next_policy_grade",
                "adapt_grade_branch",
            )
        },
    }
    seal = root / "replay.json"
    if not check and not seal.exists():
        write(seal, stamp)
    require(read(seal) == stamp, "changed grade")
    print("verified", len(logs), digest(seal))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check)
