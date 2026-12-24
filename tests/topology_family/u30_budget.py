"""Replay joint commits and aborts at work limits. Check full physical grafts."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from campaign import table
from optimal import check
from u30_axis import exchange
from u30_joint import BILL, HEAD, joint
from u30_run import rows, STATUS
from u30_suffix import expand
from u30_window import regions

PUBLIC = (STATUS+" champion").split()
FIELDS = "region limit budget total status "+STATUS+" nodes edges champion"
CAPS = (1, 6, 18, 54, 216)


def states(src):
    starts = {r["region"]: r for r in rows(src/"walk/turns.tsv")
              if r["policy"] == "bp" and r["slot"] == "1"}
    results = {r["region"]: r for r in rows(src/"joint/u30-joint.tsv")}
    check(starts.keys() == results.keys() and len(results) == 24, "missing window")
    for k, r in results.items():
        check(starts[k]["action"] == "P" and starts[k]["spent"] == r["physical"]
              and r["status"] == "complete", "unknown first turn or incomplete reference")
    return starts, results


def limits(quota, target):
    return [(str(k), k*quota) for k in CAPS]+[("exact", target), ("short", target-1)]


def acquire(src, data):
    # A decision sees the current window and its work limit only. Two
    # diagnostic limits deliberately probe the already known boundary.
    graphs = defaultdict(list)
    for row in rows(src/"joint/dag.tsv"):
        graphs[row["region"]].append((int(row["node"]), int(row["mask"]),
                                      int(row["count"]), row["edges"]))
    _, results = states(src)
    records = []
    for r in regions(data):
        ref = results.pop(r.name)
        graph = graphs.pop(r.name)
        trees = expand(graph, ref["roots"], r.all)
        original = {exchange(tree, int(ref["direction"])) for tree in trees}
        check(len(original) == len(trees) == int(ref["known"])
              and all(r.full(t) == int(ref["score"]) for t in original), "failed physical graft")
        for label, budget in limits(r.quota, int(ref["total"])):
            result, lines = joint(r, budget)
            row = dict(zip(HEAD.split(), map(str, result), strict=True))
            bill = sum(int(row[k]) for k in ("physical setup "+BILL+" return").split())
            check(bill == int(row["total"]) <= budget, "unpaid operation")
            if row["status"] == "complete":
                check(row == ref and lines == graph, "committed operation changed")
            else:
                check(not lines and row["roots"] == "-" and row["return"] == "0",
                      "leaked partial grammar or return")
            row.update(limit=label, budget=budget)
            records.append([row[k] for k in FIELDS.split()])
        print(r.name, len(original), "physical grafts", flush=True)
    check(not graphs and not results, "unused grammar")
    table(src/"joint/u30-budgets.tsv", FIELDS, records)


def verify(src):
    starts, results = states(src)
    ledger = iter(rows(src/"joint/u30-budgets.tsv"))
    closed = Counter()
    for item in rows(src/"walk/inputs.tsv"):
        name = item["region"]
        start, ref = starts[name], results.pop(name)
        target = int(ref["total"])
        for label, budget in limits(int(item["quota"]), target):
            row = next(ledger)
            check((row["region"], row["limit"], int(row["budget"])) == (name, label, budget)
                  and int(start["spent"]) <= int(row["total"]) <= budget, "wrong window or charge")
            if target <= budget:
                check(all(row[k] == ref[k] for k in PUBLIC+["status", "total", "nodes", "edges"]),
                      "lost affordable certificate")
                closed[label] += 1
            else:
                check(row["status"] == "refused" and row["nodes"] == row["edges"] == "0"
                      and all(row[k] == start[k] for k in PUBLIC), "partial commitment")
    check(next(ledger, None) is None and not results, "unreconciled budget records")
    print("Joint commitments", dict(closed), "of 24 each, including", 24-closed["short"],
          "one-unit shortfalls correctly refused")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("unified", type=Path)
    cli.add_argument("--acquire", type=Path, metavar="RESULTS_ROOT")
    args = cli.parse_args()
    if args.acquire:
        acquire(args.unified, args.acquire)
    verify(args.unified)
