"""Separate accuracy run. Never change a registered refusal."""
from pathlib import Path
import sys

from campaign import table
from optimal import check
from u30_filter import Screen
from u30_run import rows
from u30_suffix import trace
from u30_walk import Engine
from u31_windows import Local


def run(folder):
    success = {row["region"] for row in rows(folder/"runs.tsv") if row["status"] == "complete"}
    report, dag = [], []
    for row in rows(folder/"inputs.tsv"):
        if row["region"] in success:
            continue
        r = Local(row)
        e = Engine(r, False)
        _, x = e.execute("P")
        chart = Screen(r, x.score, 8192*r.quota-e.meter.total())
        roots, price, tree = chart.solve([(r.all,)])
        check(price == r.price(tree), "failed recovery")
        lines, heads = trace(roots)
        dag.extend((r.name, *v) for v in lines)
        report.append((r.name, price, sum(root.count for root in roots),
                       e.meter.total()+chart.meter.total(), heads))
        print(*report[-1], flush=True)
    table(folder/"recovery.tsv", "region price count work roots", report)
    table(folder/"recovered.tsv", "region node mask count edges", dag)


if __name__ == "__main__":
    run(Path(sys.argv[1]))
