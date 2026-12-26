#!/usr/bin/env python3
"""Compare a fresh campaign 36, 37 or 38 acquisition to every published result.

This is a stricter, same-environment comparison than the acquisition driver's
score and frontier checks. A different solver proposal is a difference here
even if its final bounds agree. Archived runs use the exact --check instead.
"""
import argparse
import csv
import hashlib
import math
from pathlib import Path
import re
import subprocess
import tempfile
from statistics import median


# Bytes in the original one-line, absolute menu lists including the newline.
MENU_BYTES = {36: 48, 37: 47, 38: 47}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def measurement(name, field, n):
    if name.startswith(f'u{n}-') and name.endswith('-time.tsv'):
        # Includes counts at measured time cutoffs. The join cutoffs and
        # exact costs are separate records and must agree exactly.
        return any(word in field for word in ('cpu', 'wall', 'rss'))
    if name in ('d2-cost.tsv', 'd2-attempts.tsv', 'd2-native.tsv'):
        return field == 'nanoseconds'
    if name == 'd10-distance-timing.tsv':
        return field in ('wall_ns', 'cpu_ticks')
    if name == 'd10-distance-timing-summary.tsv':
        return field.endswith(('_ns', '_over_method')) or field.startswith('faster_than_')
    if name == 'd10-distance-gather.tsv':
        return field in ('minimum', 'median_ns', 'maximum')
    if name == f'b{n}-enrich-meters.tsv':
        return field == 'elapsed_ns'
    if name in {f'b{n}-reply-{part}.tsv' for part in ('cpu', 'timings', 'windows')}:
        return field.endswith(('_ns', '_ppm')) or field == 'faster'
    return bool(re.fullmatch(fr'b{n}-test-B\d+-(subset|witness)-time\.tsv', name)
                and field.endswith('_ns'))


def compare_file(base, work, name, n, fee):
    before, after = base / name, work / 'tables' / name
    require(name.endswith('.tsv'), f'{name} differs')
    left, right = (p.read_text().splitlines() for p in (before, after))
    require(left and right and left[0] == right[0] and len(left) == len(right),
            f'{name} header or row count differs')
    labels = left[0].split('\t')
    changed = 0
    for number, (a, b) in enumerate(zip(left[1:], right[1:]), 2):
        fields, values = a.split('\t'), b.split('\t')
        where = f'{name} line {number}'
        require(len(fields) == len(values) == len(labels), f'{where} has the wrong width')
        for label, x, y in zip(labels, fields, values):
            cell = f'{where} {label}'
            if measurement(name, label, n):
                if y != '-' or not label.endswith('_over_method'):
                    require(math.isfinite(float(y)) and float(y) >= 0, f'{cell} invalid measurement')
            elif ((name == f'b{n}-enrich-result.tsv' and label in ('build_work', 'verify_work'))
                  or (name == f'b{n}-enrich-meters.tsv' and label == 'work')):
                require(int(y) - int(x) == fee, f'{cell} unexpected work charge')
            elif (name == f'b{n}-enrich-pins.tsv' and fields[0] == 'result.tsv'
                  and label == 'sha256'):
                report = f'b{n}-enrich-result.tsv'
                require(x == digest(base / report) and y == digest(work / 'tables' / report),
                        f'{cell} unbound work report')
            elif (name == f'b{n}-reply-sources.tsv' and fields[0] in ('latency.tsv', 'time.tsv')
                  and label in ('bytes', 'sha256')):
                raw = work / 'large' / 'replies' / f'B{n}' / fields[0]
                expected = str(raw.stat().st_size) if label == 'bytes' else digest(raw)
                require(y == expected, f'{cell} unbound clock receipt')
            else:
                require(x == y, f'{cell} differs')
            changed += x != y
    return changed


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter='\t'))


def walk_clocks(n, work):
    """Bind the time through support to each trial and recount the deadlines."""
    def read(stem):
        return rows(work / 'tables' / f'u{n}-{stem}.tsv')

    raw = work / 'raw' / 'unified'
    build, = read('build-time')
    require([build] == rows(raw / 'catalogue.tsv'), 'catalogue clock differs')
    groups = {}
    runs = read('runs')
    times = read('time')
    require(len(times) == len(runs), 'wrong clock count')
    for r, t in zip(runs, times):
        group, region, arm = (r[k] for k in ('group', 'region', 'arm'))
        require([t] == rows(raw / group / region / arm / 'time.tsv'), 'unbound trial clock')
        for label in ('all', group) if group == 'random' else ('all', 'physical', group):
            groups.setdefault((label, arm), []).append((r, t))
    for line in read('summary-time'):
        key = line['group'], line['arm']
        clocks = [t for _, t in groups[key]]
        cpu = [int(t['support_cpu']) for t in clocks]
        for field in ('prefix_cpu', 'search_cpu', 'compile_cpu', 'cpu', 'support_cpu', 'support_wall'):
            require(int(line[field]) == sum(int(t[field]) for t in clocks), f'{key} wrong {field}')
        peak = max(int(t[k]) for t in clocks for k in ('python_rss', 'native_rss'))
        require(float(line['median_cpu']) == median(cpu) and int(line['max_cpu']) == max(cpu)
                and int(line['peak_rss']) == peak, f'{key} wrong peak or median')

    deadlines = {(v['arm'], v['setup']): v for v in read('deadline-time')}
    if n == 38:
        cuts = {(v['arm'], v['setup'], v['clock']): v for v in read('cutoffs-time')}
    for row in read('catalogue-time'):
        key = row['arm'], row['setup']
        uses, builds = int(row['loads']), int(row['builds'])
        panel = groups['all', row['arm']]
        for clock in ('cpu', 'wall'):
            unit = int(build[clock+'_ns'])*builds
            tax = (unit+uses-1)//uses if uses else 0
            elapsed = [int(t['support_'+clock])+tax*(int(r['depth']) >= 8) for r, t in panel]
            total = sum(elapsed) - uses*tax + unit
            require(total == int(row['support_'+clock]), f'{key} wrong {clock} total')
            if n == 38:
                cut = cuts[key + (clock,)]
                require(total == int(cut['cpu_wall_ns']) and tax == int(cut['cpu_wall_tax_ns']),
                        f'{key} wrong {clock} setup')
            for ms in ('100', '500', '2000', '5000'):
                limit = int(ms)*1_000_000
                done = sum(int(r['complete']) for (r, _), v in zip(panel, elapsed) if v <= limit)
                if key in deadlines:
                    require(done == int(deadlines[key][clock+ms]), f'{key} wrong {clock} at {ms} ms')
                if n == 38:
                    charged = sum(min(v, limit) for v in elapsed)
                    require(done == int(cut['cpu_wall_complete'+ms]) and
                            charged == int(cut['cpu_wall_charged'+ms]), f'{key} wrong {clock} cutoff')


def queue_clocks(n, work):
    """Check cold and prepaid queue charges and the extra chart deadlines."""
    def read(stem):
        return rows(work / 'tables' / f'u{n}-{stem}.tsv')

    costs = {(r['group'], r['region'], r['arm'], r['ceiling']): int(r['cpu_ns'])
             for r in read('queue-time')}
    trials = {}
    for r in read('steering'):
        trials.setdefault((r['arm'], r['ceiling']), []).append((r['group'], r['region']))
    for bill in read('queue-bills-time'):
        arm, limit = bill['arm'], bill['limit']
        phases = [('P', '0'), (arm, limit)]
        if bill['setup'] == 'cold' and arm != 'refund':
            phases.append(('projection', '0'))
        if arm not in ('blind', 'refund'):
            phases.extend([('restriction', '0'), (arm + '-rank', '0')])
        if arm in ('mixed', 'triple'):
            phases.append(('triple-index', '0'))
        if arm == 'mixed':
            phases.extend([('rule-rank', '0'), ('triple-rank', '0')])
        total = sum(costs[key + phase] for key in trials[arm, limit] for phase in phases)
        require(int(bill['cpu_ns']) == total, f'{arm} wrong queue time')

    if n != 38:
        return
    build, = read('build-time')
    groups = {}
    for r, t in zip(read('responses'), read('responses-time'), strict=True):
        groups.setdefault(r['mode'], []).append((int(r['depth']) >= 8, t))
    for line in read('response-deadline-time'):
        panel = groups[line['mode']]
        clock = line['clock']
        count = int(line['loads'])
        total = int(line['builds']) * int(build[clock + '_ns'])
        charge = (total + count - 1) // count if count else 0
        elapsed = [int(t[clock]) + charge * deep for deep, t in panel]
        require(int(line['cpu_or_wall_ns']) == sum(elapsed) - charge * count + total
                and int(line['rss']) == max(int(t['rss']) for _, t in panel),
                'wrong response time or peak')
        for ms in (100, 500, 2000, 5000):
            require(int(line[f'cpu_wall{ms}']) == sum(v <= ms * 1_000_000 for v in elapsed),
                    'wrong response cutoff')


def reply_clocks(n, work):
    """Bind the permission costs, paired ratios and sequence windows to both raw clocks."""
    def read(stem):
        return rows(work / 'tables' / f'b{n}-reply-{stem}.tsv')

    raw = work / 'large' / 'replies' / f'B{n}'
    times = rows(raw / 'time.tsv')
    costs = {(r['stage'], r['part'], r['method']): int(r['cpu_ns']) for r in times}
    require(len(costs) == len(times) and min(costs.values()) > 0, 'bad grant clock')
    opening = sum(costs['start', 'setup', key] for key in ('read', 'catalogue', 'streams'))
    setup = costs['start', 'setup', 'envelope']
    groups = {}
    fields = ('count_ns', 'mark_ns', 'common_ns', 'setup_ns', 'total_ns')
    for route, bill in zip(read('charges'), read('cpu'), strict=True):
        stage, method, ran = route['stage'], route['method'], route['executed']
        base = opening if stage == 'start' else 0
        tax = setup if stage == 'start' and method == 'envelope' else 0
        mark = costs[stage, 'local', 'mark'] if ran in ('demand', 'restore') else 0
        common = sum(costs[stage, 'local', k] for k in ('activate', 'filter', 'target', 'price', 'reserve'))
        parts = (costs[stage, 'counts', ran], mark, common, base + tax)
        total = sum(parts)
        ratio = total / (costs[stage, 'counts', 'full'] + common + base)
        require(tuple(int(bill[k]) for k in fields) == parts + (total,)
                and int(bill['dense_ppm']) == round(ratio * 1_000_000),
                f'{stage} {method} wrong grant charge')
        labels = [route['class']]
        if stage == 'start' or stage.startswith('P'):
            labels.append('end_to_end')
        if stage.startswith('A'):
            k = int(stage[1:])
            labels.append('through8' if k <= 8 else 'through256' if k <= 256 else 'above256')
        for label in labels:
            groups.setdefault((label, method), []).append((bill, ratio))
    for line in read('timings'):
        panel = groups.pop((line['class'], line['method']))
        ratios = [v for _, v in panel]
        require(len(panel) == int(line['changes']) and all(
                    sum(int(b[k]) for b, _ in panel) == int(line[k]) for k in fields)
                and sum(v < 1 for v in ratios) == int(line['faster'])
                and round(median(ratios) * 1_000_000) == int(line['paired_ppm']),
                'wrong grant summary')
    require(not groups, 'unreported grant clocks')

    latency = rows(raw / 'latency.tsv')
    steps = {(r['stage'], r['sequence'], r['method'], int(r['step'])): r for r in latency}
    require(len(steps) == len(latency), 'duplicate bank clock')
    windows = {}
    for line in read('windows'):
        stage, seq, method = line['stage'], line['sequence'], line['method']
        panel = [steps.pop((stage, seq, method, i)) for i in range(len(seq))]
        require(''.join(v['bank'] for v in panel) == seq, 'wrong bank sequence')
        names = ('identity', 'filter', 'target', 'mark', 'extend', 'price', 'reserve')
        parts = {k + '_ns': sum(int(v[k]) for v in panel) for k in names}
        require(all(int(v[k]) >= 0 for v in panel for k in names), 'negative bank clock')
        initial = {'dense': ('counts', 'full'), 'envelope': ('counts', 'envelope')}
        parts['initial_ns'] = costs[(stage,) + initial.get(method, ('local', 'inside'))]
        parts['activate_ns'] = costs[stage, 'local', 'activate']
        parts['setup_ns'] = setup if method == 'envelope' else 0
        parts['total_ns'] = sum(parts.values())
        if method == 'dense':
            windows[stage, seq] = parts['total_ns']
        require(all(int(line[k]) == v for k, v in parts.items()) and
                round(1_000_000 * parts['total_ns'] / windows[stage, seq]) == int(line['dense_ppm']),
                f'{stage} {method} wrong sequence charge')
    require(not steps, 'unreported sequence clocks')


def distance_clocks(work):
    """Check the rotations, medians and paired ratios against the native clocks."""
    tables = work / 'tables'
    paths = {}
    timings, gathers = {}, {}
    for r in rows(tables / 'd10-distance-timing.tsv'):
        step, method = r['step'], r['method']
        path = work / 'large' / 'distance' / r['branch'] / r['state']
        if step not in paths:
            paths[step] = rows(path / 'timing.clock')
            for g in rows(path / 'gather.clock'):
                cpu = int(g['cpu_ticks'])*10**9//int(g['hz'])
                for j in (step, 'all'):
                    for clock, value in (('wall', int(g['wall_ns'])), ('cpu', cpu)):
                        totals = gathers.setdefault((j, g['method'], clock), [0]*4)
                        totals[int(g['round'])] += value
        slot = 4*int(r['round']) + int(r['slot'])
        require(all(r[k] == v for k, v in paths[step][slot].items()), 'unbound native clock')
        cpu = int(r['cpu_ticks'])*10**9/int(r['ticks_per_second'])
        for j in (step, 'all'):
            for clock, value in (('wall', int(r['wall_ns'])), ('cpu', cpu)):
                totals = timings.setdefault((j, method, clock), [0]*8)
                if int(r['repeats']):
                    totals[int(r['round'])] += value/int(r['repeats'])
                else:
                    require(value == 0, 'nonzero clock on empty input')

    for r in rows(tables / 'd10-distance-gather.tsv'):
        values = gathers[r['step'], r['method'], r['measure']]
        require([int(r[k]) for k in ('minimum', 'median_ns', 'maximum')] ==
                [min(values), round(median(values)), max(values)], 'wrong gather summary')
    for r in rows(tables / 'd10-distance-timing-summary.tsv'):
        step, clock = r['step'], r['channel']
        values = timings[step, r['method'], clock]
        require([int(r[k]) for k in ('minimum_ns', 'median_ns', 'maximum_ns')] ==
                [round(min(values)), round(median(values)), round(max(values))], 'wrong timing summary')
        for other in ('direct', 'memo', 'strict'):
            pairs = list(zip(values, timings[step, other, clock]))
            ratios = [b/a for a, b in pairs if a and b]
            expected = f'{median(ratios):.6f}' if len(ratios) == len(pairs) else '-'
            require(r[other+'_over_method'] == expected and
                    int(r['faster_than_'+other]) == sum(a < b for a, b in pairs), 'wrong paired timing')


def compare(n, work):
    base = Path(__file__).resolve().parent / f'A{n}-B{n}'
    index = {x[66:]: x[:64] for x in (base / 'tables.sha256').read_text().splitlines()}
    require(digest(base / 'outputs.sha256') == index['outputs.sha256'], 'bad result manifest')
    published = {}
    for line in (base / 'outputs.sha256').read_text().splitlines():
        pin, name = line.split('  ', 1)
        require(name not in published and digest(base / name) == pin, f'bad published {name}')
        published[name] = pin
    found = {f.name for f in (work / 'tables').iterdir()}
    require(found == published.keys(), f'unmatched files {sorted(found ^ published.keys())}')

    menu = (work / 'large' / 'enrichment' / 'full.list').read_bytes()
    require(menu.startswith(b'/') and menu.endswith(b'/large/enrichment/packed.tsv\n')
            and menu.count(b'\n') == 1, 'unexpected menu list')
    fee = 2 * (len(menu) - MENU_BYTES[n])
    changed = []
    for name, pin in published.items():
        different = digest(work / 'tables' / name) != pin
        if different or name in (f'b{n}-enrich-result.tsv', f'b{n}-enrich-meters.tsv',
                                 f'b{n}-enrich-pins.tsv', f'b{n}-reply-sources.tsv'):
            fields = compare_file(base, work, name, n, fee)
            if different:
                require(fields, f'{name} unexpected formatting change')
                changed.append(name)
    walk_clocks(n, work)
    queue_clocks(n, work)
    reply_clocks(n, work)
    distance_clocks(work)
    identical = len(published)-len(changed)
    print(f'Campaign {n} matched {len(published)} results, {identical} byte identical')
    print(f'Menu list {MENU_BYTES[n]} to {len(menu)} bytes, {fee:+d} work per native pass')
    if changed:
        print('Measured values and dependent receipts checked in', ', '.join(changed))


def snapshots(data):
    """Check all three captured comparisons, one extraction at a time."""
    manifest = Path(__file__).with_name('A36-A38-replay.sha256')
    lines = manifest.read_text().splitlines()
    require(len(lines) == len(MENU_BYTES), 'incomplete snapshot manifest')
    for n, line in zip(sorted(MENU_BYTES), lines):
        pin, name = line.split('  ', 1)
        require(re.fullmatch(fr'larch3-A{n}-B{n}\.[a-zA-Z0-9]+/logs/verified-fresh\.tar\.zst', name),
                'unexpected snapshot path')
        archive = data / name
        require(digest(archive) == pin, f'changed snapshot {name}')
        with tempfile.TemporaryDirectory() as work:
            subprocess.run(['tar', '--zstd', '-xf', archive], cwd=work, check=True)
            compare(n, Path(work))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__,
                                     usage='%(prog)s {36,37,38} WORK | --snapshots RESULTS_ROOT')
    parser.add_argument('campaign', type=int, nargs='?', choices=sorted(MENU_BYTES))
    parser.add_argument('work', type=Path, nargs='?', help='fresh work directory from the driver')
    parser.add_argument('--snapshots', type=Path, metavar='RESULTS_ROOT',
                        help='check the three saved comparisons using tar and zstd')
    args = parser.parse_args()
    if args.snapshots is not None and args.campaign is None and args.work is None:
        snapshots(args.snapshots.resolve())
    elif args.snapshots is None and args.campaign is not None and args.work is not None:
        compare(args.campaign, args.work.resolve())
    else:
        parser.error('specify one campaign and its directory, or use --snapshots')
