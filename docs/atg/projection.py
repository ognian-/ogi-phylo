"""Rebuild or replay the two-way Startmat projection trial.

The recipe holds original coordinates and disjoint conflict groups. Both
scores are recomputed. Python discovery uses the retained graph coverage
tests in shells.py and a sparse original-coordinate graph for conflicts.
"""

import argparse
import json
import subprocess
from collections import defaultdict
from heapq import heapify, heappop, heappush
from itertools import combinations
from pathlib import Path
from time import monotonic

from exchange import check_groups, exposure, project
from pair_cover import counts, rank
from qualify_shells import LIMITS, PANEL, inputs, proposal, stage
from shell_replay import certify, check_shell, shell_plan
from shells import pack, panel_case, proof_input, summarize


def conflicts(rows, sites):
    states, joint = counts(rows, sites)
    graph = defaultdict(set)
    # Without a common deviation the intersections form a forest through UA.
    for (i, j), table in joint.items():
        if rank(states[i], states[j], table):
            graph[i].add(j)
            graph[j].add(i)
    return graph


def groups(rows, sites):
    """Match the native live-degree proposal on uncompressed original sites."""
    adj = conflicts(rows, sites)

    def key(i):
        return len(adj[i]), i

    queue = [key(i) for i in adj]
    heapify(queue)
    result = []
    while queue:
        degree, i = heappop(queue)
        if i not in adj or degree != len(adj[i]):
            continue
        j = min(adj[i], key=key)
        common = adj[i] & adj[j]
        choice = sorted([i, j, min(common, key=key)] if common else [i, j])
        result.append(choice if common else choice + [0])
        for site in choice:
            for neighbor in adj.pop(site, set()):
                adj[neighbor].remove(site)
                if adj[neighbor]:
                    heappush(queue, key(neighbor))
                else:
                    del adj[neighbor]
    return sorted(result)


def offer(rows, sites):
    """Propose cheap removals with evidence recomputed at this projection."""
    retained = project(rows, sites)
    cost = exposure(retained, pack(retained, 12))
    pool = {i for i, (h, n) in cost.items() if h <= n}
    activated = {i for g in groups(rows, pool | sites) for i in g}
    return sites | {s for s in pool if cost[s][1] > 1 or s in activated}


def restoration_gains(rows, sites):
    """Extra distinct rows from restoring one site, less its singleton payment."""
    buckets = defaultdict(list)
    alleles = defaultdict(set)
    for row in rows:
        key = tuple(v for v in row if v >> 4 not in sites)
        lost = {v >> 4: v & 15 for v in row if v >> 4 in sites}
        for site, value in lost.items():
            alleles[site].add(value)
        buckets[key].append(lost)
    gain = {site: -len(alleles[site]) for site in sites}
    for bucket in buckets.values():
        if len(bucket) < 2:
            continue
        for site in set().union(*bucket):
            gain[site] += len({row.get(site, 0) for row in bucket}) - 1
    return gain


def reverse(rows, sites, strict=False):
    protected = {i for group in groups(rows, sites) for i in group if i}
    gain = restoration_gains(rows, sites)
    return {
        i for i in sites if gain[i] < 0 or (not gain[i] and (strict or i in protected))
    }


def discover(rows, old, ablations=None):
    """Recreate these proposals. Reprice the final result independently."""

    def trace(name, sites):
        if ablations:
            print(name, flush=True)
            check(
                rows,
                {"complement": sorted(sites), "groups": groups(rows, sites)},
                ablations,
            )

    sites = old
    for _ in range(2):
        sites = offer(rows, sites)
        print("forward", len(sites), "complementary sites", flush=True)
        trace("forward", sites)
    if ablations:
        trace("restore only positive gains", reverse(rows, sites, strict=True))
    sites = reverse(rows, sites)
    print("reverse", len(sites), "complementary sites", flush=True)
    trace("restore including unused ties", sites)
    return offer(rows, sites)


def check(rows, recipe, checker):
    sites = set(recipe["complement"])
    assert sorted(sites) == recipe["complement"]
    assert all(type(s) is int and s > 0 for s in sites)
    seen = set()
    edges = []
    for a, b, c in recipe["groups"]:
        assert all(type(v) is int for v in (a, b, c))
        assert a < b and (not c or b < c)
        g = [a, b, c] if c else [a, b]
        assert set(g) <= sites and not seen.intersection(g)
        seen.update(g)
        edges.extend([i, j, 4 - len(g)] for i, j in combinations(g, 2))
    other = check_groups(rows, sites, edges)
    kept = project(rows, sites)
    layers = pack(kept, 12)
    n, _, picks, left, digest = summarize(kept, layers)
    verdict = subprocess.run(
        [checker],
        input="".join(proof_input(kept, layers)),
        text=True,
        capture_output=True,
        check=True,
    )
    assert int(verdict.stdout) == left
    print(
        f"distinct={n} charges={picks} retained={left} complement={other} total={left + other}"
    )
    print("shell digest", digest)
    return n, left - n + 1, other


def replay_native(binary, panel, out, recipe, measured, millis=600_000):
    sites = recipe["complement"]
    selected = list(map(tuple, recipe["groups"]))
    out.mkdir()
    for case in ("startmat", "startmat-witness"):
        owner = out / case
        _, entry = stage(panel, case, owner)
        h, records = certify(
            binary,
            owner,
            witness=bool(entry["witness"]),
            limits=(*LIMITS[:2], millis),
            plan=shell_plan(sites, selected),
        )
        check_shell(h, records, sites, selected, *measured)
        for field in ("observations_sha256", "reference_sha256"):
            assert h[field] == entry["identity"][field]
        assert h["witness_pin_available"] == bool(entry["witness"])
        if entry["witness"]:
            assert (
                h["witness_sha256"]
                == entry["native"]["result"]["header"]["witness_sha256"]
            )
        assert h["actual_ua"] == 1 and h["upper_bound"] == (
            59420 if entry["witness"] else 59423
        )
        print(case, h["lower_bound"], h["upper_bound"], h["work"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--panel", type=Path, default=PANEL)
    parser.add_argument(
        "--check", type=Path, required=True, help="compiled check_shells.cpp"
    )
    parser.add_argument(
        "--binary", type=Path, help="also generate and replay two native receipts"
    )
    parser.add_argument("--out", type=Path, help="fresh native results directory")
    parser.add_argument(
        "--millis", type=int, default=600_000, help="per-command native deadline"
    )
    parser.add_argument(
        "--proof", type=Path, default=Path(__file__).with_name("projection.json")
    )
    parser.add_argument(
        "--discover", action="store_true", help="rebuild the saved partition and groups"
    )
    parser.add_argument(
        "--ablations",
        action="store_true",
        help="also check intermediate and control partitions",
    )
    args = parser.parse_args()
    if bool(args.binary) != bool(args.out):
        parser.error("--binary and --out are used together")
    start = monotonic()
    src, _, _, entry = inputs(args.panel, "startmat")
    header, _, rows, old = panel_case(src.parent)
    assert header["observations_sha256"] == entry["identity"]["observations_sha256"]
    assert len(rows) == 33040 and () in rows and len(old) == 6105
    recipe = json.loads(args.proof.read_text())
    if args.discover or args.ablations:
        checker = args.check.resolve(strict=True) if args.ablations else None
        if checker:
            sites = set(proposal(args.panel)[0])
            print("repack the original 7,157 sites", flush=True)
            check(
                rows,
                {"complement": sorted(sites), "groups": groups(rows, sites)},
                checker,
            )
        sites = discover(rows, old, checker)
        assert sorted(sites) == recipe["complement"]
        assert groups(rows, sites) == recipe["groups"]
        print("reconstructed recipe after", round(monotonic() - start, 2), "s")
    measured = check(rows, recipe, args.check.resolve(strict=True))
    assert measured[0] - 1 + sum(measured[1:]) == recipe["lower"]
    if args.binary:
        replay_native(
            args.binary.resolve(strict=True),
            args.panel,
            args.out,
            recipe,
            measured,
            args.millis,
        )
    print("total seconds", round(monotonic() - start, 2))


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    main()
