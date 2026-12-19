#!/usr/bin/env python3
"""Read sealed Startmat launches offline and profile every distinct saved split tree.

Usage after both solution replays have finished:
  taskset -c 8 python3 publication/benchmark-r19-founder-cold.py "$r19" "$r19/founder/cold-check"

The release verifier supplies the lower-bound replay. The frozen independent
tree reader checks literal costs, UA edges, observations and reference. No
estimate is substituted for a censored worker or an unfinished repair.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys
import time

MENU = ('indexed', 'pairs', 'current', 'wide')
PATHS = ('direct', 'alternate', 'joined', 'reversed')
WORKER = ('leader slot seed input_generation width requested_width width_retries pulse_limit '
          'input_total TOTAL actual_UA checked capped censored native_stop stalled lease_ns scan_ns '
          'wall_ns full_passes drift_started drift_completed neutral_escapes neutral_commits '
          'pairs_considered strict_gains').split()


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def write(path, fields, rows):
    with path.open('x') as out:
        tab = csv.writer(out, delimiter='\t', lineterminator='\n')
        tab.writerow(fields)
        for row in rows:
            assert len(row) == len(fields)
            tab.writerow('-' if v is None else int(v) if isinstance(v, bool) else v for v in row)


def split_paths(j):
    """Match events to branches by first index and parent, including cap attempts."""
    b, t = j['split'], j['trajectory']
    events = j['founders']['events']
    ownership = {}
    spent = 0
    best = None
    for i, e in enumerate(events):
        assert e['id'] == i and all(0 <= p < i and events[p]['verified'] for p in e['parents'])
        spent += e['work'] + e['publication_work'] + e['selection_work']
        if e['verified'] and (best is None or e['total'] < events[best]['total']):
            best = i
        assert spent == e['work_at'] and e['best_at'] == events[best]['total'], i
    assert t['arm'] == 'split' and spent == t['work']
    assert spent <= t['work_limit'] - t['work_limit'] // 5 and t['audit_work'] <= t['work_limit'] // 5
    assert sum(e['selection_work'] for e in events) == b['scout_screen_work'] + b['screen_work']
    if events:
        assert events[0]['kind'] == 'incumbent' and events[best]['total'] == j['upper_bound']
        assert events[best]['actual_UA'] == j['actual_UA']
    initial = int(len(events) > 1 and events[1]['kind'] == 'assignment' and not t.get('literal_start'))
    if b['nominee']:
        assert events[b['nominee']]['kind'] in ('spr', 'leader') and events[b['nominee']]['verified']
    starts = (initial, b['nominee'] or initial, b['exchange'], b['reverse_exchange'])
    for idx in starts[2:]:
        if idx:
            e = events[idx]
            assert b['screened'] and b['partitions_differ'] and e['kind'] == 'exchange'
            assert sorted(e['parents']) == sorted([b['direct']['end'], b['alternate']['end']])
            ownership[idx] = 'exchange' if idx == b['exchange'] else 'reverse_exchange'
    for name, start in zip(PATHS, starts):
        p = b[name]
        if 'first' not in p:
            assert not p['calls'] and not p['work']
            continue
        assert p['start'] == start and events[start]['verified']
        if name in ('joined', 'reversed'):
            assert start and p['calls'] <= 4
        if p['complete']:
            assert p['calls'] and p['calls'] % 4 == 0
        assert p['calls'] <= 4 * j['founders']['round_limit']
        parent = start
        charge = 0
        order = MENU[::-1] if name == 'alternate' else MENU
        for n in range(p['calls'] + 1):
            idx = p['first'] + n
            # A capped attempt can be logged without incrementing calls.
            if n == p['calls'] and (idx >= len(events) or events[idx]['kind'] not in MENU or
                                    any(b[k].get('first') == idx for k in PATHS if k != name)):
                break
            e = events[idx]
            assert idx not in ownership and e['parents'] == [parent] and e['kind'] == order[n % 4]
            assert e['round'] == n // 4 + 1
            if n == p['calls']:
                assert not p['complete'] and not e['verified'] and e['stop'] != 'completed_declared_menu'
            else:
                assert e['verified'] or e['stop'] == 'completed_declared_menu'
            if e['verified']:
                assert e['total'] < events[parent]['total']
                parent = idx
            ownership[idx] = name
            charge += e['work'] + e['publication_work']
        assert p['end'] == parent and p['total'] == events[parent]['total']
        assert p['actual_UA'] == events[parent]['actual_UA'] and charge == p['work'] <= p['work_limit']
    assert all(e['id'] in ownership or e['kind'] in ('incumbent', 'assignment', 'spr', 'leader') for e in events)
    return best, ownership


def spr_rows(panel, j, search, lines, save):
    workers = [x for x in lines if x['event'] == 'spr-worker']
    donors = [x for x in lines if x['event'] == 'spr-donor']
    h, leader = search['handoff'], j['leader']
    assert len(workers) == h['issued'] and sum(x['checked'] for x in workers) == h['checked']
    assert sum(x['censored'] for x in workers) == h['worker_censored']
    assert len(donors) == h['spr_donors'] == j['handoff']['donors']
    assert sum(bool(x['leader']) for x in workers) == 1 and workers[0]['leader']
    lead = workers[0]
    for w in workers:
        assert 0 <= w['drift_completed'] <= w['drift_started']
        assert w['width'] <= w['requested_width'] <= j['settings']['threads']
    if leader['saved']:
        assert lead['checked'] and (lead['TOTAL'], lead['actual_UA']) == (leader['total'], leader['actual_UA'])
        assert lead['full_passes'] == leader['full_passes'] and lead['neutral_escapes'] == leader['escapes']
        assert lead['drift_completed'] == leader['drift'] == j['trajectory']['leader_drift']
        save('leader', 'search/spr-leader.pb', leader['total'], leader['actual_UA'])
    for i, d in enumerate(donors):
        name = f'spr-donor-{i:06d}.pb'
        assert Path(d['path']).name == name
        save(f'donor-{i}', 'search/' + name, d['TOTAL'], d['actual_UA'])
    rows = [[panel, i, *(w[k] for k in WORKER)] for i, w in enumerate(workers)]
    return rows, lead, sum(w['drift_completed'] for w in workers)


def read_panel(root, panel, pins, files, aliases, founder):
    base = root / panel / 'Startmat'
    solution = base / 'solution'
    opt = solution / 'optimization'
    manifest = base / 'SHA256SUMS'
    files[manifest] = digest(manifest)
    sealed = {}
    for line in manifest.read_text().splitlines():
        sha, name = line.split('  ', 1)
        sealed[base / name] = sha

    def checked(path):
        if path not in files:
            files[path] = digest(path)
        assert files[path] == sealed[path], path
        return path

    def save(label, name, total, ua, literal=None):
        assert re.fullmatch(r'(?:search/)?[a-zA-Z0-9_-]+\.pb', name)
        file = checked((solution if label in ('source', 'solution') else opt) / name)
        aliases.append((panel, label, file, total, ua, literal))
        return files[file]

    request = checked(base / 'request.tsv').read_text().strip().split('\t')
    assert len(request) == 10 and request[0] == 'Startmat'
    run = json.loads(checked(solution / 'RUN.json').read_bytes())
    s = json.loads(checked(solution / 'RESULT.json').read_bytes())
    j = json.loads(checked(opt / 'RESULT.json').read_bytes())
    search = json.loads(checked(opt / 'search/RESULT.json').read_bytes())
    lines = [json.loads(x) for x in checked(opt / 'search/LEDGER.jsonl').read_text().splitlines()]
    assert checked(base / 'replay.time').read_text().split()[0] == '0'
    assert checked(base / 'replay.json').read_bytes() == (solution / 'RESULT.json').read_bytes()
    assert s['controller'] == 'solve' and s['verified'] and s['lower_bound'] <= s['upper_bound']
    assert files[checked(solution / 'certificate/proof.txt')] == s['proof_sha256']
    assert run['optimized'] and run['split_founder'] and not (run['prior'] or run['resume'] or run['refine'])
    assert run['profile'] == 'frontier' and run['seconds'] == int(request[3])
    assert run['work'] <= run['work_limit'] == int(request[6])
    assert run['verify_work'] <= run['verify_work_limit'] == int(request[7])
    settings, t, b = j['settings'], j['trajectory'], j['split']
    assert j['controller'] == 'optimize' and j['plateau_ran'] and settings['frontier_search']
    assert not (settings['donors'] or settings['refine'] or settings['tbr_passes'])
    assert int(request[4]) == settings['threads'] and settings['seed'] == int(request[9])
    assert settings['seconds'] == run['optimization_seconds']
    for record in (j, s):
        assert record['observations_sha256'] == pins[8] and record['reference_sha256'] == pins[9]
    # The release input score optimizes internal labels on the initial
    # topology. The profile reader instead sums the actual stored edges.
    assert save('source', 'source.pb', int(founder['total']), int(founder['ua']),
                founder['literal_sha256']) == pins[2] == s['source_sha256']
    assert files[checked(opt / 'source.pb')] == pins[2]
    workers, lead, pulses = spr_rows(panel, j, search, lines, save)
    score = search['best_checked']['score']
    assert score['TOTAL'] == j['plateau_total']
    save('plateau', 'search/witness.pb', score['TOTAL'], score['actual_UA'])
    best, ownership = split_paths(j)
    events = j['founders']['events']
    if events:
        assert (events[0]['total'], events[0]['actual_UA']) == (score['TOTAL'], score['actual_UA'])
    details = []
    for e in events:
        i = e['id']
        if e['verified']:
            save(f'e{i}', e['path'], e['total'], e['actual_UA'],
                 j['best_checked']['literal_sha256'] if i == best else None)
        details.append([panel, i, ownership.get(i, e['kind']), e['kind'], ','.join(map(str, e['parents'])) or '-',
                        e['round'], e['stop'], e.get('total'), e.get('actual_UA'), e['work'], e['publication_work'],
                        e['selection_work'], e['work_at'], e['best_at'], e['wall_ns'], e.get('path')])
    assert j['upper_bound'] == j['best_checked']['TOTAL'] == s['witness_total']
    assert j['actual_UA'] == j['best_checked']['actual_UA'] == s['actual_UA']
    winner = save('optimizer', 'witness.pb', j['upper_bound'], j['actual_UA'], j['best_checked']['literal_sha256'])
    assert save('solution', 'witness.pb', s['witness_total'], s['actual_UA']) == winner == s['witness_sha256']
    branches = []
    for name in PATHS:
        p = b[name]
        origin = events[p['start']] if 'first' in p else {}
        branches.append([panel, name, p.get('start'), origin.get('total'), origin.get('actual_UA'),
                         *(p.get(k) for k in ('first', 'calls', 'complete', 'flat', 'end', 'total', 'actual_UA',
                            'work', 'work_limit', 'continuation_work_limit', 'wall_ns', 'window_ns',
                            'continuation_window_ns'))])
    summary = [panel, request[1], request[2], run['seconds'], run['optimization_seconds'], j['wall_ns'],
               t['process_cpu_ns'], settings['spr_seconds'], lead['width'], lead['full_passes'],
               lead['drift_started'], lead['drift_completed'], lead['neutral_escapes'], lead['wall_ns'],
               lead['TOTAL'] if lead['checked'] else None, lead['actual_UA'] if lead['checked'] else None,
               len(workers), pulses, j['handoff']['donors'], score['TOTAL'], score['actual_UA'], b['stop'],
               b['nominee'] or None, b['scout_screen_work'], b['screen_work'], b['screened'], b['partitions_differ'],
               *(v for name in PATHS for v in (b[name]['calls'], b[name].get('total'))),
               *(events[b[k]].get('total') if b[k] else None for k in ('exchange', 'reverse_exchange')),
               t['work'], t['audit_work'], t['audited'], best, s['witness_total'], s['actual_UA'], s['upper_bound'],
               s['lower_bound'], winner, s['proof_sha256']]
    return summary, workers, branches, details


def profile(checker, origin, pins, files, aliases, out):
    # Reopen identical bytes only once, including copies across the two launches.
    unique = {}
    for _, _, path, *_ in aliases:
        unique.setdefault(files[path], path)
    cmd = [str(checker), str(origin), *map(str, unique.values())]
    (out / 'invoke.cmd').write_text('env -i PATH=/nonexistent LC_ALL=C ' + shlex.join(cmd) + '\n')
    start = time.monotonic_ns()
    with (out / 'profiles.tsv').open('xb') as log, (out / 'profiles.err').open('xb') as err:
        subprocess.run(cmd, check=True, stdout=log, stderr=err, env={'PATH': '/nonexistent', 'LC_ALL': 'C'})
    (out / 'profile-wall-ns').write_text(str(time.monotonic_ns() - start) + '\n')
    records = (out / 'profiles.tsv').read_text().splitlines()
    assert len(records) == len(unique)
    profiles = {}
    for i, (sha, row) in enumerate(zip(unique, records)):
        index, total, ua, cost, obs, ref, literal, topology = row.split('\t')
        assert int(index) == i and (obs, ref) == (pins[8], pins[9])
        profiles[sha] = (i, int(total), int(ua), int(cost), literal, topology)
    checked = []
    for panel, label, file, total, ua, literal in aliases:
        sha = files[file]
        i, score, actual, cost, lit, topo = profiles[sha]
        assert (score, actual) == (total, ua) and (literal is None or literal == lit), (panel, label, file)
        checked.append([panel, label, i, total, ua, sha, lit, topo, str(file)])
    write(out / 'checked.tsv', 'panel label profile total ua sha256 literal_sha256 topology_sha256 file'.split(), checked)


def main():
    if not __debug__:
        sys.exit('Checks require Python assertions. Remove -O.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--panel', choices=('cold', 'repeat'), help='check a single sealed launch')
    args = parser.parse_args()
    root = args.archive.resolve(strict=True)
    out = args.output.resolve()
    release = Path(__file__).with_name('benchmark-r19-release.tsv').resolve()
    pins, = [line.split('\t') for line in release.read_text().splitlines() if line.startswith('Startmat\t')]
    checker = root.parent / 'larch3-r14.Gf6cTdtK/founder/checker/check'
    origin = root.parent / pins[1]
    original = origin.with_name('VERIFICATION.json')
    census = release.with_name('R19-startmat-checked.tsv')
    files = {path: digest(path) for path in
             (Path(__file__).resolve(), release, checker, origin, original, census)}
    with census.open() as f:
        founder, = (r for r in csv.DictReader(f, delimiter='\t') if r['first_path'] == 'founder')
    assigned = json.loads(original.read_bytes())
    assert assigned['status'] == 'PASS' and assigned['native']['sha256'] == founder['file_sha256'] == pins[2]
    assert (assigned['TOTAL'], assigned['actual_UA']) == (int(pins[3]), int(pins[4]))
    assert files[checker] == '02d5bf285eb428e5fcfcda17c53683ef8cd5263d9f6ebc9624d8eb168abe1b16'
    assert files[origin] == pins[2]
    aliases, summaries, workers, branches, events = [], [], [], [], []
    for panel in [args.panel] if args.panel else ['cold', 'repeat']:
        summary, w, b, e = read_panel(root, panel, pins, files, aliases, founder)
        summaries.append(summary)
        workers.extend(w)
        branches.extend(b)
        events.extend(e)
    assert len(set(s[1] for s in summaries)) == len(summaries) and len(set(s[2] for s in summaries)) == 1
    out.mkdir()
    (out / 'inputs.sha256').write_text(''.join(f'{sha}  {path}\n' for path, sha in files.items()))
    profile(checker, origin, pins, files, aliases, out)
    subprocess.run(['sha256sum', '--quiet', '-c', 'inputs.sha256'], cwd=out, check=True)
    write(out / 'R19-founder-cold-workers.tsv', ['panel', 'index', *WORKER], workers)
    write(out / 'R19-founder-cold-branches.tsv', ('panel branch start input input_UA first calls complete flat end '
          'total ua work work_limit continuation_work_limit wall_ns window_ns continuation_window_ns').split(), branches)
    write(out / 'R19-founder-cold-events.tsv', ('panel id branch kind parents round stop total ua work publication_work '
          'selection_work work_at best_at wall_ns path').split(), events)
    table = out / 'R19-founder-cold.tsv'
    write(table, ('panel trial binary_sha256 seconds optimizer_seconds optimizer_wall_ns optimizer_cpu_ns spr_seconds '
          'leader_width leader_passes leader_started leader_pulses leader_escapes leader_wall_ns leader_tree leader_UA '
          'spr_workers spr_pulses spr_donors plateau_tree plateau_UA split_stop nominee scout_screen_work screen_work '
          'screened partitions_differ direct_calls direct alternate_calls alternate joined_calls joined reversed_calls '
          'reversed exchange reverse_exchange trajectory_work audit_work audited winner_event tree ua upper lower '
          'witness_sha256 proof_sha256').split(), summaries)
    (out / 'SHA256SUMS').write_text(''.join(f'{digest(path)}  {path.name}\n' for path in sorted(out.iterdir())))
    print(table.read_text(), end='')


if __name__ == '__main__':
    main()
