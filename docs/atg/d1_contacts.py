"""Direct controls on the named-partition expansion. No historical winners are read here."""

import argparse
import hashlib
import json
import math
from collections import defaultdict
from itertools import product
from pathlib import Path
from time import process_time

from paired_clades import ROOT, Union, join, reduce_pool, stabilize

ARCHIVE = ROOT.parent / "ogi-phylo-results"
SUITE = ARCHIVE / "atg-native.BSPHH5Oj"
SOURCES = (
    SUITE / "host/record-far/verify/witness.pb",
    ARCHIVE
    / "startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/source.pb",
    SUITE / "donors/both-combined/witness.pb",
)
DIGESTS = (
    "14c7e2dbd85cc4f3e357a8b3cc5a4c49e2b8ac90e01b14f496c61721b8bd3e98",
    "292f11e70b4255982cf5aa9b415d8526a73ec4cbab0357e79ee7a11686fd73f6",
    "66cbf3b858e369041d7c4e7408d4ac5909f3f7e9b3919ae608272f6f8e715e77",
)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def dump(path, value):
    with path.open("x") as f:
        json.dump(value, f, sort_keys=True, indent=1, allow_nan=False)
        f.write("\n")


def sample(axis, item):
    key = f"d1-partition-v1/{axis}/{item}".encode()
    return int.from_bytes(hashlib.sha256(key).digest()[:8], "big")


def load():
    donors = Union()
    for path, sha in zip(SOURCES, DIGESTS, strict=True):
        if digest(path) != sha:
            raise ValueError(f"unrecognized donor {path}")
        donors.add(path)
    return donors


class Menu:
    """Declare one action per missing ordered pair of named partitions.

    Aliases stay attached to each action. Selecting an action does not
    force its use. A hidden contact never substitutes for an existing one.
    """

    def __init__(self, u):
        self.u = u
        self.ref = u.identity[2]
        classes = defaultdict(list)
        for v in u.groups:
            classes[u.partitions[v]].append(v)
        self.aliases = {min(ids): tuple(sorted(ids)) for ids in classes.values()}
        self.aliases.update((v, (v,)) for v in u.leaves)
        self.canon = {x: v for v, ids in self.aliases.items() for x in ids}
        self.tops = sorted({self.canon[v] for v in u.roots})
        self.order = sorted(self.aliases, key=lambda p: (len(u.cover[p]), p))
        self.parents = defaultdict(set)
        self.contact = []
        self.slots = {}
        # Order the marks by named partition, independent of genotype aliases.
        rank = {key: i for i, key in enumerate(sorted(classes))}
        self.rank = {v: rank[u.partitions[v]] for v in self.aliases if v in u.groups}
        for p in sorted(self.rank, key=self.rank.get):
            slots = []
            for j, part in enumerate(u.partitions[p]):
                supported = {
                    self.canon[c] for v in self.aliases[p] for c in u.groups[v][j]
                }
                children = {self.canon[c] for c in u.by_cover[part]}
                assert supported and supported <= children
                pool = []
                for child in sorted(children, key=lambda v: self.rank.get(v, -1)):
                    self.parents[child].add(p)
                    mark = None
                    if child not in supported:
                        mark = len(self.contact)
                        self.contact.append((p, j, child))
                    pool.append((child, mark))
                slots.append(pool)
            self.slots[p] = slots
        columns = [[] for _ in self.ref]
        for v, name in u.leaves.items():
            for site, b in u.states[v].items():
                columns[site].append((u.ranks[name], b))
        classes = defaultdict(list)
        for site, entries in enumerate(columns):
            classes[self.ref[site], tuple(entries)].append(site)
        self.patterns = list(classes.values())

    def catalog(self):
        for i, (p, j, c) in enumerate(self.contact):
            yield (
                i,
                self.rank[p],
                j,
                self.rank[c],
                len(self.u.cover[p]),
                len(self.u.cover[c]),
                self.aliases[p],
                self.aliases[c],
            )

    def weights(self, paid):
        return {
            sites[0]: n
            for sites in self.patterns
            if (n := sum(s in paid for s in sites))
        }


class Chart:
    """Exact score, fewer used marks on ties, one physical realization.

    Each subtree trace carries the complete rights it uses. An update
    replaces a whole slot union and repairs only possible ancestors.
    """

    def __init__(self, menu, paid, blocked=()):
        self.menu = menu
        self.radix = len(menu.u.leaves) + 1
        self.weights = {s: n * self.radix for s, n in menu.weights(paid).items()}
        self.blocked = set(blocked)
        self.table = {}
        self.products = self.rebuilt = self.width = 0
        for p in menu.order:
            if p in menu.slots:
                self.table[p] = self.make(p)
            else:
                leaf = tuple(
                    sorted(
                        (s, b) for s, b in menu.u.states[p].items() if s in self.weights
                    )
                )
                self.table[p] = {leaf: (0, (p, (), ()))}

    def make(self, p):
        self.rebuilt += 1
        pools = []
        for slot in self.menu.slots[p]:
            candidates = {}
            for c, mark in slot:
                if mark is not None and mark in self.blocked:
                    continue
                for masks, (cost, trace) in self.table[c].items():
                    value = cost + int(mark is not None)
                    if masks not in candidates or value < candidates[masks][0]:
                        candidates[masks] = (value, (mark, trace))
            reduced = reduce_pool(candidates, self.menu.ref, self.weights)
            pools.append([(m, *row) for m, row in reduced.items()])
        if math.prod(map(len, pools)) > 128:
            pools = stabilize(pools, self.menu.ref, self.weights)
            if math.prod(map(len, pools)) > 50_000:
                raise RuntimeError("unresolved sibling product")
        out = {}
        for choice in product(*pools):
            self.products += 1
            masks, cost, *_ = join(
                [(r, c) for r, c, _ in choice], self.menu.ref, self.weights
            )
            if masks in out and out[masks][0] <= cost:
                continue
            marks = [m for _, _, (m, _) in choice if m is not None]
            children = tuple(t for _, _, (_, t) in choice)
            marks.extend(a for t in children for a in t[1])
            out[masks] = cost, (p, tuple(sorted(marks)), children)
        self.width = max(self.width, len(out))
        return out

    def minimum(self):
        best = math.inf
        for top in self.menu.tops:
            for masks, (cost, trace) in self.table[top].items():
                total = cost + sum(
                    self.weights[s] for s, b in masks if not b & self.menu.ref[s]
                )
                if total < best:
                    best, winner = total, trace
        score, count = divmod(best, self.radix)
        assert count == len(winner[1]) == len(set(winner[1]))
        assert self.blocked.isdisjoint(winner[1])
        return score, winner

    def with_deleted(self, mark, visit):
        """Synchronous rollback. Update every affected head before quoting."""
        assert mark not in self.blocked
        self.blocked.add(mark)
        delta = {self.menu.contact[mark][0]}
        stack = list(delta)
        for child in stack:
            for p in self.menu.parents[child]:
                if p not in delta:
                    delta.add(p)
                    stack.append(p)
        original = {p: self.table[p] for p in delta}
        try:
            for p in sorted(delta, key=lambda v: len(self.menu.u.cover[v])):
                self.table[p] = self.make(p)
            visit()
        finally:
            self.table.update(original)
            self.blocked.remove(mark)

    def counters(self):
        return {
            "products": self.products,
            "nodes_priced": self.rebuilt,
            "max_width": self.width,
        }


def proposals(menu):
    candidates = []
    # The proposer only sees partial observations, never a complete
    # candidate score or the archived contact identities. Keep repeated
    # nominations and charge identical menus only once at grading.
    folds = [sample("site", i + 1) % 4 for i in range(len(menu.ref))]
    for fraction in (1, 2, 3):
        for fold in range(4):
            paid = {s for s, g in enumerate(folds) if (g - fold) % 4 < fraction}
            start = process_time()
            chart = Chart(menu, paid)
            _, trace = chart.minimum()
            candidates.append(
                {
                    "method": "partial",
                    "numerator": fraction,
                    "fold": fold,
                    "originals": len(paid),
                    "patterns": len(chart.weights),
                    "contacts": trace[1],
                    "cpu": process_time() - start,
                    **chart.counters(),
                }
            )
            print(
                "partial",
                fraction,
                fold,
                "marks",
                len(trace[1]),
                "products",
                chart.products,
                flush=True,
            )
            del chart
    return candidates


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=False)
    start = process_time()
    menu = Menu(load())
    compilation = process_time() - start
    catalog = args.out / "catalog.json"
    dump(catalog, list(menu.catalog()))
    offers = proposals(menu)
    dump(
        args.out / "sealed.json",
        {
            "inputs": DIGESTS,
            "catalog_sha256": digest(catalog),
            "contacts": len(menu.contact),
            "compilation_cpu": compilation,
            "physical_nodes": len(menu.u.groups),
            "named_partitions": len(menu.slots),
            "patterns": len(menu.patterns),
            "proposals": offers,
        },
    )


if __name__ == "__main__":
    main()
