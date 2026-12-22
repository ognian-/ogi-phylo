"""Join A18 discovery streams and isolate the splits from losing trajectories."""
import argparse
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, parse, table
from a15_founder_grammar import literal
from a15_temporal import rows
from t18_lock import lock


def prepare(source, run, out):
    e = Experiment(source)
    old = source/"larch3-A17-B17.qrfvZtIE"
    menus = [old/"acceptance/joint-result/repriced.tsv"]
    menus.extend(run/"expansion"/(label+".tsv") for label in ("flat-bridge", "flat-end", "up-bridge", "up-end"))
    menus.append(run/"acceptance/J.splits.tsv")
    for n in range(1, 5):
        menus.extend((run/f"acceptance/N{n}/reprice.tsv", run/f"acceptance/N{n}.splits.tsv"))
    lock(run/"walk")
    starts = [old/"founder/parent-history.tsv", old/"memory/parent-history.tsv", run/"founder/parent-history.tsv",
              run/"walk/prefix.tsv", run/"walk/future.tsv"]
    cost = defaultdict(set)
    for path in starts:
        for r in rows(path):
            if r.get("panel", "d10") not in ("d10", "early", "terminal"):
                continue
            if int(r["score"]) <= 640:
                cost[int(r["score"])].add(parse(r["clades"]))
    e.verify(cost)
    summary = []
    observed = set()
    for lo, hi in [(629, 629), (630, 630), (631, 632), (633, 640)]:
        batch = set()
        for score in range(lo, hi+1):
            for tree in cost[score]:
                v = e.read(tree)
                check(e.score(v) == score, "wrong d10 history")
                batch.update((m, a, b) for m, (a, b) in literal(v).items())
        extra = batch-observed
        summary.append([lo, hi, sum(len(cost[s]) for s in range(lo, hi+1)), len(batch), len(extra)])
        observed |= batch
        target = out/f"history-{hi}.tsv"
        table(target, "parent left right", ([f"{v:x}" for v in x] for x in sorted(extra)))
        menus.append(target)
        if hi in (629, 640):
            (out/f"panel-{hi}.list").write_text("".join(str(p.resolve())+"\n" for p in menus))
    table(out/"history.tsv", "low high trees splits extra", summary)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "run", "out"):
        cli.add_argument(name, type=Path)
    p = cli.parse_args()
    prepare(p.source, p.run, p.out)
