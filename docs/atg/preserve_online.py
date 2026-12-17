"""Use fitted coefficients for one purchase at a time and verify the live decisions."""

import argparse
import hashlib
from pathlib import Path
from time import process_time_ns

import numpy as np
from bundles_clock_data import Physical, state
from frontier_actions import digest, read, require, table
import frontier_trials as ft
from preserve_fit import load, quote
from preserve_race_model import ARMS, CAPS, MODELS, SEED, calendar, priority
from response_schedule import save
from survive_predict import read_rows


class Planner:
    """One founder's paid observations. Fitted coefficients may be shared across planners."""

    def __init__(self, models, case, bootstrap, cap=256, method="residual"):
        require(
            cap in CAPS and method in MODELS and 0 <= bootstrap < cap * 10**6,
            "invalid budget or method",
        )
        self.models = models
        self.case = case
        self.cap = cap
        self.bootstrap = bootstrap
        self.method = method
        self.paid = {}
        self.graph = None
        self.next = ARMS[0]

    def observe(self, row):
        require(
            row["case"] == self.case
            and row["arm"] == self.next
            and int(row["count"]) == 2
            and int(row["after"]) == 0
            and int(row["cap"]) == 5000000,
            "unrequested or incompatible observation",
        )
        require(
            digest(Path(row["folder"]) / "check.stdout") == row["receipt"],
            "changed live receipt",
        )
        if self.graph is None:
            self.graph = Physical(ft.data(f"literal-{SEED}/{self.case}"))
        self.paid[row["arm"]] = state(row, self.graph, [])
        self.next = None

    def choose(self):
        if not self.paid:
            return {"action": "open", "arm": ARMS[0], "forecasts": []}
        if (
            self.bootstrap + sum(r["work"] for r in self.paid.values())
            >= self.cap * 10**6
        ):
            return {"action": "stop", "forecasts": []}
        rows = [
            f
            for f in quote(self.models, self.case, self.paid, self.bootstrap, self.cap)
            if f["method"] == self.method
        ]
        for r in rows:
            if r["action"] == "open" and r["buy"]:
                self.next = r["arm"]
                return {"action": "open", "arm": self.next, "forecasts": rows}
        keep = [r for r in rows if r["action"] == "retain" and r["buy"]]
        parent = max(keep, key=lambda r: r["gain"])["arm"] if keep else ""
        return {
            "action": "continue",
            "incumbent": priority(self.paid)[0],
            "parent": parent,
            "forecasts": rows,
        }


def audit_case(models, t, folder, spec, summary, plan):
    case = spec["case"]
    root = folder / case
    calls = read_rows(root / "calls.tsv")
    boot = int(spec["work"])
    cap = plan["cap"]
    limit = cap * 10**6
    now = process_time_ns()
    model = Planner(models, case, boot, cap, plan["method"])
    duration = process_time_ns() - now
    follow = []
    chosen = []
    work = boot
    count = 0
    while work < limit:
        now = process_time_ns()
        choice = model.choose()
        duration += process_time_ns() - now
        expected = read(root / f"choice-{count}.json")
        for a, b in zip(
            choice.pop("forecasts"), expected.pop("forecasts"), strict=True
        ):
            keys = ("gain", "work", "p")
            np.testing.assert_allclose(
                [a.pop(k) for k in keys], [b.pop(k) for k in keys], rtol=1e-9, atol=1e-7
            )
            require(a == b, "different signal")
        require(expected == choice, "different online purchase")
        if choice["action"] == "continue":
            chosen = [choice["incumbent"]] + (
                [choice["parent"]] if choice["parent"] else []
            )
            follow = calendar(*chosen)
            break
        r = calls[count]
        require(r["step"] == "step0" and r["arm"] == choice["arm"], "unpaid opening")
        now = process_time_ns()
        model.observe(r)
        duration += process_time_ns() - now
        work += int(r["work"])
        count += 1
    openings = count
    for step, arm in follow:
        if work >= limit:
            break
        r = calls[count]
        require((step, arm) == (r["step"], r["arm"]), "different continuation")
        work += int(r["work"])
        count += 1
    require(
        count == len(calls) == int(summary["calls"])
        and work == int(summary["work"])
        and int(summary["overrun"]) == max(0, work - limit),
        "expense mismatch",
    )
    best = int(spec["admission"])
    lower = int(spec["floor"] or 0)
    tree = spec["snapshot"]
    receipt = Path(spec["ledger"]).parent.parent / "check.stdout"
    proof = str(receipt) if lower else ""
    steps = iter(read_rows(root / "publications.tsv"))
    cursor = boot
    for row in calls:
        path = Path(row["folder"])
        require(digest(path / "check.stdout") == row["receipt"], "wrong receipt")
        verified = {r["dir"]: r for r in read(path / "check.stdout")["evidence"]}
        end = 0
        while end < int(row["work"]):
            s = next(steps)
            end = int(s["work"])
            require(
                (s["arm"], s["step"]) == (row["arm"], row["step"])
                and cursor + end == int(s["used"])
                and int(s["affordable"]) == int(cursor + end <= limit),
                "clock mismatch",
            )
            snap = path / "run" / s["snapshot"]
            header = (snap / "COMMIT.txt").read_bytes().splitlines()[0]
            require(
                header.startswith(b"LARCH3-G1 ")
                and int(header.split()[3]) == int(s["price"]),
                "wrong publication",
            )
            envelope = header + b"\n"
            for filename in ("source.pb", "witness.pb", "trace.jsonl"):
                envelope += (digest(snap / filename) + "\n").encode()
            require(
                hashlib.sha256(envelope).hexdigest() == s["sha"]
                and (snap / "COMMIT.txt").read_bytes()
                == envelope + (s["sha"] + "\n").encode(),
                "commit mismatch",
            )
            if cursor + end <= limit:
                if int(s["price"]) < best:
                    best = int(s["price"])
                    tree = str(snap)
                if int(s["lower"]) > lower:
                    r = verified[s["proof"]]
                    require(int(s["lower"]) == r["lower_bound"], "wrong proof")
                    lower = int(s["lower"])
                    proof = str(path / "run" / s["proof"])
        require(end == int(row["work"]), "bad end")
        cursor += end
    require(
        next(steps, None) is None
        and (best, lower, tree, proof)
        == (
            int(summary["score"]),
            int(summary["lower"] or 0),
            summary["tree"],
            summary["proof"],
        ),
        "retention mismatch",
    )
    return {
        "case": case,
        "opened": openings,
        "choices": openings + int(bool(chosen)),
        "calls": count,
        "score": best,
        "lower": lower,
        "coordinate": int(summary["coordinate"]),
        "overrun": max(0, work - limit),
        "work": work,
        "job_count": int(summary["jobs"]),
    }, duration


def audit(t, folder, check):
    plan = read(folder / "plan.json")
    models = load(t / "fit/coefficients.npz")
    specs = read_rows(t / "panel/roster.tsv")[: len(plan["cases"])]
    summaries = read_rows(folder / "runs.tsv")
    lines = []
    elapsed = 0
    for spec, summary, c in zip(specs, summaries, plan["cases"], strict=True):
        require(c == spec["case"] == summary["case"], "case mismatch")
        record, clock = audit_case(models, t, folder, spec, summary, plan)
        elapsed += clock
        lines.append(record)
    table(
        folder / "checked.tsv", lines, check=check or (folder / "checked.tsv").exists()
    )
    total = {k: sum(r[k] for r in lines) for k in lines[0] if k != "case"}
    total["uncovered"] = sum(not r["lower"] for r in lines)
    total["overruns"] = sum(bool(r["overrun"]) for r in lines)
    save(folder / "summary.json", total, check)
    print(total, "cached planning CPU ns", elapsed, flush=True)
    if not check:
        save(
            folder / "cost.json",
            {
                "cached_ns": elapsed,
                "repeat_fit_ns": sum(int(r["planning_ns"]) for r in summaries),
            },
            False,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    audit(args.study.resolve(), args.folder.resolve(), args.check)
