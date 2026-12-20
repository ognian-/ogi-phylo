"""Replay checked literals and independently reconstruct every probe ranking."""

import os
import sys
from collections import Counter, defaultdict
from fractions import Fraction
from functools import lru_cache
from hashlib import sha256
from itertools import combinations
from math import prod
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests/topology_family"))
from campaign import check, data, original, replay, table


@lru_cache(maxsize=16384)
def squares(width, pairs):
    """Direct inclusion-exclusion over all compatible positive pair sets."""
    cells = Counter()
    for k in range(len(pairs) + 1):
        for positive in combinations(pairs, k):
            if len(set().union(*positive)) != 2 * k:
                continue
            trees = prod(range(3, 2 * (width - k) - 2, 2))
            for j in range(k + 1):
                for cell in combinations(positive, j):
                    cells[cell] += (-1) ** (k - j) * trees
    return sum(size * size for size in cells.values())


def nominations(path, mode):
    graph = replay.native(path)
    edges, events, kids = {}, Counter(), defaultdict(list)
    for parent, _, child, mutations in graph.edges:
        kids[parent].append(child)
        edges[child] = [site for site, _ in mutations]
        events.update(edges[child])
    ua, = graph.names.keys() - edges.keys()
    root, = kids[ua]
    blocks, owners, order = defaultdict(list), {root: root}, [root]
    for parent in order:
        for child in kids[parent]:
            order.append(child)
            if not kids[child] or edges[child]:
                blocks[owners[parent]].append(child)
                owners[child] = child
            else:
                owners[child] = owners[parent]
    least = {}
    for node in reversed(order):
        least[node] = min((least[c] for c in kids[node]), default=graph.names[node])
    candidates = [(r, x, y) for r, group in blocks.items() if len(group) > 2
                  for x, y in combinations(sorted(group, key=least.get), 2)]
    candidates.sort(key=lambda t: (least[t[1]], least[t[2]]))
    count = len(candidates)
    selected = defaultdict(tuple)

    def priority(t):
        r, x, y = t
        b = len(blocks[r])
        if mode == "lexical":
            return 0
        if mode == "marginal":
            return b
        prior = selected[r]
        return Fraction(squares(b, prior + ((x, y),)), squares(b, prior))

    weights = bytearray(len(graph.reference))
    for i in range(min(count, 8)):
        r, x, y = min(candidates, key=priority)
        candidates.remove((r, x, y))
        selected[r] += ((x, y),)
        for site in edges[x] + edges[y]:
            if events[site] > 1:
                weights[site - 1] |= 128 >> i
    fingerprint = 14695981039346656037
    for value in weights:
        fingerprint = (fingerprint ^ value) * 1099511628211 % (1 << 64)
    return count, min(count, 8), sum(map(bool, weights)), fingerprint


def audit(root, tags):
    limit = int(os.environ.get("A3_FOUNDER_WORK", 50_000_000))
    check(1 <= limit <= 50_000_000, "invalid founder allowance")
    for tag in tags:
        pin = None
        for seed in ("original", "71", "181", "293", "409"):
            pair = root / tag / seed
            tree = pair / ("original/source.pb" if seed == "original" else "draw/sample.pb")
            before = original(tree)
            pin = pin or before[:2]
            for mode in ("original", "shadow", "lexical", "marginal", "conditional"):
                folder = pair / mode
                result = data(folder / "RESULT.json")
                check(tree.read_bytes() == (folder / "source.pb").read_bytes(), "changed start")
                after = original(folder / "witness.pb")
                check(pin == before[:2] == after[:2] ==
                      (result["reference_sha256"], result["observations_sha256"]), "changed observations")
                check(after[2:] == (result["upper_bound"], result["actual_UA"])
                      and after[2] <= before[2], "wrong score")
                t = result["trajectory"]
                check(t["literal_start"] and t["work_limit"] == limit and
                      t.get("probe_guide", "original") == mode, "settings")
                events = result["founders"]["events"]
                work = 0
                for e in events:
                    work += e["work"] + e["publication_work"] + e["selection_work"]
                    check(work == e["work_at"], "work ledger")
                    if mode == "original" or e["kind"] not in ("indexed", "current", "wide") or (
                            e["stop"] == "probe_limit" and not e["work"]):
                        continue
                    parent, = e["parents"]
                    expected = nominations(folder / events[parent]["path"], mode)
                    check(expected == (e["probe_candidates"], e["probes"], e["probe_sites"],
                                       e["probe_fingerprint"]), f"incorrect ranking in {folder}, event {e['id']}")
                check(work == t["work"] <= limit - limit // 5 and t["audit_work"] <= limit // 5, "work cap")
                paths = sum(e.get("guided_paths", 0) for e in events)
                seeds = sum(e.get("guided_seeds", 0) for e in events)
                if mode == "shadow":
                    check(paths == seeds == 0, "shadow applied a priority")
                first = next((e for e in events if e["kind"] == "indexed"), {})
                yield [tag, seed, mode, *before[2:], *after[2:], result["stop"], limit, t["work"],
                       sum(e["selection_work"] for e in events), first.get("first_path_site", ""),
                       paths, seeds, int(t["audited"]), t["audit_work"],
                       result["wall_ns"], sha256((folder / "witness.pb").read_bytes()).hexdigest()]


if __name__ == "__main__":
    root = Path(sys.argv[1])
    results = list(audit(root, sys.argv[2:] or ("d8-cold", "d10-cold", "d7-cold", "d10")))
    table(root / "optimize.tsv", "case start mode before before_ua after after_ua stop work_limit work "
          "probe_work first_path_site guided_paths guided_seeds audited audit_work wall_ns witness_sha256", results)
    print("Verified", len(results), "optimizer runs and their probe rankings")
