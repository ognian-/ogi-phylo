"""Run the frozen B35 native experiment with a new chart and actual D labels."""
import argparse
import csv
from pathlib import Path
import os
import subprocess as sp
import sys
import tempfile

from b36_enrich import HERE, PREV, BONUSES, hashed


def labels(text, arms):
    # Simultaneous substitution is necessary when a new label was an old one.
    import re
    tags = dict(zip(('D1', 'D3', 'D6', 'D9'), (f'D{x}' for x in arms), strict=True))
    return re.sub(r'\bD[1369]\b', lambda m: tags[m[0]], text)


def program(scratch, source, name, arms, number):
    def write(path, text):
        (scratch/path).write_text(labels(text, arms))

    def read(path):
        return (HERE/path).read_text()

    def compile_one(name):
        sp.run([os.environ.get('CXX', 'g++'), '-O2', '-std=c++20', '-march=native',
                '-I', HERE, scratch/(name+'.cpp'), '-lgmpxx', '-lgmp', '-o', scratch/name], check=True)

    if name == 'run':
        write('run.cpp', read('b35_reply.cpp').replace('"B35"', f'"B{number}"'))
        compile_one(name)
        return
    write('check.cpp', read('b35_reply_proof.cpp'))
    trace = read('b35_reply_trace.hpp')
    # B35's fixed four grants have no meaning in a new inventory. Use
    # the complete separate sibling experiment for these receipt fields.
    assert 'fresh|=q.name=="D1";' in trace
    write('b35_reply_trace.hpp', trace.replace('for(auto& q:p.jobs)fresh|=q.name=="D1";', ''))
    compile_one(name)
    inventory = read('b35_reply_inputs.py')
    assert 'if fresh:\n        remote_input(appearance, splits)' in inventory
    write('b35_reply_inputs.py', inventory.replace('if fresh:\n        remote_input(appearance, splits)', '')
          .replace("output.name == 'B35'", f"output.name == 'B{number}'")
          .replace('ARMS = (1, 3, 6, 9)', f'ARMS = {tuple(arms)}'))
    callback = read('b35_reply_trace.py')
    assert "assert 'D1' not in plan.rights" in callback
    write('b35_reply_trace.py', callback.replace("assert 'D1' not in plan.rights",
                                                 "assert 'D1' in plan.rights"))
    sys.path.insert(0, str(scratch))


def collect(work, source, previous, scratch, chart, arms):
    target = work/chart
    target.mkdir(parents=True)
    (work/'protocol.txt').write_bytes((HERE/'b36_reply_protocol.txt').read_bytes())
    for name in ('claims.tsv', 'packets.tsv'):
        (scratch/name).symlink_to(source/name)

    def value(x):
        with (x/'full/batches.tsv').open() as f:
            row, = csv.DictReader(f, delimiter='\t')
            return row['optimum']

    command = [scratch/'run', chart, str(source)+'/', value(previous), value(source),
               str(scratch)+'/', str(target)+'/']
    with (target/'vectors.tsv.gz').open('wb') as file:
        with sp.Popen(command, stdout=sp.PIPE) as stream:
            sp.run(['gzip', '-n', '-1'], stdin=stream.stdout, stdout=file, check=True)
            assert stream.wait() == 0


def audit(work, source, previous, scratch, chart, check):
    from b29_reply_verify import emit, rows
    from b35_reply_verify import check_chart, DERIVED, RAW
    from b35_reply_inputs import first_counts
    assert (work/'protocol.txt').read_bytes() == (HERE/'b36_reply_protocol.txt').read_bytes()
    csv.field_size_limit(2**25)
    result = check_chart(work, scratch/'check', scratch, chart, previous, source)
    for k in RAW:
        result[k] = list(rows(work/chart/(k+'.tsv')))
    first_counts(source, result['flow'])
    for k in (*RAW, 'closure', 'projection', 'strata', 'paid', *DERIVED):
        labels = DERIVED.get(k)
        records = []
        for r in result[k]:
            if isinstance(r, dict):
                if labels is None:
                    labels = list(r)
                assert labels == list(r)
                r = list(r.values())
            assert len(r) == len(labels)
            records.append([chart, *r])
        emit(work/('reply-'+k+'.tsv'), ['chart', *labels], records, check)
    records = [(p.name, p.stat().st_size, hashed(p)) for p in sorted((work/chart).iterdir())
               if p.is_file() and p.suffix in ('.gz', '.bin', '.tsv')]
    emit(work/'reply-sources.tsv', ['file', 'bytes', 'sha256'], records, check)


def run(mode, work, source, previous, number, arms):
    if not __debug__:
        sys.exit('assertions required')
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp)
        chart = f'B{number}'
        program(path, source, 'run' if mode=='collect' else 'check', arms, number)
        if mode == 'collect':
            collect(work, source, previous, path, chart, arms)
        else:
            audit(work, source, previous, path, chart, mode == 'check')


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('mode', choices=['collect', 'audit', 'check'])
    p.add_argument('work', type=Path)
    p.add_argument('data', type=Path)
    opt = p.parse_args()
    run(opt.mode, opt.work.resolve(), opt.work.resolve().parent/'enrichment',
        opt.data.resolve()/PREV/'enrichment', 36, BONUSES)
