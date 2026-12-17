"""Founder-paired upper and lower changes, costs, and separately charged proof increments."""

import argparse
from itertools import permutations
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from reach_panel_runs import pin
from stitches_panel_audit import key
from stitches_panel_plan import CASES, METHODS, MODES, PREDICT_NS, SEED
from stitches_panel_stream import PANEL
from survive_predict import read_rows
from turns_panel_report import contrast, summary


def aggregate(rows, owners):
    out = summary(rows[0]["method"], rows, owners)
    out.pop("second")
    return {
        "mode": rows[0]["mode"],
        **out,
        "probes": sum(int(r["probe_count"]) for r in rows),
        "tails": sum(int(r["tail_count"]) for r in rows),
        "new_finishes": sum(
            int(x["final_lower"]) > int(x["before_final"]) > 0 for x in rows
        ),
        "finish_increase": sum(
            int(x["lower"]) - int(x["before_final"])
            for x in rows
            if int(x["before_final"])
        ),
        "finish_work": sum(
            int(x["final_work"]) for x in rows if x["program"] == "finish"
        ),
        "aliases": sum(int(x["terminal_alias"]) for x in owners),
    }


def paired(label, a, b, rows, draw):
    out = contrast(a, b, rows, draw)
    gains = np.array([int(x["lower"]) - int(y["lower"]) for x, y in rows])
    work = np.array([int(y["used"]) - int(x["used"]) for x, y in rows])
    l, h = np.quantile(gains[draw].sum(axis=1), [0.025, 0.975])
    wl, wh = np.quantile(work[draw].sum(axis=1), [0.025, 0.975])
    return {
        "experiment": label,
        **out,
        "lower_stronger": int(sum(gains > 0)),
        "lower_weaker": int(sum(gains < 0)),
        "lower_lo": float(l),
        "lower_hi": float(h),
        "saved_lo": float(wl),
        "saved_hi": float(wh),
        "same_endpoints": sum(
            x["score"] == y["score"] and x["lower"] == y["lower"] for x, y in rows
        ),
        "new_tails": sum(x["tail"] != y["tail"] for x, y in rows),
    }


def terminal_details(folder, results):
    calls = {q["folder"]: q for q in read_rows(folder / "calls.tsv")}
    for b in read_rows(folder / "usages.tsv"):
        if b["step"] != "terminal":
            continue
        x = results[key(b)]
        row = calls[b["folder"]]
        spent = int(row["work"]) - int(row["proof_work"]) - int(row["verify_work"])
        owned = int(x["before_final"])
        for event in ledger(Path(row["folder"]) / "run"):
            if event["event"] != "proof":
                continue
            lower = int(event["lower_bound"] or 0)
            spent += event["work"] + event["verify_work"]
            yield {
                "case": x["case"],
                "method": x["method"],
                "mode": x["mode"],
                "trigger": x["defer"],
                "step": event["final_step"] + 1,
                "production": event["proof_allowance"],
                "purse": event["verify_allowance"],
                "work": event["work"],
                "verification": event["verify_work"],
                "cumulative": spent,
                "verified": int(event["verified"]),
                "prior": owned,
                "value": lower,
                "retained": max(owned, lower),
                "gain": max(0, lower - owned),
                "stop": event["stop"],
                "folder": row["folder"],
            }
            owned = max(owned, lower)
        require(
            owned == int(x["lower"]) and spent == int(x["final_work"]),
            "mismatched final",
        )


def prices(calls):
    for trigger in ("0", "1"):
        for method in PANEL:
            for mode in MODES:
                for step in (1, 2):
                    group = [
                        x
                        for x in calls
                        if x["trigger"] == trigger
                        and x["method"] == method
                        and x["mode"] == mode
                        and x["step"] == step
                    ]
                    if not group:
                        continue
                    yield {
                        "trigger": trigger,
                        "method": method,
                        "mode": mode,
                        "step": step,
                        "count": len(group),
                        "stronger": sum(x["gain"] > 0 for x in group),
                        **{
                            k: sum(r[k] for r in group)
                            for k in (
                                "verified",
                                "gain",
                                "work",
                                "verification",
                                "cumulative",
                                "retained",
                            )
                        },
                    }


def run(d, check):
    root = d / "panel"
    files = [
        root / stage / tag
        for stage in ("live", "control")
        for tag in ("audit.json", "summary.json")
    ] + [d / "race/gate.json"]
    for path in files:
        pin(path)
    require(
        read(d / "race/gate_cpu.json")["total"] * 1e9 <= PREDICT_NS, "budget exceeded"
    )
    draw = np.random.default_rng(SEED).integers(0, len(CASES), size=(5000, len(CASES)))
    live = {(r["case"], r["method"]): r for r in read_rows(root / "live/results.tsv")}
    ctrl = {key(r): r for r in read_rows(root / "control/results.tsv")}
    owner = {(r["case"], r["method"]): r for r in read_rows(root / "live/owners.tsv")}
    ownc = {key(r): r for r in read_rows(root / "control/owners.tsv")}
    require(
        all(live[c, m] == ctrl[c, m, "finish"] for c in CASES for m in PANEL),
        "changed baseline",
    )
    require(
        all(
            ctrl[c, m, t]["score"] == ctrl[c, m, "finish"]["score"]
            for c in CASES
            for m in PANEL
            for t in ["short"]
        ),
        "terminal changed score",
    )
    output = {}
    output["live-totals"] = [
        aggregate([live[c, m] for c in CASES], [owner[c, m] for c in CASES])
        for m in METHODS
    ]
    output["live-contrasts"] = [
        paired("selector", a, b, [(live[c, a], live[c, b]) for c in CASES], draw)
        for a, b in permutations(METHODS, 2)
    ]
    output["timing-totals"] = [
        aggregate([ctrl[c, m, t] for c in CASES], [ownc[c, m, t] for c in CASES])
        for m in PANEL
        for t in MODES
    ]
    output["timing-contrasts"] = [
        paired(m, a, b, [(ctrl[c, m, a], ctrl[c, m, b]) for c in CASES], draw)
        for m in PANEL
        for a, b in permutations(MODES, 2)
    ]
    output["terminal"] = list(terminal_details(root / "control", ctrl))
    output["terminal-totals"] = list(prices(output["terminal"]))
    output["changes"] = [
        {
            k: ctrl[c, m, t][k]
            for k in (
                "case",
                "method",
                "mode",
                "continuation",
                "tail",
                "score",
                "lower",
                "before_final",
                "final_lower",
                "probe_count",
                "tail_count",
                "used",
                "jobs",
                "stop",
                "veto",
                "witness",
                "proof",
            )
        }
        for c in CASES
        for m in PANEL
        if len({(ctrl[c, m, t]["score"], ctrl[c, m, t]["lower"]) for t in MODES}) > 1
        for t in MODES
    ]
    for tag, batch in output.items():
        path = root / (tag + ".tsv")
        table(path, batch, check=check or path.exists())
        files.append(path)
        print(tag, len(batch), digest(path), flush=True)
    seal(
        root / "report.json",
        [Path(__file__), Path(__file__).with_name("turns_panel_report.py"), *files],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
