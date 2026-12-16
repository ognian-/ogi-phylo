"""Measure the effect of an intermediate neutral publication at fixed strict child."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from reach_panel_child import SELECTORS
from reach_panel_grade import bootstrap
from reach_panel_runs import pin
from survive_predict import read_rows


def contrast(row, ablation):
    require(
        row["case"] == ablation["case"]
        and row["before"] == ablation["before"]
        and row["quoted"] == ablation["quoted"]
        and row["child_sha"] == ablation["child"],
        "different child",
    )
    return {
        "case": row["case"],
        "parent": row["parent"],
        "child": row["child_sha"],
        **{
            k: int(ablation[k]) - int(row[k])
            for k in (
                "arrival",
                "search1",
                "search2",
                "search3",
                "score",
                "work0",
                "work",
                "producer_work",
            )
        },
        **{
            "same_" + k: int(row[k] == ablation[k])
            for k in ("admission_sha", "producers", "witness_sha")
        },
        "both_floors": int(bool(row["best_lower"] and ablation["best_lower"])),
        "lower_change": int(row["best_lower"]) - int(ablation["best_lower"])
        if row["best_lower"] and ablation["best_lower"]
        else None,
        "pair_receipt": row["receipt"],
        "ablation_receipt": ablation["receipt"],
    }


def summarize(name, rows, paired):
    out = {
        "group": name,
        "n": len(rows),
        "founders": len({r["case"] for r in rows}),
        **{
            k: sum(r[k] or 0 for r in rows)
            for k in (
                "arrival",
                "search1",
                "search2",
                "search3",
                "score",
                "same_admission_sha",
                "same_producers",
                "same_witness_sha",
                "work0",
                "work",
                "producer_work",
                "both_floors",
                "lower_change",
            )
        },
        "wins": sum(r["score"] > 0 for r in rows),
        "ties": sum(r["score"] == 0 for r in rows),
        "losses": sum(r["score"] < 0 for r in rows),
    }
    if paired:
        require(out["founders"] == len(rows), "duplicated founder")
        out["lo"], out["hi"] = bootstrap([r["score"] for r in rows])
    return out


def main(q, check):
    root = q / "panel/child"
    sources = [
        root / "launch.json",
        root / "history.tsv",
        q / "panel/audit.json",
        q / "panel/history.tsv",
        Path(__file__),
    ]
    pin(root / "launch.json")
    pin(q / "panel/audit.json")
    trials = {(r["case"], r["trial"]): r for r in read_rows(root / "history.tsv")}
    actual = {(r["case"], r["parent"]): r for r in read_rows(q / "panel/history.tsv")}
    links = read_rows(root / "pairs.tsv")
    pairs = {}
    for r in links:
        key = r["case"], r["parent"]
        alt = trials[r["case"], r["trial"]]
        receipt = root / r["case"] / r["trial"] / "check.stdout"
        require(alt["receipt"] == digest(receipt), "ablation receipt")
        pairs[key] = contrast(actual[key], alt)
    selectors = read_rows(q / "spectral/decisions.tsv")
    summaries = []
    for model in SELECTORS:
        records = [
            pairs[r["case"], r["search4"]]
            for r in selectors
            if r["model"] == model and r["search4"] != "ordinary"
        ]
        summaries.append(summarize(model, records, True))
    summaries.extend(
        [
            summarize(
                "duplicates",
                [pairs[r["case"], r["parent"]] for r in links if int(r["repeated"])],
                False,
            ),
            summarize("union", list(pairs.values()), False),
        ]
    )
    for name, data in (("comparisons", list(pairs.values())), ("totals", summaries)):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())
        sources.append(path)
        print(path, len(data), digest(path))
    seal(root / "grade.json", sources, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
