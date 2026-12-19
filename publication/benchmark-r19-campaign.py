#!/usr/bin/env python3
"""Check campaign parentage and replay the first and final gains over R18."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys


def digest(path):
    with path.open('rb') as src:
        return hashlib.file_digest(src, 'sha256').hexdigest()


def require(test, path, what):
    if not test:
        raise ValueError(f"{path} failed {what}")


def replay(src, dest, binary, issued):
    dest.mkdir(parents=True)
    for name in ('source.pb', 'proof.txt', 'witness.pb', 'plan.txt'):
        if (src / name).exists():
            shutil.copyfile(src / name, dest / name)
    cmd = [str(binary), 'verify', '--certificate', str(dest),
           '--verify-work', '120000000000', '--memory-mib', '8192', '--seconds', '600']
    (dest.parent / 'argv.json').write_text(json.dumps(cmd) + '\n')
    p = subprocess.run(cmd, env={'PATH': '/nonexistent', 'LC_ALL': 'C'}, capture_output=True)
    (dest.parent / 'replay.json').write_bytes(p.stdout)
    (dest.parent / 'stderr').write_bytes(p.stderr)
    p.check_returncode()
    checked = json.loads(p.stdout)
    for k in ('verified', 'lower_bound', 'upper_bound', 'source_sha256',
              'observations_sha256', 'reference_sha256', 'proof_sha256',
              'witness_sha256', 'actual_ua'):
        require(issued.get(k) == checked.get(k), dest, k)
    return checked['verify_work']


def audit(case, panel, baseline, args):
    root = args.root / panel / case / 'solution'
    if not (root / 'RUN.json').is_file():
        return
    run = json.loads((root / 'RUN.json').read_bytes())
    campaign = run.get('campaign', [])
    if not campaign:
        return
    require(not run['resume'] and not run['prior'], root, 'cold input')
    producer, checks = (run[k] - sum(s[k] for s in campaign) for k in ('work', 'verify_work'))
    require(min(producer, checks) >= 0, root, 'opening charges')
    proofs = {}
    seen = False
    for i, stage in enumerate(campaign):
        name = 'certificate' if i == run['winner'] else f'step-{i}'
        d = root / name
        producer += stage['work']
        checks += stage['verify_work']
        require(stage['stage'] == i and stage['work'] <= stage['cap'], d, 'index or cap')
        if not (d / 'RESULT.json').exists():
            require(not stage['saved'] and stage['work'] == stage['cap'], d, 'failed grant')
            continue
        row = json.loads((d / 'RESULT.json').read_bytes())
        require(row['verified'] and row['lower_bound'] == stage['lower'], d, 'endpoint')
        for k in ('work', 'verify_work'):
            require(row[k] == stage[k], d, k)
        for label, key in [('parent', 'prior_proof_sha256'), ('donor', 'donor_proof_sha256')]:
            index = stage.get(label)
            if index is None:
                require(key not in row, d, f'unexpected {key}')
            else:
                require(index < i and index in proofs and proofs[index] == row[key], d, label)
                if label == 'parent':
                    require(stage['lower'] >= campaign[index]['lower'], d, 'decrease')
        require(digest(d / 'source.pb') == row['source_sha256'], d, 'source')
        require(digest(d / 'proof.txt') == row['proof_sha256'], d, 'proof')
        proofs[i] = row['proof_sha256']
        event = stage['lower'] > baseline and not seen
        seen |= event
        cost = None
        final_gain = name == 'certificate' and stage['lower'] > baseline
        if args.replay and (event or final_gain):
            dest = args.replay / panel / case / name / 'proof'
            cost = replay(d, dest, args.binary, row)
        with (d / 'proof.txt').open() as f:
            header = dict(item.split('=', 1) for item in f.readline().split() if '=' in item)
            splits = leaves = 0
            if header.get('hybrid_nodes'):
                for record in f:
                    if record.startswith('topology_certify_hybrid '):
                        splits += ' kind=split ' in record
                        leaves += ' kind=leaf ' in record
                require(splits + leaves == int(header['hybrid_nodes']) and leaves == splits + 1,
                        d, 'branch tree')
        terms = [header.get('hybrid_' + k) for k in
                 ('numerator', 'denominator', 'extra_numerator', 'extra_denominator', 'prime')]
        yield (panel, case, i, stage['policy'], stage['parent'], stage.get('donor'),
               stage['lower'], producer, checks, stage['end_ns'], baseline, int(event),
               int(name == 'certificate'), cost, *terms, splits, leaves, proofs[i])
    require(run['winner'] in proofs, root, 'winner')
    require(campaign[run['winner']]['lower'] == max(campaign[i]['lower'] for i in proofs),
            root, 'best stage')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    parser.add_argument('--replay', type=Path)
    parser.add_argument('--binary', type=Path)
    args = parser.parse_args()
    if args.replay:
        if not args.binary:
            parser.error('--replay requires --binary')
        args.replay.mkdir(parents=True)
        args.binary = args.binary.resolve(strict=True)
        (args.replay / 'binary.sha256').write_text(f'{digest(args.binary)}  {args.binary}\n')
    out = csv.writer(sys.stdout, delimiter='\t', lineterminator='\n')
    out.writerow(('panel case stage policy parent donor lower producer checks end_ns baseline first_gain '
                  'winner replay_work paid_n paid_d extra_n extra_d prime splits leaves proof_sha256').split())
    for panel in ('cold', 'repeat'):
        with Path(__file__).with_name(f'R18-{panel}-solutions.tsv').open() as f:
            for row in csv.DictReader(f, delimiter='\t'):
                for line in audit(row['case'], panel, int(row['lower']), args):
                    out.writerow('-' if v is None else v for v in line)


if __name__ == '__main__':
    main()
