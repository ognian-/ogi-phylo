"""Anytime, deterministic first-present disjunctions with a common price-query cap."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a19_repack import ARCHIVES, check, count, crosses, masks, pin, records, table
from a19_repack_branch import Queue, ledger
from a19_repack_rows import Bank
from a20_allpairs import key
from a21_inputs import parents
from a22_inputs import predecessor

BUDGET = 24
HALF = BUDGET//2
ARMS = ("follow", "marginal", "direct", "modes", "shuffle")
FIELDS = "box piece path cap child required forbidden"
WORK = "box piece path cap tests strict pivots members priced cells"


def first(panel, previous):
    active = {k: {} for k in parents(previous)}
    untouched = {k: v for k, v in previous.items() if k not in active}
    for x, v in panel.items():
        if x in untouched:
            check(v == untouched.pop(x), "unexpected unvisited change")
            continue
        k = x if x in active else (*x[:2], x[2].rsplit(".", 1)[0])
        check(k in active and previous[k][0] <= v[0] and previous[k][1] <= v[1],
              "unknown parent or missing signs")
        active[k][x] = v
    check(not untouched, "missing carry")
    return active


def orders(root, arm):
    pool = defaultdict(list)
    for r in records(root/"orders.tsv"):
        k = key(r)
        check(len(pool[k]) == int(r["rank"]), "rank gap")
        pool[k].append(int(r[arm], 16))
    for seq in pool.values():
        check(len(seq) == len(set(seq)), "duplicate pivot")
    return pool


class Bounded(Queue):
    def offered(self, source):
        need, ban, mass, _ = source
        choices = []
        for x in self.targets:
            if x in need or x in ban or any(crosses(x, t) for t in need):
                continue
            m = count(self.bank.proof.n, need | {x}, ban)
            if 0 < m < mass:
                choices.append((m, x))
        return [x for _, x in sorted(choices)]

    def search(self, k, source, order):
        need, ban = source[:2]
        check(not set(order) & (need | ban), "fixed pivot")
        # No successful all-absent price yet. On failure retain the whole source.
        active = None
        tested = {}
        charged = 0
        start = self.pivots
        strict = self.calls["strict"]
        saved = {}

        def save(cap):
            saved[cap] = (charged, self.calls["strict"]-strict, self.pivots-start, active, dict(tested))

        def ask(question, yes, no):
            nonlocal charged
            check(charged < BUDGET, "over budget")
            charged += 1
            return self.trial(k, (need, ban), question, yes, no)

        def omit(question, pivots):
            nonlocal active
            closed, _ = ask(question, set(), set(pivots))
            if closed:
                active = tuple(pivots)
            if charged == HALF:
                save(HALF)
            return closed

        def trim(lo, hi):
            if lo >= hi or charged == BUDGET:
                return
            rest = set(active).difference(order[lo:hi])
            if not omit("trim", [x for x in active if x in rest]) and hi-lo > 1:
                mid = (lo+hi)//2
                trim(mid, hi)
                trim(lo, mid)

        if order and omit("full", order):
            lo, hi = 0, len(order)
            while hi-lo > 1 and charged < BUDGET:
                mid = (lo+hi)//2
                if omit("prefix", order[:mid]):
                    hi = mid
                else:
                    lo = mid
            trim(0, hi-1)
            skipped = set()
            for x in active:
                if charged == BUDGET:
                    break
                if not count(self.bank.proof.n, need | {x}, ban | skipped):
                    tested[x] = None
                    skipped.add(x)
                    continue
                closed, updated = ask("first", {x}, skipped)
                tested[x] = None if closed else frozenset(updated)
                skipped.add(x)
                if charged == HALF:
                    save(HALF)
        if HALF not in saved:
            save(HALF)
        save(BUDGET)
        return saved

    def execute(self, previous, first_wave):
        side = self.wave != "follow"
        ranking = orders(self.run, self.wave) if side else {}
        stats, rows = [], []
        for i, k in enumerate(parents(previous), 1):
            part = first_wave[k]
            if not part:
                for cap in (HALF, BUDGET):
                    stats.append((*k, cap, 0, 0, 0, 0, 0, 0))
                continue
            top = min(part, key=lambda x: (-part[x][2], x))
            source = previous[k] if side else part[top]
            order = ranking[k] if side else self.offered(source)
            result = self.search(k, source, order)
            for cap, (trials, strict, pivots, active, tested) in result.items():
                cells = [] if side else [v[:2] for x, v in sorted(part.items()) if x != top]
                cells.extend(partition(source, active, tested))
                stats.append((*k, cap, trials, strict, pivots, len(active or ()), len(tested), len(cells)))
                rows.extend((*k, cap, j, masks(a), masks(b)) for j, (a, b) in enumerate(cells))
            if i % 16 == 0:
                print(self.wave, i, self.pivots, flush=True)
        if self.fit is not None:
            self.out.close()
        else:
            check(next(self.log, None) is None, "foreign test")
            table(self.run/f"parts-{self.wave}.tsv", FIELDS, rows)
            table(self.run/f"work-{self.wave}.tsv", WORK, stats)


def partition(source, active, tested):
    """Unpriced first members survive under their exact signs, including earlier bans."""
    need, ban = source[:2]
    if active is None:
        yield need, ban
        return
    skip = frozenset()
    for x in active:
        here = tested.get(x, need | {x})
        if here is not None:
            check(need | {x} <= here, "missing positive sign")
            yield here, ban | skip
        skip = skip | {x}


def run(root, data, arm, fit):
    previous = predecessor(data)
    pin(root/"leaves-12.tsv", "792cebf350a28fac475480cfb9a70e2c7898c20d8d03b59bc26039375621e359")
    if arm != "follow":
        pin(root/"orders.tsv", "0d26717ee676f955d3e1a90048de364349b0001f2b678e2e85a3c319db27583c")
    common = first(ledger(root, 12), previous)
    bank = Bank(data)
    solver = None
    if fit:
        from a19_repack_fit import Fit
        solver = Fit(bank, "trees")
    Bounded(bank, root, solver, arm).execute(previous, common)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("arm", choices=ARMS)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.arm, args.fit)
