"""Exploratory post-lock gates on the registered native review. No refitting."""

import argparse
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from horizons_value_fit import SCALE, SEED, history
from horizons_value_policy import Model
from reversals_panel_grade import interval
from stitches_rights import owner, save


def conditions(returns, kernel, native_p, kernel_p, bill, physical):
    require(max(returns) <= SCALE, "not stopped")
    return {
        "registered": True,
        **{
            "threshold_" + str(z): max(returns) <= z
            for z in (0, 100000, 250000, 500000, 750000)
        },
        "p10": max(native_p) <= 100000,
        "p20": max(native_p) <= 200000,
        "kernel": max(kernel) <= SCALE,
        "kernel_half": max(kernel) <= 500000,
        "kernel_p20": max(kernel_p) <= 200000,
        "work_rate": all(10 * y <= cost for y, cost in zip(kernel, bill, strict=True)),
        "no_greedy": not physical,
        "no_greedy_half": not physical and max(returns) <= 500000,
        "work_no_greedy": not physical
        and all(10 * y <= cost for y, cost in zip(kernel, bill, strict=True)),
    }


def trial(root, model, period):
    tag = "short" if period == 1 else "long"
    q = root / "value" / tag
    panel = root / "panel" if period == 1 else root / "panel/long"
    routes = {(*owner(r), r["method"]): r for r in read_rows(q / "routes.tsv")}
    scores = {
        (*owner(r), r["prefix"], r["cursor"]): r
        for r in read_rows(q / "scores.tsv")
        if r["model"] == "kernel" and r["prefix"] != "01"
    }
    votes = {(*owner(r), r["prefix"]): r for r in read_rows(q / "votes.tsv")}
    dispatch = {
        (*owner(r), m): r
        for m in ("native_stop", "native_review")
        for r in read_rows(root / "dispatch" / tag / f"{m}.tsv")
    }
    require(len(dispatch) == 160, "native coverage")
    for k, item in dispatch.items():
        prior = routes[k]
        require(
            item["policy"] == prior["policy"]
            and item["price"] == prior["score"]
            and item["floor"] == prior["floor"]
            and int(item["total"]) <= int(prior["allowance"]),
            "path join",
        )
    sample = []
    for g, c, method in sorted(routes):
        if method != "native_stop":
            continue
        prior = routes[g, c, method]
        review = routes[g, c, "native_review"]
        p = prior["policy"]
        if p == review["policy"]:
            continue
        require(p != "01" and review["policy"].startswith(p), "unmatched stop")
        data = votes[g, c, p]
        mark = history(panel / "live" / g / c / p, p)[-1]
        greedy = model.greedy(mark, (g, c))
        edge = mark.total - min(greedy)
        ker = [scores[g, c, p, i] for i in "01"]
        returns = [int(data["return" + j]) for j in "01"]
        predicted = [int(r["return"]) for r in ker]
        fees = [int(r["work_pred"]) for r in ker]
        flags = conditions(
            returns,
            predicted,
            [int(data["probability" + j]) for j in "01"],
            [int(r["probability"]) for r in ker],
            fees,
            edge > 0,
        )
        sample.append(
            {
                "horizon": tag,
                "group": g,
                "case": c,
                "prefix": p,
                "native": max(returns),
                "kernel": max(predicted),
                "greedy": edge,
                "missed": int(prior["score"]) - int(review["score"]),
                "lower": int(prior["floor"]) - int(review["floor"]),
                "saved": int(review["total"]) - int(prior["total"]),
                "review_total": int(dispatch[g, c, "native_review"]["total"]),
                "stop_total": int(dispatch[g, c, "native_stop"]["total"]),
                **{k: int(v) for k, v in flags.items()},
            }
        )
    summaries = []
    for g, n in (("base", 64), ("multi", 16)):
        chosen = {r["case"]: r for r in sample if r["group"] == g}
        draws = np.random.default_rng(SEED).integers(0, n, (5000, n))
        for flag in conditions([0], [0], [0], [0], [0], False):
            rows = [chosen.get(f"test-{i:03d}", {}) for i in range(n)]
            subset = [r for r in rows if r.get(flag, False)]
            losses = interval(
                [r["missed"] if r.get(flag, False) else 0 for r in rows], draws
            )
            work = interval(
                [r["saved"] if r.get(flag, False) else 0 for r in rows], draws
            )
            summaries.append(
                {
                    "horizon": tag,
                    "group": g,
                    "rule": flag,
                    "stops": len(subset),
                    "missed_count": losses["wins"],
                    "missed": losses["saved"],
                    "loss_low": losses["low"],
                    "loss_high": losses["high"],
                    "work_saved": work["saved"],
                    "native_saved": sum(
                        r["review_total"] - r["stop_total"] for r in subset
                    ),
                    "work_low": work["low"],
                    "work_high": work["high"],
                    "lower": sum(r["lower"] for r in subset),
                }
            )
    return sample, summaries


def run(root, check):
    q = root / "value"
    files = [q / t / "results.json" for t in ("short", "long")]
    for f in files:
        verify_pins(f)
    verify_pins(root / "dispatch/native.json")
    files.append(root / "dispatch/native.json")
    files.extend(
        root / "dispatch" / tag / f"{m}.tsv"
        for m in ("native_stop", "native_review")
        for tag in ("short", "long")
    )
    model = Model(root)
    both = [trial(root, model, j) for j in (1, 3)]
    for i, name in enumerate(("guard_cases", "guards")):
        path = q / f"{name}.tsv"
        save(path, both[0][i] + both[1][i], check)
        files.append(path)
    seal(q / "guards.json", [Path(__file__).resolve(), *files], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
