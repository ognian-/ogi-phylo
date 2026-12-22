"""Report all T18 panels and the pre-declared primary comparison."""
from collections import defaultdict
from itertools import product
from pathlib import Path
from statistics import median
import sys

from a15_founder import check, table
from a15_temporal import rows
from t18_lock import lock
from t18_policy import ARMS, BUDGETS
from t18_walk import PANELS, HORIZONS


def report(out):
    lock(out)
    data = defaultdict(list)
    direct = {}
    for raw in rows(out/"outcomes.tsv"):
        r = {k: (v if k in ("panel", "arm") else int(v)) for k, v in raw.items()}
        for panel in ("all", r["panel"]):
            data[panel, r["k"], r["horizon"], r["arm"]].append(r)
        if r["arm"] == "direct":
            direct[r["panel"], r["group"], r["k"], r["horizon"]] = r

    def value(r):
        return -r["price"], r["count"]

    results = []
    for panel, k, h, arm in product(("all",)+PANELS, BUDGETS, HORIZONS, ARMS):
        sample = data[panel, k, h, arm]
        check(len(sample) == (36 if panel == "all" else 6), "wrong sample size")
        compared = []
        for r in sample:
            d = direct[r["panel"], r["group"], k, h]
            compared.append((value(r) > value(d))-(value(r) < value(d)))
        def total(field):
            return sum(r[field] for r in sample)
        fold = [r["count"]/r["original"] for r in sample if r["price"] == r["base"]]
        med = round(median(fold), 6) if fold else "-"
        results.append([panel, k, h, arm, total("base")-total("price"),
                        total("base")-total("oracle"), med, sum(x > 1 for x in fold),
                        compared.count(1), compared.count(0), compared.count(-1),
                        total("predict_score"),
                        sum(r["predict_score"] and r["price"] == r["base"] for r in sample),
                        total("predict_volume"),
                        sum(r["predict_volume"] and not r["exclusive"] for r in sample),
                        total("used"), total("repeated"), sum(r["outside_direct"] > 0 for r in sample),
                        total("joins"), total("common")])
    keys = ("panel k horizon arm savings potential median_fold broader wins ties losses strict false_strict "
            "volume false_volume used repeat novel_cases joins common")
    table(out/"summary.tsv", keys, results)
    table(out/"primary.tsv", keys, [r for r in results if r[1:3] == [16, 12]])
    stats = []
    for window in ("prefix", "future"):
        by_group = defaultdict(list)
        for r in rows(out/f"{window}.tsv"):
            by_group[r["panel"]].append(r)
        for panel in PANELS:
            group = by_group[panel]
            stats.append([window, panel, len(group), len({r["key"] for r in group}),
                          sum(int(r["probes"]) for r in group), sum(int(r["probes"]) > 0 for r in group)])
    table(out/"walks.tsv", "part panel observations distinct probes moves", stats)


if __name__ == "__main__":
    report(Path(sys.argv[1]))
