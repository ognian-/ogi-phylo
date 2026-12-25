"""Cross-check every portfolio operation by enumerating a seven-tip language."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from b21_distance_literal import clades, trees
from b25_enrich_report import tsv
from b27_enrich_report import rows
from b34_enrich_literal import fixture


def verify(x, check):
    # Every missing cherry is controlled by one permission. Enumerate
    # directly, then compare the permission chart on the same portfolios.
    mandatory = 48
    edges = [m for m in range(128) if m.bit_count()==2 and m!=mandatory]
    bonus = (1, 3, 6, 9)
    offers = []
    # Each stream has its panel's common prefix, an arm-specific
    # right and a right shared by just two arms. Include one instance
    # of a repeated grant across the two sides of a purchase.
    for stream in range(32):
        side = 10*(stream//16)
        panel, arm = divmod(stream%16, 4)
        early = [edges[side+4+arm]]
        if stream == 31:
            early.append(edges[8])
        offers.append(([edges[side+panel]], early, [edges[side+8+(panel+arm)%2]]))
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
        keys = [4*i+j for j in range(4)] + [16+4*i+j for j in range(4)]
        panels.append(keys)
        for cumulative in range(1+bool(i)):
            batch = panels if cumulative else [keys]
            menus, fixed = [], []
            for k, key in enumerate(keys):
                arm, side = bonus[k%4], int(k>=4)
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
            for j in range(4):
                for k in range(4, 8):
                    stage, arm = 1+cumulative, 10*bonus[j]+bonus[k-4]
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
    assert len(counts) == len(control) == 168 and len(cross) == 112 and len(prefixes) == 14
    assert any(r[4] for r in cross) and any(r[7] for r in cross)
    assert any(r[-1] < a[-1] for r, a in zip(control, counts))
    for k in range(8):
        rem = set.union(*(pooled[j] for j in range(8) if j!=k))
        n = len(winners(rem))
        assert n < len(population)
        removed.append([6 if k<4 else 7, bonus[k%4], len(rem), n, len(edges)-len(rem),
                        len(population)-n])
    diversity = []
    high = pooled[3, 7]
    h = winners(high)
    for k in range(3):
        other = pooled[k, k+4]
        o, total = winners(other), winners(high | other)
        assert h & o == winners(high & other)
        diversity.append([99, 11*bonus[k], len(high & other), len(other-high), len((h & o)-old),
                          len(h-o), len(o-h), len(total-(h | o)), len(total-h), len(total-o), len(total)])
    assert all(min(r[4:]) > 0 for r in diversity)
    records = [
        ("diversity", "base alternative shared_rights added_rights shared_gain base_only other_only "
         "recombination added_gain reverse_gain union_count", diversity),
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
