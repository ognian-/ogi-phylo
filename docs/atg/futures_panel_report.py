"""Founder-level comparisons for paired capped continuations, proof owners and gates."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from futures_panel_audit import RULES, key
from futures_panel_plan import SEED, cases
from futures_panel_run import CORE, GATES
from reach_panel_runs import pin
from survive_predict import read_rows


def cumulative(calls, marks, common, by_event):
    upper = 10**9
    lower = 0
    for b in calls:
        start = int(b["before"])
        for m in marks[b["folder"]]:
            when = start + int(m["spent"]) if by_event else int(b["after"])
            if when <= common:
                upper = min(upper, int(m["score"]))
                lower = max(lower, int(m["lower"]))
    require(upper < 10**9 and lower <= upper, "no common endpoint")
    return upper, lower


def paired(gain, draws):
    g = np.array(gain, dtype=np.int64)
    lo, hi = np.quantile(g[draws].sum(axis=1), [0.025, 0.975])
    return {
        "points": int(g.sum()),
        "wins": int(sum(g > 0)),
        "losses": int(sum(g < 0)),
        "ties": int(sum(g == 0)),
        "lo": round(lo, 2),
        "hi": round(hi, 2),
    }


def account(d, usage, results):
    """Reconstruct opening suppressions and all aggregate tariffs, including failures."""
    root = d / "panel"
    calls = {x["folder"]: x for x in read_rows(root / "paid/calls.tsv")}
    fees = {x["case"]: x for x in read_rows(root / "fees.tsv")}
    quote = {
        (x["case"], x["arm"]): int(x["opening"])
        for x in read_rows(d / "race/entries.tsv")
    }
    columns = (
        "chart_work",
        "membership_work",
        "producer_work",
        "publication_work",
        "trace_work",
        "profile_work",
        "proof_work",
        "verify_work",
        "coordinate",
    )
    for (c, method, rule), purchases in usage.items():
        decision = results[c, method, rule]
        bought = [calls[r["folder"]] for r in purchases]
        owned = int(bought[0]["lower"])
        trigger = int(decision["trigger"])
        for x in bought:
            if x["step"] == "step0":
                limit = int(x["limit"])
                skip = trigger or quote[c, x["arm"]] > limit
                v = min(60_000_000, limit // 2 - 3_000_000)
                expected = (1, 1, 1) if skip else (3_000_000, v - 1_000_000, v)
                require(
                    int(x["deferred"]) == int(skip)
                    and (not skip or trigger or owned)
                    and tuple(int(x[k]) for k in ("cap", "first", "purse")) == expected,
                    "mispriced opening",
                )
        totals = {k: sum(int(x[k]) for x in bought) for k in columns}
        menu = (int(fees[c]["menu_ns"]) + 79) // 80
        tariff = int(fees[c]["fit_ns"]) // 80
        require(
            sum(totals.values()) + menu + tariff == int(decision["used"]),
            "unattributed fee",
        )
        ending = [r for r in bought if r["step"] == "terminal"]
        bound = max(int(r["lower"]) for r in bought if r["step"] != "terminal")
        yield {
            "case": c,
            "method": method,
            "rule": rule,
            "menu": menu,
            "forecast": tariff,
            **totals,
            "sum": decision["used"],
            "pre_terminal": bound,
            "gain": int(decision["lower"]) - bound,
            "end_cost": sum(int(r["work"]) for r in ending),
            "attempts": sum(int(r["attempts"]) for r in ending),
            "verified": sum(int(r["verified"]) for r in ending),
        }


def calculate(d):
    root = d / "panel/paid"
    results = {key(r): r for r in read_rows(root / "results.tsv")}
    owners = {key(r): r for r in read_rows(root / "owners.tsv")}
    usage = defaultdict(list)
    for r in read_rows(root / "usages.tsv"):
        usage[key(r)].append(r)
    marks = defaultdict(list)
    for r in read_rows(root / "marks.tsv"):
        marks[r["folder"]].append(r)
    names = cases(d)
    gate = {r["case"]: r for r in read_rows(d / "race/gate.tsv")}
    draw = np.random.default_rng(SEED).integers(0, len(names), (5000, len(names)))
    totals = []
    comparisons = []
    shifts = []
    ranks = []
    for m in CORE + GATES:
        for rule in RULES:
            batch = [results[c, m, rule] for c in names]
            stats = {
                k: sum(float(r[k]) if k.endswith("_cpu") else int(r[k]) for r in batch)
                for k in (
                    "trigger",
                    "gate",
                    "third",
                    "extra",
                    "terminal",
                    "calls",
                    "jobs",
                    "score",
                    "lower",
                    "used",
                    "fee",
                    "producer_work",
                    "verify_work",
                    "proof_work",
                    "coordinate",
                    "solve_cpu",
                    "check_cpu",
                )
            }
            totals.append(
                dict(
                    method=m,
                    rule=rule,
                    **stats,
                    stops=sum(bool(r["stop"]) for r in batch),
                    proof_owners=sum(bool(r["proof"]) for r in batch),
                    maximum=max(int(r["used"]) for r in batch),
                    cross=sum(int(owners[key(r)]["cross_owner"]) for r in batch),
                )
            )
    pairs = [
        ((a, "winner"), (b, "winner"))
        for a, b in [
            ("delay", "extend"),
            ("delay", "extend6"),
            ("delay", "probe"),
            ("delay", "double"),
            ("delay", "guarded"),
            ("delay", "race"),
            ("probe", "double"),
            ("double", "guarded"),
            ("extend", "probe"),
            ("extend6", "double"),
            ("residual", "linear"),
            ("residual", "placebo"),
            ("linear", "uniform"),
        ]
        + [(m, "double") for m in GATES]
        + [(m, "delay") for m in GATES]
    ]
    pairs.extend(
        ((m, r), (m, "winner")) for m in CORE + GATES for r in RULES if r != "winner"
    )
    for a, b in pairs:
        outcomes = []
        for c in names:
            ka = (c, *a)
            kb = (c, *b)
            x = results[ka]
            y = results[kb]
            shared = min(int(x["used"]), int(y["used"]))
            if (a, b) == (("delay", "winner"), ("extend", "winner")):
                require(
                    [
                        r["folder"]
                        for r in usage[ka]
                        if r["role"] not in ("proof", "extra4")
                    ]
                    == [
                        r["folder"]
                        for r in usage[kb]
                        if r["role"] not in ("proof", "extra4")
                    ]
                    and x["fork_room"] == y["fork_room"]
                    and x["prior_path"] == y["prior_path"]
                    and x["extra"] == y["extra"],
                    "unmatched fork",
                )
            mids = {}
            for cut in ("whole", "event"):
                au, al = cumulative(usage[ka], marks, shared, cut == "event")
                bu, bl = cumulative(usage[kb], marks, shared, cut == "event")
                mids[cut + "_upper"] = bu - au
                mids[cut + "_lower"] = al - bl
            swings = dict(
                upper=int(y["score"]) - int(x["score"]),
                lower=int(x["lower"]) - int(y["lower"]),
                work=int(y["used"]) - int(x["used"]),
                jobs=int(x["jobs"]) - int(y["jobs"]),
                room=shared,
                **mids,
            )
            outcomes.append(swings)
            if swings["upper"] or swings["lower"]:
                shifts.append(dict(case=c, a="/".join(a), b="/".join(b), **swings))
        comparisons.append(
            dict(
                a="/".join(a),
                b="/".join(b),
                **paired([x["upper"] for x in outcomes], draw),
                **{
                    "lb_" + k: v
                    for k, v in paired([x["lower"] for x in outcomes], draw).items()
                },
                **{
                    k: sum(x[k] for x in outcomes)
                    for k in outcomes[0]
                    if k not in ("upper", "lower")
                },
            )
        )
    for k in GATES:
        candidates = [c for c, r in gate.items() if int(r["median"])]

        def gain(c):
            return int(results[c, "double", "winner"]["score"]) - int(
                results[c, "delay", "winner"]["score"]
            )

        def rank(c, k=k):
            return float(gate[c]["pred_" + k]) if k != "uniform" else int(gate[c][k])

        positive = [c for c in candidates if gain(c) > 0]
        other = [c for c in candidates if gain(c) <= 0]
        hits = [c for c in candidates if int(gate[c][k])]
        denominator = len(positive) * len(other)
        auc = (
            sum(
                (rank(a) > rank(b)) + 0.5 * (rank(a) == rank(b))
                for a in positive
                for b in other
            )
            / denominator
            if denominator
            else ""
        )
        ranks.append(
            {
                "gate": k,
                "candidates": len(candidates),
                "positive": len(positive),
                "negative": sum(gain(c) < 0 for c in candidates),
                "predicted": len(hits),
                "hits": sum(gain(c) > 0 for c in hits),
                "harms": sum(gain(c) < 0 for c in hits),
                "available": sum(gain(c) for c in positive),
                "captured": sum(max(0, gain(c)) for c in hits),
                "net": sum(gain(c) for c in hits),
                "auc": auc,
            }
        )
    return {
        "account": list(account(d, usage, results)),
        "totals": totals,
        "comparisons": comparisons,
        "changes": shifts,
        "rank": ranks,
    }


def run(d, check):
    root = d / "panel/paid"
    files = [root / "audit.json", root / "summary.json", d / "race/gate.json"]
    for path in files:
        pin(path)
    for name, batch in calculate(d).items():
        output = root / (name + ".tsv")
        if batch:
            table(output, batch, check=check or output.exists())
            files.append(output)
    seal(root / "report.json", [*files, Path(__file__)], check)
    print(d.name, digest(root / "report.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
