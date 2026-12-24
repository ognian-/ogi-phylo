"""Small literal winner languages for incremental blockers and exact quote ties."""
from collections import Counter
from random import Random

from a15_founder import check, table
from b25_packet_native import sankoff
from b26_block_native import cyclic, fixture, verify
from b26_block_run import subsets
from b27_block_delta import Stream
from t18_small import families

CONTROL = ("case step trees winners cuts states max_states grown rebuilt width blockers "
           "queries finite repaired direct")


def literal(winners):
    # Enumerate inclusion-minimal hitting sets directly on named winning
    # trees, branching on the first missed tree, without any Cartesian cuts.
    mandatory = frozenset.intersection(*winners)
    found, seen = set(), set()

    def extend(ban):
        if ban in seen:
            return
        seen.add(ban)
        private = set()
        missing = None
        for t in winners:
            used = t & ban
            if len(used) == 1:
                private.update(used)
            if not used:
                missing = t
        if private != ban:
            return
        if missing is None:
            found.add(tuple(sorted(ban)))
            return
        for r in missing-mandatory:
            extend(ban | {r})

    extend(frozenset())
    return sorted(found)


def examples():
    # Clade 7 is mandatory throughout, but donor 2 destroys independence.
    first = {(31,(15,16)), (7,(3,4)), (15,(7,8)), (3,(1,2))}
    extra = {(7,(2,5)), (31,(7,24)), (5,(1,4)), (24,(8,16))}
    yield "coupled", [[1,1,1,2,2,2]], (first, extra)
    # A finite spare enters before the last optimal comb.
    for n in (4, 5):
        yield "comb"+str(n), [[1]*(n+1)], [cyclic(n, i) for i in range(n)]
        cols = [[2 if i in (0, j+1) else 1 for i in range(n+1)] for j in range(n-1)]
        yield "spare"+str(n), cols, [cyclic(n, i) for i in range(n)]
    rng = Random(270041)
    for j in range(24):
        cols = [[rng.randrange(1, 16) for _ in range(6)] for _ in range(1+j % 4)]
        candidates = rng.sample(families(31), 6)
        rights = sorted(frozenset.union(*candidates[1:])-candidates[0])
        rng.shuffle(rights)
        yield "partial"+str(j), cols, [candidates[0]]+[rights[i::4] for i in range(4)]


def controls(tool, out):
    records = []
    for case, cols, changes in examples():
        e = fixture(cols)
        costs = {t: sankoff(t, cols) for t in families(e.full)}
        menu = set()
        stream = Stream(e)
        previous = set()
        for h, grants in enumerate(changes):
            menu.update(grants)
            scores = {t: v for t, v in costs.items() if t <= menu}
            p = min(scores.values())
            winners = [t for t, v in scores.items() if v == p]
            summary = stream.advance(menu)
            c = stream.stats
            if case == "coupled":
                check((7 in stream.cuts) == (h == 0) and all(7 in dict(t) for t in winners),
                      "missed mandatory dependent cut")
            oracle = literal(winners)
            check(summary[:2] == (p, len(winners)) and oracle == summary[-1],
                  "literal optional-label blockers")
            queries = sorted({s for b in previous.union(oracle) for s in subsets(b)})
            answers, work = verify(tool, e, menu, summary, queries)
            for b in queries:
                allowed = Counter(v for t, v in scores.items() if set(b).isdisjoint(t))
                result = (min(allowed)-p, allowed[min(allowed)]) if allowed else ("inf", 0)
                check(result == answers[b], "literal avoidance")
            records.append([case, h, len(scores), len(winners), len(stream.cuts), c["states"],
                            c["max_states"], c["grown"], c["rebuilt"],
                            max(map(len, oracle), default=0), len(oracle), len(queries),
                            sum(answers[b][0] != "inf" for b in oracle), work["repair"], work["full"]])
            previous = set(oracle)
    check(any(r[6] > 1 for r in records) and any(r[7] for r in records)
          and any(r[9] == 4 and r[12] for r in records)
          and any(r[9] == 5 for r in records), "missing broad control")
    table(out/"controls.tsv", CONTROL, records)


if __name__ == "__main__":
    from argparse import ArgumentParser
    from pathlib import Path
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("tool", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    controls(args.tool, args.out)
