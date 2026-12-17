"""Audit policy receipts and compare discovery, displacement and branch selection."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_race_model import CASES
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from stitches_race_gate import select
from stitches_race_model import ARMS, BASE, METHODS, SEED, choices
from survive_predict import read_rows

CAP = 256000000


def interval(seq, n=64):
    x = np.asarray(seq)
    require(x.shape == (n,) and n > 0, "one observation per founder")
    ids = np.random.default_rng(SEED).integers(0, n, (5000, n))
    lo, hi = np.percentile(x[ids].sum(1), [2.5, 97.5])
    return {
        "saving": int(x.sum()),
        "wins": int(sum(x > 0)),
        "losses": int(sum(x < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def lock(s):
    root = s / "race"
    for label in ("train", "opening", "lock", "probe", "gate"):
        pin(root / f"{label}.json")
    require(read(root / "gate_cpu.json")["total"] <= 16, "forecast tariff")
    plans = {
        (r["case"], r["method"]): r["continuation"]
        for r in read_rows(root / "decisions.tsv")
    }
    tails = {
        (r["case"], r["method"]): r["continuation"]
        for r in read_rows(root / "tails.tsv")
    }
    pairs = defaultdict(list)
    for r in read_rows(root / "quotes.tsv"):
        pairs[r["case"]].append(
            {
                k: v if k in ("case", "leader", "parent") else float(v)
                for k, v in r.items()
            }
        )
    for c, rows in pairs.items():
        require(
            plans[c, "triple"].split(",")
            == [rows[0]["leader"], rows[0]["parent"], rows[1]["parent"]],
            "different probes",
        )
        for m, v in choices(c, rows).items():
            require(tails[c, m] == rows[0]["leader"] + "," + v, "vote changed")
    gates = {r["case"]: r for r in read_rows(root / "gate.tsv")}
    for r in gates.values():
        expected = select(
            {
                k: float(r[k])
                for k in (
                    "left",
                    "private",
                    "benefit",
                    "pred_linear",
                    "pred_residual",
                    "pred_placebo",
                    "median_work",
                    "high_work",
                )
            }
        )
        require(all(int(r[m]) == v for m, v in expected.items()), "acquisition drift")
    return plans, tails, pairs, gates


def bought(s, plans, tails, pairs, gates):
    root = s / "panel/live"
    pin(root / "summary.json")
    results = {(r["case"], r["method"]): r for r in read_rows(root / "results.tsv")}
    fees = {r["case"]: int(r["fee"]) for r in read_rows(s / "panel/fees.tsv")}
    calls = {q["folder"]: q for q in read_rows(root / "calls.tsv")}
    for path, q in calls.items():
        p = Path(path)
        require(
            q["receipt"] == digest(p / "check.stdout")
            and q["ledger"] == digest(p / "run/LEDGER.jsonl"),
            "receipt or ledger drift",
        )
    paid = defaultdict(list)
    meters = {}
    for use in read_rows(root / "usages.tsv"):
        idx = c, m = use["case"], use["method"]
        r = calls[use["folder"]]
        before = meters.get(idx, fees[c])
        amount = int(r["work"])
        require(
            int(use["index"]) == len(paid[idx])
            and r["case"] == c
            and r["arm"] == use["arm"]
            and r["step"] == use["step"]
            and use["mode"] == "finish"
            and before == int(use["before"])
            and r["limit"] == use["limit"]
            and r["work"] == use["bill"]
            and amount <= int(r["limit"])
            and before + int(r["limit"]) <= CAP
            and before + amount == int(use["after"]),
            "invoice",
        )
        meters[idx] = before + amount
        paid[idx].append(r)
    require(
        set(paid) == set(results) == {(c, m) for c in CASES for m in BASE + METHODS},
        "unequal exposure",
    )
    for (c, m), rs in paid.items():
        result = results[c, m]
        probes = plans[c, "triple" if m in METHODS else m]
        tail = tails[c, m] if m in METHODS else probes
        require(result["continuation"] == probes and result["tail"] == tail, "routes")
        expected = [("initial", "initial"), *(("step0", a) for a in ARMS)]
        for label, arms in (("step2", probes), ("tail4", tail)):
            if arms:
                expected.extend((label, a) for a in arms.split(","))
        body = rs[:-1] if rs[-1]["step"] == "terminal" else rs
        require(
            [(x["step"], x["arm"]) for x in body] == expected[: len(body)]
            and (len(body) == len(expected) or result["stop"])
            and int(result["fee"]) == fees[c]
            and meters[c, m] == int(result["used"]) <= CAP
            and all(
                int(result[k]) == sum(int(x[k]) for x in rs)
                for k in ("jobs", "producer_work", "verify_work", "proof_work")
            )
            and min(int(x["score"]) for x in rs)
            == int(result["score"])
            >= int(result["lower"])
            == max(int(x["lower"]) for x in rs)
            and any(
                x["score"] == result["score"] and x["witness"] == result["witness"]
                for x in rs
            )
            and (
                result["lower"] == "0"
                or any(
                    x["lower"] == result["lower"] and x["proof"] == result["proof"]
                    for x in rs
                )
            ),
            ("unfunded or unrealized branch", c, m),
        )
    for c in CASES:
        held = paid[c, "triple"]

        def first(r):
            return r["step"] in ("initial", "step0", "step2")

        for m in METHODS:
            require(
                [r for r in paid[c, m] if first(r)] == [r for r in held if first(r)],
                "different purchased probes",
            )
            if c in pairs:
                ref = "fixed" if tails[c, m] == tails[c, "fixed"] else "forced2"
                require(
                    tails[c, m] == tails[c, ref] and paid[c, m] == paid[c, ref],
                    "unpaid vote",
                )
        if c in gates:
            common = [r for r in paid[c, "double"] if first(r)]
            gate = gates[c]
            require(
                common == held[: len(common)]
                and len(common) == 6
                and [r["receipt"] for r in common[-2:]]
                == [gate["receipt1"], gate["receipt2"]]
                and CAP - fees[c] - sum(int(r["work"]) for r in common)
                == int(gate["left"]),
                "unpaid stop decision",
            )
    return results, paid


def data(s):
    plans, tails, pairs, gates = lock(s)
    results, paid = bought(s, plans, tails, pairs, gates)
    return plans, tails, pairs, gates, results, paid


def comparison(ours, base, name, ref):
    require(set(ours) == set(CASES) == set(base), "unequal costs")
    return {
        "method": name,
        "control": ref,
        **interval([int(base[c]["score"]) - int(ours[c]["score"]) for c in CASES]),
        **{
            "lb_" + k: v
            for k, v in interval(
                [int(ours[c]["lower"]) - int(base[c]["lower"]) for c in CASES]
            ).items()
        },
        "work": sum(int(ours[c]["used"]) - int(base[c]["used"]) for c in CASES),
        "jobs": sum(int(ours[c]["jobs"]) - int(base[c]["jobs"]) for c in CASES),
    }


def totals(rows):
    return {
        **{
            k: sum(int(r[k]) for r in rows.values())
            for k in (
                "score",
                "lower",
                "jobs",
                "used",
                "producer_work",
                "verify_work",
                "final_work",
                "terminal",
            )
        },
        "maximum": max(int(r["used"]) for r in rows.values()),
        "proofs": sum(int(r["lower"]) > 0 for r in rows.values()),
        "stops": sum(bool(r["stop"]) for r in rows.values()),
    }


def gain(c, base, other, route, third):
    extra = [r for r in route if r["step"] == "step2" and r["arm"] == third]
    kept = [r for r in route if r not in extra and r["step"] != "terminal"]
    delayed = min(int(r["score"]) for r in kept)
    payout = delayed - int(other["score"])
    lost = delayed - int(base["score"])
    require(
        payout >= 0 and int(base["score"]) - int(other["score"]) == payout - lost,
        "unexplained discovery",
    )
    return {
        "case": c,
        "third": third,
        "paid": int(bool(extra)),
        "bill": sum(int(r["work"]) for r in extra),
        "displaced": int(base["jobs"])
        - int(other["jobs"])
        + sum(int(r["jobs"]) for r in extra),
        "gain": payout,
        "loss": lost,
        "net": payout - lost,
        "work": int(other["used"]) - int(base["used"]),
        "floor": int(other["lower"]) - int(base["lower"]),
    }


def grade(s):
    plans, tails, pairs, _, results, paid = data(s)
    paths = {m: {c: results[c, m] for c in CASES} for m in BASE + METHODS}
    benefits = []
    for c in CASES:
        if int(results[c, "double"]["defer"]):
            continue
        r = gain(
            c,
            results[c, "double"],
            results[c, "fixed"],
            paid[c, "fixed"],
            plans[c, "triple"].split(",")[-1],
        )
        r["alt"] = int(results[c, "fixed"]["score"]) - int(
            results[c, "forced2"]["score"]
        )
        r["lower_change"] = int(results[c, "forced2"]["lower"]) - int(
            results[c, "fixed"]["lower"]
        )
        benefits.append(r)
    summary = []
    for m, rs in paths.items():

        def delta(c, m=m):
            return int(results[c, "fixed"]["score"]) - int(results[c, m]["score"])

        summary.append(
            {
                "method": m,
                **totals(rs),
                "switches": sum(tails[c, m] != tails[c, "fixed"] for c in pairs)
                if m in METHODS
                else "",
                "gain_switch": sum(delta(c) for c in pairs) if m in METHODS else "",
                "gain_double": sum(
                    int(results[c, "double"]["score"]) - int(rs[c]["score"])
                    for c in CASES
                ),
                "loss_to_oracle": sum(
                    max(delta(c, "forced2"), 0) - delta(c) for c in pairs
                )
                if m in METHODS
                else "",
            }
        )
    return {
        "totals": summary,
        "access": benefits,
        "comparisons": [
            comparison(v, paths[b], m, b)
            for b in (
                "leader",
                "double",
                "triple",
                "fixed",
                "hold",
                "strict",
                "dynamic",
                "shuffle",
                "random",
            )
            for m, v in paths.items()
            if m != b
        ],
    }


def run(fn):
    args = argparse.ArgumentParser(description=fn.__doc__)
    args.add_argument("s", type=Path)
    args.add_argument("--check", action="store_true")
    x = args.parse_args()
    for name, batch in fn(x.s.resolve()).items():
        rows = list(batch)
        p = x.s / "race" / (name + ".tsv")
        table(p, rows, check=x.check or p.exists())
        print(name, len(rows))


if __name__ == "__main__":
    run(grade)
