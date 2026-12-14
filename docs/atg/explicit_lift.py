"""Census of exact triple support gaps and completion proofs on 74 frozen menus.

Run from the repository root with Python 3.11+ and assertions enabled.
All archive accesses are read-only. Three exact utilities are loaded after
checking their hashes. No projected winner is treated as an all-tree claim.
"""

import json
import runpy
from collections import Counter, defaultdict
from functools import cache
from hashlib import sha256
from itertools import combinations
from pathlib import Path

if not __debug__:
    raise RuntimeError("The audit requires Python assertions")

ARCHIVE = Path(__file__).resolve().parents[3] / "ogi-phylo-results"
COHORT = ARCHIVE / "hierarchical-spectral-3h/coherence"
CONSTRUCT = ARCHIVE / "pattern-directed-closures/startmat-blind"


def pin(path, digest):
    if sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Different archived file {path}")
    return path


pricing = runpy.run_path(
    str(
        pin(
            CONSTRUCT / "scout.py",
            "6d9326c8c4bc159a2db64eae8ad68151a6939e517618f8b8764d068cf08dbb31",
        )
    )
)
closure = runpy.run_path(
    str(
        pin(
            CONSTRUCT / "closure.py",
            "1cb4c936d8702be44e45105e3c597cb414e78f3f541809ef61392e394448f016",
        )
    )
)
intervals = runpy.run_path(
    str(
        pin(
            ARCHIVE / "masked-split-intervals/common/intervals.py",
            "a261f72f400ae615cd42a1e5bfffe2059a76ef6f9abd016b3efbbef924d1a8dc",
        )
    )
)["intervals"]
canonical = closure["canonical"]
laminar = closure["compare_laminar"]


def score(body, row):
    value, mask = pricing["quote"](body, row)
    assert (value, mask) == pricing["conditional_score"](body, row)
    return value


def domains(row):
    """Expand every interval, including root and singleton edges."""
    for lo, hi in intervals(row["mask"], row["out"]):
        free = hi & ~lo
        q = free
        while True:
            yield lo | q
            if not q:
                break
            q = (q - 1) & free


def skeleton(required, n):
    """Return all required internal clades in child-before-parent order."""
    sets = sorted(
        {*required, (1 << n) - 1, *(1 << i for i in range(n))},
        key=lambda x: (x.bit_count(), x),
    )
    children = defaultdict(list)
    for k, x in enumerate(sets[:-1]):
        y = next(v for v in sets[k + 1 :] if x & v == x)
        children[y].append(x)
    for parent, kids in children.items():
        union = 0
        for child in kids:
            assert not union & child
            union |= child
        assert union == parent and len(kids) >= 2
    return tuple((v, children[v]) for v in sets if children[v])


@cache
def refine(masks):
    """Minimum unit-cost resolution for one row, free within this branch."""
    valid = [s for s in range(1, 16) if all(s & x for x in masks)]
    m = min(s.bit_count() for s in valid)
    labels = 0
    for s in valid:
        if s.bit_count() == m:
            labels |= s
    return m - 1, labels


def best_refinement(branches, row):
    value = 0
    states = {1 << i: m for i, m in enumerate(row["mask"])}
    for parent, kids in branches:
        extra, states[parent] = refine(frozenset(states[c] for c in kids))
        value += extra
    return value + int(not states[branches[-1][0]] & row["out"])


def pair_charge(required, rows, allowed, minima):
    """Disjoint pairs of one-change terms with no laminar realization."""
    active = {
        i: [c for c in opt if all(laminar(c, r) for r in required)]
        for i, opt in allowed.items()
    }
    active = [(i, x) for i, x in active.items() if x]
    assert {i for i, m in enumerate(minima) if m == 1} == {i for i, x in active}
    conflicts = []
    for (i, x), (j, y) in combinations(active, 2):
        if not any(laminar(a, b) for a in x for b in y):
            conflicts.append((min(rows[i]["weight"], rows[j]["weight"]), i, j))
    used = set()
    cost = 0
    for v, i, j in sorted(conflicts, reverse=True):
        if i not in used and j not in used:
            used.update([i, j])
            cost += v
    return cost


def prove_families(rows, n, allowed, requests, stats):
    @cache
    def close(required):
        """Prove no strict gain over the carried body in this entire family."""
        stats["distinct_states"] += 1
        branches = skeleton(required, n)
        minima = [best_refinement(branches, f) for f in rows]
        bound = sum(
            (v - f["incumbent"]) * f["weight"]
            for f, v in zip(rows, minima, strict=True)
        )
        if bound >= 0:
            return "independent"
        if bound + pair_charge(required, rows, allowed, minima) >= 0:
            return "pairs"
        unresolved = [kids for _, kids in branches if len(kids) >= 3]
        if not unresolved:
            raise ValueError(f"Strict completion for {required}")
        # Every binary refinement joins at least one pair of these children.
        for a, b in combinations(min(unresolved, key=len), 2):
            close(tuple(sorted((*required, a | b))))
        return "branch"

    for request in sorted(requests):
        stats[close(request)] += 1
    close.cache_clear()


def evaluate(frame, pre, grade):
    rows = frame["rows"]
    n = frame["n"]
    full = (1 << n) - 1
    old = canonical(frame["old"])[0]
    inventory = closure["_shape_inventory"](old)
    bodies = [canonical(c["shape"])[0] for c in frame["candidates"]]
    assert old in bodies and len(bodies) == len(set(bodies))
    assert all(canonical(t)[1] == full for t in bodies)
    stats = Counter(scopes=1, cells=len(rows) * len(bodies), bodies=len(bodies))
    supports = []
    allowed = {}
    totals = [0] * len(bodies)
    seen = set()
    for i, f in enumerate(rows):
        assert len(f["positions"]) == f["weight"] and not seen.intersection(
            f["positions"]
        )
        seen.update(f["positions"])
        costs = [score(t, f) for t in bodies]
        assert costs[bodies.index(old)] == f["incumbent"]
        m = min(costs)
        assert m >= f["floor"]
        for j, c in enumerate(costs):
            totals[j] += (c - f["incumbent"]) * f["weight"]
        bits = sum(1 << j for j, c in enumerate(costs) if c == m)
        if f["floor"] == 1:
            allowed[i] = set(domains(f))
            assert int(pre["floor_one_presence_bits"][str(i)], 16) == (
                bits if m == 1 else 0
            )
        supports.append(bits)
    assert min(totals) == grade["exact_value"]
    stats["strict_menus"] = int(min(totals) < 0)
    stats["zero_entries"] = sum(x.bit_count() for x in supports)
    stats["different_supports"] = len(set(supports))
    one = {i for i, v in pre["floor_one_presence_bits"].items() if int(v, 16)}
    one = set(map(int, one))
    requests = set()
    proposed = set()
    for i, j, k in combinations(range(len(rows)), 3):
        a, b, c = supports[i], supports[j], supports[k]
        stats["triples"] += 1
        if not (a & b and b & c and a & c):
            continue
        stats["all_pairs"] += 1
        if a & b & c:
            continue
        stats["missing"] += 1
        paid = all(rows[t]["paid"] for t in (i, j, k))
        stats["paid_missing"] += paid
        if not {i, j, k} <= one:
            continue
        stats["one_change"] += 1
        stats["one_paid"] += paid
        found = {
            tuple(sorted({x, y, z}))
            for x in allowed[i]
            for y in allowed[j]
            if laminar(x, y)
            for z in allowed[k]
            if laminar(x, z) and laminar(y, z)
        }
        stats["feasible"] += bool(found)
        stats["paid_feasible"] += bool(found) and paid
        for req in found:
            body = canonical(closure["_complete"](req, inventory, full))[0]
            assert set(req) <= closure["_shape_inventory"](body).keys()
            assert all(pricing["quote"](body, rows[q])[0] == 1 for q in (i, j, k))
            requests.add(req)
            proposed.add(body)
    stats["missing_scopes"] = int(stats["missing"] > 0)
    stats["strict_missing_scopes"] = stats["strict_menus"] * stats["missing_scopes"]
    stats["constructible_scopes"] = int(bool(requests))
    assert proposed.isdisjoint(bodies)
    stats["families"] = len(requests)
    stats["proposed"] = len(proposed)
    for body in proposed:
        value = sum((score(body, f) - f["incumbent"]) * f["weight"] for f in rows)
        stats["strict"] += value < 0
        stats["tied"] += value == 0
        stats["lost_by_two"] += value == 2
        assert value >= 2
    prove_families(rows, n, allowed, requests, stats)
    return stats


def main():
    data = json.loads(
        pin(
            COHORT / "DATA.json",
            "72d8909989244b2bfcdc7d93ac08640a9e59a112a481ff5d53ea9d03d47268f3",
        ).read_text()
    )["datasets"]
    pre = json.loads(
        pin(
            COHORT / "PREFLIGHT.json",
            "9caf7cd81abc44de1ee4090d5ac8d6d8472ebc263e2c428326156e8856db358f",
        ).read_text()
    )["cohorts"]
    grades = json.loads(
        pin(
            COHORT / "GRADE.json",
            "66af0f10a072af913757d5f40e3aa9edd656b790be7063e7fce8f8d016fddff1",
        ).read_text()
    )["result"]
    aggregate = Counter()
    for label, dataset in data.items():
        total = Counter()
        for sid, frame in dataset["frames"].items():
            total.update(evaluate(frame, pre[label][sid], grades[label]["scopes"][sid]))
        print(label, json.dumps(total, sort_keys=True), flush=True)
        aggregate.update(total)
    print("all", json.dumps(aggregate, sort_keys=True))
    assert aggregate["scopes"] == 74 and aggregate["missing"] == 56726
    assert aggregate["families"] == 490 and aggregate["distinct_states"] == 1108


if __name__ == "__main__":
    main()
