"""Reconcile prospective portfolio results from native receipts and dispatches."""

import argparse
from fractions import Fraction
from pathlib import Path

import numpy as np

import adapt_grade_branch as branch
import adapt_grade_choice as choices
from adapt_fresh import CASES, HISTORY, MIXED
from frontier_actions import digest, read, require, table
from survive_predict import ALL, read_rows

PANELS = {"oracle": CASES, "producer": MIXED}
FINANCE = (
    "native",
    "production",
    "internal_replay",
    "external",
    "forecast",
    "thinking",
    "charged",
)
TIMING = ("solve_ns", "check_ns", "forecast_ns", "think_ns")
OUTCOMES = (
    "calls",
    "score",
    "oracle",
    "loss",
    "missed",
    "no_floor",
    "oracle_no_floor",
    "lost_floor",
    "saved_vs_first",
    "overhead_calls",
)
SEED = 27091


def aggregate(rows):
    summed = {k: sum(r[k] for r in rows) for k in (*OUTCOMES, *FINANCE, *TIMING)}
    return {
        "founders": len(rows),
        **summed,
        "max_charge": max(r["charged"] for r in rows),
        "cpu_s": round(sum(summed[k] for k in TIMING) / 1e9, 6),
    }


def compare(first, second):
    """Report savings for the second member of each ordered pair."""
    require(
        [x["case"] for x in first] == [x["case"] for x in second],
        "unpaired observations",
    )
    matched = list(zip(first, second, strict=True))
    index = np.random.default_rng(SEED).integers(len(first), size=(5000, len(first)))
    report = {
        "base": first[0]["policy"],
        "challenger": second[0]["policy"],
        "changed": sum(
            set(x["actions"].split(",")) != set(y["actions"].split(","))
            for x, y in matched
        ),
        "wins": sum(x["score"] > y["score"] for x, y in matched),
        "losses": sum(x["score"] < y["score"] for x, y in matched),
        "gained_proof": sum(x["no_floor"] > y["no_floor"] for x, y in matched),
        "lost_proof": sum(x["no_floor"] < y["no_floor"] for x, y in matched),
    }
    for k in ("score", "calls", "charged", "cpu_ns"):
        delta = np.array([a[k] - b[k] for a, b in matched], dtype=np.int64)
        lo, hi = np.quantile(delta[index].sum(axis=1), [0.025, 0.975])
        report[k + "_saved"] = int(delta.sum())
        report[k + "_lo"] = round(float(lo), 3)
        report[k + "_hi"] = round(float(hi), 3)
        if k == "score":
            report["min_omit"] = int(delta.sum() - delta.max())
            report["max_omit"] = int(delta.sum() - delta.min())
    return report


def summarize(case, p, targets, slate, bills):
    selected = [slate[a] for a in targets]
    score = min(int(r["literal"]) for r in selected)
    best = min(int(r["literal"]) for r in slate.values())
    floor = max((int(r["floor"]) for r in selected if r["floor"]), default=None)
    bound = max((int(r["floor"]) for r in slate.values() if r["floor"]), default=None)
    require(bound is None or bound <= best, "incoherent joint scores")
    times = {
        s + "_ns": sum(round(float(r[s + "_cpu"]) * 1e9) for r in selected)
        for s in ("solve", "check")
    }
    first = int(selected[0]["literal"])
    return {
        "case": case,
        "policy": p,
        "actions": ",".join(targets),
        "calls": len(selected),
        "score": score,
        "oracle": best,
        "loss": score - best,
        "missed": int(score != best),
        "floor": floor,
        "oracle_floor": bound,
        "no_floor": int(floor is None),
        "oracle_no_floor": int(bound is None),
        "lost_floor": int(floor != bound),
        "saved_vs_first": first - score,
        "overhead_calls": len(selected) - 1,
        "production": sum(int(r["proof_work"]) for r in selected),
        "internal_replay": sum(int(r["verify_work"]) for r in selected),
        **bills,
        **times,
        "cpu_ns": sum(times.values()) + bills["think_ns"] + bills["forecast_ns"],
    }


def validate(root, base, plan):
    lock = root / "schedule/freeze.json"
    frozen = read(lock)
    require(
        frozen["policies"] == list(choices.POLICIES)
        and frozen["mixed"] == MIXED
        and frozen["all"] == ALL
        and frozen["budget"] == choices.CAP
        and frozen["reserve"] == choices.GATE
        and frozen["stop_reserve"] == choices.CAP - choices.LIMIT
        and frozen["tariff"] == choices.tariff(10**9),
        "wrong scheduling protocol",
    )
    pins = read(base / "start.json")
    require(
        str(lock) in pins and str(root / "schedule/forecast.json") in frozen["inputs"],
        "incomplete launch pins",
    )
    for d in (pins, plan["pins"], frozen["inputs"]):
        for k, v in d.items():
            require(digest(Path(k)) == v, "changed design " + k)
    for k, v in frozen["source"].items():
        require(digest(Path(__file__).with_name(k + ".py")) == v, "changed source " + k)


def owners(base, case, request):
    first = {}
    for e in request["events"]:
        first.setdefault(e["name"], {k: e[k] for k in ("policy", "budget", "before")})
    for a in ALL:
        require(
            read(base / "dispatch" / (case + "-" + a + ".json"))
            == first.get(a, {"policy": "oracle"}),
            "wrong first payer",
        )


def cross_check(root, frozen):
    src = root / "spectrum"
    menu = read(src / "menu.json")
    require(
        digest(src / "menu.json") == read(src / "freeze.json")["menu"]["menu.json"]
        and digest(src / "preview.npz") == menu["files"]["preview.npz"],
        "changed trajectory table",
    )
    with np.load(src / "preview.npz", allow_pickle=False) as data:
        require(
            np.array_equal([f["scores"] for f in frozen], data["scores"])
            and np.array_equal(
                [f["weights"] for f in frozen], np.rint(data["weights"] * 120)
            ),
            "different trajectories",
        )
        codes = data["codes"]
    history = read_rows(root.parent / HISTORY / "schedule/oracle/actions/held.tsv")
    total = dict.fromkeys(ALL, 0)
    hits = dict.fromkeys(ALL, 0)
    for r in history:
        a = r["candidate_id"]
        hits[a] += bool(r["floor"])
        total[a] += int(r["work"]) + choices.tariff(round(float(r["check_cpu"]) * 1e9))
    proof = sorted(["hold", *ALL[:-1]], key=lambda k: -Fraction(hits[k], total[k]))
    for f in frozen:
        require(
            f["estimated_cost"] == total and f["proof_order"] == proof,
            "historical rates",
        )
    return codes


def controls(f, slate, trees, codes):
    order = sorted(["hold", *ALL[:-1]], key=lambda k: int(slate[k]["action"]))
    require(f["queue"]["full"] == order, "action price")
    for p, keys in (
        ("current", trees),
        ("response", {a: tuple(codes[:, j]) for j, a in enumerate(ALL)}),
    ):
        first = {}
        for name in order:
            first.setdefault(keys[name], name)
        require(f["queue"][p] == list(first.values()), "wrong grouping " + p)


def records(root, panel):
    base = root / "schedule" / panel
    cases = PANELS[panel]
    plan = read(root / "fresh/actions/held/PLAN.json")
    validate(root, base, plan)
    frozen = read(root / "schedule/forecast.json")
    require([f["case"] for f in frozen] == CASES, "incorrect founder roster")
    rows = read_rows(base / "actions/held.tsv")
    by = {(r["case"], r["candidate_id"]): r for r in rows}
    require(len(rows) == len(by) == len(cases) * len(ALL), "incomplete branch roster")
    jobs = 1 if panel == "oracle" else 2
    codes = cross_check(root, frozen)
    scheduled = 0
    identities = set()
    results = []
    feedback = []
    for i, f in enumerate(frozen[: len(cases)]):
        case = f["case"]
        slate = {a: by[case, a] for a in ALL}
        branches = {
            a: branch.inspect(
                base / "actions/held/runs" / case / a, slate[a], plan, jobs
            )
            for a in ALL
        }
        pins = {b[0] for b in branches.values()}
        controls(f, slate, {a: b[1] for a, b in branches.items()}, codes[i])
        require(
            len(pins) == 1
            and not pins.intersection(identities)
            and len({r["prefix_sha"] for r in slate.values()}) == 1,
            "observation mismatch",
        )
        identities.update(pins)
        request = read(base / "dispatch" / (case + ".json"))
        outcomes, slices = choices.check(f, slate, request, jobs)
        owners(base, case, request)
        feedback.extend(slices)
        scheduled += len(request["requests"])
        for policy, (targets, bills) in outcomes.items():
            results.append(summarize(case, policy, targets, slate, bills))
    for stage, count in (("schedule", scheduled), ("complete", len(rows))):
        phase = read(base / (stage + ".json"))
        require(
            phase["runs"] == count
            and len(phase["files"]) == len(cases) * (13 if stage == "complete" else 1),
            "allocation count mismatch",
        )
        for name, value in phase["files"].items():
            require(digest(base / "dispatch" / name) == value, "altered dispatch")
    return results, feedback


def grade(root, panel, check):
    rows, details = records(root, panel)
    by = {}
    for r in rows:
        by.setdefault(r["policy"], []).append(r)
    totals = [{"policy": p, **aggregate(records)} for p, records in by.items()]
    contrast = [
        compare(by[base], by[p])
        for base in ("current", "per_work", "adaptive", "pair")
        for p in by
        if p != base
    ]
    outputs = {
        "costs": rows,
        "summary": totals,
        "paired": contrast,
        "posterior": details,
    }
    for name, data in outputs.items():
        table(root / "schedule" / panel / ("adapt_" + name + ".tsv"), data, check=check)
    print(panel, "graded", len(rows), "policies x founders")
    for x in contrast:
        if (x["base"], x["challenger"]) in (
            ("current", "per_work"),
            ("per_work", "adaptive"),
            ("adaptive", "insured"),
        ):
            print(x)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--panels", nargs="+", choices=PANELS, default=PANELS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for p in args.panels:
        grade(args.archive.resolve(), p, args.check)
