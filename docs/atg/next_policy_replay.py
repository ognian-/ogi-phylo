"""Feed completed outcomes to native policies and independently verify each step."""

import argparse
import json
import subprocess
from pathlib import Path
from resource import RUSAGE_CHILDREN, getrusage
from time import process_time_ns

import numpy as np

from frontier_actions import digest, read, require, table, write
from next_policy import ALL, POLICIES, TAGS
from next_policy_choice import decide, fixed, parse, pilot
from next_policy_feedback import feedback
from next_policy_grade import export, outcome


def native(exe, model, policy, expected):
    limit = policy.rstrip("i")[-1]
    command = [
        exe,
        "joint",
        "--portfolio-replay",
        model,
        model.with_suffix(".feedback"),
        limit,
    ]
    if policy.startswith("bellman"):
        command.append("--bellman")
    if policy.endswith("i"):
        command.append("--insurance")
    trial = subprocess.run(
        command, check=False, capture_output=True, text=True, timeout=10
    )
    require(trial.returncode == 0, (command, trial.stdout, trial.stderr))
    rows = []
    for raw in trial.stdout.splitlines():
        label, *args = raw.split()
        record = dict(s.split("=", 1) for s in args)
        require(len(record) == len(args), "duplicate native field")
        if label == "portfolio_call":
            rows.append(record)
        else:
            require(
                label == "portfolio_stop" and int(record["calls"]) == len(rows),
                "wrong stop",
            )
            best = min(expected, key=lambda row: row["total"])
            require(
                int(record["best_action"]) == best["action"]
                and int(record["best_total"]) == best["total"]
                and int(record["slot_work"]) == 0,
                "wrong branch summary",
            )
            work = int(record["work"])
    require(
        len(rows) == len(expected) and label == "portfolio_stop" and work > 0,
        "call count",
    )
    previous = 0
    for observed, wanted in zip(rows, expected, strict=True):
        require(previous < int(observed["work"]) <= work, "planner meter")
        previous = int(observed["work"])
        require(
            all(int(observed[k]) == v for k, v in wanted.items()),
            (command, observed, wanted),
        )
    return work, trial.stdout


def evaluate(exe, root, cases, tags=TAGS):
    runs = []
    logs = []
    projected = []
    for ix, item in enumerate(cases, 1):
        case, record, rows, scores, proofs, signal, slot_work, donor = item
        quote = int(np.argmin(record["quote"]))
        for key, j in (("hold", ALL.index("hold")), ("quoted", quote)):
            runs.append(outcome(case, key, [j], rows))
        for tag in tags:
            for variant in ("slot", "plain"):
                name = tag + "-" + variant
                model = root / name / (case + ".model")
                panel = parse(model)
                slots = signal if variant == "slot" else np.zeros_like(signal)
                actual = scores[:, : panel.prices.shape[2]]
                require(panel.paths == record["paths"], "wrong action files")
                if variant == "plain":
                    for policy, actions in zip(
                        ("single", "fixed_pair"), fixed(panel), strict=True
                    ):
                        runs.append(outcome(case, tag + "-" + policy, actions, rows))
                value, calls, first = pilot(panel)
                target = panel.prices[:, :, -1]
                lower = panel.weight @ target.min(axis=1)
                projected.append(
                    {
                        "case": case,
                        "menu": name,
                        "first": ALL[first],
                        "projected_calls_120": calls,
                        "projected_loss_120": value - int(lower),
                        "actual_donor": donor,
                        "terminal_error": int(
                            np.abs(target[donor] - scores[:, -1]).sum()
                        ),
                    }
                )
                for policy in POLICIES:
                    key = name + "-" + policy
                    events = decide(panel, actual, slots, proofs, first, policy)
                    for event in events:
                        j = event["action"]
                        event.update(
                            proof=int(proofs[j]),
                            slot=int(slots[j]),
                            total=int(actual[j, -1]),
                        )
                        event.update(
                            {f"score_{k}": int(v) for k, v in enumerate(actual[j])}
                        )
                    work, raw = native(exe, model, policy, events)
                    logs.append({"case": case, "policy": key, "receipts": raw})
                    ids = [e["action"] for e in events]
                    runs.append(
                        outcome(
                            case,
                            key,
                            ids,
                            rows,
                            slot_work if variant == "slot" else None,
                            work,
                            events,
                        )
                    )
        if ix % 16 == 0:
            print("native", case, len(logs), flush=True)
    return runs, logs, projected


def child():
    usage = getrusage(RUSAGE_CHILDREN)
    return round(1e9 * (usage.ru_utime + usage.ru_stime))


def replay(q, exe, check, inputs_only):
    root = q / "policy"
    matched = feedback(q, check)
    if inputs_only:
        return
    before = child()
    t = process_time_ns()
    rows, logs, projected = evaluate(exe, root, matched)
    measured = {"children": child() - before, "python": process_time_ns() - t}
    export(root, rows, check)
    dest = root / "pilot.tsv"
    table(dest, projected, check=check or dest.exists())
    content = "".join(json.dumps(r, sort_keys=True) + "\n" for r in logs)
    file = root / "receipts.jsonl"
    if not check and not file.exists():
        with file.open("x") as f:
            f.write(content)
    require(file.read_text() == content, "different replay receipts")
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
        "outputs": {f.name: digest(f) for f in [file, *root.glob("*.tsv")]},
        "source": {
            k: digest(Path(__file__).with_name(k + ".py"))
            for k in (
                "next_policy_replay",
                "next_policy_choice",
                "next_policy_grade",
                "next_policy_feedback",
                "adapt_grade_branch",
            )
        },
    }
    seal = root / "replay.json"
    if not check and not seal.exists():
        write(seal, {**stamp, "cpu_ns": measured})
    prior = read(seal)
    print("original CPU ns", prior.pop("cpu_ns"), "evaluations", len(logs))
    require(stamp == prior, "replay metadata")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--exe", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--inputs-only", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve()
    replay(
        base,
        args.exe or base / "final/install/bin/larch3",
        args.check,
        args.inputs_only,
    )
