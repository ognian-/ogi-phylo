"""Cross-check every portfolio operation by enumerating a six-tip language."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from b21_distance_literal import clades, trees
from b25_enrich_report import tsv
from b27_enrich_report import rows


def fixture(work, offers):
    # The reader expects 297 tips. Join each extra tip in a fixed order
    # above the variable six-tip tree so that it contributes no choices.
    chart, ids, counts = [], {}, {}

    def add(mask, splits):
        edges = [(ids[a], ids[b]) for a, b in splits]
        ways = sum(counts[a]*counts[b] for a, b in splits) or 1
        counts[mask] = ways
        ids[mask] = len(chart)
        chart.append([ids[mask], format(mask, "x"), ways,
                      ",".join(f"{a}/{b}" for a, b in edges) or "-"])

    for mask in range(1, 64):
        add(mask, [(a, mask^a) for a in range(1, mask) if not a & ~mask and a < (mask^a)])
    for i in range(6, 297):
        add(1 << i, [])
        add((2 << i)-1, [((1 << i)-1, 1 << i)])
    tsv(work, "grammar.tsv", "state mask named_count children", chart, False)
    ids = {}
    packets, draws = [], []
    for stream, rights in enumerate(offers):
        k = len(packets)
        # Repeated offers must never consume a second permission.
        for r in rights + rights[:1]:
            packets.append((0, len(packets), ids.setdefault(r, len(ids)+1), 0, 1))
        draws.append([stream, 0, 0, k, len(packets)-k, len(packets)-k, 0])
    tsv(work, "draws.tsv", "stream seed arm first_probe draws neutral paid", draws, False)
    tsv(work, "packets.tsv", "source probe lower upper proxy", packets, False)
    tsv(work, "claims.tsv", "parent left right",
        [(format(r, "x"), format(r & -r, "x"), format(r & (r-1), "x")) for r in ids], False)


def verify(x, check):
    # Each new permission enables one more cherry. At least one pair
    # of disjoint cherries requires joining two different portfolios.
    offers = [[5], [10], [17], [34], [3, 36], [12, 36], [9, 24], [18, 24],
              [33], [20], [6], [40]]
    mandatory = 48
    population = [{m for m in clades(t)[1] if m.bit_count() == 2} - {mandatory}
                  for t in trees(range(6))]
    assert len(population) == 945

    def winners(rights):
        return {i for i, need in enumerate(population) if need <= rights}

    counts, overlaps = [], []

    def advance(stage, panel, arm, current):
        k = panel if not stage else 4+2*panel+arm
        granted = set(offers[k])
        nxt = current | granted
        previous, after = len(winners(current)), len(winners(nxt))
        counts.append([stage, panel, arm, k, len(current), len(granted), len(nxt-current),
                       len(nxt), previous, after-previous, after])
        return nxt

    base = set()
    for i in range(4):
        base = advance(0, i, 1, base)

    def compare(stage, panel, p, y):
        left, right, pool = winners(p), winners(y), winners(p | y)
        assert left & right == winners(p & y)
        overlaps.append([stage, panel, len((p & y)-base), len((p | y)-base),
                         len((left & right)-winners(base)), len(left-right), len(right-left),
                         len(pool-(left | right)), len(pool)])

    for i in range(4):
        p, y = advance(1, i, 0, base), advance(1, i, 1, base)
        compare(1, i, p, y)
        if i:
            a, b = advance(2, i, 0, a), advance(2, i, 1, b)
            compare(2, i, a, b)
        else:
            a, b = p, y
    assert overlaps[-1][-1] == len(population) and min(overlaps[0][4:8]) > 0
    if not check:
        with TemporaryDirectory() as name:
            folder = Path(name)
            fixture(folder, offers)
            subprocess.run([x/"market", str(len(winners(set()))), folder/"grammar.tsv",
                            str(len(population)), name+"/"], check=True)
            assert [list(r.values()) for r in rows(folder, "counts.tsv")] == counts
            assert [list(r.values()) for r in rows(folder, "overlap.tsv")] == overlaps
    tsv(x, "literal.tsv", "stage panel shared_rights union_rights shared_gain p_only y_only "
        "recombination union_count", overlaps, check)
