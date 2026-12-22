"""Exact intersections in three fully repriced named split grammars.

Run only after native verification and independent recounts. The claim that
each chart accepts every optimum over its own splits requires full repricing.
"""

from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path

from campaign import table
from optimal import check


def stream(folder, ids, full):
    # The smaller named child and the parent determine the other child.
    labels = []
    with (folder/"closure.tsv").open("rb") as f:
        next(f)
        for i, line in enumerate(f):
            state, m, count, children = line.rstrip().split(b"\t")
            mask = int(m, 16)
            parent = ids.setdefault(mask, len(ids))
            check(int(state) == i and parent < 1 << 32, "invalid state")
            labels.append(parent)
            links = []
            if children != b"-":
                prefix = parent << 32
                for item in children.split(b","):
                    a, b = item.split(b"/")
                    x, y = int(a), int(b)
                    links.append((prefix | labels[x], x, y))
            yield links, int(count), mask == full


def project(folder, ids, full, colors, bit):
    # Counts of trees using exclusively the first menu, exclusively the
    # second, common splits, and the union of the two menus respectively.
    old, fresh, both, either = [], [], [], []
    total = [0]*5
    for links, count, root in stream(folder, ids, full):
        a = b = c = d = int(not links)
        for k, x, y in links:
            owner = colors.get(k, 0)
            if bit and not owner & bit:
                owner |= bit
                colors[k] = owner
            if owner & 1:
                a += old[x]*old[y]
            if owner & 2:
                b += fresh[x]*fresh[y]
            if owner == 3:
                c += both[x]*both[y]
            if owner:
                d += either[x]*either[y]
        old.append(a)
        fresh.append(b)
        both.append(c)
        either.append(d)
        check(c <= min(a, b) and a+b-c <= d <= count and (not bit or count == d), "nested counts")
        if root:
            total = [u+v for u, v in zip(total, [count, a, b, c, d], strict=True)]
    return total


def main(older, fresh, pool, out):
    inputs = [older, fresh, pool]
    reports = [json.loads((d/"RESULT.json").read_text()) for d in inputs]
    for key in ("mask_order", "observations_sha256", "reference_sha256", "score", "iterations"):
        check(all(r[key] == reports[0][key] for r in reports), "different responses")
    check([r["founders"] for r in reports] == [105, 16, 121] and
          all(r["witness"] == "closure.pb" for r in reports), "wrong panel")
    ids, colors = {}, {}
    full = (1 << len(reports[0]["mask_order"]))-1
    # After the first pass only 105 is known. After the second, both
    # separate menus are indexed. Evaluate the pooled chart last.
    a = project(older, ids, full, colors, 1)
    b = project(fresh, ids, full, colors, 2)
    s = Counter(colors.values())
    print("separate splits", s, flush=True)
    total, u, v, common, union = project(pool, ids, full, colors, 0)
    check([a[0], b[0], total] == [int(r["named_count"]) for r in reports], "wrong total")
    check(u <= a[0] and v <= b[0] and common <= b[1] == b[3], "bad projection")
    table(out/"overlap.tsv", "old fresh pooled old_inter_fresh old_inter_pool fresh_inter_pool "
          "intersection reused_splits mixed_only novel_split outside_both old_only_rules "
          "fresh_only_rules common_rules",
          [[a[0], b[0], total, b[1], u, v, common, union, union-u-v+common,
            total-union, total-u-v+common, s[1], s[2], s[3]]])


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("older", "fresh", "pool", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    main(args.older, args.fresh, args.pool, args.out)
