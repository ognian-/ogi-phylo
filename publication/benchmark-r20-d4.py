#!/usr/bin/env python3
"""Check warm d4 continuations and compare incidence/shape recipes offline.

Run with R19_ARCHIVE R20_D4_DIRECTORY OUTPUT_DIRECTORY [TRIAL...].
Without an explicit list, summarize completed directories. The archived
assisted proof is opened only here, never by the trial runner.
"""
import csv
from fractions import Fraction
import hashlib
import json
import math
from pathlib import Path
import shlex
import struct
import sys

if not __debug__ or len(sys.argv) < 4:
    sys.exit(__doc__)
r19, root, out = map(Path, sys.argv[1:4])
out.mkdir(exist_ok=True)
prefix = {6: (334356232573, 6803586660, 1627380746887, 49000000000),
          7: (367573448523, 7282471676, 1704164552987, 16000000000)}
source = 'a48778e52e9efa10dd6fa376af52bb375cf3639aa686f258de8678e41a43eedc'
frozen = '21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def proof(path):
    frame = hashlib.sha256()
    paid = {}
    ingredients = set()
    recipes = {}
    selected = set()
    inputs = set()
    with path.open('rb') as lines:
        header = dict(item.split('=', 1) for item in next(lines).decode().split()[2:])
        for line in lines:
            if line.startswith((b'topology_certify_structural_block ', b'topology_certify_structural_site ')):
                frame.update(line)
            if not line.startswith(b'topology_certify_hybrid S '):
                continue
            row = dict(item.split('=', 1) for item in line.decode().split()[2:])
            kind = row['kind']
            labels = tuple(sorted(tuple(map(int, t.split(':'))) for t in row['terms'].split(','))) if 'terms' in row else ()
            # Compare cut operands by primitive recipe even if the new
            # proof uses different ordinals for those primitives.
            if kind == 'g':
                inputs.update(j for j, _ in labels)
                labels = tuple(sorted((recipes[j], weight) for j, weight in labels))
            key = kind, int(row['index']), labels
            j = int(row['ordinal'])
            recipes[j] = key
            if kind in ('m', 'q'):
                ingredients.add(key)
            if int(row['n']) > 0:
                selected.add(j)
                if kind in ('m', 'q'):
                    paid[key] = j
    assert frame.digest() != hashlib.sha256().digest()
    assert selected | inputs == recipes.keys()
    n, d, x, y, prime, lower = (int(header['hybrid_' + k]) for k in
                                 'numerator denominator extra_numerator extra_denominator prime lower'.split())
    assert math.ceil(Fraction(n, d) + Fraction(x, y)) == lower
    return (frame.digest(), paid, ingredients, (n, d, x, y, prime, lower),
            set(recipes.values()), {recipes[j] for j in selected})


def support(k):
    return k[0], frozenset(a for a, _ in k[2] if k[0] == 'm' or a)


def catalog(path, wanted):
    data = memoryview(path.read_bytes())
    assert data[:8] == b'L3DISC01' and hashlib.sha256(data[:-32]).digest() == data[-32:]
    primitives, labels, cuts = struct.unpack_from('<24Q', data, 104)[12:15]
    pos = 296
    full = set()
    same = set()
    groups = {support(k) for k in wanted}
    for _ in range(primitives):
        kind, index, n = struct.unpack_from('<3Q', data, pos)
        pos += 24
        if kind in (3, 4):
            terms = tuple(sorted(struct.iter_unpack('<QQ', data[pos:pos + 16 * n])))
            k = 'm' if kind == 3 else 'q', index, terms
            if k in wanted:
                full.add(k)
            g = support(k)
            if g in groups:
                same.add(g)
        pos += 16 * n
    assert pos == 296 + 24 * primitives + 16 * labels
    return primitives + cuts, full, same


def payments(path, a):
    """Track additions by stable primitive/cut IDs through the final full fit."""
    assert sha(path) == a['history_sha256']
    frames = []
    new = {'3': set(), '4': set(), '14': set()}
    paid = set()
    deps = {}
    with path.open('rb') as lines:
        for line in lines:
            if line.startswith(b'F\t'):
                frames.append(line.split())
                paid.clear()
            elif line.startswith(b'R\t'):
                r = line.decode().split()
                if int(r[1]) > 0:
                    new[r[4]].add(r[3])
                if r[4] == '14':
                    deps[r[3]] = {v.split(':')[0] for v in r[9].split(',')}
            elif line.startswith(b'M\t'):
                m = line.decode().split()
                if int(m[4]):
                    paid.add(m[3])
    assert len(frames) == a['history_frames'] and len(paid) == a['paid']
    assert Fraction(int(frames[-1][7]), int(frames[-1][8])) == Fraction(a['numerator'], a['denominator'])
    assert sum(map(len, new.values())) == a['final_rows'] - a['target_rows']
    live = set().union(*(deps[k] for k in paid if k in deps)) | paid
    counts = [len(g & s) for g in new.values() for s in (g, paid, live)]
    return [len(frames), sum(f[5] == b'1' for f in frames), *counts]


def write(name, fields, records):
    with (out / ('R20-d4-' + name + '.tsv')).open('w', newline='') as f:
        writer = csv.writer(f, delimiter='\t', lineterminator='\n')
        writer.writerow(fields.split())
        writer.writerows(records)


donor = r19 / 'd4/transfer/atg-paid/run/proof.txt'
assert sha(donor) == '324e5dc46aa664e9add561816d3e44b54cfe3428b82cfec5d351e3ca36ec398a'
frame, assisted, *_ = proof(donor)
stage7 = r19 / 'cold/d4/solution/step-7'
assert sha(stage7 / 'discovery.bin') == '21bca34f47dcde8153da0b5b159359e86b04cd995412ba88873f60b6b0a47f4f'
initial = proof(stage7 / 'proof.txt')
assert initial[0] == frame
_, found, _ = catalog(stage7 / 'discovery.bin', assisted)
missing = {k: v for k, v in assisted.items() if k not in found}
assert len(missing) == 21 and sum(k[0] == 'm' for k in missing) == 13
assert all(k[0] == 'm' or len(support(k)[1]) == 3 for k in missing)
trials = sys.argv[4:] or sorted(p.parent.name for p in root.glob('*/start.tsv')
                              if (p.parent / 'SHA256SUMS').exists() or (p.parent.with_suffix('.code')).exists())
assert trials and len(set(trials)) == len(trials)
ledger, overlap, failures, histories, growth = [], [], [], [], []
for trial in trials:
    p = root / trial
    stage, mode, budget, cpu = (p / 'start.tsv').read_text().split()
    before, checks, elapsed, limit = prefix[int(stage.rstrip('r'))]
    assert int(budget) == limit
    hashes = [line[:64] for line in (p / 'inputs.sha256').read_text().splitlines()]
    assert len(hashes) == 5 and hashes[:2] == [frozen, source]
    seed = r19 / ('repeat' if stage == '7r' else 'cold') / ('d4/solution/step-' + stage.rstrip('r'))
    assert hashes[2:4] == [sha(seed / k) for k in ('proof.txt', 'discovery.bin')]
    if mode == 'proof':
        assert sorted(f.name for f in (p / 'proof').iterdir()) == ['proof.txt', 'source.pb']
        assert sha(p / 'proof/source.pb') == source and sha(p / 'proof/proof.txt') == hashes[2]
    else:
        assert mode == 'full'
    spent = 0
    calls = sorted(p.glob('call-*'), key=lambda f: int(f.name.split('-')[1]))
    assert calls
    for i, call in enumerate(calls):
        assert call.name == f'call-{i}'
        command = shlex.split((call / 'produce.cmd').read_text())
        op = command[command.index('--resume') - 1]
        args = command[command.index('--out') + 2:command.index('--work')]
        assert not set(args).intersection(('--bank', '--append', '--donor', '--donor-bank', '--source'))
        assert int(command[command.index('--work') + 1]) == limit - spent
        assert int(command[command.index('--verify-work') + 1]) == 120000000000 - checks
        assert int(command[command.index('--seconds') + 1]) == (3000000000000 - elapsed) // 10**9
        rc = int((call / 'produce.exit').read_text())
        base = trial, i, stage, mode, op, ' '.join(args), hashes[-1]
        if rc != 0 and not (rc == 3 and op == 'certify'):
            diagnostic = (call / 'produce.err').read_text().splitlines()[0]
            failures.append((*base, rc, spent, limit - spent, diagnostic))
            assert i == len(calls) - 1
            continue
        run = call / 'run'
        a = json.loads((call / 'produce.json').read_bytes())
        b = json.loads((call / 'replay.json').read_bytes())
        assert (call / 'produce.json').read_bytes() == (run / 'RESULT.json').read_bytes()
        assert a['verified'] and b['verified'] and b['status'] == 'verified'
        assert int((call / 'replay.exit').read_text()) == 0
        for key in ('lower_bound', 'upper_bound', 'proof_version', 'gap', 'lower_available', 'upper_available'):
            assert a[key] == b[key]
        assert b['upper_bound'] == 14227 and b['actual_ua'] == 0 and b['proof_version'] == 5
        assert b['observations_sha256'] == '39859f36729feaf0015ecd3ae6c4f5e3c761123ca66c61876fffc5a629cca1e5'
        assert b['reference_sha256'] == '8a49321f02d50d6cf184a79fe297595ce6911a50a5e57291b785a47bc621c2d4'
        assert b['source_sha256'] == source == sha(run / 'source.pb') == sha(call / 'check/source.pb')
        assert b['proof_sha256'] == sha(run / 'proof.txt') == sha(call / 'check/proof.txt')
        assert a['peak_bytes'] <= 16384 << 20 and b['peak_bytes'] <= 8192 << 20
        assert b['verify_work'] <= 120000000000 and b['elapsed_ns'] <= 1200 * 10**9
        spent += a['work']
        checks += a['verify_work']
        elapsed += a['elapsed_ns']
        assert spent <= limit and before + spent <= 384000000000
        assert checks <= 120000000000 and elapsed <= 3000000000000
        current, paid, ingredients, charge, used, selected = proof(run / 'proof.txt')
        assert current == frame and charge[-1] == b['lower_bound']
        disc = a.get('discovery', {})
        start = disc.get('startup_rows', a.get('target_rows'))
        rows, exact, groups = catalog(run / 'discovery.bin', missing)
        assert rows == disc.get('state_rows', a.get('final_rows'))
        if a.get('history'):
            histories.append((trial, i, *payments(run / 'HISTORY.tsv', a)))
        if i == 0 and stage in ('7', '7r') and op == 'certify' and '--pilot-rounds' in args:
            assert disc['startup_rows'] == 3266 and a['prior_proof_sha256'] == hashes[2]
            assert disc['donor_status'] == 'unused' and not disc['restored']
            counts = []
            for kind, field in (('m', 'incidence'), ('q', 'projections'), ('g', 'cuts')):
                counts.append(disc[field])
                for source_set in (selected, used):
                    counts.append(sum(k[0] == kind for k in source_set - initial[4]))
            assert sum(counts[::3]) == rows - start
            growth.append((trial, disc['passes'], *counts, hashes[2], sha(run / 'discovery.bin')))
        ledger.append((*base, start, rows, disc.get('passes', a.get('rounds')), a.get('new_paid', '-'),
                       *charge, a['work'], spent, before + spent, a['verify_work'], checks, a['elapsed_ns'],
                       elapsed, a['peak_bytes'], b['verify_work'], b['proof_sha256']))
        for kind in ('m', 'q'):
            target = {k for k in missing if k[0] == kind}
            def ids(values):
                return ','.join(map(str, sorted(missing[k] for k in target if k in values))) or '-'
            subset = [k for k in target if support(k) in groups]
            supports = set(map(support, paid))
            direct = [k for k in target if support(k) in supports]
            overlap.append((trial, i, kind, len(target), ids(subset), ids(exact), ids(direct), ids(ingredients), ids(paid)))
common = 'trial call stage start operation options binary_sha256 '
write('trials', common + 'initial_rows final_rows passes new_paid paid_n paid_d extra_n extra_d prime lower '
      'work path_work producer verify_work checks elapsed_ns end_ns peak_bytes replay_work proof_sha256', ledger)
write('overlap', 'trial call family absent support_in_bank exact_in_bank support_paid exact_in_proof exact_paid', overlap)
write('payments', 'trial call frames converged incidence_added incidence_paid incidence_used '
      'shapes_added shapes_paid shapes_used cuts_added cuts_paid cuts_used', histories)
write('growth', 'trial passes incidence_added incidence_paid incidence_used shapes_added shapes_paid '
      'shapes_used cuts_added cuts_paid cuts_used parent_proof_sha256 final_bank_sha256', growth)
write('failed', common + 'exit prior_work grant diagnostic', failures)
