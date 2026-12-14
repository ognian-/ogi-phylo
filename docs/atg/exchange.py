"""Reprice both sides of the Startmat projection. Verification needs no optimizer."""

import argparse
import json
import subprocess
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from pair_cover import find, verify
from shells import PANEL, indices, near, pack, panel_case, proof_input, summarize

SAVED = Path(__file__).with_name("exchange.json")


def project(full, sites):
    return sorted({tuple(v for v in x if v // 16 not in sites) for x in full})


def exposure(rows, layers):
    """Count the tight pairs that a one-site removal would disturb.

    No exposure estimate enters the verified floor. The chosen projection
    is reconstructed and checked independently after moving whole batches.
    """
    burden = Counter()
    alleles = defaultdict(set)
    sparse = []
    for row in rows:
        sparse.append({v // 16: v for v in row})
        for v in row:
            alleles[v // 16].add(v)
    selected = []
    for layer, picks in layers:
        labels = set(picks)
        masks = {v: layer.members[v] for v in labels}
        active = sum(masks.values())  # disjoint bitsets
        selected.append((layer.owner, masks, active))

    def charge(i, mask):
        a = sparse[i]
        for j in indices(mask):
            b = sparse[j]
            burden.update(s for s in a.keys() | b.keys() if a.get(s) != b.get(s))

    for i, bins in enumerate(near(rows, 2 * len(layers) + 1)):
        charge(i, bins[0])
        for (owner, masks, active), even, odd in zip(
            selected, bins[1::2], bins[2::2], strict=True
        ):
            if owner[i] in masks:
                charge(i, (even | (odd & active)) & ~masks[owner[i]])
            else:
                charge(i, even & active)
    return {i: (burden[i], len(v)) for i, v in alleles.items()}


def propose(full, complement):
    retained = project(full, complement)
    cost = exposure(retained, pack(retained, 12))
    pool = {i for i, (h, n) in cost.items() if h <= n}
    initial = find(full, pool | complement)
    active = {v for i, j, _ in initial for v in (i, j)}
    extra = {i for i in pool if cost[i][1] > 1 or i in active}
    final = find(full, extra | complement)
    print(f"eligible={len(pool)} chosen={len(extra)}")
    return {"sites": sorted(extra), "pairs": final}


def check_groups(full, sites, pairs):
    """Second check by explicit four-state support, independent of the sparse rank code.

    This certificate uses only disjoint pairs and triangles of incompatible sites.
    No linear programming, general cycle ranks or fractional rounding are needed.
    """
    adjacency = defaultdict(set)
    for i, j, _ in pairs:
        adjacency[i].add(j)
        adjacency[j].add(i)
    groups = {tuple(sorted({i} | n)) for i, n in adjacency.items()}
    assert sum(map(len, groups)) == len(adjacency)
    assert set(adjacency) <= sites
    assert {len(g) for g in groups} <= {2, 3}
    assert {(i, j, 4 - len(g)) for g in groups for i, j in combinations(g, 2)} == {
        tuple(p) for p in pairs
    }
    # Bits indicate observations, zero state is the reference at that column.
    bits = {i: defaultdict(int) for i in sites}
    for t, row in enumerate(full):
        for v in row:
            if v // 16 in bits:
                bits[v // 16][v % 16] |= 1 << t
    for b in bits.values():
        b[0] = ((1 << len(full)) - 1) ^ sum(b.values())
        assert b[0] and 2 <= len(b) <= 4
    for group in groups:
        for i, j in combinations(group, 2):
            # Incidence graph with m vertices needs at most m - 1 edges
            # to be a forest. Search every subset to detect a cycle.
            left, right = list(bits[i].values()), list(bits[j].values())
            assert any(
                sum(bool(x & y) for x in a for y in b) >= len(a) + len(b)
                for k in range(2, len(left) + 1)
                for a in combinations(left, k)
                for l in range(2, len(right) + 1)
                for b in combinations(right, l)
            )
    singleton = sum(len(b) - 1 for b in bits.values())
    counts = Counter(map(len, groups))
    print(
        f"complement={len(sites)} singleton={singleton} pairs={counts[2]} triangles={counts[3]}"
    )
    return singleton + counts[2] + 2 * counts[3]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--panel", type=Path, default=PANEL)
    parser.add_argument(
        "--check", type=Path, required=True, help="compiled check_shells.cpp"
    )
    parser.add_argument(
        "--discover", type=Path, help="write a fresh proposal here (needs SciPy)"
    )
    parser.add_argument("--proof", type=Path, default=SAVED)
    args = parser.parse_args()
    folder = args.panel / "startmat"
    assert sha256((folder / "source.pb").read_bytes()).hexdigest() == (
        "292f11e70b4255982cf5aa9b415d8526a73ec4cbab0357e79ee7a11686fd73f6"
    )
    header, _, full, old = panel_case(folder)
    assert header["observations_sha256"] == (
        "d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b"
    )
    assert len(full) == 33040 and () in full and len(old) == 6105
    if args.discover:
        proposal = propose(full, old)
        with args.discover.open("x") as f:
            json.dump(proposal, f)
            f.write("\n")
    proof = json.loads((args.discover or args.proof).read_text())
    extra = set(proof["sites"])
    assert sorted(extra) == proof["sites"] and not extra & old
    sites = old | extra
    pair_floor = verify(full, sites, proof["pairs"])
    group_floor = check_groups(full, sites, proof["pairs"])
    assert group_floor >= pair_floor
    kept = project(full, sites)
    layers = pack(kept, 12)
    n, _, picks, floor, digest = summarize(kept, layers)
    check = subprocess.run(
        [args.check],
        input="".join(proof_input(kept, layers)),
        text=True,
        capture_output=True,
        check=True,
    )
    assert int(check.stdout) == floor
    print(f"kept_distinct={n} shells={picks} digest={digest}")
    print(
        f"retained_floor={floor} one_round={pair_floor} group_floor={group_floor} total={floor + group_floor}"
    )


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    main()
