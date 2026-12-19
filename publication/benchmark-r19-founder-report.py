#!/usr/bin/env python3
"""Check archived trial and fresh profile results before writing the two tables."""
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys

if len(sys.argv) < 4 or not __debug__:
    sys.exit("usage: benchmark-r19-founder-report.py ROOT NEW_REPORT TRIAL ...")
root, out = map(Path, sys.argv[1:3])
trials = sys.argv[3:]
summary, events = [], []
prefix = {}
menu = ['indexed', 'pairs', 'current', 'wide']


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def table(name, keys, records):
    with (out / f'R19-founder{name}.tsv').open('x') as stream:
        writer = csv.writer(stream, delimiter='\t', lineterminator='\n')
        writer.writerow(keys.split())
        for row in records:
            writer.writerow('-' if item is None else item for item in row)


for trial in trials:
    mode, arm = trial.split('-')
    assert mode in ('calls', 'clock', 'protected') and arm in ('single', 'split')
    launch, replay = root / trial, root / (trial + '-replay')
    for directory in launch, replay:
        for index in 'inputs.sha256', 'SHA256SUMS':
            subprocess.run(['sha256sum', '--quiet', '-c', index], check=True, cwd=directory)
    run = launch / 'run'
    j = json.loads((run / 'RESULT.json').read_bytes())
    lower = json.loads((replay / 'lower.json').read_bytes())
    assert lower['verified'] and lower['lower_bound'] == 52783
    assert lower['proof_sha256'] == 'ea66b7c6952ac9b7b612d334f7b408182cd9aadd254afaf3ac3ebcfa28252f35'
    assert digest(run / 'source.pb') == '7c00fa24d7a3333d33ee7b3adff61c63ac717bea38199cc86983902bbaa5aa3f'
    assert j['readback'] == 'semantic' and not j['plateau_ran']
    settings, t = j['settings'], j['trajectory']
    assert settings['refine'] and settings['threads'] == 1 and not settings['donors']
    assert settings['seconds'] == (1200 if mode == 'calls' else 600)
    assert settings['memory_mib'] == 8192 and settings['seed'] == 799403361
    assert t['arm'] == arm and t['literal_start'] and not t['drift_eligible']
    assert t['work_limit'] == 30_000_000_000 and t['work'] <= 24_000_000_000 and t['audit_work'] <= 6_000_000_000
    assert j['founders']['round_limit'] == (6 if mode != 'calls' else 3 if arm == 'single' else 1)
    names = (replay / 'names').read_text().splitlines()
    profiles = (replay / 'profiles.tsv').read_text().splitlines()
    assert len(names) == len(set(names)) == len(profiles)
    checked = {}
    replay_work = 0 if (replay / 'lower.shared').exists() else lower['verify_work']
    for i, (name, line) in enumerate(zip(names, profiles)):
        index, score, ua, cost, obs, ref, literal, topology = line.split('\t')
        assert int(index) == i and name == Path(name).name
        assert lower['observations_sha256'] == j['observations_sha256'] == obs
        assert lower['reference_sha256'] == j['reference_sha256'] == ref
        checked[name] = (int(score), int(ua), literal, topology)
        replay_work += int(cost)
    history = j['founders']['events']
    assert set(checked) == {'witness.pb'} | {e['path'] for e in history if e['verified']}
    assert checked['source.pb'][:2] == (59448, 2)
    assert checked['witness.pb'][:3] == (j['upper_bound'], j['actual_UA'], j['best_checked']['literal_sha256'])
    assert j['upper_bound'] >= lower['lower_bound']
    assert history[0]['kind'] == 'incumbent' and history[1]['kind'] == 'assignment'
    best, spent, publication = 59448, 0, 0
    calls = partial = 0
    for i, e in enumerate(history):
        assert i == e['id'] and all(0 <= p < i and history[p]['verified'] for p in e['parents'])
        publication += e['publication_work']
        spent += e['work'] + e['publication_work'] + e['selection_work']
        assert spent == e['work_at']
        sha = None
        if e['verified']:
            assert checked[e['path']][:2] == (e['total'], e['actual_UA'])
            sha = digest(run / e['path'])
            best = min(best, e['total'])
        if e['kind'] in menu:
            if e['verified'] or e['stop'] == 'completed_declared_menu':
                calls += 1
            else:
                partial += 1
        assert e['best_at'] == best
        if i < 6 and e['verified']:
            assert prefix.setdefault(i, sha) == sha
        events.append([trial, i, e['kind'], ','.join(map(str, e['parents'])) or '-', e['round'], e['stop'],
                       e.get('total'), e.get('actual_UA'), e['work'], e['publication_work'], e['selection_work'],
                       spent, best, e['wall_ns'], sha])
    assert spent == t['work'] and best == j['upper_bound']
    split = j.get('split', {})
    if arm == 'split':
        assert not split['nominee'] and not split['scout_screen_work']
        counted = history[1]['work'] + split['screen_work']
        for key in 'exchange', 'reverse_exchange':
            if split[key]:
                event = history[split[key]]
                assert event['kind'] == 'exchange'
                assert set(event['parents']) == {split['direct']['end'], split['alternate']['end']}
                counted += event['work']
        for key in 'direct', 'alternate', 'joined', 'reversed':
            branch = split[key]
            if 'first' not in branch:
                assert not branch['calls'] and not branch['work']
                continue
            assert branch['work'] <= branch['work_limit']
            counted += branch['work']
            parent = branch['start']
            assert parent == {'direct': 0, 'alternate': 0, 'joined': split['exchange'],
                              'reversed': split['reverse_exchange']}[key]
            order = menu[::-1] if key == 'alternate' else menu
            for n in range(branch['calls']):
                row = history[branch['first'] + n]
                assert row['parents'] == [parent] and row['kind'] == order[n % 4]
                if row['verified']:
                    parent = row['id']
            assert parent == branch['end'] and history[parent]['total'] == branch['total']
            if branch['complete']:
                assert branch['calls'] >= 4 and branch['calls'] % 4 == 0
        assert counted == spent
    elapsed, user, system = map(float, (launch / 'time').read_text().split())
    summary.append([trial, (launch / 'inputs.sha256').read_text().split()[0], settings['seconds'],
                    calls, partial, split.get('stop', j['stop']), split.get('direct', {}).get('total', best),
                    split.get('alternate', {}).get('total'), history[split['exchange']].get('total')
                    if split.get('exchange') else None, best, j['actual_UA'], lower['lower_bound'],
                    j['profile_work'], spent, publication, t['audit_work'], f'{elapsed:.3f}', f'{user+system:.3f}',
                    len(profiles), replay_work, digest(run / 'witness.pb')])
out.mkdir()
table('', 'trial binary_sha256 seconds calls incomplete stop direct alternate exchange winner ua lower '
      'profile_work trajectory_work repair_publication_work audit_work wall_s cpu_s profiles replay_work witness_sha256', summary)
table('-events', 'trial id kind parents round stop total ua work publication_work selection_work work_at best_at wall_ns sha256', events)
