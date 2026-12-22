"""Independently grade the T18 reserve replication after its second lock."""

from argparse import ArgumentParser
from collections import defaultdict
from itertools import product
from pathlib import Path
from statistics import median

from a15_founder import check, parse, table
from a15_founder_grammar import literal
from a15_temporal import rows
from t18_grade import check_trace, inspect, simultaneous
from t18_policy import decode, read_group, viable
from t18_reserve import ARMS, GROUPS, K, PANELS, bind, minimum
from t18_walk import Alignment, CLOCK, HEADER, walk


def grade(root, out):
    bind(out)
    prefix = rows(out/"prefix.tsv")
    choices = {(r["panel"], int(r["group"]), r["arm"]): r for r in rows(out/"choices.tsv")}
    traces, result = [], []
    for panel in PANELS:
        e = Alignment(root, panel)
        verify = defaultdict(set)
        for g in range(GROUPS):
            pre = [r for r in prefix if r["panel"] == panel and int(r["group"]) == g]
            frames = read_group(e, pre)
            active = frozenset.union(*frames[-1][:3])
            past = frozenset.union(*(tree for f in frames for tree in f))
            fresh = []
            for donor in range(3):
                track = [r for r in pre if int(r["donor"]) == donor]
                start = e.read(parse(track[-1]["clades"]))
                seen = {bytes.fromhex(r["key"]) for r in track}
                fresh.extend(walk(e, panel, g, donor, start, seen, CLOCK+1, CLOCK+12))
            traces.extend(fresh)
            records = [dict(zip(HEADER.split(), row, strict=True)) for row in fresh]
            future = check_trace(e, pre, records, verify)
            advancing = frozenset.union(*(future[12, d] for d in range(3)))
            today = inspect(e, active, verify)
            base = inspect(e, advancing, verify)
            ceiling, need, witness, _ = minimum(e, advancing, past-advancing, K)
            check(inspect(e, viable(e, advancing | witness), verify).price == ceiling, "oracle error")
            menus = {}
            for arm in ARMS:
                row = choices[panel, g, arm]
                archive = decode(e, bytes.fromhex(row["payload"]))
                check(archive <= past-active and len(archive) == K, "invalid reserve")
                present = inspect(e, viable(e, active | archive), verify)
                check((present.price, present.count) == (int(row["now"]), int(row["now_count"])),
                      "invalid prefix chart")
                menus[arm] = viable(e, advancing | archive)
            cost, prices = simultaneous(e, list(menus.values()))
            for arm, expected in zip(ARMS, prices, strict=True):
                row = choices[panel, g, arm]
                p = inspect(e, menus[arm], verify)
                check((p.price, p.count, p.joins) == expected and ceiling <= p.price <= base.price,
                      "invalid intervention")
                result.append([panel, g, arm, base.price, base.count, ceiling, need, p.price, p.count,
                               int(row["reserved"]), today.price-int(row["now"]), p.joins, cost])
        e.verify(verify)
        print(panel, e.work["verified"], flush=True)
    table(out/"future.tsv", HEADER, traces)
    fields = ("panel group arm base original oracle need price count reserved predicted joins common").split()
    table(out/"graded.tsv", " ".join(fields), result)
    observations = {(r[0], r[1], r[2]): dict(zip(fields, r, strict=True)) for r in result}
    summary = []
    for panel, arm in product(("all",)+PANELS, ARMS):
        sample = [r for (q, _, a), r in observations.items() if a == arm and (panel == "all" or q == panel)]
        vs = "history" if arm in ("history", "reserve_history") else "direct"
        rivals = [observations[r["panel"], r["group"], vs] for r in sample]

        def rank(r):
            return -r["price"], r["count"]

        def total(key):
            return sum(r[key] for r in sample)

        delta = [(rank(x) > rank(y))-(rank(x) < rank(y)) for x, y in zip(sample, rivals, strict=True)]
        fold = [r["count"]/r["original"] for r in sample if r["price"] == r["base"]]
        summary.append([panel, arm, len(sample), total("base")-total("oracle"), total("base")-total("price"),
                        sum(r["predicted"] > 0 for r in sample),
                        sum(r["predicted"] > 0 and r["price"] == r["base"] for r in sample),
                        round(median(fold), 6) if fold else "-", vs,
                        delta.count(1), delta.count(0), delta.count(-1), total("joins"), total("common")])
    table(out/"summary.tsv", "panel arm n potential savings strict false median_fold "
          "versus wins ties losses joins common", summary)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    a = cli.parse_args()
    grade(a.source, a.out)
