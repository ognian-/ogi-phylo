"""Did an old winning tree survive, or did the same rights find new exteriors?"""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import check, parse, table
from a15_founder_grammar import literal
from a15_temporal import rows
from t17_outcomes import restricted_count
from t17_retention import solve
from t18_grade import inspect
from t18_policy import decode, read_group, usage, viable
from t18_reserve import GROUPS, K, PANELS, bind, minimum
from t18_walk import Alignment, CLOCK


def audit(source, work):
    bind(work)
    prior = rows(work/"prefix.tsv")
    after = rows(work/"future.tsv")
    selected = {(r["panel"], int(r["group"])): r for r in rows(work/"choices.tsv")
                if r["arm"] == "reserve" and int(r["reserved"])}
    result = []
    for panel in PANELS:
        if not any((panel, g) in selected for g in range(GROUPS)):
            continue
        e = Alignment(source, panel)
        verify = defaultdict(set)
        for g in range(GROUPS):
            if (panel, g) not in selected:
                continue
            r = selected[panel, g]
            def cohort(q):
                return q["panel"] == panel and int(q["group"]) == g
            frames = read_group(e, list(filter(cohort, prior)))
            active = frozenset.union(*frames[-1][:3])
            past = frozenset.union(*(tree for f in frames for tree in f))
            target, cost, seed, _ = minimum(e, active, past-active, K)
            check(target == int(r["target"]) and cost == int(r["reserved"])
                  and seed <= decode(e, bytes.fromhex(r["payload"])), "wrong reservation")
            original = inspect(e, viable(e, active | seed), verify)
            traces = defaultdict(set)
            for x in filter(cohort, after):
                tree = e.read(parse(x["clades"]))
                traces[int(x["step"])-CLOCK].update(literal(tree).items())
            for h, adv in sorted(traces.items()):
                oracle, need, _, _ = minimum(e, adv, past-adv, K)
                now = solve(e, adv)
                menu = viable(e, adv | seed)
                retained = inspect(e, menu, verify)
                support, _ = usage(retained)
                same = retained.price == original.price
                overlap = restricted_count(original, menu) if same else 0
                check(not same or overlap == restricted_count(retained, active | seed), "intersection")
                result.append([panel, g, h, target, cost, now.price, oracle, need, retained.price,
                               len(seed & adv), sum(support[x] > 0 for x in seed-adv),
                               sum(support[x] == retained.count for x in seed-adv),
                               original.count, retained.count, overlap])
        e.verify(verify)
    table(work/"reuse.tsv", "panel group horizon target cost base oracle need price native used required "
          "before after common", result)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("work", type=Path)
    opt = cli.parse_args()
    audit(opt.source, opt.work)
