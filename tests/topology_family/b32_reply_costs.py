"""Live quoting, screening, disposal and counted product work are distinct."""
from statistics import median

from b29_reply_verify import emit, key_table, rows
from b30_reply_verify import REASONS


METHODS = ('all-proof', 'all-guard', 'direct', 'proof', 'guard', 'screen')
CLOCK = ('filter_ns', 'live_ns', 'reserve_ns', 'other_ns', 'dispose_ns')


def method_checks(scores, menu, fresh, change, effect):
    retired = effect['retired_zero'] + effect['retired_one']
    assert change['menu_change'] == retired + effect['thinned']
    assert menu['active'] == effect['stable'] + effect['thinned']
    assert menu['active'] + retired + change['vacant'] == menu['markets']
    assert effect['untied'] + menu['tied_markets'] == menu['active']
    assert effect['rectangle'] + effect['negative'] <= effect['untied']
    assert scores['guard']['held'] <= effect['same_paid']-effect['stale']
    for name in METHODS:
        v = scores[name]
        stock = name.startswith('all-')
        assert v['scans'] == (0 if stock else effect['scans'])
        assert sum(v[k] for k in REASONS) == menu['markets' if stock else 'active']
        assert v['dots'] + v['held_cells'] == fresh['cells'] == menu['contacts']
        if name.endswith('guard'):
            assert v['held'] <= v['unchanged']
            assert v['paid_checks'] >= menu['active']
            assert v['singles'] <= fresh['singles'] and v['terms'] <= fresh['terms']
            assert v['vacant_held'] == (change['vacant'] if stock else 0)
        else:
            assert v['singles'] == fresh['singles'] and v['terms'] == fresh['terms']
            assert all(not v[k] for k in ('held', 'held_cells', 'vacant_held', 'paid_checks', 'role_probes'))
        if name in ('screen', 'direct'):
            assert v['refresh'] == menu['active']
            assert not v['state_tests'] and not v['price_tests']
        else:
            for k in REASONS:
                expected = change[k]
                if not stock and k == 'menu_change':
                    expected -= retired
                if not stock and k == 'vacant':
                    expected = 0
                assert v[k] == expected
        if name == 'screen':
            assert v['flat'] == effect['rectangle']
            assert v['negative'] == effect['negative']
            assert v['comparisons'] == effect['comparisons']
        else:
            assert not v['flat'] and not v['negative'] and not v['comparisons']
    for name in 'proof', 'guard':
        for k in 'terms', 'singles', 'dots', 'held', 'held_cells', 'state_tests', 'price_tests':
            assert scores[name][k] == scores['all-'+name][k]


def group(stage):
    if stage in ('repeat', 'union'):
        return stage
    if stage in ('one', 'joint', 'follow'):
        return 'purchase'
    if stage.startswith(('A', 'double')):
        return 'small'
    if stage.endswith('-all') or stage == 'base':
        return 'pooled'
    return 'paired'


def report(work, charts, check):
    results, raw = [], []
    for chart in charts:
        source = work/chart
        times = key_table(source/'time.tsv', 'stage', 'part', 'method')
        trials = key_table(source/'trials.tsv', 'stage', 'round', 'method')
        for index, row in enumerate(rows(source/'flow.tsv'), 1):
            stage = row['stage']
            clocks = {}
            totals = {}
            for name in METHODS:
                runs = []
                for i in range(len(METHODS)):
                    r = trials.pop((stage, str(i), name))
                    pos = r.pop('position')
                    assert 0 <= pos < len(METHODS) and METHODS[(i+pos+index) % len(METHODS)] == name
                    assert r.keys() == set(CLOCK) and min(r.values()) >= 0
                    assert r['other_ns'] > 0 and r['dispose_ns'] > 0
                    for part in CLOCK[:3]:
                        assert (r[part] == 0) == name.startswith('all-')
                    raw.append([chart, stage, i, pos, name, *[r[k] for k in CLOCK]])
                    runs.append(r)
                clocks[name] = {k: [r[k] for r in runs] for k in CLOCK}
                totals[name] = [sum(r.values()) for r in runs]
            activation, full, scan = (times[stage, 'counts', m]['cpu_ns'] for m in ('activate', 'full', 'scan'))
            for name in METHODS:
                def ratios(numerator, denominator):
                    pairs = list(zip(numerator, denominator, strict=True))
                    return [round(1e6*median(a/b for a, b in pairs)), sum(a < b for a, b in pairs)]
                local = [] if name.startswith('all-') else ratios(clocks[name]['live_ns'], clocks['proof']['live_ns'])
                results.append([chart, stage, group(stage), name,
                                *(round(median(clocks[name][k])) for k in CLOCK),
                                round(median(totals[name])), *(local or ('-', '-')),
                                *ratios(totals[name], totals['all-guard']),
                                *ratios(totals[name], totals['proof']),
                                *ratios(totals[name], totals['direct']), activation, full, scan])
        assert not trials
    emit(work/'reply-observations.tsv', ['chart', 'stage', 'round', 'position', 'method', *CLOCK], raw, check)
    emit(work/'reply-costs.tsv', ['chart', 'stage', 'group', 'method', *CLOCK,
         *('total_ns live_vs_proof_ppm live_wins_vs_proof vs_stock_guard_ppm wins_vs_stock_guard '
           'vs_proof_ppm wins_vs_proof vs_direct_ppm wins_vs_direct activation_ns full_ns scan_ns').split()],
         results, check)
