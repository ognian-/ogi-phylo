"""Reconcile proposals, live continuations, control paths and final work."""

import argparse
from pathlib import Path

from frontier_actions import require, table
from survive_predict import read_rows


def contrast(deltas):
    return (
        sum(deltas),
        sum(x > 0 for x in deltas),
        deltas.count(0),
        sum(x < 0 for x in deltas),
    )


def grade(q):
    prices = read_rows(q / "window/prices.tsv")
    histories = read_rows(q / "survival/rows.tsv")
    control = {
        r["case"]: r
        for r in read_rows(q / "survival/ordinary.tsv")
        if r["method"] == "ordinary"
    }
    require(
        len(prices) == 552 and len(histories) == 256 and len(control) == 64,
        "incomplete",
    )
    groups = {}
    for r in prices:
        groups.setdefault(r["case"], {})[r["mode"]] = r
    for prefix in ("d", "test", "after"):
        panel = [v for k, v in groups.items() if k.startswith(prefix)]
        for mode in ("window", "larger", "shift", "neutral"):
            print(
                prefix,
                mode,
                *(
                    sum(int(r[mode][k]) for r in panel)
                    for k in ("terminal", "work", "shifted", "second_offers")
                ),
            )
        print(
            "shift over larger",
            contrast(
                [
                    int(r["larger"]["terminal"]) - int(r["shift"]["terminal"])
                    for r in panel
                ]
            ),
        )
    methods = {mode: {} for mode in ("window", "larger", "shift", "neutral")}
    for r in histories:
        key = r["case"]
        c = control[key]
        proposal = groups["after-" + key][r["mode"]]
        require(
            c["arrival"] == r["before"] and proposal["terminal"] == r["quoted"],
            "changed start",
        )
        methods[r["mode"]][key] = r
    for tag, a in methods.items():
        require(a.keys() == control.keys(), "roster")
        print(
            tag,
            *(
                sum(int(v[k]) for v in a.values())
                for k in (
                    "offered",
                    "accepted",
                    "quoted",
                    "arrival",
                    "job2",
                    "job4",
                    "job6",
                    "job8",
                    "work",
                )
            ),
            sum(r["terminal"] == control[k]["witness_sha"] for k, r in a.items()),
            contrast([int(control[k]["score"]) - int(v["job8"]) for k, v in a.items()]),
            contrast(
                [
                    int(v["lower"]) - int(control[k]["best_lower"])
                    for k, v in a.items()
                    if v["lower"] and control[k]["best_lower"]
                ]
            ),
        )
    summary = []
    for base, trial in (("window", "shift"), ("larger", "shift"), ("window", "larger")):
        for case in control:
            a, b = methods[base][case], methods[trial][case]
            summary.append(
                {
                    "case": case,
                    "base": base,
                    "trial": trial,
                    **{
                        s: int(a[s]) - int(b[s])
                        for s in (
                            "quoted",
                            "arrival",
                            "job2",
                            "job4",
                            "job6",
                            "job8",
                            "work",
                        )
                    },
                }
            )
        for col in ("arrival", "job8"):
            print(
                base,
                trial,
                col,
                contrast(
                    [
                        r[col]
                        for r in summary
                        if r["base"] == base and r["trial"] == trial
                    ]
                ),
            )
        print(
            "initial wins ending as",
            contrast(
                [
                    r["job8"]
                    for r in summary
                    if r["base"] == base and r["trial"] == trial and r["arrival"] > 0
                ]
            ),
        )
    out = q / "survival/deltas.tsv"
    table(out, summary, check=out.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    grade(cli.parse_args().archive.resolve())
