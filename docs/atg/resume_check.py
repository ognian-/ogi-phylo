"""Cross-check live work, matched arms and retained records against the final ledger."""

import argparse
import csv
import sys
from collections import Counter
from itertools import product
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
import larch3_joint_replay as replay


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def panel(q, scope, owners, limit):
    root = q / "policy" / scope
    cases = {s["case"]: s for s in rows(owners)}
    history = rows(root / "history.tsv")
    expected = set(product(cases, ("ordinary", "one", "five", "resume"), ("1", "2")))
    stops = Counter()
    for r in history:
        key = r["case"], r["method"], r["slice"]
        replay.require(key in expected, f"unmatched run {key}")
        expected.remove(key)
        case = cases[key[0]]
        with replay.directory(root.joinpath("runs", *key, "run")) as run:
            summary = replay.records(run)[0]
        replay.require(
            summary["observations_sha256"] == case["alignment"]
            and summary["reference_sha256"] == case["reference"]
            and summary["online_work"] == limit == int(r["limit"])
            and summary["online_used"] == int(r["work"])
            and summary["best_checked"]["TOTAL"] == int(r["score"])
            and summary["stop"] == r["stop"]
            and int(r["lower"]) >= int(r["previous_lower"]),
            f"changed history {key}",
        )
        stops[summary["stop"]] += 1
    replay.require(not expected, "missing matched runs")
    print(scope, len(history), dict(stops))
    return cases


def check(q):
    panel(q, "fresh", q / "policy/roster.tsv", 64_000_000)
    owners = panel(q, "historical", q / "policy/historical/owners.tsv", 512_000_000)
    local = HERE / "resume_records_intervals.tsv"
    replay.require(
        (q / "final/records/grade/intervals.tsv").read_bytes() == local.read_bytes(),
        "interval ledger mismatch",
    )
    old = {r["case"]: r for r in rows(HERE / "shift_records_intervals.tsv")}
    new = rows(local)
    replay.require(
        len(old) == len(new) == len(owners) == 10 and set(owners) == set(old),
        "historical roster",
    )
    for r in new:
        name = r["case"]
        prior = old.pop(name)
        owner = owners[name]
        lo, hi = int(r["lower"]), int(r["upper"])
        replay.require(
            all(r[k] == prior[k] for k in (*replay.PINS, "scope", "scoring"))
            and r["observations_sha256"] == owner["alignment"]
            and r["reference_sha256"] == owner["reference"]
            and owner["lower"] == prior["lower"] == r["previous_lower"]
            and owner["arrival"] == prior["upper"]
            and lo >= int(prior["lower"])
            and hi <= int(prior["upper"])
            and 0 <= hi - lo == int(r["gap"])
            and lo - int(prior["lower"]) == int(r["improvement"]),
            f"invalid comparison on {name}",
        )
        print(name, prior["lower"], lo, hi, hi - lo)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    check(cli.parse_args().archive.resolve())
