"""Compare verified cold endpoints with equal funding on each side of the intervention."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def optional(x):
    return int(x) if x != "" else None


def best(*xs):
    return max((x for x in xs if x is not None), default=None)


def match(r, a, b):
    require(
        r["case"] == a["case"] == b["case"]
        and r["parent"] == b["method"]
        and r["schedule"] == b["schedule"]
        and a["alignment"] == b["alignment"]
        and a["reference"] == b["reference"]
        and r["before"] == a["score"]
        and r["prior_lower"] == a["prior"] == b["prior"]
        and r["score"] == b["score"]
        and r["witness_sha"] == b["literal_sha"]
        and r["best_lower"] == b["live_lower"],
        "unmatched endpoint",
    )
    prior = optional(a["prior"])
    live = optional(b["live_lower"])
    prefix = (
        optional(a["terminal_lower"]) if a["terminal_status"] == "verified" else None
    )
    final = (
        optional(b["terminal_lower"]) if b["terminal_status"] == "verified" else None
    )
    paired = prefix is not None and final is not None
    base = best(prior, prefix)
    retain = best(base, live, final)
    require(
        (retain is None or retain <= int(r["score"]))
        and best(prior, live) == optional(r["retained_lower"]),
        "unverified or contradictory end",
    )
    return {
        "case": r["case"],
        "parent": r["parent"],
        "schedule": r["schedule"],
        "score": r["score"],
        "prior": prior,
        "live": live,
        "prefix": prefix,
        "end": final,
        "pair": int(paired),
        "change": final - prefix if paired else None,
        "previously_blank": int(prior is None),
        "prefix_gain": base - prior if prior is not None else None,
        "apparent_gain": max(prior, final) - prior
        if prior is not None and final is not None
        else None,
        "matched_gain": max(0, final - base) if paired else None,
        "after_live": retain - best(base, live) if paired else None,
        "retained": retain,
        "prefix_verify": a["verification"],
        "terminal_verify": b["verification"],
        "prefix_produce": a["production"],
        "terminal_produce": b["production"],
        "prefix_proof": a["proof_sha"],
        "final_proof": b["proof_sha"],
        "owner_sha": b["owner_sha"],
        "witness_sha": b["literal_sha"],
    }


def summarize(key, rows):
    change = [r["change"] for r in rows if r["pair"]]
    return {
        "selector": key[0],
        "schedule": key[1],
        "n": len(rows),
        "paired": len(change),
        "up": sum(d > 0 for d in change),
        "same": change.count(0),
        "down": sum(d < 0 for d in change),
        "change": sum(change),
        **{
            k: sum(int(r[k]) for r in rows if r[k] is not None)
            for k in (
                "previously_blank",
                "prefix_gain",
                "apparent_gain",
                "matched_gain",
                "after_live",
                "retained",
                "prefix_produce",
                "prefix_verify",
                "terminal_produce",
                "terminal_verify",
            )
        },
        "prefix_above_120M": sum(int(r["prefix_verify"]) > 120_000_000 for r in rows),
        "terminal_above_120M": sum(
            int(r["terminal_verify"]) > 120_000_000 for r in rows
        ),
    }


def grouped(owners):
    """Fixed final literal, different paid physical grammars."""
    strata = defaultdict(dict)
    for r in owners:
        if not r["pair"]:
            continue
        key = r["case"], r["witness_sha"]
        previous = strata[key].setdefault(r["owner_sha"], r)
        require(
            all(
                r[k] == previous[k]
                for k in (
                    "terminal_verify",
                    "terminal_produce",
                    "score",
                    "end",
                    "final_proof",
                )
            ),
            "inconsistent identical owner",
        )
    for (case, literal), group in sorted(strata.items()):
        if len(group) < 2:
            continue
        yield {
            "case": case,
            "witness": literal,
            "grammars": len(group),
            **{
                k + "_" + suffix: fn(int(r[k]) for r in group.values())
                for k in ("end", "terminal_verify", "terminal_produce")
                for suffix, fn in [("min", min), ("max", max)]
            },
        }


def main(m, check):
    root = m / "panel"
    out = root / "repricing"
    files = [
        root / "grade.json",
        out / "prefix-launch.json",
        out / "final-launch.json",
        root / "history.tsv",
        root / "selections.tsv",
        out / "prefix.tsv",
        out / "final.tsv",
        Path(__file__),
    ]
    for p in files[:3]:
        pin(p)
    prefix = {r["case"]: r for r in read_rows(out / "prefix.tsv")}
    final = {
        (r["case"], r["method"], r["schedule"]): r for r in read_rows(out / "final.tsv")
    }
    history = read_rows(root / "history.tsv")
    require(len(prefix) == 64 and len(history) == len(final), "proof cohort")
    for record in [*prefix.values(), *final.values()]:
        p = Path(record["proof"])
        require(
            digest(p) == record["proof_sha"]
            and digest(p.with_name("verify.stdout")) == record["verification_sha"],
            "proof change",
        )
    aligned = {}
    for r in history:
        key = r["case"], r["parent"], r["schedule"]
        aligned[key] = match(r, prefix[r["case"]], final[key])
    groups = defaultdict(list)
    for r in read_rows(root / "selections.tsv"):
        groups[r["selector"], r["schedule"]].append(
            aligned[r["case"], r["parent"], r["schedule"]]
        )
    items = {
        "matched": list(aligned.values()),
        "totals": [summarize(k, v) for k, v in groups.items()],
    }
    fixed = list(grouped(aligned.values()))
    if fixed:
        items["same_literal"] = fixed
    for k, data in items.items():
        path = out / (k + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
        print(path, len(data), digest(path), flush=True)
    seal(out / "grade.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
