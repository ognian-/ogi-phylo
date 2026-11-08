#!/usr/bin/env python3
"""Root-only serial acquisition, after review/commit/Release/native drainage.

The author does not execute this program. Root runs the generated verifier plan
with the existing current-closure driver; old verifier PASSes are not promoted.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import signal
import struct
import subprocess
import sys
import time

BASE = Path('/home/ogi-agent/github/ogi-phylo-results')
C327 = BASE/'campaign327-larch359.0x2673kq'
C328 = BASE/'campaign328-larch360.xkeeyumq'
C329 = BASE/'campaign329-larch361.q6ahhja6'
MIB = 1 << 20
SEED_OBSERVATIONS = BASE/'campaign278-larch310.dcs6m8o_/seedtree-chart-optimize-positive-owned.pb'
SEED_VERIFIER = BASE/'campaign314-larch346.iajw9sa0/full-seed-session/verify-seed-session.py'
MAT_OBSERVATIONS = BASE/'startmat-rs-drewqsup/verify_observations.py'
MAT = Path('/home/ogi-agent/matsen/larch/data/startmat/startmat_no_ancestral.pb.gz')
REFERENCE = Path('/home/ogi-agent/matsen/larch/data/startmat/refseq.txt.gz')

def digest(path):
    path = Path(path); h = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(MIB), b''):
            h.update(chunk)
    return dict(path=str(path.resolve()), bytes=path.stat().st_size, sha256=h.hexdigest())

def write(path, value):
    with Path(path).open('x') as stream:
        if isinstance(value, str):
            stream.write(value)
        else:
            json.dump(value, stream, indent=2); stream.write('\n')

def same_bytes(a, b):
    if Path(a).stat().st_size != Path(b).stat().st_size:
        return False
    with Path(a).open('rb') as left, Path(b).open('rb') as right:
        while True:
            x, y = left.read(MIB), right.read(MIB)
            if x != y:
                return False
            if not x:
                return True

def child_limits():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_AS, (16 << 30, 16 << 30))

def run(directory, label, argv):
    before = resource.getrusage(resource.RUSAGE_CHILDREN); start = time.monotonic()
    process = subprocess.Popen(list(map(str, argv)), stdin=subprocess.DEVNULL,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               start_new_session=True, preexec_fn=child_limits)
    try:
        out, err = process.communicate(timeout=1800)
    except BaseException:
        os.killpg(process.pid, signal.SIGKILL); process.communicate(); raise
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    stdout, stderr = directory/(label+'.stdout'), directory/(label+'.stderr')
    stdout.write_bytes(out); stderr.write_bytes(err)
    write(directory/(label+'.json'), dict(argv=list(map(str, argv)), exit_code=process.returncode,
          wall_seconds=time.monotonic()-start, child_user_seconds=after.ru_utime-before.ru_utime,
          child_system_seconds=after.ru_stime-before.ru_stime, child_peak_rss_kib=after.ru_maxrss,
          peak_scope='cumulative child high-water maximum since this runner started; nonadditive and not phase-local kernel RSS',
          stdout=digest(stdout), stderr=digest(stderr)))
    assert process.returncode == 0 and not err, (label, process.returncode, err.decode(errors='replace'))
    rows = [json.loads(line) for line in out.decode().splitlines() if line.startswith('{')]
    assert rows and rows[-1]['phase'] == 'workspace_destroyed'
    assert rows[-1]['main_current_bytes'] == rows[-1]['result'] == 0
    return rows

def frames(path, destination):
    """Independent held format2 framing; no producer/checkpoint decoder call."""
    assert Path(path).stat().st_size <= 1 << 30
    data = Path(path).read_bytes(); at = 0
    def raw(size):
        nonlocal at
        assert 0 <= size <= len(data)-at
        value = data[at:at+size]; at += size; return value
    def word():
        return struct.unpack('<Q', raw(8))[0]
    assert raw(8) == b'L3PBANK\0'
    header = tuple(word() for _ in range(17))
    assert header[0:2] == (2, 1) and header[3] <= 64
    mode, count, total = word(), word(), word()
    assert mode == 1 and 1 <= count <= 65 and 1 <= total <= 100000
    partitions = tuple(tuple(word() for _ in range(6)) for _ in range(count))
    members = []
    for _ in range(3):
        count = word(); assert 1 <= count <= header[10]
        members.append(tuple(raw(word()).hex() for _ in range(count)))
    roster, frame_metadata = [], []
    for ordinal in range(header[3]+1):
        actual, normalization, objective, size = word(), word(), word(), word()
        assert actual == ordinal and normalization in (0, 1, 2) and objective == 1
        frame_metadata.append((actual, normalization, objective, size))
        payload = raw(size); target = destination/f'bank-frame-{ordinal}.pb'
        with target.open('xb') as stream:
            stream.write(payload)
        roster.append(digest(target))
    assert raw(8) == b'L3PBEND\0' and at == len(data)
    return dict(header=header, partitions=partitions, members=members, frame_metadata=frame_metadata, roster=roster)

def cases():
    small = C327/'science/two-explicit-loci'
    seed = json.loads((small/'two-loci-input.json').read_text())
    large = json.loads((C328/'startmat-input-metadata.json').read_text())
    return [dict(name='seedtree', bank=small/'second.bank', builder=small/'second.builder',
                 metadata=small/'two-loci-input.json', leaves=597, sites=29903, classes=1110,
                 band=(8, 9), ports=seed['marked_ports'], starts=2, seed=19),
            dict(name='startmat', bank=C328/'startmat-protected-retry2/final.bank',
                 builder=C329/'startmat-real-compact361/compact.builder',
                 metadata=C328/'startmat-input-metadata.json', leaves=33039, sites=29903,
                 classes=14966, band=(2, 13),
                 ports=[dict(role=p['role'], members=p['clade']['members']) for p in large['plan_roles']],
                 starts=1, seed=19)]

def verifier_commands(case, payload, ordinal, args, root):
    if case['name'] == 'seedtree':
        return dict(original_observations_and_independent_whole_sankoff=[
                    sys.executable, '-I', '-B', str(SEED_VERIFIER), str(SEED_OBSERVATIONS), str(payload)])
    prefix = root/f'verifier-assigned-{ordinal}'
    candidate, mapping = str(prefix)+'.fitch-0.pb', str(prefix)+'.fitch-0.map'
    return dict(original_observations=[sys.executable, '-I', '-B', str(MAT_OBSERVATIONS),
                                      str(MAT), str(REFERENCE), str(payload)],
                current_whole_assignment=[str(args.ogi_phylo), '--format', 'native', '--workers', '1',
                    '--memory-bytes', '8589934592', '--validate', '--fitch', '--fitch-workers', '1',
                    '--fitch-job-bytes', '4294967296', '--fitch-tile-sites', '64',
                    '--fitch-max-node-site-work', '1000000000000', '--fitch-save-prefix', str(prefix), str(payload)],
                independent_whole_sankoff=[str(args.verify_fitch), '--source', str(payload),
                    '--candidate', candidate, '--map', mapping, '--id', '0', '--memory-bytes', '8589934592'])

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--adapter', type=Path, required=True); p.add_argument('--output', type=Path, required=True)
    p.add_argument('--ogi-phylo', type=Path, required=True); p.add_argument('--verify-fitch', type=Path, required=True)
    p.add_argument('--case', choices=('both', 'seedtree', 'startmat'), default='both')
    args = p.parse_args(); root = args.output; root.mkdir(exist_ok=False, parents=True)
    selected = [c for c in cases() if args.case == 'both' or c['name'] == args.case]
    inputs = [args.adapter, args.ogi_phylo, args.verify_fitch, Path(__file__), SEED_VERIFIER,
              SEED_OBSERVATIONS, MAT_OBSERVATIONS, MAT, REFERENCE]
    inputs += [c[key] for c in selected for key in ('bank', 'builder', 'metadata')]
    pinned = [digest(path) for path in sorted(set(inputs), key=str)]
    write(root/'input-pins.json', pinned)
    verification, results = [], []
    for case in selected:
        directory = root/case['name']; directory.mkdir()
        plan = directory/'plan.txt'; lo, hi = case['band']
        text = f"APP362_PLAN 1 {case['leaves']} {case['sites']} {case['classes']} {lo} {hi} {len(case['ports'])}\n"
        for port in case['ports']:
            assert 1 <= len(port['members']) <= 64 and all('\n' not in n and 0 < len(n.encode()) < 1023 for n in port['members'])
            text += f"{port['role']} {len(port['members'])}\n"+'\n'.join(port['members'])+'\n'
        write(plan, text)
        automatic, explicit = directory/'trajectory', directory/'explicit'
        automatic.mkdir(); explicit.mkdir()
        common = [case['bank'], case['builder'], plan]
        automatic_rows = run(directory, 'trajectory', [args.adapter, 'trajectory', *common, automatic, case['starts'], case['seed']])
        explicit_rows = run(directory, 'explicit', [args.adapter, 'replay', *common, explicit, automatic/'replay.txt'])
        trajectory = next(row for row in automatic_rows if row['phase'] == 'trajectory')
        assert trajectory['published'] and trajectory['domains_committed'] and trajectory['final_verified']
        assert trajectory['loci_published'] <= 2 and trajectory['moves_scored'] <= 512 and trajectory['donors_published'] <= 2
        for rows in (automatic_rows, explicit_rows):
            saved = next(row for row in rows if row['phase']=='owned_checkpoint_after_domain_retirement')
            assert saved['verified'] and saved['classes'] == case['classes']
            assert (saved['total'], saved['ua']) == (saved['reload_total'], saved['reload_ua'])
            assert (saved['total'], saved['ua']) == (trajectory['score'], trajectory['ua_score'])
        for row in automatic_rows:
            if row['phase'] == 'selected_locus' and row['selection_prepared']:
                assert row['raw_eligible_loci'] == row['eligible_loci']+row['metadata_excluded_loci']
                assert 2*row['raw_eligible_loci'] == row['admitted_slots']+row['metadata_excluded_slots']
        assert same_bytes(automatic/'final.pb', explicit/'final.pb'), 'exact owned witnesses differ'
        auto_bank, explicit_bank = frames(automatic/'final.bank', automatic), frames(explicit/'final.bank', explicit)
        assert auto_bank['header'] == explicit_bank['header']
        assert auto_bank['partitions'] == explicit_bank['partitions'] and auto_bank['members'] == explicit_bank['members']
        assert auto_bank['frame_metadata'] == explicit_bank['frame_metadata'], 'complete BANK frame metadata differs'
        assert len(auto_bank['roster']) == len(explicit_bank['roster'])
        for a, b in zip(auto_bank['roster'], explicit_bank['roster']):
            assert same_bytes(a['path'], b['path']), 'complete ordered BANK roster differs'
        assert same_bytes(automatic/'final.builder', explicit/'final.builder'), 'exact ordinary CB2 PLAN/witness identity differs'
        assert next(r for r in explicit_rows if r['phase']=='published_boundary')['next_rng'] == trajectory['next_rng_state']
        owned = [automatic/'final.pb', explicit/'final.pb']+[Path(r['path']) for r in auto_bank['roster']+explicit_bank['roster']]
        unique = []
        for payload in owned:
            alias = next((r for r in unique if same_bytes(r['path'], payload)), None)
            if alias is not None:
                alias['aliases'].append(str(payload)); continue
            row = digest(payload); row['aliases'] = [str(payload)]
            row['commands'] = verifier_commands(case, payload, len(verification), args, root)
            unique.append(row); verification.append(row)
        results.append(dict(case=case['name'], leaves=case['leaves'], sites=case['sites'], classes=case['classes'],
                            starts=case['starts'], max_loci=2, trajectory=trajectory,
                            automatic=digest(automatic/'final.pb'), explicit=digest(explicit/'final.pb'),
                            roster=auto_bank, exact_owned_roster_PLAN_RNG=True,
                            extra_persistence_and_verification_work='Separate native phase rows; never claimed equal.'))
    assert all(digest(row['path']) == row for row in pinned), 'pinned input changed'
    write(root/'verification-plan.json', dict(status='PENDING_ROOT_BOTH_FRESH_SCIENTIFIC_VERIFIERS',
          requirements='Run all commands serially under Root current actual closure. Require exact original-observation PASS and independent whole Sankoff PASS per distinct full byte payload; compare final-payload TOTAL/UA to native final checkpoint. Preserve every failure.',
          alias_policy='Only complete byte comparisons within this current acquisition deduplicate; no historical closure promotion.', payloads=verification))
    write(root/'acquisition-result.json', dict(status='ACQUISITION_PASS_PENDING_BOTH_FRESH_SCIENTIFIC_VERIFIERS',
          cases=results, verifier_plan=str(root/'verification-plan.json'), scientific_qualification=False,
          scope='Bounded selected protected loci; no timing/gain/global plateau/full RS or parity claim.'))

if __name__ == '__main__':
    main()
