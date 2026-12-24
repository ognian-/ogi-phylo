"""Reissue permission histories, replay the physical proof and audit purchases."""
import argparse
import csv
import gzip
import hashlib
from pathlib import Path

from b29_reply_verify import emit, rows
from b34_reply_extra import EXTRA
from b34_reply_check import ANSWER, verify
from b34_reply_costs import account, CHARGES, CLOCKS, TOTALS, TIMES
from b34_reply_inputs import reconstruct, sources
from b34_reply_physical import graph

CHARTS = ('B33', 'B34')
RAW = ('build', 'flow', 'work', 'menus', 'local', 'requests', 'envelope', 'fixture')
DERIVED = dict(extra=EXTRA, answers=ANSWER, charges=CHARGES, summary=TOTALS, cpu=CLOCKS, timings=TIMES,
               purchases='stage purchases grants isolated interactions gain'.split())


def fixture(output):
    # Literal trees under the old and extended permissions. Before the
    # grant AC cannot resolve, even though its outside context exists.
    trees = ('((AB)C)', '((AC)B)')
    expected = []
    for grant in (0, 1):
        active = trees[:1+grant]
        a = sum('A' in t for t in active)
        c = sum('C' in t for t in active)
        ac = sum('(AC)' in t for t in active)
        assert a == c == len(active)
        expected.append([grant, 1, len(active), 1, 0, a, c, ac, 4+grant, 1+2*grant, grant])
    assert [list(map(int, r.values())) for r in rows(output/'fixture.tsv')] == expected


def digests(work, inputs):
    files = [('protocol', work/'protocol.txt'), ('B32/full/batches', inputs['B32']/'full/batches.tsv'),
             ('B33/prior_menus', inputs['B33'].parent/'replies/B33/menus.tsv')]
    for name in CHARTS:
        files += [(name+'/'+key, inputs[name]/(key+'.tsv')) for key in
                  ('claims', 'draws', 'packets', 'full/restricted', 'full/batches', 'counts', 'roles/index',
                   'roles/prices', 'roles/trials', 'roles/counts', 'roles/buys')]
        files += [(name+'/replies/'+key, work/name/(key+'.tsv')) for key in
                  (*RAW, 'roles', 'basket', 'choices', 'kept', 'prices', 'ties', 'decisions', 'transfer')]
        files += [(name+'/replies/mask', work/name/'mask.bin')]
    for name, path in files:
        with path.open('rb') as f:
            yield name, path.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()
    for name in CHARTS:
        digest, n = hashlib.sha256(), 0
        with gzip.open(work/name/'vectors.tsv.gz', 'rb') as f:
            while block := f.read(2**20):
                digest.update(block)
                n += len(block)
        yield name+'/replies/vectors', n, digest.hexdigest()


def check_chart(work, helper, scratch, chart, old, source):
    output = work/chart
    fixture(output)
    plan = reconstruct(old, source, output)
    projection, proof, extra = graph(helper, scratch, source, output, plan)
    print(chart, len(proof), 'outside masks reconstructed,', projection['stage'], 'physical projection verified',
          flush=True)
    cases = verify(source, output, plan, projection)
    charges, cpu, summary, times = account(output, plan, cases)
    return dict(extra=extra, answers=cases, purchases=plan.purchases, charges=charges, summary=summary, cpu=cpu, timings=times,
                closure=[dict(stage=k, **values) for k, values in proof.items()], projection=[projection])


def execute(work, root, scratch, check):
    inputs = sources(work, root)
    tables = {}
    for previous, chart in zip(('B32', 'B33'), CHARTS, strict=True):
        tables[chart] = check_chart(work, scratch/'check', scratch, chart, inputs[previous], inputs[chart])
        for key in RAW:
            tables[chart][key] = list(rows(work/chart/(key+'.tsv')))
    for name in (*RAW, 'closure', 'projection', *DERIVED):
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
    execute(args.work, args.root, args.scratch, args.check)
