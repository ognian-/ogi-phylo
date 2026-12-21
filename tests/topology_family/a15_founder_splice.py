"""One exact-response preserving NNI pass over accepted productions.

The raw wave-2 grammar is large. This separate arm promises a constructive
subset of its 629 trees and counts that sublanguage exactly. No inference
about the score minimum on wave 2 or the unrestricted problem follows.
"""

from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a15_founder import Experiment, check, table, tags
from a15_founder_expand import State, extract, write_check
from a15_founder_native import read


def splice(e, out):
    counts = Counter()

    def join(x, y):
        p, cost = e.fitch.join(x.profile, y.profile)
        counts["joins"] += 1
        return x.mask | y.mask, p, x.cost + y.cost + cost

    def key(r):
        return r.mask, r.profile, r.cost

    def order(a, b):
        return (a, b) if a.mask < b.mask else (b, a)

    live = []
    folder = out / "expanded"
    for i, row in enumerate(read(folder / "wave-1.tsv")):
        m = int(row["mask"], 16)
        check(i == int(row["state"]), "unindexed live row")
        if row["children"] == "-":
            r = State(m, e.tips[m].profile, 0, 1)
        else:
            links = []
            for token in row["children"].split(","):
                x, y = map(int, token.split("/"))
                check(0 <= x < i and 0 <= y < i, "cycle")
                links.append((live[x], live[y]))
            r = State(*join(*links[0]), 0, links)
            check(m == r.mask and all(join(*ab) == key(r) for ab in links), "response changed")
            r.count = sum(a.count * b.count for a, b in links)
        check(int(row["named_count"]) == r.count, "missing named parses")
        live.append(r)

    index = {key(r): r for r in live}
    check(len(index) == len(live), "duplicate state")
    roots = [r for r in live if r.mask == e.full]
    before = sum(r.count for r in roots)
    pool = {r: set(r.splits) for r in live}
    # Freeze all nominees before adding any. Exact equality of the
    # reconstructed parent response is sufficient in *every* exterior.
    for r in live:
        for a, b in r.splits:
            for c, s in ((a, b), (b, a)):
                for x, y in c.splits:
                    for side, rest in ((x, y), (y, x)):
                        counts["tested"] += 1
                        z = join(side, s)
                        child = index.get(z) or State(*z, 0)
                        if join(child, rest) != key(r):
                            continue
                        counts["accepted"] += 1
                        if z not in index:
                            index[z] = child
                            pool[child] = set()
                        pool[child].add(order(side, s))
                        pool[r].add(order(child, rest))

    examples = {}
    for r in sorted(index.values(), key=key):
        if not pool[r]:
            examples[r] = (0, ())
            continue
        old = set(r.splits)
        r.splits = sorted(pool[r], key=lambda ab: (key(ab[0]), key(ab[1])))
        r.count = sum(x.count * y.count for x, y in r.splits)
        examples[r] = max((examples[x][0] + examples[y][0] + int((x, y) not in old),
                           examples[x][1] + examples[y][1] + (r.mask,)) for x, y in r.splits)
    after = sum(r.count for r in roots)
    check(after >= before, "lost accepted parses")
    states, ids = extract(roots)
    check(len(states) == len(index), "unreachable states")
    write_check(e, folder, "splice", states, ids, 629, after)
    novel, tree = max(examples[r] for r in roots)
    e.verify({629: [tree[:-1]]})
    table(out / "splice.tsv", "before tested accepted joins live_states live_rules after novel",
          [[before, counts["tested"], counts["accepted"], counts["joins"], len(states),
            sum(len(r.splits) for r in states), after, novel]])
    table(out / "splice-witness.tsv", "score novel clades", [[629, novel, tags(tree[:-1])]])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    args = p.parse_args()
    splice(Experiment(args.source), args.out)
