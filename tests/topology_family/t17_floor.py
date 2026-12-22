"""Post-lock oracle. Which past rights are necessary for the best enlarged family?"""

from argparse import ArgumentParser
from pathlib import Path
from statistics import median

import t17_retention as model
from a15_founder import Experiment, check, table
from a15_temporal import rows
from t17_memory import ACTIONS, MEMORY, decode


def audit(e, work):
    def index(path):
        return {(int(r["group"]), int(r["step"]), r["selection"], r["arm"]): r
                for r in rows(work/path)}
    choices, labels = index("archives.tsv"), index("graded.tsv")
    records, summary = [], []
    for g, group in enumerate(model.panels(work/"parent-history.tsv", 33201, 3)):
        for t in model.TIMES:
            target = min(t+12, max(map(len, group))-1)
            future, _ = model.frame(e, group, target)
            current, _ = model.frame(e, group, t)
            for policy in ACTIONS:
                def rights(arm):
                    return decode(choices[g, t, policy, arm]["rights"])
                held = model.members(int(choices[g, t, policy, "none"]["keep"]))
                advancing = model.union(future, held)
                full = model.solve(e, advancing | rights("all"))
                # Every live split is used by some named optimum. Losing one
                # removes its tree, even if an equal-price witness remains.
                need = full.splits - advancing
                restricted = model.solve(e, advancing | need)
                check((restricted.count, restricted.price) == (full.count, full.price), "insufficient support")
                for arm in MEMORY:
                    available = rights(arm)-advancing
                    r = labels[g, t, policy, arm]
                    same = int(r["score"]) == full.price and int(r["count"]) == full.count
                    check(same == (need <= available), "wrong remedy")
                    lost = need & model.union(current, held)
                    records.append([g, t, policy, arm, len(available), len(need), len(need & available),
                                    len(lost), int(same), full.joins, restricted.joins])
    for policy in ACTIONS:
        for arm in MEMORY:
            panel = [r for r in records if r[2:4] == [policy, arm]]
            trials = [r for k, r in labels.items() if k[2:] == (policy, arm)]
            factor = [int(r["count"])/int(r["direct_count"]) for r in trials if r["direct_price"] == r["score"]]
            summary.append([policy, arm, *(sum(r[i] for r in panel) for i in range(4, 11)),
                            len(factor), format(median(factor), ".12g") if factor else "-"])
    keys = "selection arm available required covered expired_active complete full_joins oracle_joins"
    table(work/"floor.tsv", "group step "+keys, records)
    table(work/"archive-cover.tsv", keys+" tied median_fold", summary)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("work", type=Path)
    args = cli.parse_args()
    audit(Experiment(args.source), args.work)
