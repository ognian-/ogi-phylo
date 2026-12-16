"""Founder-paired control comparisons and retained, independently matched proof endpoints."""

import argparse
from collections import defaultdict
from itertools import permutations
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from reach_panel import CONTROLS, SEED
from reach_panel_runs import MODELS, pin
from survive_predict import read_rows


def budget(row, cap):
    values = [int(row["before"])]
    for i in range(5):
        if int(row[f"work{i}"]) <= cap:
            values.append(int(row[f"search{i}"]))
    return min(values)


def bootstrap(values):
    draws = np.random.default_rng(SEED).choice(values, (5000, len(values)))
    return np.percentile(draws.sum(axis=1), (2.5, 97.5)).round(4)


def select(history, decisions):
    actual = {(r["case"], r["parent"]): r for r in history}
    selection = {(r["case"], r["model"]): r["search4"] for r in decisions}
    cases = sorted({r["case"] for r in history})
    require(
        len(cases) == 64
        and len(actual) == len(history)
        and len(selection) == len(decisions) == 64 * len(MODELS),
        "missing decisions or trials",
    )
    for case in cases:
        candidates = {p: r for (c, p), r in actual.items() if c == case}
        require(set(CONTROLS) <= set(candidates), "missing controls")
        available = sorted(set(candidates) - set(CONTROLS)) or ["ordinary"]
        lowest = min(available, key=lambda a: int(candidates[a]["quoted"]))
        require(lowest == selection[case, "price"], "changed lexical tie")
        for arm in (*CONTROLS, *MODELS, "best_parent", "best_any"):
            if arm in CONTROLS:
                name = arm
            elif arm in MODELS:
                name = selection[case, arm]
                require(name in available, "unavailable decision")
            else:
                eligible = available if arm == "best_parent" else sorted(candidates)
                name = min(eligible, key=lambda a: int(candidates[a]["score"]))
            yield {"selector": arm, **candidates[name]}


def summarize(arm, rows):
    def count(k):
        return sum(int(r[k]) for r in rows)

    def gain(k):
        return count("before") - count(k)

    return {
        "selector": arm,
        "n": len(rows),
        "start": count("before"),
        "quote": gain("quoted"),
        "arrival": gain("arrival"),
        **{f"job{2 * i}": gain(f"search{i}") for i in range(1, 5)},
        "score": count("score"),
        "live_covered": sum(bool(r["best_lower"]) for r in rows),
        "previous": count("prior_lower"),
        "retained": count("retained_lower"),
        **{
            k: count(k)
            for k in (
                "common_work",
                "work",
                "construct_work",
                "producer_work",
                "chart_work",
                "membership_work",
                "publication_work",
                "profile_work",
                "trace_work",
                "proof_work",
                "verify_work",
            )
        },
        **{
            k: round(sum(float(r[k]) for r in rows), 5)
            for k in ("solve_cpu", "check_cpu")
        },
        **{
            f"saved_{cap}M": count("before")
            - sum(budget(r, cap * 1_000_000) for r in rows)
            for cap in (16, 32, 64, 256)
        },
    }


def contrast(a, b, paired):
    xs = paired[a]
    ys = paired[b]
    pairs = list(zip(xs, ys, strict=True))
    require(
        all(
            x["case"] == y["case"]
            and x["before"] == y["before"]
            and x["prior_lower"] == y["prior_lower"]
            for x, y in pairs
        ),
        "mismatched suffixes",
    )

    def delta(k):
        return np.array([int(x[k]) - int(y[k]) for x, y in pairs])

    first, last = delta("arrival"), delta("score")
    lo, hi = bootstrap(last)
    return {
        "baseline": a,
        "contender": b,
        "n": len(pairs),
        "changed": sum(x["parent"] != y["parent"] for x, y in pairs),
        "same_admission": sum(
            x["admission_sha"] == y["admission_sha"] for x, y in pairs
        ),
        "same_final": sum(x["witness_sha"] == y["witness_sha"] for x, y in pairs),
        "quoted": delta("quoted").sum(),
        "arrival": first.sum(),
        **{f"job{2 * i}": delta(f"search{i}").sum() for i in range(1, 5)},
        "lo": lo,
        "hi": hi,
        "wins": (last > 0).sum(),
        "ties": (last == 0).sum(),
        "losses": (last < 0).sum(),
        "ahead": (first > 0).sum(),
        "behind": (first < 0).sum(),
        "ahead_lose": ((first > 0) & (last < 0)).sum(),
        "ahead_tie": ((first > 0) & (last == 0)).sum(),
        "behind_win": ((first < 0) & (last > 0)).sum(),
        "work_saving": delta("work").sum(),
        "retained_change": -delta("retained_lower").sum(),
    }


def endpoints(row, initial, stop):
    require(
        initial["case"] == row["case"] == stop["case"]
        and initial["alignment"] == stop["alignment"]
        and initial["reference"] == stop["reference"]
        and initial["prior"] == row["prior_lower"] == stop["prior"]
        and stop["score"] == row["score"]
        and stop["literal_sha"] == row["witness_sha"]
        and stop["method"] == row["parent"]
        and initial["score"] == row["before"],
        "different proof basis",
    )
    prior = int(row["prior_lower"])
    live = int(row["retained_lower"])
    start = (
        int(initial["terminal_lower"])
        if initial["terminal_status"] == "verified"
        else None
    )
    final = (
        int(stop["terminal_lower"]) if stop["terminal_status"] == "verified" else None
    )
    base = max(prior, start or prior)
    retained = max(base, live, final or base)
    require(retained <= int(row["score"]), "contradictory witnesses")
    paired = start is not None and final is not None
    return {
        "case": row["case"],
        "method": row["parent"],
        "score": row["score"],
        "live": live,
        "prior": prior,
        "prefix": start,
        "end": final,
        "paired": int(paired),
        "signed": final - start if paired else None,
        "prefix_extra": base - prior,
        "apparent_gain": max(0, (final or prior) - prior),
        "matched_gain": max(0, (final or base) - base),
        "added_after_live": retained - max(base, live),
        "retained": retained,
        "prefix_produce": initial["production"],
        "prefix_verify": initial["verification"],
        "end_produce": stop["production"],
        "end_verify": stop["verification"],
        "prefix_proof": initial["proof_sha"],
        "end_proof": stop["proof_sha"],
        "literal": stop["literal_sha"],
        "grammar": stop["owner_sha"],
    }


def proof_summary(arm, rows):
    delta = [r["signed"] for r in rows if r["paired"]]
    return {
        "selector": arm,
        "n": len(rows),
        "paired": len(delta),
        "signed": sum(delta),
        "up": sum(d > 0 for d in delta),
        "flat": delta.count(0),
        "down": sum(d < 0 for d in delta),
        **{
            k: sum(int(r[k]) for r in rows)
            for k in (
                "prior",
                "prefix_extra",
                "apparent_gain",
                "matched_gain",
                "added_after_live",
                "retained",
                "prefix_produce",
                "prefix_verify",
                "end_produce",
                "end_verify",
            )
        },
        "costly_prefix": sum(int(r["prefix_verify"]) > 120_000_000 for r in rows),
        "costly_end": sum(int(r["end_verify"]) > 120_000_000 for r in rows),
    }


def same_literal(rows):
    groups = defaultdict(list)
    for r in rows:
        groups[r["case"], r["literal"]].append(r)
    for (case, literal), group in groups.items():
        if len(group) < 2:
            continue
        floors = [r["end"] for r in group if r["paired"]]
        yield {
            "case": case,
            "literal": literal,
            "methods": ",".join(r["method"] for r in group),
            "n": len(group),
            "grammars": len({r["grammar"] for r in group}),
            "min_lower": min(floors, default=""),
            "max_lower": max(floors, default=""),
            "verified": len(floors),
            "bills": len({r["end_verify"] for r in group}),
        }


def main(q, check, matched):
    root = q / "panel"
    audit = root / "audit.json"
    pin(root / "launch.json")
    pin(audit)
    paths = [Path(__file__), audit, q / "spectral/decisions.tsv", root / "history.tsv"]
    history = read_rows(root / "history.tsv")
    selections = list(select(history, read_rows(q / "spectral/decisions.tsv")))
    paired = defaultdict(list)
    for r in selections:
        paired[r["selector"]].append(r)
    if matched:
        out = root / "repricing"
        pin(out / "final-launch.json")
        paths.extend([out / "final-launch.json", out / "prefix.tsv", out / "final.tsv"])
        starts = {r["case"]: r for r in read_rows(out / "prefix.tsv")}
        stops = {(r["case"], r["method"]): r for r in read_rows(out / "final.tsv")}
        require(
            len(starts) == 64 and len(stops) == len(history), "proof panel mismatch"
        )
        aligned = {
            (r["case"], r["parent"]): endpoints(
                r, starts[r["case"]], stops[r["case"], r["parent"]]
            )
            for r in history
        }
        groups = {
            a: [aligned[x["case"], x["parent"]] for x in rows]
            for a, rows in paired.items()
        }
        tables = {
            "matched": list(aligned.values()),
            "totals": [proof_summary(a, xs) for a, xs in groups.items()],
            "same_literal": list(same_literal(aligned.values())),
        }
    else:
        out = root
        tables = {
            "selections": selections,
            "totals": [summarize(a, xs) for a, xs in paired.items()],
            "comparisons": [contrast(a, b, paired) for a, b in permutations(paired, 2)],
        }
    for name, data in tables.items():
        path = out / (name + ".tsv")
        table(path, data, check=check or path.exists())
        paths.append(path)
        print(path, len(data), digest(path))
    seal(out / "grade.json", paths, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--matched", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check, args.matched)
