"""Light replay from physical tips, sealed traces and the signed ledger."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a15_founder import Experiment, parse
from a19_repack_rows import parse_terms
from optimal import check
from signals import measurements, partitions
from u29_exchange import rows
from u29_return import signed


def index(path, fields):
    a = rows(path)
    d = {tuple(r[k] for k in fields.split()): r for r in a}
    check(len(a) == len(d), "duplicate record")
    return d


def verify(w, data):
    e = Experiment(data)
    src = w/"transfer"
    reports = index(src/"u29-transfer.tsv", "rank bank arm")
    x = index(src/"witnesses.tsv", "rank bank arm")
    splits = partitions(e.columns)
    cost_floor = {i: len(set(v))-1 for i, v in enumerate(e.columns, 1)}
    check(x.keys() == reports.keys() and len(x) == 45, "physical panel")
    for (n, b, arm), r in x.items():
        stats = reports[n, b, arm]
        root = parse(r["clades"])
        need, ban = parse(r["need"]), parse(r["ban"])
        tree = e.read(root)
        check(need <= root and not root & ban and tree.key.hex() == stats["key"], "unsigned tree")
        v, _, present, costs = measurements(src/f"{n}-{b}-{arm}.pb", e.ranks, e.identity, e.columns)
        check(v == e.score(tree) == int(stats["score"]) and root == present-e.tips.keys()-{e.full},
              "wrong physical score")
        bill = Counter(parse_terms(r["point"]))
        check(bill == Counter(parse_terms(x[n, b, "signed"]["point"])), "target moved")
        d = Counter(signed(r["residual"]))
        distance = target = 0
        for site, (_, copies) in splits.items():
            for i in copies:
                expected = cost_floor[i]+bill[site]
                check(costs[i]-expected == d[site], "foreign residual")
                distance += abs(costs[i]-expected)
                target += expected
        check(distance == int(stats["L1"]) and target == 628, "incorrect objective")
    folder = w/"feedback"
    winners = index(folder/"donors.tsv", "rank bank arm")
    steps = index(folder/"u29-feedback.tsv", "rank bank arm epoch")
    check(len(winners) == 45 and len(steps) == 180, "donor panel")
    for (n, b, arm), r in winners.items():
        t = parse(r["clades"])
        z = x[n, b, "signed"]
        check(parse(z["need"]) <= t and not parse(z["ban"]) & t, "illegal donor")
        tree = e.read(t)
        result = steps[n, b, arm, "4"]
        check(tree.key.hex() == r["key"] == result["key"] and e.score(tree) == int(result["score"]),
              "wrong returned donor")
    target = Counter(parse_terms(x["502", "bridge-2", "signed"]["point"]))
    cuts = rows(w/"hub/u29-hub.tsv")
    for row in cuts:
        check(sum(target[i]*c for i, c in parse_terms(row["terms"]).items()) == int(row["rhs"])-1,
              "unseparated point")
    check(len(cuts) == 11 and sum(int(r["cases"]) for r in cuts) == len(rows(w/"hub/cases.tsv")),
          "missing option")
    print("verified 45 physical exports and 45 returned donors")


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run", type=Path)
    p.add_argument("data", type=Path)
    args = p.parse_args()
    verify(args.run, args.data)
