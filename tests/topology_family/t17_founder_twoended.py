"""A post-lock mechanism check for repeated two-ended de novo TBR events."""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, named, parse, proper, table
from a15_founder_native import read


def review(source, out, publish):
    e = Experiment(source)

    def mask(*names):
        return sum(1 << e.names.index(n) for n in names)

    contact = mask("KF938752", "KY634854", "KC443366")
    target = mask("AB796463", "AB975983", "LC465295")
    x = mask("KF938752"), mask("KY634854")
    y = contact, target
    paid = {r["lineage"]: int(r["step"]) for r in read(publish / "t17-founders-two-ended.tsv")}
    hist = {(r["lineage"], r["phase"], int(r["step"])): r
            for r in read(out / "parent-history.tsv")}
    verify = defaultdict(set)
    rows = []
    for (n, phase, step), r in hist.items():
        event = phase == "tbr" and step + 1 == paid.get(n)
        if not event and phase != "direct":
            continue
        tree = e.read(parse(r["clades"]))
        one, two = e.move(tree, x), e.move(tree, y)
        both = e.move(one, y) if one is not None else None
        reverse = e.move(two, x) if two is not None else None
        if event:
            check(both is not None and reverse is not None and
                  both.key.hex() == reverse.key.hex() == hist[n, "tbr", step + 1]["key"], "failed TBR replay")
        values = []
        for t in (tree, one, two, both, reverse):
            if t:
                verify[e.score(t)].add(proper(t))
                values.append(e.score(t))
            else:
                values.append("-")
        rows.append([n, phase, step, int(n in paid), int(bool(named(tree, contact))),
                     int(bool(named(tree, x[0] | x[1]))), int(bool(named(tree, target))), *values])
    e.verify(verify)
    table(publish / "t17-founders-two-ended-paths.tsv",
          "lineage phase step event contact oriented target price X Y XY YX", rows)
    table(out / "two-ended-cost.tsv", "metric count", sorted(e.work.items()))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    a = p.parse_args()
    review(a.source, a.out, a.publish)
