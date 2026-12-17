"""Recombine physical candidates by named leaf sets with conditional Fitch dominance."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from time import process_time

from cursors_signal import join
from cursors_signal_native import encode
from stitches_signal import digest, require, sets, table


class Chart:
    def __init__(self, g):
        self.g = g
        self.edges = defaultdict(set)
        self.initial = {}
        self.owner = {}
        self.tips = [1 << i for i in range(g.n)]
        self.all = (1 << g.n) - 1
        self.labels = ["home"]
        self.occurrences = Counter()
        for v in g.nodes(g.witness):
            if v >= g.n:
                l, r = g.children[v]
                self.note(g.tax[l], g.tax[r], 0)

    def note(self, a, b, source):
        if a > b:
            a, b = b, a
        require(not a & b, "overlap")
        c = a | b
        if a not in self.edges[c]:
            self.edges[c].add(a)
            self.owner[c, a] = source
        return c

    def add(self, path):
        self.labels.append(str(path))
        seen = len(self.labels) - 1
        count = 0
        with path.open() as f:
            for line in f:
                if not line.startswith("tree "):
                    continue
                count += 1
                u = self.tips[:]
                fields = list(map(int, line.split()[3:]))
                for l, r in zip(fields[::2], fields[1::2], strict=True):
                    u.append(self.note(u[l], u[r], seen))
                require(u[-1] == self.all, "root")
        print("read", seen, count, len(self.edges), len(self.owner), flush=True)

    def close(self):
        clades = set(self.edges) | set(self.tips)
        children = defaultdict(list)
        fresh = 0
        for parent in sorted(clades, key=int.bit_count):
            if parent in self.edges:
                # The child with the least numbered tip suffices.
                for a in children[parent & -parent]:
                    if (parent ^ a) in clades and not a & ~parent:
                        fresh += int(min(a, parent ^ a) not in self.edges[parent])
                        self.note(a, parent ^ a, -1)
            rem = parent
            while rem:
                t = rem & -rem
                children[t].append(parent)
                rem -= t
        print("closure", len(clades), len(self.owner), fresh, flush=True)

    def solve(self, method, filename, check=False):
        g = self.g
        active = {c: [(0, g.msg(i), i)] for i, c in enumerate(self.tips)}
        self.tests = 0
        self.cmp = 0
        largest = 0
        generated = 0
        pending = Counter()
        for c, edges in self.edges.items():
            for a in edges:
                pending[a] += 1
                pending[c ^ a] += 1
        for step, c in enumerate(sorted(self.edges, key=lambda p: (p.bit_count(), p))):
            options = {}
            for a in sorted(self.edges[c]):
                b = c ^ a
                for x, P, i in active[a]:
                    for y, Q, j in active[b]:
                        R, extra = join(P, Q, g.full)
                        self.tests += 1
                        z = x + y + extra
                        t = (z, i, j)
                        if R not in options or options[R] > t:
                            options[R] = t
                for key in (a, b):
                    pending[key] -= 1
                    if not pending[key]:
                        del active[key]
            frontier = []
            generated += len(options)
            for q, (y, a, b) in sorted(options.items(), key=lambda item: item[1][0]):
                dominated = False
                for x, p, _ in frontier:
                    self.cmp += 1
                    # A site can cost at most one extra when p omits an option in q.
                    if (
                        x
                        + (
                            (q[0] & ~p[0])
                            | (q[1] & ~p[1])
                            | (q[2] & ~p[2])
                            | (q[3] & ~p[3])
                        ).bit_count()
                        <= y
                    ):
                        dominated = True
                        break
                if not dominated:
                    frontier.append((y, q, g.combine(a, b)))
            active[c] = frontier
            if len(frontier) > largest:
                largest = len(frontier)
                if largest >= 100:
                    print(
                        "large",
                        step,
                        c.bit_count(),
                        len(options),
                        largest,
                        self.tests,
                        self.cmp,
                        flush=True,
                    )
        minimum = min(active[self.all], key=lambda row: g.score(row[2]))
        t = minimum[2]
        price = g.score(t)
        counts = Counter()
        for n in g.nodes(t):
            if n >= g.n:
                a, b = g.children[n]
                counts[self.owner[g.tax[n], min(g.tax[a], g.tax[b])]] += 1
        print(
            method,
            price,
            "clades",
            len(self.edges),
            "splits",
            len(self.owner),
            "profiles",
            generated,
            "peak",
            largest,
            "joins",
            self.tests,
            "comparisons",
            self.cmp,
            "sources",
            counts,
            flush=True,
        )
        if price < g.start:
            fee, ua = encode(g, t, filename, check or filename.exists())
            require(fee == price, "traceback")
            print("RECORD", price, ua, filename, digest(filename), flush=True)
        return {
            "method": method,
            "price": price,
            "clades": len(self.edges),
            "splits": len(self.owner),
            "profiles": generated,
            "peak": largest,
            "joins": self.tests,
            "comparisons": self.cmp,
            "novel": counts[-1],
        }


def run(root, cohorts, label, check):
    g = sets(root, "last")[0]
    chart = Chart(g)
    home = root / "signal/chart" / label
    home.mkdir(exist_ok=True, parents=True)
    tick = process_time()
    for c in cohorts:
        for folder in sorted((root / "signal" / c).glob("*")):
            if (folder / "verified.tsv").is_file():
                chart.add(folder / "trace")
    report = [chart.solve("physical", home / "physical.pb", check)]
    chart.close()
    report.append(chart.solve("complete", home / "complete.pb", check))
    print("cpu", process_time() - tick)
    table(home / "summary.tsv", report, check=check or (home / "summary.tsv").exists())


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohorts")
    cli.add_argument("label")
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.archive.resolve(), a.cohorts.split(","), a.label, a.check)
