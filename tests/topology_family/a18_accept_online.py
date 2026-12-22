"""Recompute the next adaptive ranking using purchased native grammars only."""
from collections import Counter
from fractions import Fraction
from pathlib import Path
import sys

from a18_accept_lock import check, read, write


def current(path):
    with path.open() as f:
        next(f)
        rows = [line.rstrip("\n").split("\t") for line in f]
    local = Counter()
    support = Counter()
    inside = []
    outside = [0]*len(rows)
    root = rows[-1][1]
    for i, (state, m, n, _) in enumerate(rows):
        check(i == int(state), "native order")
        inside.append(int(n))
        local[m] += int(n)
        outside[i] = int(m == root)
    for i in reversed(range(len(rows))):
        _, m, _, children = rows[i]
        check(outside[i] > 0, "orphan")
        support[m] += outside[i]*inside[i]
        if children != "-":
            for edge in children.split(","):
                a, b = map(int, edge.split("/"))
                outside[a] += outside[i]*inside[b]
                outside[b] += outside[i]*inside[a]
    return local, support


def main():
    d = Path(sys.argv[1])
    results = []
    for trial in read(d / "d10-accept-native.tsv"):
        tag, policy, k = trial["panel"], trial["policy"], int(trial["k"])
        if policy != "updated" or k >= 1024:
            continue
        path = d / "partial" / trial["receipt"] / "repriced.tsv"
        local, supported = current(path)
        proposals = read(d / f"{tag}.features.tsv")
        ranked = [int(a["offer"]) for a in read(d / f"{tag}.selected.tsv") if a["policy"] == policy]
        bought = set(ranked[:k])

        def score(i):
            r = proposals[i]
            return Fraction(local[r["x"]]*local[r["y"]]*local[r["z"]]*supported[r["p"]], local[r["p"]])

        top = sorted((i for i in range(len(proposals)) if i not in bought), key=score, reverse=True)[:3*k]
        check(top == ranked[k:4*k], "new-menu leakage")
        results.append((tag, k, trial["receipt"], len(top)))
    write(d / "d10-accept-online.tsv", "panel after native next_verified", results)


if __name__ == "__main__":
    main()
