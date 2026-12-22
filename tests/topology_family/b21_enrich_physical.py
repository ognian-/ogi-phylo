"""Reprice sampled physical omissions on one fixed literal derivation."""
from pathlib import Path
import sys
from a15_founder import Experiment, parse, nodes
from b18_rectangles import table


def check(work, root):
    e = Experiment(root)
    dest = work / "physical"
    dest.mkdir(exist_ok=True)
    samples = {629: [], 630: []}
    purchases = [r for r in table(work / "paths.tsv") if r["arm"] == "S"]
    fresh = {t: table(work / f"S{t}.tsv") for t in ("a", "b")}
    offsets = {t: 0 for t in fresh}
    lines = table(work / "physical.tsv")
    assert len(lines) == 8
    for i, row in enumerate(lines):
        assert int(row["case"]) == i
        p = purchases[i]
        sets = {}
        for tag, score in (("old",629),("a",629),("b",630),("ab",630)):
            masks = parse(row[tag])
            assert len(masks) == 295
            tree = e.read(masks)
            assert e.score(tree) == score
            e.export(tree, dest / f"{i}-{tag}.pb")
            samples[score].append(masks)
            sets[tag] = {node.rule for node in nodes(tree) if node.left}
        old, a, b, joint = (sets[k] for k in ("old","a","b","ab"))
        assert len(a - old) == len(b - old) == 2 and len(joint - old) == 4
        assert joint - old == (a - old) | (b - old)
        assert old - joint == (old - a) | (old - b)
        for t in fresh:
            end = offsets[t] + int(p[f"new_{t}"])
            added = {tuple(int(v, 16) for v in m.values()) for m in fresh[t][offsets[t]:end]}
            assert added <= sets[t] - old
            offsets[t] = end
    e.verify(samples)
    print("literal omission sets", len(lines), "trees", e.work["verified"])


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check(*map(Path,sys.argv[1:]))
