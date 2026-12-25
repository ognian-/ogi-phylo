"""Reissue permission masks for the independent opposite-daughter reader."""
from array import array
import csv
from pathlib import Path
import subprocess
import sys
import tempfile

from b29_reply_verify import key_table, record, rows
from b33_reply_physical import vectors
from b35_reply_inputs import WINDOWS


def prepare(tmp, output, plan):
    build = record(output/'build.tsv')
    permissions = array('Q', [1])*(build['permissions']+1)
    jobs = {'bound': (0, 0)}
    for row in plan.flow:
        name, prior = row['stage'], row['from']
        jobs[name] = (list(jobs).index(prior) if prior != '-' else 0, int(prior != '-'))
        if name in WINDOWS:
            for bank in '01':
                jobs[name+'-'+bank] = (list(jobs).index(name), 0)
    assert len(jobs) < 64 and permissions.itemsize == 8
    for i, stage in enumerate(jobs):
        if not i:
            continue
        bit = 1 << i
        for right in plan.rights[stage.split('-')[0]]:
            permissions[right] |= bit
    if sys.byteorder != 'little':
        permissions.byteswap()
    with (tmp/'owners.bin').open('wb') as f:
        permissions[1:].tofile(f)
    with (tmp/'jobs.tsv').open('w') as f:
        print(build['states'], build['arcs'], list(jobs).index(plan.terminal), len(jobs), file=f)
        for k, v in jobs.items():
            print(k, *v, file=f)
    with (tmp/'vectors.tsv').open('w') as f:
        writer = csv.writer(f, delimiter='\t', lineterminator='\n')
        hit = False
        for r in vectors(output):
            if r.pop('stage') == plan.terminal:
                writer.writerow(r.values())
                hit = True
            elif hit:
                break
        assert hit
    return list(jobs)


def graph(helper, scratch, source, output, plan):
    with tempfile.TemporaryDirectory(dir=scratch) as root:
        tmp = Path(root)
        jobs = prepare(tmp, output, plan)
        subprocess.run([str(helper), str(source)+'/', str(output)+'/', root+'/'], check=True)
        proof = key_table(tmp/'closure.tsv', 'stage')
        projection, = rows(tmp/'projection.tsv')
        strata = key_table(tmp/'strata.tsv', 'stage', 'membership')
        paid = key_table(tmp/'paid.tsv', 'stage')
        terms = list(rows(tmp/'terms.tsv'))
        remote = list(rows(tmp/'remote.tsv'))
    assert list(proof) == jobs and projection['stage'] == plan.terminal
    assert list(paid) == ['start', *plan.payments]
    assert int(projection['count']) == paid[plan.terminal]['count']
    build = record(output/'build.tsv')
    assert (int(projection['states']), int(projection['products'])) == (build['states'], build['arcs'])
    work = key_table(output/'work.tsv', 'stage', 'method')
    bound = record(output/'envelope.tsv')
    requests = key_table(output/'requests.tsv', 'stage')
    static = proof['bound']
    assert static['active'] == build['arcs'] and static['active_reads'] == static['mark_reads'] == bound['reads']
    for r in plan.flow:
        name = r['stage']
        if name in paid:
            assert paid[name] == dict(active=int(r['active']), count=int(r['new']))
        q, independent = requests[name], proof[name]
        assert int(r['active']) == independent['active']
        for k, field in (('reads', 'mark_reads'), ('active_reads', 'active_reads')):
            assert q[k] == (independent[field] if q['requested'] else 0)
        for k in ('prior_positive', 'new_positive', 'omitted_positive', 'dropped_positive',
                  'new_parents', 'new_inputs', 'restore_products'):
            assert q[k] == independent[k], (name, k, q[k], independent[k])
        for method in ('demand', 'envelope'):
            result = work[name, method]
            assert result['read_down'] == (independent if method == 'demand' else static)['read_down']
            assert result['outside'] == independent['outside' if method == 'demand' else 'envelope']
        if name in WINDOWS:
            assert sum(strata[name, str(i)]['states'] for i in range(8)) == build['states']
            assert sum(strata[name, str(i)]['visits'] for i in range(8)) == build['arcs']
            assert sum(strata[name, str(i)]['terms'] for i in range(8)) == 2*int(r['active'])
    print(output.name, len(jobs), 'verified masks,', len(paid), 'dense root counts,',
          projection['menus'], 'terminal prices reconstructed', flush=True)
    return projection, proof, strata, paid, terms, remote
