"""Fit once from B30 observations and reproduce the locked selector thereafter."""
import hashlib
from collections import defaultdict
from pathlib import Path
from statistics import median

from b29_reply_verify import emit, key_table, rows

PANELS = ('historical', 'ambiguous', 'unpaid', 'heldout', 'dense')
CHANNELS = ('counts', *PANELS)
METHODS = ('direct', 'proof', 'vectors', 'guard')
HARDWARE = ('direct', 'scan')
BREAKS = (2, 8, 32, 128, 512, 2048)
PPM = 1_000_000
FROZEN = ('calibration', 'fit', 'policy', 'commit')
FIELDS = ('stage panel edges method active median_ns paired_ppm pair_wins pairs').split()


def options(panel):
    return HARDWARE if panel == 'counts' else METHODS


def observations(path):
    trials = key_table(path / 'trials.tsv', 'stage', 'panel', 'round', 'method')
    times = key_table(path / 'time.tsv', 'stage', 'part', 'method')
    detail = key_table(path / 'invalid.tsv', 'stage', 'panel')
    limits = list(rows(path / 'flow.tsv'))
    assert len(limits) in (15, 37)
    assert all(v['cpu_ns'] > 0 for v in times.values())
    schedule = [(r['stage'], r['method']) for r in rows(path / 'work.tsv')]
    for serial, flow in enumerate(limits, 1):
        stage = flow['stage']
        n = int(flow['edges'])
        assert n > 0
        methods = ('full', 'scan') if serial % 2 else ('scan', 'full')
        assert [m for name, m in schedule if name == stage] == list(methods)
        for panel in CHANNELS:
            clocks = defaultdict(list)
            if panel == 'counts':
                active = 1
                for m, k in zip(HARDWARE, ('full', 'scan'), strict=True):
                    clocks[m].append(times[stage, panel, k]['cpu_ns'])
            else:
                active = int(detail[stage, panel]['active'] > 0)
                for m in METHODS:
                    for j in range(8):
                        t = trials.pop((stage, panel, str(j), m))
                        slot = t['position']
                        assert 0 <= slot < 4 and METHODS[(serial + PANELS.index(panel) + slot + j) % 4] == m
                        assert min(t['compute_ns'], t['dispose_ns']) > 0
                        clocks[m].append(t['compute_ns'] + t['dispose_ns'])
            for m, times_ns in clocks.items():
                direct = clocks['direct']
                ratio = round(PPM * median(a / b for a, b in zip(times_ns, direct, strict=True)))
                wins = sum(a < b for a, b in zip(times_ns, direct, strict=True))
                yield [stage, panel, n, m, active, round(median(times_ns)), ratio, wins, len(direct)]
    assert not trials


def fit(source):
    scores = defaultdict(dict)
    sizes = {}
    seen = set()
    for item in rows(source):
        stage, panel, method = (item[k] for k in ('stage', 'panel', 'method'))
        assert panel in CHANNELS and method in options(panel)
        assert (stage, panel, method) not in seen
        seen.add((stage, panel, method))
        edges = int(item['edges'])
        assert edges == sizes.setdefault(stage, edges) > 0
        if item['active'] == '0':
            assert (stage, panel) == ('union', 'unpaid')
            continue
        assert item['active'] == '1'
        ratio = int(item['paired_ppm'])
        assert ratio > 0 and (method != 'direct' or ratio == PPM)
        scores[panel].setdefault(stage, {})[method] = min(ratio, 2 * PPM)
    assert len(sizes) == 15 and len(seen) == len(sizes) * sum(len(options(p)) for p in CHANNELS)
    summary, selected = [], []
    for panel in CHANNELS:
        methods = options(panel)
        costs = scores[panel]
        n = len(costs)

        def evaluate(cut, first, last):
            small = sum(sizes[s] <= cut for s in costs)
            if cut and min(small, n-small) < 3:
                return
            raw = sum(v[first if sizes[s] <= cut else last] for s, v in costs.items())
            penalty = 20_000 * n if cut else 0
            return [panel, cut, first, last, small, n-small, raw, penalty, raw + penalty]

        candidates = [evaluate(0, k, k) for k in methods]
        for cut in BREAKS:
            pairs = [('scan', 'direct')] if panel == 'counts' else [
                (i, j) for i in methods for j in methods if i != j]
            for i, j in pairs:
                if entry := evaluate(cut, i, j):
                    candidates.append(entry)
        winner = min(candidates, key=lambda a: a[-1])
        selected.append(winner[:4])
        summary.extend([*c, int(c == winner)] for c in candidates)
    return summary, selected


def make_fit(work, check):
    summary, selected = fit(work / 'reply-calibration.tsv')
    header = 'panel cut small large'.split()
    emit(work / 'reply-policy.tsv', header, selected, check)
    emit(work / 'reply-fit.tsv', header + 'nsmall nlarge raw_ppm penalty_ppm total_ppm selected'.split(),
         summary, check)
    return {p: (cut, a, b) for p, cut, a, b in selected}


def commitment(work, check):
    src = Path(__file__).parent
    files = [work / 'protocol.txt', *(work / ('reply-' + m + '.tsv') for m in FROZEN[:-1]),
             *(src / ('b31_reply' + ext) for ext in ('.cpp', '_menus.hpp', '_policy.hpp', '_fit.py'))]
    emit(work / 'reply-commit.tsv', ['file', 'sha256'],
         ([p.name, hashlib.sha256(p.read_bytes()).hexdigest()] for p in files), check)


def freeze(work):
    """Acquisition only. A replay loads the prior measurement and derives the same plan."""
    assert not any((work / ('reply-' + name + '.tsv')).exists() for name in FROZEN)
    assert not (work / 'B31/flow.tsv').exists()
    emit(work / 'reply-calibration.tsv', FIELDS, observations(work / 'B30'), False)
    make_fit(work, False)
    commitment(work, False)


if __name__ == '__main__':
    import sys
    if not __debug__ or len(sys.argv) != 3 or sys.argv[1] != '--freeze':
        raise SystemExit('usage: b31_reply_fit.py --freeze OUTDIR')
    freeze(Path(sys.argv[2]))
