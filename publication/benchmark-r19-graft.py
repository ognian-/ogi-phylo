#!/usr/bin/env python3
"""Read the seam, two charts, receipt checks and their clocks."""
import csv
import hashlib
import json
from pathlib import Path
import sys


def check(test, name):
    if not test:
        raise ValueError(f'Inconsistent trial {name}')


def main(root):
    out = csv.writer(sys.stdout, delimiter='\t', lineterminator='\n')
    out.writerow('trial phase exit wall_s user_s system_s lower tree ua chart_work producer_work checks witness_sha256'.split())

    def row(trial, phase, lo='-', score='-', ua='-', chart='-', work='-', checks='-', witness='-', status=0):
        name = phase if trial == 'shared' else phase + '-' + trial
        check(int((root / (name + '.rc')).read_text()) == status, name)
        times = (root / (name + '.time')).read_text().split()
        check(len(times) == 3 and all(float(t) >= 0 for t in times), name)
        out.writerow([trial, phase, status, *times, lo, score, ua, chart, work, checks, witness])

    def load(f):
        return json.loads((root / f).read_bytes())

    seam = load('seam.json')['seam_search']
    assigned = load('assign.json')
    check(seam['all_proper_edges_complete'] and seam['exact_within_completed_seams'], 'seam')
    check(assigned['TOTAL'] == seam['independently_scored']['parsimony_total'], 'assign')
    row('shared', 'seam')
    row('shared', 'assign', score=assigned['TOTAL'], ua=assigned['actual_UA'], witness=assigned['native']['sha256'])
    for trial in ('dc', 'old'):
        final = load(trial + '/FINAL.json')
        result = final['terminal_chart']
        score, ua = result['score']['TOTAL'], result['score']['actual_UA']
        digest = hashlib.sha256((root / trial / 'witness.pb').read_bytes()).hexdigest()
        check(final['terminal_chart_exact'] and digest == result['witness']['sha256'], trial)
        row(trial, 'merge', score=score, ua=ua, chart=final['native_chart']['work'], witness=digest)
        if trial == 'dc' and (root / 'prior-witness-check/check-dc.rc').is_file():
            row(trial, 'prior-witness-check/check', status=2)
        for phase in ('issue', 'check'):
            data = load(phase + '-' + trial + '.json')
            check(data['verified'] and data['lower_bound'] == 52783 and data['upper_bound'] == score
                  and data['actual_ua'] == ua and data['witness_sha256'] == digest, trial)
            row(trial, phase, 52783, score, ua, work=data['work'] if phase == 'issue' else '-',
                checks=data['verify_work'], witness=digest, status=3 if phase == 'issue' else 0)
        audit = load('audit-' + trial + '.json')
        check(audit['TOTAL'] == score and audit['actual_UA'] == ua and audit['native']['sha256'] == digest
              and audit['leaves'] == 33039 and audit['sites'] == 29903, trial)
        row(trial, 'audit', score=score, ua=ua, witness=digest)


if __name__ == '__main__':
    main(Path(sys.argv[1]))
