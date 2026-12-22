"""Price independent proof prefixes by exact telescoping on the first surviving set."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path
from a23_bans import both
from a19_repack import ARCHIVES, check, parse, records, table
from a19_repack_branch import TRIAL, ledger
from a20_allpairs import key
from a21_inputs import parents
from a22_search import BUDGET, first, orders, partition
from a22_signed import pack, product
from a23_inputs import predecessor
from a23_rank import ARMS

TRACES = "box piece path split policy tests pivots left right products terms mass"
TOTALS = "split policy tests pivots products terms empty wins ties losses mass"
POLICIES = [(arm,) for arm in ARMS] + list(combinations(ARMS, 2))


@lru_cache(maxsize=16384)
def audit(a, b):
    return both(297,a,b)


def volume(terms):
    total = sum(v*audit(a, b) for (a, b), v in terms.items())
    check(total >= 0, "negative indicator sum")
    return total


def combine(left, right):
    return product(left, right), len(left)*len(right)


def prefix(source, order, log):
    """Last licensed disjunction, plus conclusions reached in the prefix.

    Untested and structurally empty members can both be retained. No empty
    member acquires any mass, regardless of which counter is used.
    """
    active, tested = None, {}
    for trial in log:
        yes, no = parse(trial["present"]), parse(trial["absent"])
        closed = int(trial["strict"])
        if trial["question"] != "first":
            check(not tested and not yes and no <= set(order), "unexpected pivot group")
            if closed:
                active = [x for x in order if x in no]
        else:
            check(active is not None and len(yes) == 1, "unlicensed member")
            x, = yes
            check(x in active and x not in tested and no == set(active[:active.index(x)]), "bad prefix")
            tested[x] = None if closed else source[0] | yes | parse(trial["additions"])
    return list(partition(source, active, tested))


class Panel:
    def __init__(self, root, data):
        self.prev = predecessor(data)
        self.common = first(ledger(root, 14), self.prev)
        self.orders, self.logs = {}, {}
        for arm in ARMS:
            self.orders[arm] = orders(root, arm)
            log = defaultdict(list)
            for x in records(root/f"trials-{arm}.tsv", TRIAL.split()):
                log[key(x)].append(x)
            used = {key(r): (int(r["tests"]), int(r["pivots"])) for r in records(root/f"work-{arm}.tsv")}
            check(log.keys() <= self.common.keys() == used.keys(), "order coverage")
            for k, (calls, pivots) in used.items():
                check(calls == len(log[k]) <= BUDGET and sum(int(x["pivots"]) for x in log[k]) == pivots,
                      "work mismatch")
            self.logs[arm] = log

    def trials(self, k, arm):
        return len(self.logs[arm][k])

    def pieces(self, k, arm, n):
        if not self.common[k]:
            return []
        return prefix(self.prev[k], self.orders[arm][k], self.logs[arm][k][:n])

    def plan(self, k, policy, budget):
        return [(arm, min(self.trials(k, arm), (budget+len(policy)-1-i)//len(policy)))
                for i, arm in enumerate(policy)]

    def score(self, k):
        group = self.common[k]
        source = pack([v[:2] for v in group.values()])
        before = sum(v[2] for v in group.values())
        check(volume(source) == before, "first partition")
        results = []
        cache = {}
        matched = min(self.trials(k, a) for a in ARMS)
        for tag, cap in [("matched", matched), ("cap24", BUDGET)]:
            for policy in POLICIES:
                plan = self.plan(k, policy, cap)
                visits = tests = pivots = 0
                state = source
                for arm, n in plan:
                    if (arm, n) not in cache:
                        cache[arm,n] = pack(self.pieces(k, arm, n))
                    tests += n
                    pivots += sum(int(x["pivots"]) for x in self.logs[arm][k][:n])
                    state, work = combine(state, cache[arm,n])
                    visits += work
                m = volume(state)
                check(0 <= m <= before and tests <= cap and (tag != "matched" or tests == matched),
                      "unmatched work or larger set")
                results.append((*k, tag, "+".join(policy), tests, pivots, plan[0][1], tests-plan[0][1],
                                visits, len(state), m))
        return results


def compare(root, data):
    panel = Panel(root, data)
    byarm = defaultdict(list)
    rows = []
    for i, k in enumerate(parents(panel.prev), 1):
        for row in panel.score(k):
            byarm[row[3:5]].append(row)
            rows.append(row)
        if i%16 == 0:
            print("priced", i, audit.cache_info(), flush=True)
    table(root/"residual.tsv", TRACES, rows)
    totals = []
    for (tag, arm), group in byarm.items():
        cmp = Counter()
        for x, y in zip(group, byarm[tag,"marginal"], strict=True):
            check(x[:3] == y[:3], "changed roots")
            cmp["win" if x[-1] < y[-1] else "loss" if x[-1] > y[-1] else "tie"] += 1
        totals.append((tag, arm, *(sum(x[i] for x in group) for i in (5, 6, 9, 10)),
                       sum(x[-1] == 0 for x in group), cmp["win"], cmp["tie"], cmp["loss"],
                       sum(x[-1] for x in group)))
    table(root/"d10-orders.tsv", TOTALS, totals)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    args = p.parse_args()
    compare(args.work, args.data)
