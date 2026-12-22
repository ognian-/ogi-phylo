"""Reprice projected live splits, then repeat frozen exact-response discovery.

python3 -B tests/topology_family/a16_accept_repeat.py RESULTS_ROOT NEW_WORK_DIR
"""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path

from a15_founder import Experiment, check, table
from a15_founder_expand import extract, price, write_check
from a16_accept_grammar import A15, Grammar


def projected(g):
    rules = defaultdict(set)
    for i, children in enumerate(g.rules):
        m = g.rows[i][0]
        for x, y in children:
            rules[m].add((g.rows[x][0], g.rows[y][0]))
    return rules


def nominate(g, rules, stats, cap):
    """Stop when the sorted start-state budget would be exceeded.

    Only previously accepted parent and child pairs are a possible source
    of edits. Tests can be skipped after both new splits are already known.
    """
    @lru_cache(maxsize=131072)
    def pair(a, s):
        return g.join(a, s)

    for i in g.order:
        m, p, c = g.rows[i]
        for l, r in sorted(g.rules[i]):
            for child, sibling in ((l, r), (r, l)):
                h = g.rows[sibling][0]
                for x, y in sorted(g.rules[child]):
                    if stats["oriented"] + 2 > cap:
                        stats["stopped"] = 1
                        stats["inner_joins"] = pair.cache_info().misses
                        return
                    stats["oriented"] += 2
                    for a, b in ((x, y), (y, x)):
                        j = g.rows[a][0]
                        k, q, d = g.rows[b]
                        z = j | h
                        left = (j, h) if j < h else (h, j)
                        right = (k, z) if k < z else (z, k)
                        if left in rules.get(z, ()) and right in rules[m]:
                            continue
                        stats["tested"] += 1
                        t, u = pair(a, sibling)
                        profile, delta = g.e.fitch.join(t, q)
                        if profile == p and u + d + delta == c:
                            stats["admitted"] += 1
                            rules[z].add(left)
                            rules[m].add(right)
    stats["inner_joins"] = pair.cache_info().misses


def main(source, out, rounds, limit, cap):
    out.mkdir()
    e = Experiment(source)
    g = Grammar(e, source / A15 / "founder/expanded/splice.tsv")
    heading = ("step oriented stopped tested inner_joins admitted new_splits splits price_joins peak "
               "best count states rules new_in_witness canonical")
    history = []
    for step in range(rounds + 1):
        rules = projected(g)
        old = sum(map(len, rules.values()))
        stats = Counter()
        if step:
            nominate(g, rules, stats, cap)
        n = sum(map(len, rules.values()))
        print("projected", step, n, stats, flush=True)
        prefix = [step, *(stats[k] for k in heading.split()[1:6]), n - old, n]
        best, roots = price(e, rules, stats, limit)
        prefix += [stats["joins"], stats["peak"]]
        if best is None:
            history.append(prefix + ["-"] * 6)
            table(out / "repeat.tsv", heading, history)
            break
        total = sum(v.count for v in roots)
        live, ids = extract(roots)
        print("solved", step, best, total, len(live), sum(len(x.splits) for x in live), flush=True)
        check(best < g.score or best == g.score and total >= g.total, "lost accepted parses")
        write_check(e, out, f"wave-{step}", live, ids, best, total)
        del live, ids, roots
        h = Grammar(e, out / f"wave-{step}.tsv", best)
        extra = differences(g, h)
        novel = h.materialize(e, out / f"wave-{step}.pb", extra)
        history.append(prefix + [best, total, len(h.rows), sum(map(len, h.rules)), novel, h.canonical()])
        table(out / "repeat.tsv", heading, history)
        g = h
        if best < 629 or step and (n == old or stats["stopped"]):
            break


def differences(g, h):
    # Every old parse persists if the minimum is unchanged. Check every
    # state, named action and its exact response, not just the root total.
    old = [set() for _ in h.rows]
    if h.score == g.score:
        ids = [h.groups[m][p, c] for m, p, c in g.rows]
        for i, children in enumerate(g.rules):
            for a, b in children:
                old[ids[i]].add((ids[a], ids[b]))
            check(old[ids[i]] <= h.rules[ids[i]], "old rule missing")
    return [edges - seen for edges, seen in zip(h.rules, old, strict=True)]


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--rounds", default=1, type=int)
    p.add_argument("--limit", default=12000000, type=int)
    p.add_argument("--contacts", default=40000000, type=int)
    a = p.parse_args()
    main(a.source, a.out, a.rounds, a.limit, a.contacts)
