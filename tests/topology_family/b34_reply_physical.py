"""Cross-check every mask and charge against a second physical chart reader."""
from array import array
import csv
from pathlib import Path
import subprocess
import sys
import tempfile

import b34_reply_extra as tail
from b29_reply_verify import key_table, record, rows
from b33_reply_physical import vectors


def prepare(tmp, output, plan):
    build = record(output/'build.tsv')
    permissions = array('Q', [1])*(build['permissions']+1)
    stages = {'-': 0}
    focus = 'joint' if output.name == 'B34' else 'Y0'
    for i, row in enumerate(plan.flow, 1):
        stage = row['stage']
        stages[stage] = i
        bit = 1 << i
        for right in plan.rights[stage]:
            permissions[right] |= bit
    assert permissions.itemsize == 8
    if sys.byteorder != 'little':
        permissions.byteswap()
    with (tmp/'owners.bin').open('wb') as f:
        permissions[1:].tofile(f)
    with (tmp/'jobs.tsv').open('w') as f:
        print(build['states'], build['arcs'], stages[focus], len(stages), file=f)
        print('bound 0 0', file=f)
        for r in plan.flow:
            print(r['stage'], stages[r['from']], int(r['stage'] not in ('start', 'reset')), file=f)
    with (tmp/'vectors.tsv').open('w') as f:
        writer = csv.writer(f, delimiter='\t', lineterminator='\n')
        hit = False
        for r in vectors(output):
            if r.pop('stage') == focus:
                writer.writerow(r.values())
                hit = True
            elif hit:
                break
        assert hit
    return focus


def graph(helper, scratch, source, output, plan):
    with tempfile.TemporaryDirectory(dir=scratch) as root:
        tmp = Path(root)
        focus = prepare(tmp, output, plan)
        extra = tail.prepare(tmp, output, plan)
        subprocess.run([str(helper), str(source)+'/', str(output)+'/', root+'/'], check=True)
        extension = tail.verify(tmp, extra)
        proof = key_table(tmp/'closure.tsv', 'stage')
        projection, = rows(tmp/'projection.tsv')
    assert projection['stage'] == focus
    receipt, = [r for r in plan.flow if r['stage'] == focus]
    assert int(projection['count']) == int(receipt['new'])
    build = record(output/'build.tsv')
    assert (int(projection['states']), int(projection['products'])) == (build['states'], build['arcs'])
    work = key_table(output/'work.tsv', 'stage', 'method')
    bound = record(output/'envelope.tsv')
    requests = key_table(output/'requests.tsv', 'stage')
    static = proof['bound']
    assert static['active'] == build['arcs'] and static['active_reads'] == static['mark_reads'] == bound['reads']
    assert len(proof) == len(requests)+1 == len(plan.flow)+1
    for r in plan.flow:
        name = r['stage']
        q, independent = requests[name], proof[name]
        assert int(r['active']) == independent['active']
        assert q['reads'] == independent['mark_reads']
        for k in ('active_reads', 'prior_positive', 'new_positive', 'omitted_positive', 'dropped_positive',
                  'new_parents', 'new_inputs', 'restore_products'):
            assert q[k] == independent[k], (name, k, q[k], independent[k])
        for method in ('demand', 'envelope'):
            result = work[name, method]
            assert result['read_down'] == (independent if method == 'demand' else static)['read_down']
            assert result['outside'] == independent['outside' if method == 'demand' else 'envelope']
    return projection, proof, extension


def targets(labels, stock, output, n):
    span = {}
    places = {}
    for r in rows(output/'roles.tsv'):
        m = labels[int(r['market'])]
        assert m == r['middle']
        start, width = int(r['begin']), int(r['width'])
        assert width > 0 and 0 <= start < start+width <= n
        assert span.setdefault(m, (start, width)) == (start, width)
        role = int(r['upper'])
        key = (m, role)
        parent, index = int(r['parent']), int(r['product'])
        group = places.setdefault(key, {})
        assert 0 <= parent < n and index not in group
        group[index] = parent
    assert span.keys() == stock.keys()
    assert places.keys() == {(m, x) for m, sale in stock.items() for _, x in sale}
    return span, places


def marks(block, n, map_, offered, keep, counts, envelope=None, local=None):
    span, places = map_
    wanted = bytearray(n)
    upper = terms = 0
    for m in keep:
        start, width = span[m]
        for j in range(start, start+width):
            wanted[j] |= 1
        for name in {x for _, x in offered[m]}:
            upper += 1
            q = places[m, name]
            terms += len(q)
            for p in q.values():
                wanted[p] |= 2
    assert len(block) == n
    assert block.translate(bytes(i & 3 for i in range(256))) == wanted
    assert counts['middle'] == wanted.count(1)+wanted.count(3)
    assert counts['parents'] == wanted.count(2)+wanted.count(3)
    assert counts['requested'] == n-wanted.count(0)
    coverage = int.from_bytes(block.translate(bytes((i >> 2) & 1 for i in range(256))), 'little')
    assert counts['requested'] <= coverage.bit_count() == counts['marked']
    if envelope is not None:
        assert coverage & ~envelope == 0
        assert local['upper_names'] == upper and local['upper_terms'] == terms
    else:
        assert counts['upper_terms'] == terms
    return coverage
