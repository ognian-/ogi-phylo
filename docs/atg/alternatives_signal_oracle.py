"""Reconstruct every price and move on two archived broad grammar panels."""

import argparse
import json
from hashlib import sha256
from pathlib import Path
from time import process_time_ns

import numpy as np

from alternatives_signal import (
    SEED,
    Panel,
    neighbors,
    read_rows,
    require,
    rooted,
    table,
)
from preserve_rights_nni import Pair, rotate, template

HISTORY = "atg-preserve.NpNf9xFy"
METHODS = {
    "incumbent": 0,
    "ranked2": 2,
    "random2": 2,
    "ranked4": 4,
    "all4": 4,
    "oracle": 999,
}
MASK = (1 << 64) - 1


def splitmix(x):
    x = (x + 0x9E3779B97F4A7C15) & MASK
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & MASK
    return x ^ (x >> 31)


def fingerprint(t):
    return sha256(repr(rooted(t)).encode()).hexdigest()


def sources(panel):
    """Check all physical productions against the independently labelled triplet catalogue."""
    r = panel.row
    x = rotate(panel.x, int(r["target"]), int(r["anchor"]))
    m = Pair(x, template(json.loads(r["scaffold"])))
    (active,) = m.support(np.array([int(r["matched"])]))
    ready = {code ^ int(r["target"]) for code, _ in panel.aligned()}
    require(set(np.flatnonzero(active)) == ready, "physical source oracle")
    seen = set()
    for t in (panel.w, *panel.raw):
        key = rooted(t)
        if key in seen:
            continue
        seen.add(key)
        price = panel.g.score(t)
        require(price >= panel.price, "stale witness")
        yield t, price


def queries(panel, catalogue, method, limit=None):
    """Select solely from witness prices, in physical wire order."""
    rows = []
    order = []
    scanned = (
        0 if method == "incumbent" else min(limit or len(panel.raw), len(panel.raw))
    )
    valid = {rooted(t) for t in panel.raw[:scanned]}
    for i, (t, cost) in enumerate(catalogue):
        if i and rooted(t) not in valid:
            continue
        if cost > panel.price + METHODS[method]:
            continue
        active = order if i else range(52)
        inspected = [
            (j, u, panel.g.score(u)) for j, u in enumerate(neighbors(t)) if j in active
        ]
        if not i:
            if method.startswith("ranked"):
                order = sorted(range(52), key=lambda j: (inspected[j][2], j))[:4]
            elif method == "random2":
                order = sorted(range(52), key=lambda j: (splitmix(788039 + j), j))[:4]
            else:
                order = range(52)
        require(len(inspected) == len(active), "position mismatch")
        rows.append((t, cost, inspected))
    return scanned, rows


def summary(panel, name, scanned, queries):
    best = panel.price
    source = best
    parent = child = panel.w
    position = MASK
    offered = set()
    seen = set()
    hits = 0
    count = 0
    for i, (t, price, events) in enumerate(queries):
        for j, u, value in events:
            count += 1
            if value >= panel.price:
                continue
            hits += 1
            key = rooted(u)
            offered.add(key)
            if not i:
                seen.add(key)
            if (value, price) < (best, source):
                child, parent = u, t
                position = j
                best, source = value, price
    return {
        "case": panel.case,
        "method": name,
        "start": panel.price,
        "best": best,
        "source": source,
        "scanned": scanned,
        "unique": len({rooted(v) for v in [panel.w, *panel.raw[:scanned]]}),
        "eligible": len(queries),
        "moves": count,
        "novel": len(offered - seen),
        "improving": len(offered),
        "strict": hits,
        "position": position,
        "parent": fingerprint(parent),
        "topology": fingerprint(child),
    }


class Fitch:
    """Canonical joins keyed by the two complete named child IDs. No state hashing."""

    def __init__(self, x, cached, delta):
        ref = x["reference"]
        self.full = (1 << len(ref)) - 1
        self.tips = {}
        for i, k in enumerate(sorted(x["leaves"])):
            seq = x["leaves"][k]
            one = sum(
                (a != b) << j for j, (a, b) in enumerate(zip(seq, ref, strict=True))
            )
            self.tips[k] = i, self.full ^ one, one, 0
        self.delta = delta
        self.use_cache = cached
        self.index = {}
        self.hits = 0
        self.misses = 0
        self.sites = 0

    def join(self, a, b):
        if self.use_cache:
            key = (a[0], b[0]) if a[0] < b[0] else (b[0], a[0])
            result = self.index.get(key)
            if result is not None:
                self.hits += 1
                return result
        self.misses += 1
        self.sites += (self.full ^ (a[1] & b[1])).bit_count()
        r = a[1] | b[1]
        m = a[2] | b[2]
        result = (
            len(self.tips) + self.misses,
            r & ~m,
            m & ~r,
            a[3] + b[3] + (r & m).bit_count(),
        )
        if self.use_cache:
            self.index[key] = result
        return result

    def price(self, t, reuse):
        if isinstance(t, str):
            return self.tips[t]
        if reuse and t in self.parents:
            return self.parents[t]
        a, b = t
        z = self.join(self.price(a, reuse), self.price(b, reuse))
        if self.delta and not reuse:
            self.parents[t] = z
        return z

    def run(self, parents, adjudication):
        start = process_time_ns()
        for t in parents:
            self.parents = {}
            _, _, m, s = self.price(t, False)
            events = adjudication.pop(t, None)
            if events is None:
                continue
            base, queries = events
            require(s + m.bit_count() == base, "source price")
            for _, u, target in queries:
                _, _, m, s = self.price(u, self.delta)
                require(s + m.bit_count() == target, "wrong exchange score")
        require(not adjudication, "unvisited selected source")
        elapsed = process_time_ns() - start
        return {
            "hits": self.hits,
            "misses": self.misses,
            "sites": self.sites,
            "ns": elapsed,
        }


def audit(panel):
    started = process_time_ns()
    catalogue = list(sources(panel))
    prepared = process_time_ns() - started
    results = []
    times = []
    for method in METHODS:
        scanned, visits = queries(panel, catalogue, method)
        record = summary(panel, method, scanned, visits)
        by_tree = {t: (value, moves) for t, value, moves in visits}
        # Only the first instance of a named topology supplies moves.
        parents = [panel.w, *panel.raw[:scanned]]
        for cached, delta in [
            (True, True),
            (False, False),
            (False, True),
            (True, False),
        ]:
            if method != "oracle" and not (cached and delta):
                continue

            # Repeated witness in the grammar is priced as a source again only.
            charges = Fitch(panel.x, cached, delta).run(parents, by_tree.copy())
            ns = charges.pop("ns")
            timing = {
                "case": panel.case,
                "method": method,
                "cached": int(cached),
                "delta": int(delta),
                "cpu_ns": ns,
                "source_ns": prepared,
            }
            times.append(timing)
            if cached and delta:
                record.update(charges)
            if method == "oracle":
                mode = ("cached" if cached else "raw") + (
                    "_delta" if delta else "_full"
                )
                record.update({mode + "_" + k: v for k, v in charges.items()})
        results.append(record)
    return results, times


def rosters(root):
    for sample, archive, seed in [
        ("prior", root.parent / HISTORY, SEED - 1),
        ("fresh", root, SEED),
    ]:
        rows = [
            r for r in read_rows(archive / "rights/roster.tsv") if r["arm"] == "broad"
        ]
        require(len(rows) == 64, "cohort")
        yield sample, seed, rows


def run(root, check):
    for label, seed, rows in rosters(root):
        results = []
        timings = []
        for i, r in enumerate(rows):
            records, bench = audit(Panel(r, seed))
            results.extend(records)
            timings.extend(bench)
            if (i + 1) % 16 == 0:
                print(label, i + 1, flush=True)
        dst = root / "signal" / f"oracle-{label}.tsv"
        table(dst, results, check=check or dst.exists())
        duration = root / "signal" / f"cache-{label}.tsv"
        if not check and not duration.exists():
            table(duration, timings)
        for method in METHODS:
            rr = [v for v in results if v["method"] == method]
            print(
                label,
                method,
                *[
                    sum(r[k] for r in rr)
                    for k in (
                        "start",
                        "best",
                        "moves",
                        "novel",
                        "hits",
                        "misses",
                        "sites",
                    )
                ],
                flush=True,
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
