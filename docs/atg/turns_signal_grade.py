"""Audit policy recurrences and compare outcomes on common admissions."""

import argparse
from itertools import batched, pairwise
from pathlib import Path

from bundles_paired_live import METER, verify_pins
from frontier_actions import digest, read, require, table
from qualify_joint import ledger
from survive_predict import read_rows
from turns_signal import ORDER
from turns_signal_paid import TRIALS


def choose(mode, i, cost, gain):
    if mode == "prior":
        return 0
    if mode.isdigit():
        return int(mode[i])
    if i < 2 or mode == "alternate":
        return i % 2
    require(mode in ("race", "gain"), "policy")
    return min(
        (0, 1), key=lambda j: max(0, cost[j] - (gain[j] if mode == "gain" else 0))
    )


def inspect(folder, mode):
    result = read(folder / "RESULT.json")
    events = ledger(folder)
    cost = proof = 0
    profile = sum(p.stat().st_size for p in (folder / "import").iterdir())
    saved = []
    cursors = []
    gains = []
    trace = []
    steps = []
    low = 10**9
    for e in events:
        k = e["event"]
        if k == "profile":
            profile += e["work"]
            if e["kind"] == "cursor":
                saved[-1]["work"] += e["work"]
        if k == "cursor-init":
            cursors.append(e["total"])
            gains.append(0)
            saved[-1]["work"] += e["membership_work"]
        if k == "proof":
            proof += e["work"] + e["verify_work"]
            saved[-1]["work"] += e["work"] + e["verify_work"]
        if k == "commit":
            profile += sum(
                (folder / e["snapshot"] / name).stat().st_size
                for name in ("source.pb", "witness.pb", "trace.jsonl")
            )
            cost = sum(e[m] for m in METER)
            if e["reason"] == "bootstrap":
                low = e["total"]
            if e["reason"] == "donor":
                low = min(low, e["offered_total"])
            saved.append(
                {
                    "score": e["total"],
                    "work": cost + profile + proof,
                    "jobs": e["jobs"],
                    "minimum": low,
                    "source": e["source_sha256"],
                    "literal": e["witness_sha256"],
                }
            )
        if k == "search":
            i = len(trace)
            r = ledger(folder / e["dir"])
            proposals = [v for v in r if v["event"] == "enrichment-offer"]
            ticks = [v for v in r if v["event"] == "cursor"]
            improved = sum(v["before"] > v["after"] for v in ticks)
            low = min([low] + [v["TOTAL"] for v in proposals if v["settled"]])
            saved[-1]["minimum"] = low
            if mode != "merged":
                j = choose(mode, i, cursors, gains)
                require(
                    e["cursor"] == j and cursors[j] == e["cursor_before"],
                    ("choice", mode, i),
                )
                cursors[j] = e["cursor_after"]
                gains[j] = e["cursor_before"] - e["cursor_after"]
                require(
                    gains[j] == e["cursor_gain"]
                    and gains[j] == sum(v["before"] - v["after"] for v in ticks),
                    "local gain",
                )
                trace.append(str(j))
            else:
                trace.append("M")
            summary = {
                "turn": i + 1,
                "cursor": trace[-1],
                "global_before": e["start_total"],
                "global_after": e["total"],
                "global_gain": e["start_total"] - e["total"],
                "local_before": e.get("cursor_before", ""),
                "local_after": e.get("cursor_after", ""),
                "local_gain": e.get("cursor_gain", ""),
                "local_updates": improved,
                "offered": len(proposals),
                "accepted": sum(v["admitted"] for v in proposals),
                "novel": sum(v.get("recombined_strict", False) for v in proposals),
                "combine": low - e["total"],
                "jobs": saved[-1]["jobs"],
                "source": saved[-1]["source"],
                "literal": saved[-1]["literal"],
            }
            steps.append(summary)
    require(
        profile == result["profile_work"]
        and proof == result["fresh_proof_work"] + result["fresh_verify_work"]
        and result["price_work"] == 0,
        "meters",
    )
    require(saved[-1]["score"] == result["grammar"]["total"], "final")
    require(
        all(b["work"] >= a["work"] for a, b in pairwise(saved)), "nonmonotone meter"
    )
    for step, record in zip(steps, saved[3:], strict=True):
        step["work"] = record["work"]
    return "".join(trace), steps, saved


def limit(saved, budget):
    options = [s for s in saved if s["work"] <= budget]
    require(options, "unaffordable bootstrap")
    return options[-1]


def grade(root, groups, check):
    outcomes = {}
    trace = []
    plans = {}
    folder = root / "signal"
    verify_pins(folder / "offers.json")
    offers = {
        a["case"]: (a, b)
        for a, b in batched(read_rows(folder / "offers.tsv"), 2, strict=True)
    }
    cases = ["d2", "d10", "d6"] if "fixed" in groups else ORDER
    for group in groups:
        verify_pins(folder / (group + ".json"))
        suffix = "-d2-d10-d6" if group == "fixed" else ""
        for r in read_rows(folder / (group + suffix + ".tsv")):
            case, mode = r["case"], r["mode"]
            if case not in cases:
                continue
            p = Path(r["folder"])
            require(digest(p / "check.stdout") == r["receipt"], "external audit")
            order, steps, saved = inspect(p / "run", mode)
            require(
                saved[-1]["work"] == int(r["work"])
                and saved[-1]["score"] == int(r["score"]),
                "receipt",
            )
            outcomes[case, mode] = (order, steps, saved)
            for s in steps:
                trace.append(dict(case=case, mode=mode, **s))
            plans[case, mode] = r
    modes = [m for group in groups for m in TRIALS[group]]
    choices = []
    rows = []
    for c in cases:
        a, b = offers[c]
        acts = {m: outcomes[c, m] for m in modes}
        require(
            len({(v[2][2]["source"], v[2][2]["literal"]) for v in acts.values()}) == 1,
            "admission",
        )
        for idx in (0, 1):
            for k in ("global_after", "local_after", "literal", "source"):
                require(
                    len(
                        {
                            acts[m][1][idx][k]
                            for m in ("alternate", "race", "gain", "0100", "0111")
                        }
                    )
                    == 1,
                    ("different warmup", c, idx, k),
                )
        cap = acts["merged"][2][-1]["work"]
        for m in modes:
            path, ticks, saved = acts[m]
            capped = limit(saved, cap)
            r = plans[c, m]
            out = dict(
                case=c,
                mode=m,
                path=path,
                first=saved[1]["score"],
                admission=saved[2]["score"],
                admit_gain=min(int(a["price"]), int(b["price"])) - saved[2]["score"],
                pair=int(a["pair"]),
                **{
                    f"job{2 * j}": saved[min(j + 2, len(saved) - 1)]["score"]
                    for j in range(1, 5)
                },
                score=saved[-1]["score"],
                work=saved[-1]["work"],
                jobs=saved[-1]["jobs"],
                cap=cap,
                budget_jobs=capped["jobs"],
                budget_score=capped["score"],
                budget_work=capped["work"],
                lower=r["lower"],
                proofs=r["proofs"],
                local=sum((t["local_gain"] or 0) for t in ticks),
                updates=sum(t["local_updates"] for t in ticks),
                unpaid=sum(t["local_updates"] for t in ticks if t["global_gain"] == 0),
                novel=sum(t["novel"] for t in ticks),
                combined=ticks[-1]["combine"],
                offered=sum(t["offered"] for t in ticks),
            )
            rows.append(out)
        baseline = acts["0100"][2][-1]["score"]
        alternative = acts["0111"][2][-1]["score"]
        actual = acts["merged"][2][3]["score"]
        a0 = int(a["price"])
        b0 = int(b["price"])
        for rule, target in (
            ("price", a0 > b0),
            ("strict", int(a["strict"]) < int(b["strict"])),
            ("project", a0 - int(a["top4"]) > b0 - int(b["top4"])),
            ("residual", int(a["residual"]) < int(b["residual"])),
            ("exclusive", int(a["exclusive"]) < int(b["exclusive"])),
            ("oracle", alternative < baseline),
        ):
            choices.append(
                {
                    "case": c,
                    "rule": rule,
                    "pick": int(target),
                    "A": baseline,
                    "B": alternative,
                    "delta": baseline - alternative,
                    "score": (alternative if target else baseline),
                    "displaced": max(
                        0,
                        (alternative if target else baseline)
                        - min(baseline, alternative),
                    ),
                    "merged2": actual,
                    "admission": acts["merged"][2][2]["score"],
                    "pair": int(a["pair"]),
                    "forecast_a2": a0 - int(a["top2"]),
                    "forecast_pair2": int(a["pair"]) - int(a["pair_top2"]),
                    "forecast_merged4": int(a["pair"]) - int(a["pair_top4"]),
                    "forecast_single4": min(a0 - int(a["top4"]), b0 - int(b["top4"])),
                    "merged4": acts["merged"][2][4]["score"],
                }
            )
    label = "fixed-" if len(groups) > 1 else ""
    for k, data in [("outcomes", rows), ("decisions", choices), ("steps", trace)]:
        path = folder / (label + k + ".tsv")
        table(path, data, check=check or path.exists())
    for name in modes:
        sample = [r for r in rows if r["mode"] == name]
        print(
            name,
            *[
                (k, sum(r[k] for r in sample))
                for k in [
                    "score",
                    "work",
                    "budget_jobs",
                    "budget_score",
                    "local",
                    "updates",
                    "unpaid",
                    "novel",
                    "combined",
                ]
            ],
        )
    for name in dict.fromkeys(r["rule"] for r in choices):
        sample = [r for r in choices if r["rule"] == name]
        print(
            name,
            sum(r["pick"] for r in sample),
            sum(r["score"] for r in sample),
            sum(r["displaced"] for r in sample),
        )
    print(
        "errors",
        [
            (k, sum(abs(r[k] - r[actual]) for r in choices if r["rule"] == "price"))
            for k, actual in [
                ("pair", "admission"),
                ("forecast_a2", "merged2"),
                ("forecast_pair2", "merged2"),
                ("forecast_single4", "merged4"),
                ("forecast_merged4", "merged4"),
            ]
        ],
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--fixed", action="store_true")
    args = cli.parse_args()
    grade(
        args.archive.resolve(),
        ["main", "fixed"] if args.fixed else ["main"],
        args.check,
    )
