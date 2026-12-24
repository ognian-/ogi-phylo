"""Reusable pre-NN window operation, selected retrospectively on U30.

A physical incumbent buys a pruning threshold. A reversible computational
root, split bounds and a counted symbolic chart share a single work budget.
Return an exact DAG or retain the pre-chart certificate on refusal.
"""
from argparse import ArgumentParser
from copy import copy
from dataclasses import astuple
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode
from u29_walk import Reading
from u30_axis import exchange
from u30_filter import Screen
from u30_suffix import MAXIMUM, Refusal, trace
from u30_walk import Engine
from u30_window import regions

BILL = "outside floor context screen products checks verify"
HEAD = ("region direction distance physical setup "+BILL+" return total omitted status "
        "score lower strict upper known nodes edges roots champion")


def joint(r, work):
    check(work >= r.quota, "need one physical reservation")
    engine = Engine(r, False)
    _, state = engine.execute("P")
    witness = engine.boards["P"].best
    paid = engine.meter.total()
    directions = {0: r.above, **r.tips}
    setup = len(directions)**2+r.size
    if paid+setup+r.size > work:
        # A long physical scan can spend the whole first allowance.
        # Keep its result without even measuring direction distances.
        result = (r.name, "-", "-", paid, 0, *(0 for _ in BILL.split()),
                  0, paid, 0, "refused", *astuple(state), 0, 0, "-", encode(witness))
        return result, []
    distance, bit = min((sum(r.f.join(x, y)[1] for y in directions.values()), b)
                        for b, x in directions.items())
    view = copy(r)
    view.tips = r.tips.copy()
    if bit:
        view.tips[bit], view.above = r.above, view.tips[bit]
    check(view.price(exchange(witness, bit)) == state.score, "changed incumbent")
    chart = Screen(view, state.score, work-paid-setup-r.size)
    tag = "refused"
    lines, roots, returned = [], "-", 0
    try:
        # Keep the new chart private until even the old-orientation
        # witness is paid for and verified.
        winners, price, tree = chart.solve([(r.all,)])
        witness = exchange(tree, bit)
        check(r.price(witness) == price <= state.score, "invalid physical return")
        returned = r.size
        count = sum(c.count for c in winners)
        check(1 <= count <= state.upper, "invalid recovery")
        state = Reading(price, price, 0, count, count)
        tag = "complete"
        lines, roots = trace(winners)
    except Refusal:
        pass
    total = paid+setup+chart.meter.total()+returned
    check(total <= work, "overdrawn joint return")
    result = (r.name, bit, distance, paid, setup, *(chart.meter[k] for k in BILL.split()),
              returned, total, chart.omitted, tag, *astuple(state), len(lines),
              sum(t[3].count("/") for t in lines), roots, encode(witness))
    return result, lines


def run(w, data, allowances=MAXIMUM, region=None):
    check(not w.exists(), "use a fresh output directory")
    observations, graphs = [], []
    for r in regions(data, only=region):
        result, lines = joint(r, allowances*r.quota)
        observations.append(result)
        graphs.extend((r.name, *row) for row in lines)
        print(*result[:3], *result[13:21], flush=True)
        if region:
            break
    check(observations, "unknown window")
    w.mkdir()
    table(w/"u30-joint.tsv", HEAD, observations)
    table(w/"dag.tsv", "region node mask count edges", graphs)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("--region", help="one named U30 window, e.g. d10-cold-10")
    p.add_argument("--allowances", type=int, default=MAXIMUM,
                   help="maximum work in per-window allowances (default 216)")
    a = p.parse_args()
    if a.allowances < 1:
        p.error("the physical turn needs at least one allowance")
    run(a.out, a.data, a.allowances, a.region)
