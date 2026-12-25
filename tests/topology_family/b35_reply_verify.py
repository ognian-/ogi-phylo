"""Reissue permission histories, verify cached queries and audit all paid roots."""
import argparse
import csv
import gzip
import hashlib
from pathlib import Path

from b29_reply_verify import emit, rows
from b35_reply_check import ANSWER, INVALID, LIFETIME, REVISIT, STOP, TRACE, verify
from b35_reply_costs import account, CHARGES, CLOCKS, TOTALS, TIMES
from b35_reply_fixture import FIELDS, fixture
from b35_reply_inputs import PAID, first_counts, reconstruct
from b35_reply_physical import graph
from b35_reply_trace import PLACEMENTS, REMOTE
from b35_reply_windows import BANKS, SCHEDULE, TIMING


CHARTS = ('B34', 'B35')
RAW = ('build', 'flow', 'work', 'menus', 'local', 'requests', 'envelope', 'queries')
DERIVED = dict(answers=ANSWER, revisit=REVISIT, placements=PLACEMENTS, remote=REMOTE, stopping=STOP,
               invalidation=INVALID, purchases=PAID, lifetime=LIFETIME, trace=TRACE, banks=BANKS,
               schedule=SCHEDULE, windows=TIMING, charges=CHARGES, summary=TOTALS, cpu=CLOCKS, timings=TIMES)


def sources(work, root):
    return {'B33': root/'larch3-A33-B33.E0k2xWC6/enrichment',
            'B34': root/'larch3-A34-B34.5CDG4dw9/enrichment', 'B35': work.parent/'enrichment'}


def digests(work, inputs):
    files = [('protocol', work/'protocol.txt'), ('B33/full/batches', inputs['B33']/'full/batches.tsv'),
             ('B34/prior_flow', inputs['B34'].parent/'replies/B34/flow.tsv'),
             ('B34/prior_extra', inputs['B34'].parent/'replies/reply-extra.tsv')]
    for name in CHARTS:
        files += [(name+'/'+key, inputs[name]/(key+'.tsv')) for key in
                  ('claims', 'draws', 'packets', 'full/restricted', 'full/batches', 'roles/index',
                   'roles/prices', 'roles/trials', 'roles/counts', 'roles/buys')]
        files += [(name+'/replies/'+key, work/name/(key+'.tsv')) for key in
                  (*RAW, 'roles', 'basket', 'choices', 'kept', 'prices', 'ties', 'decisions', 'transfer', 'window-buys')]
        files += [(name+'/replies/mask', work/name/'mask.bin')]
    for name, path in files:
        with path.open('rb') as f:
            yield name, path.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()
    with (inputs['B35']/'counts.tsv').open('rb') as f:
        consumed = b''.join(next(f) for _ in range(5))
        assert consumed.endswith(b'\n')
        yield 'B35/counts_first_panel_initial', len(consumed), hashlib.sha256(consumed).hexdigest()
    for name in CHARTS:
        digest, n = hashlib.sha256(), 0
        with gzip.open(work/name/'vectors.tsv.gz', 'rb') as f:
            while block := f.read(2**20):
                digest.update(block)
                n += len(block)
        yield name+'/replies/vectors', n, digest.hexdigest()


def check_chart(work, helper, scratch, chart, old, source):
    output = work/chart
    plan = reconstruct(old, source, output)
    return assess(output, source, plan, graph(helper, scratch, source, output, plan))


def assess(output, source, plan, physical):
    projection, proof, strata, paid, terms, remote = physical
    result = verify(source, output, plan, projection, proof, strata, terms, remote)
    result.update(account(output, plan))
    return dict(**result, closure=[dict(stage=k, **values) for k, values in proof.items()],
                strata=[dict(stage=k, membership=m, **values) for (k, m), values in strata.items()],
                paid=[dict(stage=k, **values) for k, values in paid.items()], projection=[projection])


def compute(work, root, scratch):
    inputs = sources(work, root)
    tables = {}
    for previous, chart in zip(('B33', 'B34'), CHARTS, strict=True):
        tables[chart] = check_chart(work, scratch/'check', scratch, chart, inputs[previous], inputs[chart])
        for key in RAW:
            tables[chart][key] = list(rows(work/chart/(key+'.tsv')))
    return tables


def publish(work, root, tables, check):
    inputs = sources(work, root)
    first_counts(inputs['B35'], tables['B35']['flow'])
    for name in (*RAW, 'closure', 'projection', 'strata', 'paid', *DERIVED):
        labels = DERIVED.get(name)
        combined = []
        for chart in CHARTS:
            for r in tables[chart][name]:
                if isinstance(r, dict):
                    if labels is None:
                        labels = list(r)
                    assert labels == list(r)
                    combined.append([chart, *r.values()])
                else:
                    combined.append([chart, *r])
                assert len(combined[-1]) == len(labels)+1
        emit(work/('reply-'+name+'.tsv'), ['chart', *labels], combined, check)
    emit(work/'reply-fixture.tsv', FIELDS, fixture(), check)
    emit(work/'reply-sources.tsv', 'source bytes sha256'.split(), digests(work, inputs), check)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('work', type=Path)
    parser.add_argument('root', type=Path)
    parser.add_argument('scratch', type=Path)
    args = parser.parse_args()
    if not __debug__:
        raise RuntimeError('checking requires Python assertions')
    csv.field_size_limit(2**22)
    receipts = compute(args.work, args.root, args.scratch)
    publish(args.work, args.root, receipts, args.check)
