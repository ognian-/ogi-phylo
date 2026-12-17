"""Exploratory combination of sized verification and deferred retries on the linear order."""

import argparse
from collections import defaultdict
from pathlib import Path
from unittest.mock import patch

import turns_panel_audit as audit
import turns_panel_stream as stream
from construct_panel_donors import seal
from cursors_panel_owners import verify_call
from frontier_actions import read, table
from reach_panel_runs import pin
from survive_predict import read_rows
from turns_panel_native import Cashier, workers
from turns_panel_plan import ARMS


def load_call(row):
    strings = {
        "case",
        "arm",
        "step",
        "folder",
        "source",
        "snapshot",
        "witness",
        "literal",
        "commit",
        "ledger",
        "receipt",
        "proof",
        "stop",
    }
    return {
        k: v if k in strings else float(v) if k.endswith("_cpu") else int(v)
        for k, v in row.items()
    }


def run(d, check):
    root = d / "panel/hybrid"
    root.mkdir(exist_ok=True)
    lock = d / "panel/report.json"
    pin(lock)
    seal(
        root / "lock.json",
        [lock, Path(__file__), Path(stream.__file__), Path(audit.__file__)],
        check,
    )
    specs = read_rows(d / "panel/roster.tsv")
    quotes = defaultdict(dict)
    orders = {(r["case"], r["method"]): r for r in read_rows(d / "race/decisions.tsv")}
    for r in read_rows(d / "race/entries.tsv") + read_rows(d / "race/expenses.tsv"):
        quotes[r["case"], r["arm"]].update(r)
    fees = {r["case"]: r for r in read_rows(d / "panel/fees.tsv")}
    prior = defaultdict(list)
    for r in read_rows(d / "panel/control/calls.tsv"):
        prior[r["case"]].append(load_call(r))
    original = stream.scope
    standard = audit.expected_purse

    def scope(limit, step, mode, short, entry, quote):
        return original(limit, step, "defer" if short else "sized", short, entry, quote)

    def expected(limit, mode, step, arm, entry, quote, skip):
        return standard(limit, "sized", step, arm, entry, quote, skip)

    def founder(spec, cpu):
        c = spec["case"]
        buyer = Cashier(d, spec, {}, cpu, check, "combined")
        opening = read(d / "panel/live" / c / "opening.json")
        for r in prior[c]:
            if r["step"] in ("initial", "step0"):
                continue
            p = read(Path(r["folder"]) / "request.json")
            buyer.cache[
                p["arm"], p["step"], p["owner"], p["limit"], tuple(p["purse"])
            ] = r
        n = len(buyer.cache)
        expenses = {a: quotes[c, a] for a in ARMS}
        usage, result = stream.policy(
            buyer, opening, orders[c, "linear"], fees[c], expenses, "defer", True
        )
        rows = [opening["initial"], *opening["records"], *buyer.cache.values()]
        lookup = {r["folder"]: r for r in rows}
        new = list(buyer.cache.values())[n:]
        for r in new:
            verify_call(r, spec, {})
        requests = {
            b["folder"]: read(Path(b["folder"]) / "request.json")
            if b["index"]
            else {
                "limit": stream.BOOT,
                "purse": [3000000, 59000000, 60000000],
                "owner": spec["source_sha"],
            }
            for b in usage
        }
        owner = audit.audit(
            result,
            spec,
            orders,
            quotes,
            usage,
            lookup,
            requests,
            int(fees[c]["menu_ns"]),
            True,
        )
        return result, owner, usage, new

    with (
        patch.object(stream, "scope", scope),
        patch.object(audit, "expected_purse", expected),
    ):
        batches = workers(specs, [0, 1], founder)
    results, owners, usage, new = zip(*batches, strict=True)
    outputs = []
    for name, batch in (
        ("results", results),
        ("owners", owners),
        ("usages", [r for group in usage for r in group]),
        ("new", [r for group in new for r in group]),
    ):
        path = root / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        outputs.append(path)
    seal(root / "summary.json", [root / "lock.json", *outputs], check)
    print(
        "new",
        sum(len(rows) for rows in new),
        "peak",
        max(r["used"] for r in results),
        {
            k: sum(r[k] for r in results)
            for k in (
                "score",
                "lower",
                "jobs",
                "used",
                "attempts",
                "verified",
                "verify_work",
            )
        },
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
