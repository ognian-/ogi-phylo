"""Audit U30 after freezing every trajectory. No scheduler imports."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
import subprocess

from campaign import table
from optimal import check
from u29_exchange import rows
from u29_oracle import catalogue
from u29_region import encode, leaves, nodes, pair, productions, volume
from u30_account import key
from u30_window import regions


def decode(raw, mask):
    internal = list(map(int, raw.split(",")))
    check(len(internal) == mask.bit_count()-1, "wrong internal count")
    roots = {i: (i,) for i in leaves(mask)}
    for m in sorted(internal):
        kids = [x for x in roots if x & m == x]
        check(len(kids) == 2 and sum(kids) == m, "non-binary tree")
        roots[m] = pair(*(roots.pop(k) for k in kids))
    check(list(roots) == [mask] and encode(roots[mask]) == raw, "noncanonical tree")
    return roots[mask]


def literal(binary, stream):
    result = subprocess.run([binary], input=stream, text=True, capture_output=True, check=True)
    dist = defaultdict(Counter)
    for row in result.stdout.splitlines():
        name, price, count = row.split("\t")
        check(int(price) not in dist[name] and int(count) > 0, "bad multiplicity")
        dist[name][int(price)] = int(count)
    return dist


def controls(binary):
    # A different enumeration via successive insertions above every edge.
    stream = ""
    expected = {}
    for n in range(2, 8):
        cols = [[1 << ((i*i+j*i+j//3) % 4) | (2 if (i+j) % 5 == 0 else 0)
                 for i in range(n+1)] for j in range(67)]
        profiles = ["".join(format(v, "x") for v in m) for m in zip(*cols, strict=True)]
        stream += f"{n} {n} 67 11 "+" ".join(profiles)+"\n"
        from a13_response_junction import Fitch
        from u29_region import combine
        f = Fitch(cols)

        def score(t):
            costs = {i: (p, int(i == 0)*11) for i, p in f.leaves.items()}
            for v in reversed(list(nodes(t))):
                if len(v) == 3:
                    costs[v[0]] = combine(f, costs[v[1][0]], costs[v[2][0]])
            check(decode(encode(t), t[0]) == t, "tree encoding")
            return combine(f, costs[0], costs[t[0]])[1]

        expected[str(n)] = Counter(score(t) for t in catalogue(n))
    check(literal(binary, stream) == expected, "literal control mismatch")


def exhaustive(binary, path):
    inputs = {r["region"]: r for r in rows(path/"inputs.tsv")}
    stream = ""
    for r in rows(path/"messages.tsv"):
        name = r["region"]
        z = inputs[name]
        # Include the leading constant column from mask compression.
        stream += (f"{name} {z['size']} {1+int(z['columns'])} {z['offset']} {r['above']} "+
                   r["tips"].replace(",", " ")+"\n")
    dist = literal(binary, stream)
    check(dist.keys() == inputs.keys(), "missing oracle")
    table(path/"histogram.tsv", "region price count",
          ((name, p, k) for name, d in dist.items() for p, k in sorted(d.items())))
    return dist


def check_menu(r):
    """Second chart, using four bit planes and a fresh root reduction."""
    active = (1 << len(r.columns))-1
    tips = {0 if not i else 1 << (i-1):
            tuple(sum(1 << j for j, c in enumerate(r.columns) if c[i] >> k & 1)
                  for k in range(4)) for i in range(r.size+1)}

    @lru_cache(maxsize=16384)
    def join(x, y):
        both = tuple(a & b for a, b in zip(x, y, strict=True))
        diff = active ^ (both[0] | both[1] | both[2] | both[3])
        return tuple(v | (diff & (x[k] | y[k])) for k, v in enumerate(both)), diff.bit_count()

    def evaluate(menu):
        d = {i: {m: (0, 1)} for i, m in tips.items()}
        for z, a, b in sorted(menu):
            check(0 < a < b and not a & b and z == a+b <= r.all, "bad production")
            target = d.setdefault(z, {})
            for x, (v, n) in d[a].items():
                for y, (w, m) in d[b].items():
                    mask, cost = join(x, y)
                    candidate = v+w+cost
                    if mask not in target or candidate < target[mask][0]:
                        target[mask] = candidate, n*m
                    elif candidate == target[mask][0]:
                        target[mask] = candidate, target[mask][1]+n*m
        scores = Counter()
        for x, (v, n) in d[r.all].items():
            scores[v+r.offset+join(x, tips[0])[1]] += n
        return min(scores), scores[min(scores)]
    return evaluate


def audit(w, data, dist):
    def group(filename):
        groups = defaultdict(list)
        for row in rows(w/filename):
            groups[row["region"]].append(row)
        return groups

    turns, versions = group("turns.tsv"), group("menus.tsv")
    additions = defaultdict(list)
    for d in rows(w/"additions.tsv"):
        additions[d["region"], d["policy"], d["slot"]].append(d["tree"])
    answers = []
    for r in regions(data):
        name = r.name
        d = dist[name]
        check(d.total() == volume((r.all,)), "incomplete enumeration")
        best = min(d)
        price = check_menu(r)
        menus, pricing = {}, {}
        for record in versions[name]:
            address = record["grammar"]
            menu = frozenset((a | b, a, b) for a, b in
                             (map(int, t.split("/")) for t in record["productions"].split(",")))
            check(key(name, sorted(menu)) == address and address not in menus, "misaddressed rules")
            menus[address] = menu
        grafted, observed = {}, {}
        explicit = {}
        for a in turns[name]:
            p, slot, g = a["policy"], a["slot"], a["grammar"]
            s, lo, strict, upper, known = (int(a[k]) for k in "score lower strict upper known".split())
            check(lo <= best <= s and s in d, "score outside certificate")
            cheaper = sum(v for k, v in d.items() if k < s)
            check(cheaper <= strict and cheaper+d[s] <= upper and known <= d[s], "count envelope")
            champion = a["champion"]
            if champion not in grafted:
                grafted[champion] = r.full(decode(champion, r.all))
            check(grafted[champion] == s, "graft price")
            if slot == "1" or s < previous:
                explicit.clear()
            for code in additions.pop((name, p, slot), []):
                if code not in observed:
                    tree = decode(code, r.all)
                    observed[code] = r.price(tree), frozenset(productions(tree))
                v, rules = observed[code]
                check(code not in explicit and v == s, "repeated or mispriced tie")
                explicit[code] = rules
            check(champion in explicit and len(explicit) == int(a["physical_ties"]), "lost witness")
            if g not in pricing:
                pricing[g] = price(menus[g])
            winner, count = pricing[g]
            check((winner, count) == (int(a["chart_score"]), int(a["count"])), "wrong inside total")
            outside = sum(not rule <= menus[g] for rule in explicit.values())
            check(int(a["outside"]) == outside and
                  known == (count+outside if s == winner else len(explicit)), "wrong union")
            previous = s
        answers.append((name, d.total(), best, d[best], len(turns[name]), len(pricing), len(observed), len(grafted)))
        print("verified", *answers[-1], flush=True)
    check(not additions and len(answers) == len(dist) == 24, "missing window")
    table(w/"u30-oracle.tsv", "region resolutions best optima turns menus explicit grafts", answers)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("walk", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("literal", type=Path)
    a = p.parse_args()
    controls(a.literal)
    audit(a.walk, a.data, exhaustive(a.literal, a.walk))
