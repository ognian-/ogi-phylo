"""Reconcile clock changes on exactly the original nominated literal pairs."""

import argparse
from pathlib import Path

import geo_panel as ep
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from reach_spectral_clock import RULES
from reach_spectral_grade import interval
from survive_predict import read_rows


def main(q, check):
    root = q / "spectral/clock"
    lock = root / "lock.json"
    ep.require_pins(root, read(lock))
    pri = q / "panel/history.tsv"
    new = root / "history.tsv"
    choices = q / "spectral/grade/choices.tsv"
    opportunity = q / "spectral/grade/opportunity.tsv"
    pins = {
        str(p): digest(p)
        for p in (lock, pri, new, choices, opportunity, Path(__file__))
    }
    old = extract(pri, ("case", "method"))
    alt = extract(new, ("case", "method"))
    for k, r in alt.items():
        require(
            all(
                r[f] == old[k][f]
                for f in (
                    "before",
                    "quoted",
                    "first",
                    "arrival",
                    "neutral_sha",
                    "child_sha",
                    "grammar_sha",
                    "admission_sha",
                )
            ),
            "different intervention",
        )
        require(r["producers"].startswith("paths3"), "timing")
    eligible = {
        r["case"] for r in read_rows(opportunity) if int(r["cheapest_regret"]) > 0
    }
    policy = {
        (r["case"], r["model"]): r["choice"]
        for r in read_rows(choices)
        if r["horizon"] == "search4"
    }
    cases = sorted({c for c, m in policy})
    require(
        {(c, policy[c, r]) for c in cases for r in RULES} == set(alt),
        "incomplete pairs",
    )
    summary = []
    paired = []
    for group, roster in (("all", cases), ("miss", sorted(eligible))):
        for label, data in (("ordinary", old), ("early", alt)):
            for rule in RULES:
                part = [data[c, policy[c, rule]] for c in roster]
                price = [data[c, policy[c, "price"]] for c in roster]
                delta = [
                    int(b["score"]) - int(r["score"])
                    for r, b in zip(part, price, strict=True)
                ]
                lo, hi = interval(delta)
                summary.append(
                    {
                        "group": group,
                        "schedule": label,
                        "rule": rule,
                        **{
                            k: sum(int(r[k]) for r in part)
                            for k in (
                                "arrival",
                                "search1",
                                "search2",
                                "search3",
                                "search4",
                                "work",
                                "producer_work",
                            )
                        },
                        "paths": sum("paths3" in r["producers"] for r in part),
                        "vs_price": sum(delta),
                        "wins": sum(x > 0 for x in delta),
                        "ties": sum(x == 0 for x in delta),
                        "losses": sum(x < 0 for x in delta),
                        "lo": lo,
                        "hi": hi,
                    }
                )
    for c in cases:
        for rule in RULES:
            k = (c, policy[c, rule])
            a, b = old[k], alt[k]
            p = c, policy[c, "price"]
            paired.append(
                {
                    "case": c,
                    "rule": rule,
                    "parent": k[1],
                    "miss": int(c in eligible),
                    "ordinary": int(a["score"]),
                    "early": int(b["score"]),
                    "saving": int(a["score"]) - int(b["score"]),
                    "delta_work": int(b["work"]) - int(a["work"]),
                    "ordinary_paths": int("paths3" in a["producers"]),
                    "price_paths": int("paths3" in old[p]["producers"]),
                    "vs_price_ordinary": int(old[p]["score"]) - int(a["score"]),
                    "vs_price_early": int(alt[p]["score"]) - int(b["score"]),
                    "price_trajectory": old[p]["producers"],
                    "trajectory": a["producers"],
                }
            )
    out = {"summary.tsv": ep.tsv(summary), "paired.tsv": ep.tsv(paired)}
    out["check.json"] = ep.encode(
        {"inputs": pins, "files": {k: ep.sha(v) for k, v in out.items()}}
    )
    ep.publish(root / "grade", out, check)
    print(ep.sha(out["check.json"]))
    print(out["summary.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
