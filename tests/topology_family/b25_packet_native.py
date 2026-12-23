"""Named deterministic grammar exchange and exhaustive B25 controls."""
from collections import Counter
from dataclasses import dataclass
from random import Random
from subprocess import run
from types import SimpleNamespace

from a13_response_junction import Fitch
from a15_founder import check
from t18_small import families

EMPTY = frozenset()
WORD = (1 << 64)-1


def bits(keys, allowed):
    return sum(1 << i for i, v in enumerate(keys) if v in allowed)


def words(mask, width):
    return " ".join(str((mask >> (64*i)) & WORD) for i in range(width))


def alignment(e):
    width = (len(e.columns)+15)//16
    ones = ((1 << (64*width))-1)//15
    pad = ones & -(1 << (4*len(e.columns)))
    return "".join(words(e.fitch.leaves[m] | pad, width)+"\n" for m in (0, *e.tips))


def wire(e, active, offer=EMPTY, queries=0, projections=()):
    # Bits describe the original list, including any subsequently free
    # rights. A split in active now has tag zero, regardless of provenance.
    check(len(offer) <= 64, "partition this experiment into smaller offers")
    tags = {r: 1 << j for j, r in enumerate(sorted(offer)) if r not in active}
    rules = active | offer
    spans = sorted({m for m, _ in rules} | {v for _, ab in rules for v in ab if v not in e.tips} |
                   {e.full})
    index = {x: j for j, x in enumerate([*e.tips, *spans])}
    width = (e.n+63)//64
    check(0 <= queries <= 16 and len(projections) <= 64 and not (queries and projections),
          "invalid projection request")
    request = 16+len(projections) if projections else queries
    lines = [f"{len(index)} {len(rules)} {request}"]
    lines.extend(words(m, width) for m in spans)
    records = []
    for r in rules:
        m, (x, y) = r
        a, b = index[x], index[y]
        records.append((index[m], a, b, tags.get(r, 0)) if a < b else
                       (index[m], b, a, tags.get(r, 0)))
    lines.extend(f"{p} {a} {b} {c}" for p, a, b, c in sorted(records))
    for sub in projections:
        check(sub <= offer, "foreign permission")
        lines.append(str(bits(sorted(offer), sub)))
    return "\n".join(lines)+"\n"


@dataclass
class Result:
    price: int
    pairs: int
    live: int
    arcs: int
    products: int
    terms: int
    build: int
    sparse: int
    queries: int
    peak: int
    elapsed: int
    bins: dict
    answers: tuple
    projections: list

    @property
    def count(self):
        return sum(self.bins.values())

    @property
    def work(self):
        return self.build + self.sparse + self.queries

    @property
    def coefficients(self):
        return ",".join(f"{k}={v}" for k, v in sorted(self.bins.items()))

    def project(self, all_keys, part):
        """Restrict to a subset of permissions and remap them to local ranks."""
        order = sorted(all_keys)
        allowed = bits(order, part)
        result = {bits(sorted(part), {v for j, v in enumerate(order) if m >> j & 1}): n
                  for m, n in self.bins.items() if not m & ~allowed}
        check(len(result) == sum(not m & ~allowed for m in self.bins), "projection collision")
        return result


class Native:
    def __init__(self, tool, e):
        self.tool = tool
        self.e = e
        self.labels = alignment(e)

    def batch(self, tasks):
        if not tasks:
            return {}
        e = self.e
        header = f"{e.n} {len(e.columns)} {len(tasks)}\n"
        source = header + self.labels + "".join(wire(e, *t) for t in tasks.values())
        data = run([self.tool, "--batch"], input=source, text=True, stdout=-1, check=True)
        results = {}
        for key, line in zip(tasks, data.stdout.splitlines(), strict=True):
            fields = line.split()
            bins, answers = {}, []
            task = tasks[key]
            projections = [{} for _ in task[3]] if len(task) > 3 else []
            for token in fields[11:]:
                if "=" in token:
                    dst = bins
                    if ":" in token:
                        i, token = token.split(":")
                        dst = projections[int(i)]
                    j, n = map(int, token.split("="))
                    check(j not in dst and n > 0, "invalid sparse term")
                    dst[j] = n
                else:
                    answers.append(int(token))
            allowed = bits(sorted(task[1]), task[1]-task[0]) if len(task) > 1 else 0
            check(bins and all(not j & ~allowed for j in bins) and
                  len(answers) == (task[2] if len(task) > 2 else 0), "invalid histogram support")
            results[key] = Result(*map(int, fields[:11]), bins, tuple(answers), projections)
        return results


def sankoff(tree, columns):
    """Literal topology DP for ambiguous observations, including the reference."""
    cost = 0
    for col in columns:
        dp = {1 << i: [int(not (mask >> j & 1)) for j in range(4)]
              for i, mask in enumerate(col[1:])}
        for m, (a, b) in sorted(tree):
            values = [x+y for x, y in zip(dp[a], dp[b], strict=True)]
            dp[m] = [min(v, min(values)+1) for v in values]
        root = (1 << (len(col)-1))-1
        cost += min(v for j, v in enumerate(dp[root]) if col[0] >> j & 1)
    return cost


def exhaustive(tool):
    rng = Random(251025)
    reports = []
    for n in (5, 6):
        tips = {1 << i: None for i in range(n)}
        full = (1 << n)-1
        trees = families(full)
        rules = frozenset().union(*trees)
        for sites in (1, 3, 17):
            cols = [[1 if sites == 1 else rng.randrange(1, 16) for _ in range(n+1)]
                    for _ in range(sites)]
            e = SimpleNamespace(columns=cols, tips=tips, n=n, full=full, fitch=Fitch(cols))
            values = {t: sankoff(t, cols) for t in trees}
            jobs = {}
            for j in range(8):
                # Full grammar and disconnected menus containing dead rules.
                menu = (rng.choice(trees) | frozenset(rng.sample(sorted(rules), len(rules)//3))
                        if j & 1 else rules)
                k = min(len(menu), [0, 4, 8, 24, 64, 64, 16, 5][j])
                offer = frozenset(rng.sample(sorted(menu), k))
                jobs[j] = menu-offer, offer
            for j, result in Native(tool, e).batch(jobs).items():
                base, offer = jobs[j]
                costs = {t: p for t, p in values.items() if t <= base | offer}
                best = min(costs.values())
                bins = Counter(bits(sorted(offer), t) for t, p in costs.items() if p == best)
                check((best, bins) == (result.price, result.bins), "literal winner mismatch")
                reports.append([n, sites, j, len(offer), len(costs), best,
                                result.count, len(bins), result.work])
    return reports
