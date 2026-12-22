"""Price-query matched comparison and exact intersection of independently verified covers."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path

from a19_binary import independent, recount
from a19_repack import ARCHIVES, Proof, check, masks, parse, pin, records, table
from a19_repack_branch import CHILD, ledger
from a20_allpairs import key
from a20_continue import excluded, describe
from a21_inputs import parents
from a22_inputs import predecessor
from a22_outer import selected
from a22_search import ARMS, HALF, BUDGET, FIELDS, WORK, first

RESULT = "arm price_cap roots trials pivots products cells empty max_cells mass"
TRIALS = "box piece path arm price_cap trials pivots products cells max_cells mass"
SIGNED = "792cebf350a28fac475480cfb9a70e2c7898c20d8d03b59bc26039375621e359"


def read(root, previous, arm):
    parts = {}
    charges = {}
    for r in records(root/f"work-{arm}.tsv", WORK.split()):
        k, cap = key(r), int(r["cap"])
        check(k in previous and (k, cap) not in parts and int(r["tests"]) <= cap, "charge address")
        parts[k, cap] = []
        charges[k, cap] = tuple(int(r[q]) for q in ("tests", "pivots", "cells"))
    for r in records(root/f"parts-{arm}.tsv", FIELDS.split()):
        k, cap = key(r), int(r["cap"])
        a, b = parse(r["required"]), parse(r["forbidden"])
        check(previous[k][0] <= a and previous[k][1] <= b and int(r["child"]) == len(parts[k, cap]),
              "missing ancestor sign or portion")
        parts[k, cap].append((a, b))
    check(all(len(parts[x]) == z[2] for x, z in charges.items()), "incomplete partition")
    return parts, charges


def volume(cover):
    return sum(v[2] for v in cover)


def peak(cover):
    return max((v[3] for v in cover), default=0)


class Compare:
    def __init__(self, data, root, previous):
        self.proof = Proof(data)
        self.plans, self.work = {}, {}
        for arm in ARMS:
            self.plans[arm], self.work[arm] = read(root, previous, arm)
        self.tests = []
        self.products = 0

    @lru_cache(maxsize=16384)
    def cell(self, a, b):
        m, c = self.proof.size(a, b)
        check(independent(self.proof.n, a, b) == m, "contested intersection")
        return a, b, m, c

    def refine(self, cover, recipe):
        self.products += len(cover)*len(recipe)
        result = []
        for a, b, m, _ in cover:
            total = 0
            for need, ban in recipe:
                if a & ban or b & need:
                    continue
                cell = self.cell(a | need, b | ban)
                if cell[2]:
                    total += cell[2]
                    result.append(cell)
            check(total <= m, "larger refinement")
        return result

    def price(self, k, cover, names):
        cap = BUDGET//len(names) if names else 0
        start = self.products
        trials = pivots = 0
        for arm in names:
            n, p, _ = self.work[arm][k, cap]
            trials += n
            pivots += p
            cover = self.refine(cover, self.plans[arm][k, cap])
        check(trials <= BUDGET, "over budget")
        label = "+".join(names) or "initial"
        self.tests.append((*k, label, cap, trials, pivots, self.products-start,
                           len(cover), peak(cover), volume(cover)))
        return cover

    def combine(self, k, cover):
        # Each side is a disjoint cover of every score <=628 tree at this root.
        # Avoid an unbounded product. Declining a meet keeps the current bound.
        history = []
        for arm in ARMS:
            offers = self.plans[arm][k, BUDGET]
            if len(cover)*len(offers) > 1024:
                history.append("skip")
                continue
            trial = self.refine(cover, offers)
            if (volume(trial), peak(trial), len(trial)) < (volume(cover), peak(cover), len(cover)):
                cover = trial
                history.append("keep")
            else:
                history.append("equal")
        return cover, history

    def summary(self, root):
        groups = defaultdict(list)
        for t in self.tests:
            groups[t[3]].append(t)
        rows = []
        for label, group in groups.items():
            n = len(group)
            check(n == len(groups["initial"]), "different panel")
            rows.append((label, group[0][4], n, *(sum(t[j] for t in group) for j in (5, 6, 7, 8)),
                         sum(t[10] == 0 for t in group), max(t[9] for t in group), sum(t[10] for t in group)))
        table(root/"d10-orders.tsv", RESULT, rows)
        table(root/"d10-by-root.tsv", TRIALS, self.tests)
        pairwise = []
        for a, b in combinations(groups, 2):
            cmp = Counter()
            for x, y in zip(groups[a], groups[b], strict=True):
                check(x[:3] == y[:3], "changed panel")
                cmp["better" if x[-1] < y[-1] else "worse" if x[-1] > y[-1] else "equal"] += 1
            pairwise.append((a, b, cmp["better"], cmp["equal"], cmp["worse"]))
        table(root/"d10-order-pairs.tsv", "left right left_smaller equal right_smaller", pairwise)


def score_root(contest, k, cover):
    start = len(contest.tests)
    for names in [()] + [(a,) for a in ARMS] + list(combinations(ARMS, 2)):
        contest.price(k, cover, names)
    results = contest.tests[start:]
    del contest.tests[start:]
    return results


def setup_worker(contest):
    global shared
    shared = contest


def worker(args):
    return score_root(shared, *args)


def compare(root, data, workers):
    pin(root/"leaves-12.tsv", SIGNED)
    previous = predecessor(data)
    focus = parents(previous)
    panel = ledger(root, 12)
    base = first(panel, previous)
    contest = Compare(data, root, previous)
    tasks = [(k, list(base[k].values())) for k in focus]
    if workers == 1:
        for i, t in enumerate(tasks, 1):
            contest.tests.extend(score_root(contest, *t))
            if i % 8 == 0:
                print("priced", i, flush=True)
    else:
        from multiprocessing import get_context
        check(1 < workers <= len(focus), "invalid worker count")
        batches = {}
        with get_context("fork").Pool(workers, initializer=setup_worker, initargs=(contest,)) as pool:
            for rows in pool.imap_unordered(worker, tasks):
                batches[rows[0][:3]] = rows
                if len(batches) % 8 == 0:
                    print("priced", len(batches), flush=True)
        for k in focus:
            contest.tests.extend(batches[k])
    contest.summary(root)


def assemble(root, data):
    pin(root/"leaves-12.tsv", SIGNED)
    previous = predecessor(data)
    focus = parents(previous)
    panel = ledger(root, 12)
    base = first(panel, previous)
    seen = {x for p in base.values() for x in p}
    stats = [describe("A21", previous), describe("wave12", panel)]
    folder = root.parent/"forecast"
    drop = set()
    for arm in ("ancestor-excluded", "excluded"):
        keys = excluded(folder/f"{arm}.tsv")
        check(keys <= seen, "foreign child")
        drop |= keys
        stats.append(describe(arm, {k: v for k, v in panel.items() if k not in drop}))
    unvisited = {k: v for k, v in panel.items() if k not in seen}
    final = dict(unvisited)
    contest = Compare(data, root, previous)
    joins = []
    for k in focus:
        before = [v for x, v in base[k].items() if x not in drop]
        cover, history = contest.combine(k, before)
        joins.append((*k, *history, len(before), len(cover), volume(before), volume(cover)))
        for j, v in enumerate(cover):
            child = (*k[:2], f"{k[2]}^{j}")
            check(child not in final, "collision")
            final[child] = v
    stats.append(describe("joint", final))
    outer = selected(previous)
    check(outer.keys() <= unvisited.keys(), "outer overlap")
    for x in outer:
        del final[x]
    replacements = ledger(root, "outer")
    check(not replacements.keys() & final.keys(), "outer collision")
    final.update(replacements)
    stats.append(describe("outer", final))
    check(all(x[-1] >= y[-1] for x, y in zip(stats, stats[1:])), "increasing upper")
    table(root/"d10-frontier.tsv", "stage domains boxes max_cells mass", stats)
    table(root/"d10-assembly.tsv", "box piece path "+" ".join(ARMS)+" initial cells prior mass", joins)
    table(root/"leaves-13.tsv", CHILD, ((*k, m, c, masks(need), masks(ban))
          for k, (need, ban, m, c) in sorted(final.items())))
    check(ledger(root, 13) == final and recount(root/"leaves-13.tsv") == stats[-1][-1], "complete recount")
    print("relative to A21", stats[-1][-1]/stats[0][-1])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--assemble", action="store_true")
    p.add_argument("--workers", type=int, default=1)
    args = p.parse_args()
    if args.assemble:
        assemble(args.work, args.data)
    else:
        compare(args.work, args.data, args.workers)
