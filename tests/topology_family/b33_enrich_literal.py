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
        attempts = 500000 if stream < 4 else 510000
        draws.append([stream, 0, 0, first, attempts, len(packets)-k, 0])
        first += attempts
    tsv(work, "draws.tsv", "stream seed arm first_probe draws neutral paid", draws, False)
    tsv(work, "packets.tsv", "source probe lower upper proxy", packets, False)
    tsv(work, "claims.tsv", "parent left right",
        [(format(r, "x"), format(r & -r, "x"), format(r & (r-1), "x")) for r in ids], False)


def verify(x, check):
    # Every missing cherry is controlled by one permission. Enumerate
    # directly, then compare the permission chart on the same portfolios.
    offers = [([cherry], [], []) for cherry in (5, 10, 17, 34)]
    for i, row in enumerate(((3, 12, 36, 24), (9, 18, 36, 24), (33, 20, 80, 96), (6, 40, 36, 24))):
        for arm, cherry in enumerate(row):
            cutoff = [] if i == 2 else [cherry]
            if arm == 0:
                cutoff += offers[i][0]
            offers.append(([64 | (1 << i)], cutoff, [cherry] if i == 2 else []))
    mandatory = 48
    population = [{m for m in clades(t)[1] if m.bit_count() == 2} - {mandatory}
                  for t in trees(range(7))]
    assert len(population) == 10395

    def winners(rights):
        return {i for i, need in enumerate(population) if need <= rights}

    counts, overlaps, control, cross = [], [], [], []

    def advance(stage, panel, arm, current, granted):
        k = panel if stage in (0, 6) else 4+4*panel+arm
        nxt = current | granted
        previous, after = len(winners(current)), len(winners(nxt))
        counts.append([stage, panel, arm, k, len(current), len(granted), len(nxt-current),
                       len(nxt), previous, after-previous, after])
        return nxt

    def compare(stage, panel, first, pair, solo, fixed):
        c, y = pair[:2]
        left, right, pool = winners(c), winners(y), winners(c | y)
        assert left & right == winners(c & y)
        previous = winners(first)
        overlaps.append([stage, panel, len((c & y)-first), len((c | y)-first),
                         len((left & right)-previous), len(left-right), len(right-left),
                         len(pool-(left | right)), len(pool)])
        for arm in range(4):
            cut = winners(fixed[arm])
            control.append([stage, panel, arm, len(previous), len(fixed[arm]-first),
                            len(cut-previous), len(cut)])
            second = winners(solo[arm])
            both = winners(pair[arm])
            cross.append([stage, panel, arm, len(first & solo[arm]), len((previous & second)-winners(set())),
                          len(previous-second), len(second-previous), len(both-(previous | second)),
                          len(both-previous)])

    origin = set()
    for i in range(4):
        first = advance(0, i, 1, origin, set(offers[i][0]))
        k = 4+4*i
        trunk = advance(3, i, 0, first, set(offers[k][0]))
        pair, solo, fixed = [], [], []
        for arm in range(4):
            prefix, batch, after = offers[k+arm]
            grant = set(prefix+batch+after)
            pair.append(advance(1, i, arm, first, grant))
            solo.append(advance(5, i, arm, origin, grant))
            fixed.append(first | set(prefix+batch))
        compare(1, i, first, pair, solo, fixed)
        if not i:
            paid, shared, combo, singles, matched = first, trunk, pair, solo, fixed
            continue
        paid = advance(6, i, 1, paid, first)
        shared = advance(4, i, 0, shared, trunk)
        for arm in range(4):
            combo[arm] = advance(2, i, arm, combo[arm], pair[arm])
            singles[arm] = advance(7, i, arm, singles[arm], solo[arm])
            matched[arm] |= fixed[arm]
        compare(2, i, paid, combo, singles, matched)

    union = set.union(*combo)
    assert len(winners(union)) == len(population) and min(overlaps[0][4:8]) > 0
    removed = []
    for arm in range(4):
        remaining = set.union(*(u for j,u in enumerate(combo) if arm != j))
        kept = len(winners(remaining))
        removed.append([arm, len(remaining), kept, len(union-remaining), len(population)-kept])
        assert kept < len(population)
    assert any(r[4] for r in cross) and any(r[7] for r in cross)
    if not check:
        with TemporaryDirectory() as name:
            folder = Path(name)
            fixture(folder, offers)
            subprocess.run([x/"market", str(len(winners(set()))), folder/"grammar.tsv",
                            str(len(population)), name+"/"], check=True)
            assert [list(r.values()) for r in rows(folder, "counts.tsv")] == counts
            assert [list(r.values()) for r in rows(folder, "overlap.tsv")] == overlaps
            assert [list(r.values()) for r in rows(folder, "control.tsv")] == control
            assert [list(r.values()) for r in rows(folder, "cross.tsv")] == cross
            assert [list(r.values()) for r in rows(folder, "removed.tsv")] == removed
    tsv(x, "literal-removed.tsv", "arm rights count removed_rights lost", removed, check)
    tsv(x, "literal.tsv", "stage panel shared_rights union_rights shared_gain c_only y_only "
        "recombination union_count", overlaps, check)
    tsv(x, "literal-cross.tsv", "stage panel arm shared_rights shared_gain first_only second_only "
        "recombination gain", cross, check)
