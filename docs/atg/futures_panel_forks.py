"""Exploratory attribution to incumbent changes before the optional final four jobs."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from futures_panel_audit import key
from futures_panel_plan import cases
from reach_panel_runs import pin
from survive_predict import read_rows


def derive(d):
    root = d / "panel/paid"
    results = {key(r): r for r in read_rows(root / "results.tsv")}
    usage = defaultdict(list)
    for r in read_rows(root / "usages.tsv"):
        usage[key(r)].append(r)
    calls = {r["folder"]: r for r in read_rows(root / "calls.tsv")}
    forks = []
    proofs = []
    choices = []
    for c in cases(d):
        records = {m: usage[c, m, "winner"] for m in ["probe", "delay", "extend"]}
        prefix = [x["folder"] for x in records["probe"] if x["role"] != "proof"]
        common = [calls[x] for x in prefix]
        leader = min(common, key=lambda x: int(x["score"]))
        third = next((x for x in records["probe"] if x["role"] == "third"), None)
        promote = bool(third and third["arm"] == leader["arm"])
        extra = {}
        for m in ["delay", "extend"]:
            require(
                [
                    x["folder"]
                    for x in records[m]
                    if x["role"] not in ("proof", "extra4")
                ]
                == prefix,
                "history diverged",
            )
            extra[m] = next((x for x in records[m] if x["role"] == "extra4"), None)
        if extra["delay"]:
            a = extra["delay"]
            b = extra["extend"]
            require(bool(a["folder"] == b["folder"]) == promote, "different incumbent")
            require(
                b["arm"] == leader["arm"]
                and a["arm"] == third["arm"]
                and a["before"] == b["before"]
                and a["limit"] == b["limit"],
                "different fork",
            )
            forks.append(
                {
                    "case": c,
                    "leader": leader["arm"],
                    "third": third["arm"],
                    "promote": int(promote),
                    "limit": a["limit"],
                    "prior": leader["score"],
                    "delay": results[c, "delay", "winner"]["score"],
                    "extend": results[c, "extend", "winner"]["score"],
                    "delay_bill": a["bill"],
                    "extend_bill": b["bill"],
                    "delay_path": a["folder"],
                    "extend_path": b["folder"],
                }
            )
        for m in ("delay", "extend", "double"):
            primary = results[c, m, "winner"]
            both = results[c, m, "alternate"]
            requests = usage[c, m, "alternate"]
            if int(both["terminal"]) == 2:
                target = both["proof_inputs"].split(",")[1]
                predecessor = next(
                    calls[x["folder"]]
                    for x in requests
                    if x["role"] != "proof" and calls[x["folder"]]["commit"] == target
                )
                receipt = calls[requests[-1]["folder"]]
                require(
                    receipt["score"] == predecessor["score"]
                    and int(receipt["work"])
                    == int(both["used"]) - int(primary["used"]),
                    "inconsistent alternate",
                )
                proofs.append(
                    {
                        "case": c,
                        "method": m,
                        "winner": primary["owner"],
                        "score": primary["score"],
                        "donor": predecessor["arm"],
                        "donor_score": predecessor["score"],
                        "stage": predecessor["step"],
                        "lower": primary["lower"],
                        "alternate": receipt["lower"],
                        "best": both["lower"],
                        "gain": int(both["lower"]) - int(primary["lower"]),
                        "work": receipt["work"],
                        "folder": receipt["folder"],
                    }
                )
        for rule in ("winner", "alternate"):
            m = "delay" if promote else "probe"
            x = results[c, m, rule]
            choices.append(
                {
                    k: x[k]
                    for k in (
                        "case",
                        "rule",
                        "method",
                        "score",
                        "lower",
                        "used",
                        "jobs",
                        "extra",
                        "witness",
                        "proof",
                    )
                }
            )
    return {"forks": forks, "proofs": proofs, "promote": choices}


def run(d, check):
    root = d / "panel/paid"
    files = [root / "report.json", root / "summary.json", root / "audit.json"]
    for p in files:
        pin(p)
    for name, batch in derive(d).items():
        if not batch:
            continue
        output = root / (name + ".tsv")
        table(output, batch, check=check or output.exists())
        files.append(output)
    seal(root / "forks.json", [*files, Path(__file__)], check)
    print(d.name, digest(root / "forks.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
