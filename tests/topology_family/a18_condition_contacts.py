"""Cross-check all legal rooted SPR prices and construct verified named contacts."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from copy import copy
from ctypes import CDLL, POINTER, c_int, c_uint8, c_uint32, c_uint64
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, nodes, parse, proper, table
from a15_temporal import rows
from a18_condition_seed import address, restrictions


class Scanner:
    def __init__(self, tool, e, *, compact=True):
        self.e = e
        self.n = n = e.n
        # A site with at most one repeated state costs exactly k-1 on
        # every topology with k concrete states, including the reference.
        active = []
        self.constant = 0
        for col in e.columns:
            freq = Counter(col[:n+1])
            check(freq.keys() <= {1, 2, 4, 8}, "ambiguous observation")
            if compact and sum(k > 1 for k in freq.values()) <= 1:
                self.constant += len(freq) - 1
            else:
                active.append(col)
        self.width = w = max(1, (len(active)+15)//16)
        seq = [int("".join(format(col[j], "x") for col in active) or "0", 16)
               for j in [*range(1, n+1), 0]]
        self.seq = (c_uint64 * (w * (n+1))).from_buffer_copy(
            b"".join(v.to_bytes(8*w, "little") for v in seq))
        self.output = (c_uint64 * (4*n*n))()
        self.engine = CDLL(str(tool.resolve())).a18_spr
        self.engine.argtypes = [c_int]*4 + [POINTER(t) for t in (c_uint32, c_uint64, c_uint64,
                                                                   c_uint8, c_uint64, c_uint64)]
        self.engine.restype = c_int

    def scan(self, tree, req, ban, ceiling):
        n = self.n
        inner = sorted((t for t in nodes(tree) if t.left), key=lambda t: t.mask)
        names = [1 << i for i in range(n)] + [t.mask for t in inner]
        check(len(names) == 2*n-1 and req <= set(names) and not ban & set(names), "illegal SPR seed")
        index = {x: j for j, x in enumerate(names)}
        pointers = [index[c.mask] for t in inner for c in (t.left, t.right)]
        child = (c_uint32*len(pointers))(*pointers)
        key = b"".join(m.to_bytes(40, "little") for m in [*names, *sorted(ban)])
        masks = (c_uint64*(len(key)//8)).from_buffer_copy(key)
        needed = (c_uint8*len(names))(*(m in req for m in names))
        stats = (c_uint64*3)()
        score = self.engine(n, self.width, len(ban), ceiling - self.constant, child, self.seq, masks,
                            needed, self.output, stats)
        check(score >= 0 and score + self.constant == self.e.score(tree), "SPR reference mismatch")
        actions = [((r >> 32) + self.constant, names[(r >> 16) & 65535], names[r & 65535]) for r in self.output[:stats[0]]]
        return actions, stats[1], stats[2]


def realize(e, tree, action, req, ban):
    score, a, b = action
    t = e.move(tree, (a, b))
    check(t and e.score(t) == score, "SPR score changed")
    rights = proper(t)
    check(req <= rights and not rights & ban, "SPR violated the target")
    return t


def check_small(tool, e):
    """Literal comparison including every rejected edit on small trees."""
    rng = Random(1801)
    totals = Counter()
    for n in (6, 8, 11):
        model = copy(e)
        model.n, model.full = n, (1 << n)-1
        model.tips = {m: e.tips[m] for m in e.tips if m <= model.full}
        scan = Scanner(tool, model)
        for rep in range(12):
            pool = list(model.tips.values())
            while len(pool) > 1:
                a = pool.pop(rng.randrange(len(pool)))
                b = pool.pop(rng.randrange(len(pool)))
                pool.append(model.join(a, b))
            tree, = pool
            expected = []
            for x in nodes(tree):
                for y in nodes(tree):
                    moved = model.move(tree, (x.mask, y.mask))
                    if moved:
                        expected.append(((model.score(moved), x.mask, y.mask), proper(moved)))
            old = proper(tree)
            alternatives = sorted(set.union(*(set(r-old) for _, r in expected)))
            for depth in (0, 1, 3):
                req = set(rng.sample(sorted(old), depth))
                ban = set(rng.sample(alternatives, min(len(alternatives), depth*3)))
                confirmed = sorted(a for a, clades in expected if req <= clades and not ban & clades)
                actual, count, _ = scan.scan(tree, req, ban, 9999)
                check(sorted(actual) == confirmed and count == len(confirmed), "literal SPR disagreement")
                totals.update(trees=1, considered=len(expected), admitted=count)
    return totals


def read_cases(e, out):
    inputs = defaultdict(list)
    for r in rows(out/"seeds.tsv"):
        t = e.read(parse(r["clades"]))
        check(t.key.hex() == r["key"] and e.score(t) == int(r["score"]), "changed starting tree")
        inputs[int(r["case"])].append(t)
    for row in rows(out/"cases.tsv"):
        i = int(row["case"])
        pool = inputs[i]
        check(len(pool) == int(row["founders"]) and e.score(pool[0]) == int(row["start"]),
              "wrong founder panel")
        yield i, row, *restrictions(row), pool


def run(root, out):
    e = Experiment(root)
    tool = out/"contacts.so"
    print("small", check_small(tool, e), flush=True)
    scanner = Scanner(tool, e)
    raw = Scanner(tool, e, compact=False)
    cases = []
    for i, row, req, ban, pool in read_cases(e, out):
        tree = pool[0]
        score = e.score(tree)
        actions, total, work = scanner.scan(tree, req, ban, score+1)
        if i < 2:
            check((actions, total, work) == raw.scan(tree, req, ban, score+1), "changed compact prices")
        for candidate in sorted(actions)[:5]:
            realize(e, tree, candidate, req, ban)
        prices = Counter(a[0] for a in actions)
        cases.append((i, *address(row), score, total, work, min(prices, default="-"),
                      sum(v for s, v in prices.items() if s < score), prices[score], prices[score+1]))
        print(*cases[-1], flush=True)
    table(out/"contacts.tsv", "case box piece start legal joins best better equal uphill_one", cases)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.source, args.out)
