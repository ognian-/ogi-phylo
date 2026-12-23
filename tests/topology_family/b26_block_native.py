"""Private wire format and literal controls for b26_block.cpp."""
from collections import Counter
from itertools import combinations, product
from subprocess import run
from types import SimpleNamespace

from a13_response_junction import Fitch
from a15_founder import check
from b25_packet_native import alignment, sankoff
from b26_block import census
from t18_policy import viable


WORK = "pairs live projections candidates full repair surcharge changes root_scans"


def observations(e):
    # Keep every column including constants in the independent native chart.
    return alignment(SimpleNamespace(columns=e.columns, fitch=Fitch(e.columns), tips=e.tips))


def wire(e, menu, factors, queries, labels=None):
    rules = sorted(viable(e, menu))
    index = {x: j for j, x in enumerate(rules)}
    clades = [*e.tips, *sorted({m for m, _ in rules})]
    ids = {x: j for j, x in enumerate(clades)}
    check(clades[-1] == e.full and all(ids[1 << j] == j for j in range(e.n)), "wrong tip ranks")
    lines = [f"{e.n} {len(e.columns)} {len(ids)} {len(rules)} {len(factors)} {len(queries)}",
             (labels or observations(e)).strip()]
    for m, (a, b) in rules:
        x, y = sorted((ids[a], ids[b]))
        lines.append(f"{ids[m]} {x} {y}")

    def listing(items):
        indexes = sorted(index[x] for x in items)
        return " ".join(map(str, [len(indexes), *indexes]))

    lines.extend(listing(v for c, labels in f.classes.values() for v in labels) for f in factors)
    lines.extend(listing(b) for b in queries)
    return "\n".join(lines)+"\n", rules


def verify(tool, e, menu, summary, queries, labels=None):
    price, count, factors, bans = summary
    text, rules = wire(e, menu, factors, queries, labels)
    result = run([tool], input=text, stdout=-1, text=True, check=True)
    lines = iter(result.stdout.splitlines())
    check(tuple(map(int, next(lines).split())) == (price, count, len(bans)), "native forecast drift")
    for ban in bans:
        k, *ids = map(int, next(lines).split())
        check(k == len(ids) == len(ban) and tuple(rules[i] for i in ids) == ban, "wrong named cover")
    found = {}
    charges = {}
    supports = set(bans)
    for ban in queries:
        gap, n, *tolls = next(lines).split()
        value = "inf" if gap == "inf" else int(gap)
        check((int(n) == 0) == (value == "inf"), "replacement feasibility")
        if ban in supports:
            charges[ban] = tuple(map(int, tolls))
        else:
            check(tolls == ["-"], "unexpected surcharge")
        found[ban] = value, int(n)
    work = dict(zip(WORK.split(), map(int, next(lines).split()), strict=True))
    check(next(lines, None) is None and work["full"] == work["pairs"]*len(queries)
          and work["repair"] <= work["full"], "native accounting")
    check(charges.keys() == supports, "missing joint response")
    for b in bans:
        g, alt = found[b]
        # A private winner survives all the other bans. By minimality
        # there is at least one such winner for every member.
        private = [found[b[:i]+b[i+1:]] for i in range(len(b))]
        check(all(p == 0 and n for p, n in private), "missing private count")
        positive = sum(n for _, n in private)
        check(positive <= count, "overlapping private languages")
        # Uniform two, diagonal boundary, increasing positive tolls
        # (1, 2, ...), and charging only the first member.
        fee = g if alt else 1
        axis = found[b[:1]]
        expected = (min(g, 2) if alt else 2, (alt if alt and g <= 2 else 0) +
                    (positive if not alt or g >= 2 else 0),
                    fee, positive+alt, 1, private[0][1]+(alt if g == 1 else 0), *axis)
        check(charges[b] == expected, "wrong boundary price or named multiplicity")
    return found, work


def cyclic(n, start):
    """Comb with a unique root and no shared internal clades across starts."""
    x = 1 << start
    rules = set()
    for j in range(1, n):
        y = 1 << ((start+j) % n)
        rules.add((x | y, tuple(sorted((x, y)))))
        x |= y
    return frozenset(rules)


def fixture(cols):
    n = len(cols[0])-1
    fitch = Fitch(cols)
    tips = {1 << i: SimpleNamespace(profile=fitch.leaves[1 << i]) for i in range(n)}
    return SimpleNamespace(n=n, full=(1 << n)-1, columns=cols, tips=tips, fitch=fitch)


def overflow_control(tool):
    """Two independent choices on each of 64 triples exceed the native count limit."""
    e = fixture([[1]*193])
    rules = set()

    def split(a, b):
        rules.add((a | b, tuple(sorted((a, b)))))
        return a | b

    whole = 0
    for j in range(64):
        a, b, c = [1 << (3*j+k) for k in range(3)]
        block = split(split(a, b), c)
        split(a, split(b, c))
        whole = split(whole, block) if whole else block
    text, _ = wire(e, rules, [], [])
    result = run([tool], input=text, capture_output=True, text=True)
    check(result.returncode == 1 and "product overflow" in result.stderr, "count wrapped")


def controls(tool):
    overflow_control(tool)
    rows = []
    for n in (3, 4, 5):
        trees = [cyclic(n, i) for i in range(n)]
        menu = frozenset().union(*trees)
        for signals in (0, n-1):
            # One site per desired winner rewards its final tip paired
            # with the reference. The remaining comb is one point dearer.
            cols = [[2 if i in (0, j+1) else 1 for i in range(n+1)]
                    for j in range(signals)] or [[1]*(n+1)]
            e = fixture(cols)
            scores = {t: sankoff(t, cols) for t in trees}
            s = min(scores.values())
            winners = [t for t in trees if scores[t] == s]
            check(len(winners) == (signals or n), "comb score")
            oracle = sorted(tuple(sorted(b)) for b in product(*winners))
            summary = census(e, menu)
            check(summary[3] == oracle, "literal deletion antichain")
            queries = sorted({s for b in oracle for k in range(1,len(b)+1) for s in combinations(b,k)})
            answers, work = verify(tool, e, menu, summary, queries)
            for ban in queries:
                allowed = Counter(v for x, v in scores.items() if not set(ban) & x)
                expected = ((min(allowed)-s, allowed[min(allowed)]) if allowed else ("inf", 0))
                check(answers[ban] == expected, "literal counterfactual failure")
            rows.append([n, signals, len(oracle[0]), len(oracle), len(queries),
                         sum(v > 0 for v, _ in answers.values() if v != "inf"),
                         work["full"], work["repair"]])
            if n == 3 and not signals:
                # Splitting the root choices from their cherries permits
                # three projections on each side, only three actual trees.
                pieces = [SimpleNamespace(classes={1: (1, [r for r in menu if
                                  (r[0] == e.full) == select])}) for select in (True, False)]
                for bad, requests in ((pieces, []), ([], []), (summary[2], [oracle[0]*2])):
                    text, _ = wire(e, menu, bad, requests)
                    failure = run([tool], input=text, text=True, capture_output=True)
                    check(failure.returncode == 1, "malformed certificate accepted")
    check(any(r[2] >= 3 and r[5] for r in rows) and any(r[2] >= 5 for r in rows),
          "need finite and infeasible broad blockers")
    return rows
