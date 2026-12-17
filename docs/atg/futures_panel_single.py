"""One terminal attempt per affordable ordinary founder, changing only its source."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from futures_panel_audit import key
from futures_panel_plan import CAP, cases
from futures_panel_run import CORE
from reach_panel_runs import pin
from survive_predict import read_rows


def derive(d):
    root = d / "panel/paid"
    results = {key(r): r for r in read_rows(root / "results.tsv")}
    usage = defaultdict(list)
    for r in read_rows(root / "usages.tsv"):
        usage[key(r)].append(r)
    calls = {r["folder"]: r for r in read_rows(root / "calls.tsv")}
    for c in cases(d):
        for m in CORE:
            primary = results[c, m, "winner"]
            first = [calls[x["folder"]] for x in usage[c, m, "winner"]]
            paid = [x for x in first if x["step"] != "terminal"]
            winner = min(paid, key=lambda r: int(r["score"]))
            keep = set(primary["keep"].split(",")) - {winner["arm"]}
            losers = [x for x in paid if x["arm"] in keep]
            actual = first
            swap = False
            if (
                losers
                and primary["trigger"] == "0"
                and CAP - int(primary["preproof"]) >= 16_000_000
            ):
                arm = min(losers, key=lambda r: int(r["score"]))["arm"]
                stage = "step2" if winner["step"] == "tail4" else "step0"
                alt = next(
                    (x for x in losers if x["arm"] == arm and x["step"] == stage), None
                )
                if alt and alt["literal"] != winner["literal"]:
                    rival = results[c, m, "alternate"]
                    require(
                        int(rival["terminal"]) == 2
                        and rival["proof_inputs"].split(",")[1] == alt["commit"],
                        "missing independent purchase",
                    )
                    receipt = calls[usage[c, m, "alternate"][-1]["folder"]]
                    require(
                        int(receipt["limit"]) == 8000000
                        and receipt["step"] == "terminal"
                        and int(receipt["work"]) <= 8000000,
                        "altered bill",
                    )
                    actual = [*paid, receipt]
                    swap = True
            require(len(first) == len(actual), "count")
            best = max(actual, key=lambda r: int(r["lower"]))
            used = sum(int(x["work"]) for x in actual) + int(primary["fee"])
            require(
                used <= CAP
                and best["proof"]
                and winner["witness"] == primary["witness"],
                "lost owner",
            )
            yield {
                "case": c,
                "method": m,
                "swap": int(swap),
                "score": winner["score"],
                "bound": best["lower"],
                "gain": int(best["lower"]) - int(primary["lower"]),
                "spent": used,
                "saving": int(primary["used"]) - used,
                "witness": winner["witness"],
                "proof": best["proof"],
                "terminal": actual[-1]["folder"]
                if actual[-1]["step"] == "terminal"
                else "",
            }


def run(d, check):
    root = d / "panel/paid"
    files = [root / "forks.json", root / "summary.json", root / "audit.json"]
    for p in files:
        pin(p)
    output = root / "single.tsv"
    table(output, list(derive(d)), check=check or output.exists())
    seal(root / "single.json", [*files, output, Path(__file__)], check)
    print(d.name, digest(root / "single.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
