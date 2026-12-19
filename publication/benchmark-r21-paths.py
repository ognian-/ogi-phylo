#!/usr/bin/env python3
"""Measure paid physical operands in the saved d10 packing, independent of receipt age."""
import csv
from collections import defaultdict
from fractions import Fraction
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import shlex
import struct
import sys


@lru_cache(maxsize=None)
def digest(path):
    with path.open('rb') as src:
        return hashlib.file_digest(src, 'sha256').hexdigest()


@lru_cache(maxsize=None)
def read(path):
    return json.loads(path.read_bytes())


def checkpoint_header(folder):
    with (folder/'discovery.bin').open('rb') as stream:
        return struct.unpack('<37Q', stream.read(37*8))


def original_weights(path, count):
    """The complement search requires canonical unit site coefficients."""
    targets, labels = {}, defaultdict(list)
    with path.open() as stream:
        for line in stream:
            tag, _, body = line.partition(' S ')
            if tag not in ('topology_certify_weight_row', 'topology_certify_weight_site'):
                continue
            fields = dict(t.split('=', 1) for t in body.split())
            if tag.endswith('_row'):
                i = int(fields['ordinal'])
                if i >= count:
                    break
                n = int(fields['count'])
                if (fields['kind'] == '0' and 2 <= n <= 32 and
                        fields['denominator'] == '1' and int(fields['numerator'])):
                    targets[i] = n, int(fields['numerator'])
            elif fields['numerator'] == fields['denominator'] == '1':
                labels[int(fields['row'])].append(int(fields['site']))
    return ({i: tuple(labels[i]) for i, (n, _) in targets.items() if len(labels[i]) == n},
            {i: debit for i, (n, debit) in targets.items() if len(labels[i]) == n})


@lru_cache(maxsize=3)
def bank(path):
    data = (path / 'discovery.bin').read_bytes()
    assert sys.byteorder == 'little' and data[:8] in (b'L3DISC01', b'L3DISC02')
    assert hashlib.sha256(memoryview(data)[:-32]).digest() == data[-32:]
    d = memoryview(data)[:len(data)//8*8].cast('Q')
    base, np, nc, ns = d[17], d[25], d[27], d[29]
    support, debit = original_weights(path / 'proof.txt', base)
    pos = 37
    primitives = {}
    for i in range(np):
        kind, index, n = d[pos:pos+3]
        pos += 3
        terms = d[pos:pos+2*n]
        pos += 2*n
        if kind in (5, 6, 7):
            sites = tuple(terms[::2])
            assert 2 <= n <= 32 and sites == tuple(sorted(set(sites))) and all(t == 1 for t in terms[1::2])
            support[base+i] = sites
            debit[base+i] = index
            primitives[i] = ((sites,), 0, index)
        elif kind == 0 and index in support:
            primitives[i] = ((support[index],), 0, debit[index])
        elif kind in (8, 9):
            operands = tuple(support[j] for j in sorted(set(terms)))
            assert len(operands) == (2 if kind == 8 else 3)
            primitives[i] = (operands, index, index + sum(debit[j] for j in set(terms)))
        elif kind >= 10:
            raise ValueError(f'Additional dependent row type {kind} in {path}')
    cuts = {}
    for j in range(nc):
        divisor, n = d[pos:pos+2]
        cuts[np+j] = (pos+2, divisor, n)
        pos += 2+2*n
    paid, direct = defaultdict(Fraction), set()
    for i in range(ns):
        row, num, den = d[pos:pos+3]
        pos += 3
        assert num and den
        if row < np:
            direct.add(row)
            paid[row] += Fraction(num, den)
        else:
            start, divisor, n = cuts[row]
            for j in range(start, start+2*n, 2):
                k, mult = d[j:j+2]
                assert k < np and mult
                paid[k] += Fraction(num*mult, den*divisor)
    return (set(support.values()), {k: (v, k in direct, *primitives[k])
                                    for k, v in paid.items() if k in primitives},
            d[18], d[23], d[24], d[16], ns, ns-len(direct))


def measure(arm, before, current):
    prev, past, start, *_ = bank(before)
    pool, paid, end, num, den, floor, picks, cuts = bank(current)
    assert prev <= pool
    old = {s for item in past.values() for s in item[2]}
    stats = dict(arm=arm, start=start, end=end, base=floor, packing_n=num, packing_d=den,
                 selections=picks, selected_cuts=cuts, pool=len(pool), added=len(pool-prev))
    for role, size in [('singles', 1), ('pairs', 2), ('triples', 3), ('all', 0)]:
        rows = [t for t in paid.values() if not size or len(t[2]) == size]
        total = sum(weight*rank for weight, direct, group, rank, rhs in rows)
        novel = sum(weight*rank for weight, direct, group, rank, rhs in rows if set(group)-prev)
        charge = sum(weight*rhs for weight, direct, group, rank, rhs in rows)
        added = sum(weight*rhs for weight, direct, group, rank, rhs in rows if set(group)-prev)
        credited = {s for weight, direct, group, rank, rhs in rows for s in group}
        direct_rows = {s for weight, direct, group, rank, rhs in rows if direct for s in group}
        yield dict(**stats, role=role, rows=len(rows), uses=sum(len(t[2]) for t in rows),
                   rows_with_new=sum(bool(set(t[2])-prev) for t in rows),
                   rows_all_new=sum(not set(t[2])&prev for t in rows), distinct=len(credited),
                   direct=len(direct_rows), only_cut=len(credited-direct_rows), new=len(credited-prev),
                   new_direct=len(direct_rows-prev), reused=len(credited&old),
                   charge=f'{float(charge):.8f}', charge_with_new=f'{float(added):.8f}',
                   rank_weight=f'{float(total):.8f}', rank_with_new=f'{float(novel):.8f}')


def write(path, records):
    with path.open('x') as out:
        writer = csv.DictWriter(out, list(records[0]), delimiter='\t', lineterminator='\n')
        writer.writeheader()
        writer.writerows(records)


def sealed(path):
    files = []
    for line in path.read_text().splitlines():
        h, name = line.split('  ', 1)
        p = path.parent / name
        assert digest(p) == h, p
        files.append(p)
    return files


def audit(name, parent, builder, cpu, rounds=64):
    checker = r20 / 'final/install/bin/larch3'
    producer = root / builder
    folder = root / name
    start, current = parent, folder / 'run'
    assert digest(checker) == '610c059a02f64c4c28cfd7e8588750485070367f0c4bf822324902dc3d5e1fa1'
    assert sealed(folder/'inputs.sha256') == [producer, checker, start/'source.pb', start/'proof.txt',
                                              start/'discovery.bin']
    assert set(p.relative_to(folder) for p in sealed(folder/'outputs.sha256')) == {
        Path(k) for k in ['command', 'status', 'result.json', 'replay-command', 'replayed.json',
                          'run/proof.txt', 'run/source.pb', 'run/discovery.bin']}
    tokens = shlex.split((folder/'command').read_text())
    replay = shlex.split((folder/'replay-command').read_text())
    base = ['taskset', '-c', str(cpu), 'env', '-i', 'PATH=/nonexistent', 'LC_ALL=C']
    grants = ['--verify-work', '115000000000', '--memory-mib', '8192']
    assert tokens == base + [str(producer), 'certify', '--resume', str(parent), '--out', str(current),
                             '--operands', '--stagger-widths', '--pilot-rounds', str(rounds),
                             '--branch-percent', '0', '--restore-percent', '75', '--work', '160000000000',
                             '--seconds', '1800'] + grants + ['--bundle-slots', '384', '--edited-partners',
                                                               '--refresh-challengers', '--wide-edits']
    assert replay == base + [str(checker), 'verify', '--certificate', str(folder/'replay'),
                             '--seconds', '600'] + grants
    code = (folder/'status').read_text().strip()
    # Two launchers ended after the producer. Their saved results and
    # later receipt-only replays are independently checked below.
    assert code == ('unrecorded' if name in ('retain', 'through') else '3')
    assert set(p.name for p in (folder/'replay').iterdir()) == {'source.pb', 'proof.txt'}
    d = read(folder/'result.json')
    assert d['status'] == 'bounded' and d == read(current/'RESULT.json')
    v = read(folder/'replayed.json')
    seed = read(parent/'RESULT.json')
    assert v['verified'] and d['prior_proof_sha256'] == seed['proof_sha256'] == digest(start/'proof.txt')
    for field in ('proof_sha256', 'source_sha256', 'observations_sha256', 'reference_sha256',
                  'lower_bound', 'upper_bound', 'actual_ua', 'proof_version'):
        assert d[field] == v[field]
    for field in ('source_sha256', 'observations_sha256', 'reference_sha256', 'upper_bound', 'actual_ua'):
        assert d[field] == seed[field] == read(baseline/'RESULT.json')[field]
    for k, item in [('source.pb', 'source_sha256'), ('proof.txt', 'proof_sha256')]:
        assert digest(current/k) == digest(folder/'replay'/k) == d[item]
    assert d['upper_bound'] == 629 and d['actual_ua'] == 0
    assert d['work'] <= 160_000_000_000 and d['verify_work'] <= 115_000_000_000
    assert v['work'] <= 115_000_000_000 and v['elapsed_ns'] <= 600_000_000_000
    disc = d['discovery']
    w = disc['widths']
    assert disc['restored'] and disc['checkpointed'] and disc['restore_percent'] == 75
    assert w['bundle_slots'] == 384 and w['refresh_challengers'] and w['wide_edits']
    assert disc['start_pass'] == checkpoint_header(start)[18]
    assert disc['snapshot_pass'] == checkpoint_header(current)[18]
    fields = ['start_pass', 'passes', 'snapshot_pass', 'limited', 'interrupted_round', 'state_rows', 'restore_work',
              'first_pack_n', 'second_pack_n', 'last_pack_n', 'last_pack_d']
    summary = dict(arm=name, cpu=cpu, rounds=rounds, producer_exit=code, **{k: disc[k] for k in fields})
    for key in ['refresh_calls', 'refresh_limits', 'refresh_before', 'refresh_after', 'refresh_work',
                'bundle_rounds', 'bundle_overfull', 'bundle_paid_peak', 'partner_seeds', 'partner_checks',
                'partner_kept']:
        summary[key] = w[key]
    return dict(**summary, work=d['work'], elapsed_ns=d['elapsed_ns'], verify_work=d['verify_work'],
                replayed=v['verified'], replay_work=v['work'], replay_ns=v['elapsed_ns'],
                lower=v['lower_bound'], upper=v['upper_bound'], version=v['proof_version'],
                proof=v['proof_sha256'], bank=digest(current/'discovery.bin'), producer=digest(producer))


def trace(name):
    """Four-pass instrumented copies. An interior refresh precedes the next round."""
    events = []
    start = read(root/name/'result.json')['discovery']['start_pass']
    for line in (root/name/'log').read_text().splitlines():
        event, offset, *fields = line.split()
        assert event in ('round', 'refresh') and len(fields) % 2 == 0
        data = dict(zip(fields[::2], map(int, fields[1::2])))
        p = start + int(offset)
        if event == 'round' or 0 < int(offset) < 4:
            p += 1
        event_data = dict(arm=name, event=event, after_pass=p)
        for field in ('lower', 'pack_n', 'points', 'viable', 'full', 'selection', 'best',
                      'proved', 'limited', 'survives', 'trial_lower'):
            event_data[field] = data.get(field, '-')
        events.append(event_data)
    assert [a['after_pass'] for a in events] == [96, 97, 98, 99, 99, 100, 100]
    assert events[4]['proved'] and events[4]['trial_lower'] == 622
    assert events[4]['points'] == 8 and not events[4]['full']
    assert events[5]['pack_n'] == checkpoint_header(root/name/'run')[23]
    return events


if __name__ == '__main__':
    if len(sys.argv) != 4 or not __debug__:
        sys.exit('usage: benchmark-r21-paths.py R20 R21_D10 NEW_REPORT')
    r20, root, report = (Path(s).resolve() for s in sys.argv[1:])
    report.mkdir()
    live = r20 / 'public/cold/d10/solution'
    pilot = r20 / 'd10'
    baseline = live / 'step-10'
    assert digest(baseline/'discovery.bin') == digest(pilot/'pivot/run/discovery.bin')
    assert digest(baseline/'proof.txt') != digest(pilot/'pivot/run/proof.txt')
    for name in ('proof.txt', 'discovery.bin'):
        assert digest(root/'live/run'/name) == digest(live/'step-11'/name)
    assert digest(root/'boundary/run/discovery.bin') == digest(pilot/'pivot-follow/run/discovery.bin')
    assert digest(root/'through/run/discovery.bin') == digest(pilot/'pivot-public/run/discovery.bin')
    assert digest(root/'short/run/proof.txt') == digest(root/'retain/run/proof.txt')
    comparisons = [(f'live-{i}', live/f'step-{i-1}', live/f'step-{i}') for i in range(10, 15)]
    for i, (a, b) in enumerate(zip(['pivot', 'pivot-follow', 'pivot-public'],
                                   ['pivot-follow', 'pivot-public', 'pivot-public2']), start=11):
        comparisons.append((f'pilot-{i}', pilot/a/'run', pilot/b/'run'))
    arms = [
        ('live', baseline, 'start', 4),
        ('boundary', baseline, 'edges/larch3', 6),
        ('short', baseline, 'early/larch3', 4, 4),
        ('retain', baseline, 'hints/larch3', 4, 4),
        ('through', root/'boundary/run', 'scheduled/larch3', 6),
        ('reduced', pilot/'pivot-public/run', 'compact/larch3', 4),
    ]
    summaries = []
    for arm in arms:
        summaries.append(audit(*arm))
        comparisons.append((arm[0], arm[1], root/arm[0]/'run'))
    write(report / 'R21-paths.tsv', summaries)
    probes = trace('short') + trace('retain')
    with (root/'first-watch.tsv').open() as stream:
        observed = {(row['arm'], int(row['pass'])): int(row['pack_n'])
                    for row in csv.DictReader(stream, delimiter='\t')}
    assert observed['boundary', 100] == probes[-2]['pack_n'] != probes[5]['pack_n']
    write(report / 'R21-paths-probes.tsv', probes)
    pricing = [row for arm, before, current in comparisons for row in measure(arm, before, current)]
    write(report / 'R21-paths-paid.tsv', pricing)
