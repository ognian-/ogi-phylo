"""Change the computational root, keep the physical exterior and observations."""
from argparse import ArgumentParser
from copy import copy
from pathlib import Path

from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import PUB, encode, leaves, nodes, pair
from u30_run import rows
from u30_suffix import Chart, Refusal, expand, trace
from u30_walk import Engine
from u30_window import Source

NAME = "d4-founder-10"
MAXIMUM = 216


def exchange(t, bit):
    """Orient every internal edge away from the newly designated tip.

    The former exterior is now an ordinary direction in the slot that
    was vacated. Reversing the exchange reattaches the physical graft.
    """
    full = t[0]
    partial = {m: (m,) for m in leaves(full)}
    clades = [((full ^ m) | bit) if m != full and m & bit else m
              for m in (v[0] for v in nodes(t) if len(v) == 3)]
    for m in sorted(clades):
        children = [k for k in partial if k & m == k]
        check(len(children) == 2, "wrong orientation")
        partial[m] = pair(*(partial.pop(k) for k in children))
    return partial[full]


def controls():
    for n in range(3, 7):
        for bit in leaves((1 << n)-1):
            for t in catalogue(n):
                check(exchange(exchange(t, bit), bit) == t, "non-reversible exterior")


def window(data, main):
    f = next(z for z in rows(PUB/"benchmark-founders.tsv") if z["case"] == "d4")
    b = Source(data/f["source"], int(f["initial_TOTAL"]))
    chosen = next(z for z in rows(main/"inputs.tsv") if z["region"] == NAME)
    r = next(w for w in b.candidates(10) if w.span == int(chosen["span"], 16))
    r.compact()
    check(b.pin == chosen["input"] and encode(r.start) == chosen["tree"] and
          r.score == int(chosen["score"]), "new founder or span")
    return r


def run(w, data, cls=Chart, name="u30-axis"):
    controls()
    w.mkdir()
    r = window(data, w.parent/"walk")
    engine = Engine(r, False)
    _, x = engine.execute("P")
    prefix = engine.meter.total()
    messages = {0: r.above, **r.tips}
    bills = [(i, sum(r.f.join(u, v)[1] for v in messages.values())) for i, u in messages.items()]
    result, graphs, known = [], [], None
    for bit, distance in bills:
        rotated = copy(r)
        rotated.tips = r.tips.copy()
        if bit:
            rotated.above, rotated.tips[bit] = rotated.tips[bit], rotated.above
        check(rotated.price(exchange(engine.boards["P"].best, bit)) == x.score, "shifted price")
        # Each arm is a separate sensitivity run. Charge a complete
        # distance panel and the initial physical reorientation check.
        setup = prefix+len(messages)**2+r.size
        chart = cls(rotated, x.score, MAXIMUM*r.quota-setup)
        answer = ("refused", "-", "-", "-", "-")
        try:
            winners, price, tree = chart.solve([(r.all,)])
            lines, heads = trace(winners)
            graphs.extend((bit, *row) for row in lines)
            found = {exchange(t, bit) for t in expand(lines, heads, r.all)}
            check(sum(k.count for k in winners) == len(found) and all(r.full(t) == price for t in found),
                  "wrong physical graft")
            check(known is None or known == found, "inconsistent orientations")
            known = found
            answer = "complete", price, len(found), heads, encode(exchange(tree, bit))
        except Refusal:
            pass
        result.append((NAME, bit, distance, setup, chart.meter.total()+setup, chart.states, *answer))
        print(*result[-1], flush=True)
    truth = next(t for t in rows(w.parent/"walk/u30-oracle.tsv") if t["region"] == NAME)
    for row in result:
        if row[6] == "complete":
            check(row[7:9] == (int(truth["best"]), int(truth["optima"])), "wrong class")
    table(w/(name+".tsv"), "region outside distance setup work states status price count roots champion", result)
    table(w/"dag.tsv", "outside node mask count edges", graphs)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("--screen", action="store_true")
    a = p.parse_args()
    if a.screen:
        from u30_filter import Screen
        run(a.out, a.data, Screen, "u30-screen")
    else:
        run(a.out, a.data)
