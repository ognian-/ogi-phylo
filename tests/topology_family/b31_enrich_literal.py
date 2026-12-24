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
    packets, draws, previous = [], [], []
    first = 0
    for stream, (prefix, matched_tail, remainder) in enumerate(offers):
        k = len(packets)
        # Repeated offers must never consume a second permission.
        for start, batch in ((399990, prefix + prefix[:1]), (400000, matched_tail), (500000, remainder)):
            for offset, right in enumerate(batch):
                packets.append((0, first+start+offset, ids.setdefault(right, len(ids)+1), 0, 1))
        attempts = 500000 if stream < 4 else 510000
        draws.append([stream, 0, 1 if stream < 4 else stream % 2, first, attempts, len(packets)-k, 0])
        previous.append(draws[-1].copy())
        if stream >= 4 and stream % 2 == 0:
            previous[-1][4] = 500001
        first += attempts
    tsv(work, "draws.tsv", "stream seed arm first_probe draws neutral paid", draws, False)
    (work / "previous").mkdir()
    tsv(work / "previous", "draws.tsv", "stream seed arm first_probe draws neutral paid", previous, False)
    tsv(work, "packets.tsv", "source probe lower upper proxy", packets, False)
    tsv(work, "claims.tsv", "parent left right",
        [(format(r, "x"), format(r & -r, "x"), format(r & (r-1), "x")) for r in ids], False)


def verify(x, check):
    # Every missing cherry is controlled by one permission. Enumerate
    # directly, then compare the permission chart on the same portfolios.
    offers = [([cherry], [], []) for cherry in (5, 10, 17, 34)]
    for i, batch in enumerate(([3, 36], [12, 36], [9, 24], [18, 24], [33], [20], [6], [40])):
        offers.append(([64 | (1 << (i//2))], batch, [80 + i*16] if i < 2 else []))
    # Stream four adds distinct permissions at offsets 500000 and
    # 500001. Matched, prior-budget and current cuts must all differ.
    offers[4] = ([65], [36], [80, 3])
    mandatory = 48
    population = [{m for m in clades(t)[1] if m.bit_count() == 2} - {mandatory}
                  for t in trees(range(7))]
    assert len(population) == 10395

    def winners(rights):
        return {i for i, need in enumerate(population) if need <= rights}

    counts, overlaps, control, old = [], [], [], []

    def advance(stage, panel, arm, current):
        k = panel if not stage else 4+2*panel+arm
        prefix, middle, tail = offers[k]
        granted = set(prefix if stage >= 3 else prefix + middle + tail)
        nxt = current | granted
        previous, after = len(winners(current)), len(winners(nxt))
        counts.append([stage, panel, arm, k, len(current), len(granted), len(nxt-current),
                       len(nxt), previous, after-previous, after])
        return nxt

    base = set()
    for i in range(4):
        base = advance(0, i, 1, base)

    def compare(stage, panel, prior, c, y):
        left, right, pool = winners(c), winners(y), winners(c | y)
        assert left & right == winners(c & y)
        previous = winners(prior)
        overlaps.append([stage, panel, len((c & y)-prior), len((c | y)-prior),
                         len((left & right)-previous), len(left-right), len(right-left),
                         len(pool-(left | right)), len(pool)])
        classic = c - {3}
        original = winners(classic)
        old.append([stage, panel, len(previous), len(classic-prior), len(original-previous),
                    len(original), len(c-classic), len(left-original)])
        matched_c, matched_y = c - {80, 3}, y - {96}
        left, right = winners(matched_c), winners(matched_y)
        control.append([stage, panel, len(previous), len(matched_c-prior), len(matched_y-prior),
                        len(left-previous), len(right-previous), len(left), len(right)])

    for i in range(4):
        shared = advance(3, i, 0, base)
        c, y = advance(1, i, 0, base), advance(1, i, 1, base)
        compare(1, i, shared, c, y)
        if i:
            pooled = advance(4, i, 0, pooled)
            a, b = advance(2, i, 0, a), advance(2, i, 1, b)
            compare(2, i, pooled, a, b)
        else:
            pooled, a, b = shared, c, y
    assert overlaps[-1][-1] == len(population) and min(overlaps[0][4:8]) > 0
    if not check:
        with TemporaryDirectory() as name:
            folder = Path(name)
            fixture(folder, offers)
            subprocess.run([x/"market", str(len(winners(set()))), folder/"grammar.tsv",
                            str(len(population)), name+"/"], check=True)
            assert [list(r.values()) for r in rows(folder, "counts.tsv")] == counts
            assert [list(r.values()) for r in rows(folder, "overlap.tsv")] == overlaps
            assert [list(r.values()) for r in rows(folder, "control.tsv")] == control
            assert [list(r.values()) for r in rows(folder, "previous.tsv")] == old
    tsv(x, "literal.tsv", "stage panel shared_rights union_rights shared_gain c_only y_only "
        "recombination union_count", overlaps, check)
