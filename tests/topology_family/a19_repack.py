#!/usr/bin/env python3
"""Independent d10 pressure screen and exact disjoint ledger. See A19-repacking.md."""
import argparse
from collections import Counter, defaultdict
from functools import lru_cache
from hashlib import sha256
from itertools import combinations
from math import comb
from pathlib import Path
import sys

sys.dont_write_bytecode = True

from boxes import constraints
from campaign import table
from grammar import PUBLICATION
from optimal import check
from pairs import crosses
from pair_residual import count
from projections import Panel, records
from residuals import reprice, dataset, replay

ARCHIVES = PUBLICATION.parent.parent / "ogi-phylo-results"
ARMS = ("bridge", "once42", "fixed42", "once47", "fixed47")
HEADER = "box piece rounds outcome mass max_cells additions left"


def pin(file, required):
    check(sha256(file.read_bytes()).hexdigest() == required, f"foreign input {file}")


def tags(items):
    return ",".join(str(i) for i in sorted(items)) or "-"


def masks(items):
    return ",".join(format(i, "x") for i in sorted(items)) or "-"


def parse(s):
    return frozenset() if s == "-" else frozenset(int(m, 16) for m in s.split(","))


def tree_count(n, edges):
    """Integer Laplacian cofactor. Every leading minor is positive on our connected graphs."""
    q = [[0] * n for _ in range(n)]
    for u, v in edges:
        q[u][u] += 1
        q[v][v] += 1
        q[u][v] -= 1
        q[v][u] -= 1
    prev = 1
    for k in range(n-2):
        check(q[k][k] > 0, "disconnected Laplacian")
        for i in range(k+1, n-1):
            for j in range(k+1, n-1):
                q[i][j], rem = divmod(q[k][k]*q[i][j]-q[i][k]*q[k][j], prev)
                check(rem == 0, "inexact cofactor division")
        prev = q[k][k]
    return q[n-2][n-2]


def forests(n, edges):
    """Enumerate without replacement by adding only edges between components."""
    def take(members, first, chosen):
        if len(chosen) == n-1:
            yield chosen
            return
        for p in range(first, len(edges)-(n-1-len(chosen))+1):
            a, b = edges[p]
            i, j = members[a], members[b]
            if i != j:
                merged = [i if x == j else x for x in members]
                yield from take(merged, p+1, chosen + [edges[p]])
    yield from take(list(range(n)), 0, [])


def projection(values, named, bound=5000, *, allow_disconnected=False):
    """Compute each cut by deleting an edge, with the reference on the retained side."""
    vertices = sorted(set(values))
    v = len(vertices)
    index = {x: j for j, x in enumerate(vertices)}
    root = index[values[0]]
    leaves = [0] * v
    for t, x in enumerate(values[1:]):
        leaves[index[x]] |= 1 << t
    edges = [(i, j) for i, j in combinations(range(v), 2)
             if sum(a != b for a, b in zip(vertices[i], vertices[j])) == 1]

    def cuts(tree):
        graph = [[] for _ in vertices]
        for x, y in tree:
            graph[x].append(y)
            graph[y].append(x)
        result = set()
        for u, w in tree:
            seen = {root}
            todo = [root]
            for x in todo:
                for y in graph[x]:
                    if y not in seen and (x, y) != (u, w) and (y, x) != (u, w):
                        todo.append(y)
                        seen.add(y)
            if len(seen) != v:
                m = sum(value for i, value in enumerate(leaves) if i not in seen)
                if 1 < m.bit_count() < named:
                    result.add(m)
        return frozenset(result)

    if allow_disconnected:
        seen = {root}
        while True:
            new = seen | {z for x, y in edges if x in seen or y in seen for z in (x, y)}
            if seen == new:
                break
            seen = new
        if len(seen) != v:
            return v, len(edges), comb(len(edges), v-1), 0, frozenset(), []
    trials, exact = comb(len(edges), v-1), tree_count(v, edges)
    check(exact > 0, "disconnected observed graph in pinned panel")
    bridges = cuts(edges)
    if exact > bound:
        return v, len(edges), trials, exact, bridges, [bridges]
    options = [cuts(es) for es in forests(v, edges)]
    check(len(options) == exact and all(bridges <= o for o in options), "incomplete spanning list")
    return v, len(edges), trials, exact, bridges, sorted(set(options), key=lambda o: tuple(sorted(o)))


class Proof:
    def __init__(self, base):
        self.base = base
        self.solution = base / "larch3-r21.e5SIe8JE/candidate/panels/public/cold/d10/solution"
        self.prior = base / "larch3-A7-B7.0SleUZVm/run/target-d10"
        file = base / "larch3-A18-B18.gDtsiCTc/transfer/survivors.tsv"
        proof = self.solution / "certificate/proof.txt"
        pin(proof, "8cce474cc60fa7843e29b7beed2c2860f83f68b78533bbd2985563bc33870f1e")
        pin(file, "1c01aeb3d0fbf77601b00be729e1c88e59f8dbddde365bef195b18978a8f38c8")
        pin(self.prior / "RESULT.json", "157055d66405450527579f521a8825cf0dd62aaaeedce852bbea23ae2c2d5f5e")
        names, cols, _, _, identity = dataset(self.solution / "witness.pb", self.prior)
        header, raw = replay.receipt(proof.read_text())
        check((header["reference_sha256"], header["observations_sha256"]) == identity, "wrong d10")
        self.n, self.cols = len(names), cols
        self.panel = Panel(cols)
        check((self.n, len(cols), header["lower_bound"]) == (297, 667, 628), "wrong panel")
        self.rows = {k.removeprefix("topology_certify_"): v for k, v in raw.items()}
        N, D, residue, paid = reprice(self.rows, cols, header)
        sources = [r for r in self.rows["hybrid"] if r["n"] > 0]
        check(all(r["n"] >= 0 for r in self.rows["hybrid"]), "negative row")
        check((N, D, len(paid), len(sources)) == (62700003362, 100000000, 151, 151), "unrounded premise")
        self.floor = {i: len(set(c))-1 for i, c in enumerate(cols, 1)}
        check(N == sum(self.floor.values()) * D + sum(w*b for a, b, w in paid), "objective")
        self.residue, self.gap = residue, 628*D - N
        usage, self.weights = Counter(), Counter()
        self.blocks, self.paid = {}, []
        for source, (a, b, w) in zip(sources, paid, strict=True):
            check(min(a) > 0 and min(a.values()) > 0 and w > 0, "signed source")
            usage.update({s: c*w for s, c in a.items()})
            block = None
            if len(a) > 1 and max(a.values()) == 1 and sum(self.floor[s] for s in a) + b == len(set(self.values(a)))-1:
                sites = tuple(sorted(a))
                block = self.blocks.setdefault(sites, len(self.blocks))
                self.weights[block] += w
            self.paid.append((source["ordinal"], a, b, w, block))
        check(all(D == usage[i] + residue[i] and residue[i] >= 0 for i in self.floor), "unbalanced site")
        check(len(self.blocks) == 57, "changed block bank")
        self.single = {i: projection(self.values([i]), self.n)[-1] for i, f in self.floor.items() if f}
        self.block = {k: projection(self.values(B), self.n) for B, k in self.blocks.items()}
        self.domains = {}
        for r in records(file):
            key = int(r["box"]), int(r["piece"])
            need, ban = constraints(r, self.n)
            check(key not in self.domains, "duplicate address")
            self.domains[key] = (frozenset(need), frozenset(ban), int(r["mass"]), int(r["max_cells"]))
        frontier = file.parent / "tables/d10-transfer-frontier.tsv"
        pin(frontier, "8fda4590e46a8f2fa070760f3752404f70466e5674d05b4d250ecf82ca4f7487")
        self.boxes = list(records(frontier))
        check(len(self.domains) == 2231 and len(self.boxes) == 134, "lost parent rows")
        for r in self.boxes:
            subset = [v for (i, _), v in self.domains.items() if i == int(r["box"])]
            check((len(subset), sum(v[2] for v in subset), max((v[3] for v in subset), default=0)) ==
                  tuple(int(r[q]) for q in ("pieces", "mass", "max_cells")), "A18 integer ledger")

    def values(self, block):
        return list(zip(*(self.cols[i-1] for i in block)))

    @lru_cache(maxsize=16384)
    def size(self, need, ban):
        mass = count(self.n, need, ban)
        return mass, self.panel.profile(need, ban).max_cells if mass else 0

    def families(self):
        for sites, k in self.blocks.items():
            n, m, raw, exact, bridge, opts = self.block[k]
            yield (k, tags(sites), self.weights[k], n, m, raw, exact, masks(bridge), len(opts),
                   tags(j for j, _, _, _, q in self.paid if q == k))


class Screen:
    """One bit per surviving projected tree. A literal can reject many options."""
    def __init__(self, proof, limit):
        self.proof = proof
        self.options, self.index = [], defaultdict(int)

        def insert(opts):
            start = len(self.options)
            for o in opts:
                slot = 1 << len(self.options)
                for x in o:
                    self.index[x] |= slot
                self.options.append(o)
            return (1 << len(self.options)) - (1 << start)

        self.sites = {i: insert(v) for i, v in proof.single.items()}
        self.blocks = {}
        full = 0
        for k, (_, _, raw, exact, bridge, opts) in proof.block.items():
            allowed = (limit == 47 and exact <= 5000) or (limit == 42 and raw <= 5000)
            full += allowed
            self.blocks[k] = insert(opts if allowed else [bridge])
        check(full == limit, "changed family threshold")
        self.rule = lru_cache(maxsize=8192)(self._rule)
        self.assess = lru_cache(maxsize=8192)(self._assess)

    def _rule(self, mask):
        drop = 0
        for x, v in self.index.items():
            if crosses(mask, x):
                drop |= v
        return drop

    def drop(self, need, ban):
        d = 0
        for y in need:
            d |= self.rule(y)
        for y in ban:
            d |= self.index.get(y, 0)
        return d

    def _assess(self, d):
        extra = {s for s, m in self.sites.items() if not (m & ~d)}
        invalid = {k for k, m in self.blocks.items() if not (m & ~d)}
        base = sum(self.proof.residue[s] for s in extra)
        more = 0
        charged, prices, increment = set(), [], []
        for ordinal, a, b, w, k in self.proof.paid:
            slack = max(0, sum(c for s, c in a.items() if s in extra) - b)
            base += w*slack
            if slack:
                prices.append(f"{ordinal}={slack}")
                if k is not None:
                    charged.add(k)
            if not slack and k in invalid:
                increment.append(ordinal)
                more += w
        left = self.proof.gap - base - more
        forced = {k for k, w in self.proof.weights.items()
                  if k not in charged | invalid and w > left >= 0}
        required = set()
        for k in forced:
            live = self.blocks[k] & ~d
            add = None
            while live:
                v = live & -live
                group = self.options[v.bit_length()-1]
                add = group if add is None else add & group
                if not add:
                    break
                live ^= v
            required.update(add)
        return extra, invalid, tags(prices), tags(increment), base, more, left, forced, frozenset(required)

    def close(self, need, ban, iterate, trace=None):
        here = need
        d = self.drop(need, ban)
        rounds = 0
        while True:
            rounds += 1
            extra, invalid, paid, added, p, g, left, fixed, req = self.assess(d)
            fresh = req - here
            cross = next(((x, y) for x, y in combinations(sorted(fresh), 2) if crosses(x, y)), None)
            if trace is not None:
                trace.append((rounds, tags(extra), tags(invalid), paid, added, p, g, left,
                              tags(fixed), masks(fresh), masks(cross or ())))
            if left < 0:
                return rounds, "debit", here, left
            if cross:
                return rounds, "cross", here, left
            if not fresh:
                return rounds, "same" if here == need else "narrow", here, left
            here = here | fresh
            if not iterate:
                return rounds, "narrow", here, left
            d |= self.drop(fresh, ())


def baseline(proof, root):
    table(root / "blocks.tsv", "block sites weight vertices edges subsets trees bridges options hybrid_ordinals",
          proof.families())
    pilot = {r["reason"]: (int(r["pieces"]), int(r["before"]), int(r["after"]))
             for r in records(PUBLICATION / "A19-plan/d10-screen.tsv")}
    before = sum(r[2] for r in proof.domains.values())
    stats = []
    for limit in (0, 42, 47):
        screen = Screen(proof, limit)
        for arm in (["bridge"] if not limit else (f"once{limit}", f"fixed{limit}")):
            outcomes, steps, strict = [], [], []
            mass = Counter()
            old = Counter()
            tally = Counter()
            for key, (need, ban, initial, cells) in proof.domains.items():
                if not limit:
                    check(proof.size(need, ban) == (initial, cells), "earlier count or profile")
                trace = []
                n, reason, result, left = screen.close(need, ban, arm.startswith("fixed"), trace)
                if reason in ("cross", "debit"):
                    total, peak = 0, 0
                    if reason == "debit":
                        strict.append((left, key))
                else:
                    total, peak = proof.size(result, ban)
                    check(total <= initial, "larger piece")
                for t in (reason, "all"):
                    old[t] += initial
                    mass[t] += total
                    tally[t] += 1
                outcomes.append((*key, n, reason, total, peak, masks(result-need), left))
                steps.extend((*key, *row) for row in trace)
            if arm == "once42":
                check({t: (tally[t], old[t], mass[t]) for t in tally} == pilot, "pilot mismatch")
                check(max(strict) == (-716419, (96, 52)), "closest 42-block debit")
            stats.append((arm, tally["same"], tally["debit"], tally["cross"], tally["narrow"],
                          len(steps), max(o[2] for o in outcomes), f"{mass['all']/before:.12g}",
                          max(o[5] for o in outcomes), mass["all"]))
            print(*stats[-1][:-1], flush=True)
            table(root / f"{arm}.tsv", HEADER, outcomes)
            table(root / f"trace-{arm}.tsv", "box piece round extra_sites invalid_blocks ordinal_slack "
                  "incremental_ordinals site_debit graph_debit left forced_blocks new_clades contradiction", steps)
    table(root / "d10-repack-pressure.tsv", "arm same debit cross narrow steps longest fraction_A18 max_cells mass", stats)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    args = parser.parse_args()
    args.run.mkdir(parents=True, exist_ok=True)
    baseline(Proof(args.data), args.run)


if __name__ == "__main__":
    main()
