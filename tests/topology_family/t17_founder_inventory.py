"""Independently recount the bridge language by number of new splits.

A coefficient k counts trees using k named splits outside the union of
the NNI menu and the complete split menu over observed names.
"""

from argparse import ArgumentParser
from pathlib import Path

from a15_founder import Experiment, check, nni, parse, table
from a15_founder_grammar import literal
from a15_founder_native import read


def recount(source, out, publish):
    e = Experiment(source)
    controls = {r["panel"]: r for r in read(publish / "t17-founders-variation.tsv")}
    roots = controls["bridge"]
    if not roots["count"]:
        return
    total = int(roots["count"])
    observed = set(e.tips)
    swaps = set()
    for r in read(out / "natural/starts.tsv"):
        if r["radius"] == "terminal":
            t = e.read(parse(r["clades"]))
            observed.update(literal(t))
            swaps.update(literal(t).values())
            for (u, v), _, p in nni(t):
                swaps.add(tuple(sorted((u, v))))
                swaps.add(tuple(sorted((u | v, p ^ (u | v)))))
    # Every active state extends to the root, so its coefficient sum is
    # at most the root count. Check that premise row by row. One integer
    # with a field for each coefficient implements polynomial products.
    bits = total.bit_length()
    unit = 1 << bits
    masks, values = [], []
    summary = [0] * 5
    for r in read(out / "bridge.tsv"):
        parent = int(r["mask"], 16)
        check(int(r["state"]) == len(values), "invalid index")
        masks.append(parent)
        codes = r["children"]
        if codes == "-":
            v = [1] * 5
        else:
            v = [0] * 5
            for pair in codes.split(","):
                a, b = map(int, pair.split("/"))
                u, w = masks[a], masks[b]
                check(u < w and u | w == parent and not u & w, "invalid split")
                old = (u, w) in swaps
                known = all(x in observed for x in (parent, u, w))
                flags = (known, old, known and old, True, True)
                for k, keep in enumerate(flags):
                    if keep:
                        product = values[a][k] * values[b][k]
                        v[k] += product * (unit if k == 4 and not old and not known else 1)
        check(v[3] == int(r["named_count"]) <= total, "state count")
        values.append(v)
        if parent == e.full:
            summary = [a + b for a, b in zip(summary, v, strict=True)]
    observed_count, swaps_count, common, count, polynomial = summary
    check(count == total and observed_count == int(roots["observed"]) and
          swaps_count == int(roots["nni"]), "incorrect projection")
    coefficients = []
    while polynomial:
        polynomial, value = divmod(polynomial, unit)
        coefficients.append(value)
    check(sum(coefficients) == total, "coefficient overflow")
    if len({r["best"] for r in controls.values()}) == 1:
        check(controls["observed"]["count"] == roots["observed"] and controls["nni"]["count"] == roots["nni"]
              and common == int(controls["observed"]["nni"]) == int(controls["nni"]["observed"]),
              "lost control trees")
    previous = observed_count + swaps_count - common
    mixture = coefficients[0] - previous
    check(mixture >= 0, "negative mixture")
    table(publish / "t17-founders-overlap.tsv",
          "observed nni both either mixed new total degree",
          [[observed_count, swaps_count, common, previous, mixture, total - coefficients[0],
            total, len(coefficients) - 1]])
    table(publish / "t17-founders-inventory.tsv", "novel_splits trees", enumerate(coefficients))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    args = p.parse_args()
    recount(args.source, args.out, args.publish)
