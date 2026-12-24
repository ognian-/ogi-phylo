"""Cross-check every portfolio operation by enumerating a seven-tip language."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from b21_distance_literal import clades, trees
from b25_enrich_report import tsv
from b27_enrich_report import rows


def fixture(work, offers):
    # The reader expects 297 tips. Join each extra tip in a fixed order
    # above the variable seven-tip tree so that it contributes no choices.
    chart, ids, counts = [], {}, {}

    def add(mask, splits):
        edges = [(ids[a], ids[b]) for a, b in splits]
        ways = sum(counts[a]*counts[b] for a, b in splits) or 1
        counts[mask] = ways
        ids[mask] = len(chart)
        chart.append([ids[mask], format(mask, "x"), ways,
                      ",".join(f"{a}/{b}" for a, b in edges) or "-"])

    for mask in range(1, 128):
        add(mask, [(a, mask^a) for a in range(1, mask) if not a & ~mask and a < (mask^a)])
    for i in range(7, 297):
        add(1 << i, [])
        add((2 << i)-1, [((1 << i)-1, 1 << i)])
    tsv(work, "grammar.tsv", "state mask named_count children", chart, False)
    ids = {}
    packets, draws = [], []
    first = 0
    for stream, (prefix, matched_tail, remainder) in enumerate(offers):
        k = len(packets)
        # Repeated offers must never consume a second permission.
        for start, batch in ((49990, prefix + prefix[:1]), (50000, matched_tail), (500000, remainder)):
            for offset, right in enumerate(batch):
                packets.append((0, first+start+offset, ids.setdefault(right, len(ids)+1), 0, 1))
        attempts = 510000
        draws.append([stream, 0, 0, first, attempts, len(packets)-k, 0])
        first += attempts
    tsv(work, "draws.tsv", "stream seed arm first_probe draws neutral paid", draws, False)
    tsv(work, "packets.tsv", "source probe lower upper proxy", packets, False)
    tsv(work, "claims.tsv", "parent left right",
        [(format(r, "x"), format(r & -r, "x"), format(r & (r-1), "x")) for r in ids], False)


def verify(x, check):
    # Every missing cherry is controlled by one permission. Enumerate
    # directly, then compare the permission chart on the same portfolios.
    mandatory = 48
    edges = [m for m in range(128) if m.bit_count()==2 and m!=mandatory]
    offers = []
    for k, edge in enumerate(edges):
        first = [edges[0 if k < 12 else 12]]
        early, late = ([], [edge]) if k % 3 == 2 else ([edge], [])
        if k == 19:
            early.append(edges[2])
        offers.append((first, early, late))
    population = [{m for m in clades(t)[1] if m.bit_count() == 2} - {mandatory}
                  for t in trees(range(7))]
    assert len(population) == 10395

    def winners(rights):
        return {i for i, need in enumerate(population) if need <= rights}

    old = winners(set())
    counts, control, prefixes, cross, removed = [], [], [], [], []

    def advance(stage, i, arm, stream, current, granted, cut):
        after = current | granted
        previous, value, matched = len(winners(current)), len(winners(after)), len(winners(cut))
        counts.append([stage, i, arm, stream, len(current), len(granted), len(after-current),
                       len(after), previous, value-previous, value])
        control.append([stage, i, arm, len(cut), matched-len(old), matched])
        return after

    panels = []
    pooled = {}
    for i in range(4):
        keys = [3*i+j for j in range(3)] + [12+2*i+j for j in range(2)]
        panels.append(keys)
        for cumulative in range(1+bool(i)):
            batch = panels if cumulative else [keys]
            menus, fixed = [], []
            for k, key in enumerate(keys):
                arm, side = 1+(k if k<3 else k-3), int(k>=3)
                stage = ((0, 5), (6, 7))[cumulative][side]
                cut = {r for p in batch for span in offers[p[k]][:2] for r in span}
                grant = {r for part in offers[key] for r in part}
                current = pooled.get(k, set()) if cumulative else set()
                after = advance(stage, i, arm, key, current, grant, cut)
                if cumulative or i == 0:
                    pooled[k] = after
                menus.append(after)
                fixed.append(cut)
                if arm == 1:
                    trunk = {r for p in batch for r in offers[p[k]][0]}
                    n = len(winners(trunk))
                    prefixes.append([stage, i, len(trunk), n-len(old), n])
            for j in range(3):
                for k in (3, 4):
                    stage, arm = 1+cumulative, 10*(j+1)+k-2
                    left, right = menus[j], menus[k]
                    if cumulative:
                        current = pooled[j, k]
                        grant = {r for key in (keys[j], keys[k]) for part in offers[key] for r in part}
                    else:
                        current, grant = left, right
                    after = advance(stage, i, arm, keys[k], current, grant, fixed[j] | fixed[k])
                    if cumulative or i == 0:
                        pooled[j, k] = after
                    a, b, all_winners = winners(left), winners(right), winners(after)
                    assert left | right == after and a & b == winners(left & right)
                    cross.append([stage, i, arm, len(left & right), len((a & b)-old), len(a-b),
                                  len(b-a), len(all_winners-(a | b)), len(all_winners-a)])
    assert len(counts) == len(control) == 77 and len(cross) == 42 and len(prefixes) == 14
    assert any(r[4] for r in cross) and any(r[7] for r in cross)
    assert any(r[-1] < a[-1] for r, a in zip(control, counts))
    for k in range(5):
        rem = set.union(*(pooled[j] for j in range(5) if j!=k))
        n = len(winners(rem))
        assert n < len(population)
        removed.append([6 if k<3 else 7, k+1 if k<3 else k-2, len(rem), n, len(edges)-len(rem),
                        len(population)-n])
    records = [
        ("counts", "stage panel arm stream prior_rights offered added rights prior gain count", counts),
        ("control", "stage panel arm rights gain count", control),
        ("prefix", "stage panel rights gain count", prefixes),
        ("cross", "stage panel arm shared_rights shared_gain first_only second_only recombination gain", cross),
        ("removed", "stage arm rights count removed_rights lost", removed),
    ]
    if not check:
        with TemporaryDirectory() as name:
            folder = Path(name)
            fixture(folder, offers)
            subprocess.run([x/"market", str(len(old)), folder/"grammar.tsv",
                            str(len(population)), name+"/"], check=True)
            for tag, header, target in records:
                found = rows(folder, tag+".tsv")
                assert list(found[0]) == header.split()
                assert [list(r.values()) for r in found] == target, tag
    for tag, header, target in records:
        tsv(x, "literal-"+tag+".tsv", header, target, check)
