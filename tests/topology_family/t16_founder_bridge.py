"""Post-lock intervention on the three archived hard box-22 prefixes.

Give each T16 box-22 start exactly the five-tip clade of the old failures
by moving the missing fifth tip to the existing four-tip branch. Reprice
all orders of the old three named moves on the original and modified tree.
This is a fixed mechanism probe, outside the prospective policy test.
"""

import argparse
from collections import defaultdict
from itertools import permutations
from pathlib import Path

from a15_founder import Experiment, check, named, nodes, parse, proper, table, tags
from a15_founder_native import read
from t16_founder_fit import TRAIN
from t16_founder_predict import check_lock


def audit(source, root, publish):
    check_lock(root)
    e = Experiment(source)
    old = source / TRAIN
    slots = {"34-menu": (4, 10, 3), "48-menu": (12, 11, 5), "52-forced": (0, 14, 15)}
    contacts = {k: [] for k in slots}
    for r in read(old / "actions.tsv"):
        if r["lineage"] in slots and r["start"].endswith("-distant-0-22-6"):
            contacts[r["lineage"]].append(r)
    actions, parents = set(), set()
    for name, ids in slots.items():
        actions.add(tuple((int(contacts[name][i]["cut"], 16), int(contacts[name][i]["graft"], 16))
                          for i in ids))
        parents.add(int(contacts[name][ids[1]]["parent"], 16))
    edits, = actions
    contact, = parents
    u, tip = edits[1]
    four = contact ^ tip
    check(contact.bit_count() == 5 and tip.bit_count() == 1 and four & u == u, "contact mismatch")
    rows, changes, panel = [], [], []
    verify = defaultdict(set)
    for cohort, folder in (("prior", old), ("fresh", root)):
        for r in read(folder / "starts.tsv"):
            if not r["start"].endswith("-distant-0-22-6"):
                continue
            tree = e.read(parse(r["clades"]))
            check(named(tree, four) is not None, "lost four-tip address")
            tests = [("base", tree)]
            if cohort == "fresh":
                check(named(tree, contact) is None, "unnecessary intervention")
                where, = [x for x in nodes(tree) if x.left and tip in (x.left.mask, x.right.mask)]
                other = where.mask ^ tip
                altered = e.move(tree, (tip, four))
                check(altered and named(altered, contact) and e.move(altered, (tip, other)).key == tree.key,
                      "noninvertible context move")
                tests.append(("insert", altered))
                changes.append([r["start"], f"{tip:x}", f"{four:x}", f"{other:x}",
                                len(proper(tree) - proper(altered)), tags(proper(altered))])
            for phase, base in tests:
                prices, states = {"": e.score(base)}, {"": base}
                for width in range(1, 4):
                    for steps in permutations("ABC", width):
                        path = "".join(steps)
                        prefix = path[:-1]
                        if prefix not in states:
                            continue
                        t = e.move(states[prefix], edits["ABC".index(path[-1])])
                        if t is not None:
                            states[path] = t
                            prices[path] = e.score(t)
                for path, t in states.items():
                    verify[prices[path]].add(proper(t))
                    panel.append([r["start"], phase, path or "-", prices[path], t.key.hex()])
                single = [prices[k] for k in "ABC"]
                estimate = prices["AB"] + prices["AC"] + prices["BC"] - sum(single) + prices[""]
                rows.append([cohort, r["start"], phase, int(bool(named(base, contact))), *e.labels(proper(base)),
                             prices[""], *single, prices["AB"], prices["AC"], prices["BC"],
                             estimate, prices["ABC"], prices.get("ACB"),
                             min(v for k, v in prices.items() if len(k) <= 2), min(prices.values())])
    e.verify(verify)
    table(publish / "t16-founders-bridge.tsv",
          "panel start trial contact box eight score A B C AB AC BC estimate ABC ACB best2 best3", rows)
    table(root / "bridge-paths.tsv", "start trial path score key", panel)
    table(root / "bridge-changes.tsv", "start tip target undo displaced clades", changes)
    table(root / "bridge-cost.tsv", "metric count", sorted(e.work.items()))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("publish", type=Path)
    a = p.parse_args()
    audit(a.source, a.out, a.publish)
