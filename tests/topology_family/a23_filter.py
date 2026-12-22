"""Intersect validated orders and export reusable signed predicates on the 96 parents."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a20_allpairs import key
from a21_inputs import parents
from a22_signed import pack
from a23_overlay import FILTER, restrict, term_rows
from a23_signed import TRACES, BUDGET, Panel, combine, volume, audit
from a23_rank import ARMS

CELLS = "box piece path origin prior mass"
STEPS = "box piece path arm products terms before after accepted"


def build(root, data):
    panel = Panel(root, data)
    ranked = {(key(r), r["policy"]): int(r["mass"]) for r in records(root/"residual.tsv", TRACES.split())
              if r["split"]=="cap24"}
    out, bills, score = [], [], []
    for k in parents(panel.prev):
        first = panel.common[k]
        current = pack([v[:2] for v in first.values()])
        before = volume(current)
        for arm in ARMS:
            recipe = pack(panel.pieces(k, arm, BUDGET))
            joined, work = combine(current, recipe)
            # Zero terms never occur even in a later intersection.
            trial = {signs:c for signs,c in joined.items() if audit(*signs)}
            after = volume(trial)
            check(0 <= after <= min(before, ranked[k,arm]), "filter gained trees")
            take = (after,len(trial)) < (before,len(current))
            bills.append((*k,arm,work,len(trial),before,after,int(take)))
            if take:
                current, before = trial, after
        out.extend(term_rows(k, current))
        total = 0
        for x,v in first.items():
            m = restrict(v,current)
            score.append((*x,k[2],v[2],m))
            total += m
        check(total == before, "disjoint portions do not cover filter")
    table(root/"panel-filter.tsv", FILTER, out)
    table(root/"filter-steps.tsv", STEPS, bills)
    table(root/"panel-effective.tsv", CELLS, score)
    summary = []
    for arm in ARMS:
        sub = [r for r in bills if r[3] == arm]
        summary.append((arm, *(sum(r[i] for r in sub) for i in [4,5,8]), sum(r[6]>r[7] for r in sub),
                        sum(r[6] for r in sub), sum(r[7] for r in sub)))
    table(root/"d10-increments.tsv", "arm products terms accepted reduced before after", summary)
    print("first cells",len(score),"retained",sum(bool(r[-1]) for r in score),audit.cache_info(), flush=True)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    args = p.parse_args()
    build(args.work, args.data)
