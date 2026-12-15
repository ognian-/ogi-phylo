"""Brute-force controls and native cross-checks for survive_companion.py."""

import argparse
import json
import math
import random
import subprocess
import time
from collections import Counter
from itertools import product
from pathlib import Path

from overlap_trials import same, sha, table
from survive_companion import Problem, check, parse, solve, verify


def brute(p, volume_profile=False):
    """Shortest path over actual unions after literal donor submissions.
    Distinct complete donors and all physical parent labels are considered.
    No witness-assignment formula is used.
    """
    alphabet = p.validate()
    labels = range(len(p.installed))
    items = [
        (h, i, v)
        for h, row in enumerate(p.installed)
        for i, col in enumerate(row)
        for v in alphabet[i]
        if v not in col
    ]
    check(len(items) <= 15, "brute limit")
    bit = {q: 1 << k for k, q in enumerate(items)}
    offers = set()
    for h in labels:
        cells = [
            set(col) | set(p.writable[h][i]) if p.writable else alphabet[i]
            for i, col in enumerate(p.installed[h])
        ]
        for row in product(*cells):
            offers.add(sum(bit.get((h, i, v), 0) for i, v in enumerate(row)))
    obligations = []
    for row, valid in p.targets:
        obligations.append(
            [
                sum(bit.get((h, i, v), 0) for i, v in enumerate(row))
                for h in valid or labels
            ]
        )
    for i, v, valid in p.requests:
        obligations.append([bit.get((h, i, v), 0) for h in valid or labels])
    q = {0}
    seen = set()
    d = 0
    first = None

    def physical(s):
        sizes = [[len(col) for col in row] for row in p.installed]
        for j, (h, i, _) in enumerate(items):
            if s & (1 << j):
                sizes[h][i] += 1
        return sum(math.prod(row) for row in sizes)

    while q:
        goals = [
            s
            for s in q
            if all(
                any((s & need) == need for need in alternatives)
                for alternatives in obligations
            )
        ]
        if goals and not volume_profile:
            return d
        if first is not None:
            return d - 1, first, min([first] + [physical(s) for s in goals])
        if goals:
            first = min(map(physical, goals))
        seen.update(q)
        q = {s | a for s in q for a in offers} - seen
        d += 1
    return None if first is None else (d - 1, first, first)


def subset(rng, L):
    return (
        ()
        if rng.random() < 0.5
        else tuple(sorted(rng.sample(range(L), rng.randint(1, L))))
    )


def tiny(i):
    rng = random.Random(310900 + i)
    while True:
        n, L = rng.randint(1, 4), rng.randint(1, 4)
        width = [rng.randint(1, 5) for _ in range(n)]
        if sum(w - 1 for w in width) * L <= 12:
            break
    base = [
        tuple(sorted(rng.sample([0, 1, 2, 41, 300, 65535, 2**32 - 1], w)))
        for w in width
    ]
    installed = tuple(
        tuple(tuple(sorted(rng.sample(col, rng.randint(1, len(col))))) for col in base)
        for _ in range(L)
    )
    positions = [
        (j, k)
        for j, col in enumerate(base)
        for k in col
        if not any(k in a[j] for a in installed)
    ]
    rng.shuffle(positions)
    restrict = i % 3 != 0
    requests = tuple((j, k, subset(rng, L) if restrict else ()) for j, k in positions)
    targets = tuple(
        (tuple(rng.choice(col) for col in base), subset(rng, L) if restrict else ())
        for _ in range(rng.randrange(6))
    )
    writable = ()
    if i % 5 == 1:
        writable = tuple(
            tuple(tuple(v for v in col if rng.random() < 0.5) for col in base)
            for _ in range(L)
        )
    return Problem(installed, requests, targets, writable)


def controls(out, count):
    folder = out / "wire"
    folder.mkdir(exist_ok=True, parents=True)
    stats = Counter()
    for i in range(count):
        p = tiny(i)
        want = brute(p)
        exact = solve(p)
        check(
            exact.upper == want
            and exact.lower == want
            and exact.status == ("exact" if want is not None else "infeasible"),
            (i, p, want, exact),
        )
        fast = solve(p, node_limit=0)
        if want is not None:
            check(fast.lower <= want <= fast.upper, "greedy interval")
            stats.update(
                greedy_exact_cost=int(fast.upper == want),
                cap_open=int(fast.status == "bounded"),
            )
        else:
            check(fast.status == "infeasible", "constraint")
        stats.update(
            tiny=1, write_masks=int(bool(p.writable)), infeasible=int(want is None)
        )
        if not p.writable:
            wire = p.wire("c2" if i % 3 else "c1")
            check(parse(wire) == p, "wire roundtrip")
            same(folder / f"tiny-{i:04d}.txt", wire)
            stats.update({wire[:2]: 1})
    same(out / "tiny.json", json.dumps(dict(stats), sort_keys=True, indent=2) + "\n")
    print(stats)


def secondary(out, count):
    from survive_companion_volume import thin

    stats = Counter()
    for i in range(count):
        p = tiny(i)
        result = brute(p, True)
        if result is None:
            continue
        d, current, more = result
        for extra, want in enumerate((current, more)):
            q = thin(p, d + extra)
            check(q.status == "exact" and q.volume == want, (i, extra, q, want))
            verify(p, q.donors)
            capped = thin(p, d + extra, incumbent=solve(p).donors, node_limit=0)
            check(
                capped.volume >= want and len(capped.donors) <= d + extra,
                "bad fallback",
            )
            stats.update(checked=1, can_save=int(capped.volume > want))
        stats.update(extra_improves=int(more < current))
    same(out / "volume.json", json.dumps(dict(stats), sort_keys=True, indent=2) + "\n")
    print(stats)


def call(path, exe, limit=100000000, extra=None):
    p = parse(path.read_text())
    run = subprocess.run(
        [
            exe,
            "companions",
            "--input",
            path,
            "--work",
            str(limit),
            "--memory-mib",
            "64",
            *([] if extra is None else ["--volume-extra", str(extra)]),
        ],
        capture_output=True,
        check=False,
        timeout=60,
    )
    check(
        run.returncode in (0, 3),
        (path, run.returncode, run.stderr[:300], run.stdout[:300]),
    )
    d = json.loads(run.stdout)
    if run.returncode == 3:
        check(d["status"] == "capped" and d["minimum"] is None, "invalid cap")
    else:
        verify(p, d["donors"], d["assignments"], d["request_labels"])
        check(d["status"] == "exact", "invalid status")
        if extra is None:
            check(d["minimum"] == len(d["donors"]), "invalid minimum")
        else:
            from survive_companion_volume import posted, volume

            check(
                d["minimum"] <= d["placed"] == len(d["donors"]) <= d["minimum"] + extra,
                "bad count",
            )
            check(
                d["volume"] == volume(posted(p, d["donors"])), "wrong physical product"
            )
    return d


def cross(out, exe):
    rows = []
    for path in sorted((out / "wire").glob("*.txt")):
        d = call(path, exe)
        p = parse(path.read_text())
        r = solve(p)
        check(
            d["status"] == "exact" and d["minimum"] == r.upper == r.lower, (path, d, r)
        )
        rows.append(
            {
                "file": path.name,
                "minimum": r.upper,
                "nodes": d["search_nodes"],
                "work": d["work"],
                "peak": d["peak_bytes"],
            }
        )
    table(out / "cross.tsv", rows)
    same(out / "solver.sha256", sha(exe) + "\n")
    print("verified exact", len(rows))
    benchmark = []
    for path in sorted(out.glob("stress-*.txt")):
        d = call(path, exe, 10000000)
        benchmark.append(
            {
                "file": path.name,
                **{
                    k: d[k]
                    for k in ("status", "minimum", "work", "peak_bytes", "search_nodes")
                },
            }
        )
        if d["status"] == "capped":
            check(
                all(k not in d for k in ("donors", "assignments", "request_labels")),
                "partial plan",
            )
    if benchmark:
        table(out / "native_stress.tsv", benchmark)


def refine(out, exe, dest):
    """Check both volume ceilings against every ordinary tiny oracle and physical trial."""
    from survive_companion_volume import thin

    rows = []
    pin = sha(exe)
    ordinary = sorted((out / "wire").glob("*.txt"))
    trials = sorted((out / "trials").glob("*/*/instance.txt"))
    check(ordinary and trials, "run controls and physical trials first")
    paths = ordinary + trials
    for path in paths:
        p = parse(path.read_text())
        primary = call(path, exe)
        check(primary["status"] == "exact", "solver cap")
        is_tiny = path.parent.name == "wire"
        expected = brute(p, True) if is_tiny else None
        for extra in (0, 1):
            d = call(path, exe, extra=extra)
            check(
                d["status"] == "exact" and d["minimum"] == primary["minimum"],
                "solver cap or changed minimum",
            )
            if expected is not None:
                check(
                    d["minimum"] == expected[0] and d["volume"] == expected[extra + 1],
                    (path, extra, "BFS mismatch"),
                )
            v = thin(p, d["minimum"] + extra, incumbent=primary["donors"])
            check(
                v.status == "exact"
                and (d["volume"], d["placed"]) == (v.volume, len(v.donors)),
                (path, extra, "secondary objective"),
            )
            check(
                d["donors"] == list(map(list, v.donors)),
                (path, extra, "placement mismatch", d["donors"], v.donors),
            )
            if path.parent.name == "joint":
                check(
                    d["donors"]
                    == json.loads(
                        (path.parent / f"volume-{extra}" / "plan.json").read_text()
                    ),
                    (path, extra, "changed native input"),
                )
            rows.append(
                {
                    "case": str(path.relative_to(out)),
                    "extra": extra,
                    **{
                        k: d[k]
                        for k in (
                            "minimum",
                            "placed",
                            "before_volume",
                            "volume",
                            "refine_nodes",
                            "refine_work",
                            "work",
                            "peak_bytes",
                        )
                    },
                }
            )
    check(sha(exe) == pin, "solver changed")
    dest.mkdir(parents=True, exist_ok=True)
    table(dest / "volume_cli.tsv", rows)
    same(dest / "volume_cli.sha256", pin + "\n")
    print("verified volume", len(rows))


def stress(out):
    rows = []
    for n, L, width, t in [
        (16, 5, 7, 9),
        (64, 8, 12, 32),
        (128, 12, 32, 100),
        (512, 8, 16, 128),
    ]:
        rng = random.Random(18663 + n)
        installed = tuple(tuple((h % width,) for _ in range(n)) for h in range(L))
        requests = tuple((j, k, ()) for j in range(n) for k in range(L, width))
        targets = tuple(
            (tuple(rng.randrange(width) for _ in range(n)), subset(rng, L))
            for _ in range(t)
        )
        p = Problem(installed, requests, targets)
        same(out / f"stress-{n}.txt", p.wire("c2"))
        start = time.process_time()
        r = solve(p, node_limit=100 if n <= 64 else 0)
        cpu = time.process_time() - start
        check(r.upper is not None, "fallback")
        verify(p, r.donors, r.assignments, r.request_labels)
        rows.append(
            {
                "slots": n,
                "aliases": L,
                "choices": width,
                "requests": len(requests),
                "targets": t,
                "status": r.status,
                "lower": r.lower,
                "upper": r.upper,
                "nodes": r.nodes,
                "cpu": cpu,
            }
        )
    table(out / "stress.tsv", rows)
    print(rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "action", choices=("controls", "stress", "cross", "secondary", "refine")
    )
    parser.add_argument("--count", type=int, default=900)
    parser.add_argument("--exe", type=Path)
    parser.add_argument("--dest", type=Path)
    a = parser.parse_args()
    a.out.mkdir(exist_ok=True, parents=True)
    if a.action == "controls":
        controls(a.out, a.count)
    elif a.action == "secondary":
        secondary(a.out, a.count)
    elif a.action == "stress":
        stress(a.out)
    elif a.exe and a.action == "refine":
        refine(a.out, a.exe.resolve(), a.dest or a.out)
    elif a.exe:
        cross(a.out, a.exe.resolve())
    else:
        parser.error("--exe required")
