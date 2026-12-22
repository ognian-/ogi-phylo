"""Recompute the literal d10 witness scores and collate A17 menu replay."""
from csv import DictReader
from hashlib import file_digest
import json
from pathlib import Path
import re
from shutil import copyfile
from sys import argv

from a15_founder import Experiment
from optimal import check
from signals import measurements


def sha(path):
    with path.open('rb') as f:
        return file_digest(f, 'sha256').hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def rows(path):
    with path.open() as stream:
        return list(DictReader(stream, delimiter='\t'))


def observations(e, path):
    cols = [c for c in e.columns if len(set(c)) > 1]
    with path.open('w') as stream:
        print(e.n, len(cols), file=stream)
        for row in zip(*cols, strict=True):
            print(''.join(f'{v:x}' for v in row), file=stream)


def collect(e, root, out):
    ref = root / 'larch3-A16-B16.MlbTX4vQ/pool/both'
    expected = read(ref / 'RESULT.json')
    prefix = 'd10-expand'
    paths = [out / f'new{i}.tsv' for i in range(1, 4)]
    panels = ['union', 'batch1', 'batch2', 'batch3', 'target', 'combined']
    counts = {}
    with (out / f'{prefix}.tsv').open('w') as stream:
        for i, name in enumerate(panels):
            folder = out / name
            paths.extend(sorted(folder.glob('*')))
            r = read(folder / 'RESULT.json')
            for k in ('reference_sha256', 'observations_sha256', 'mask_order', 'score'):
                check(r[k] == expected[k], f'changed {k}')
            check(r['complete'] and not r['global_coverage'], 'wrong scope')
            check(sha(folder / r['witness']) == r['witness_sha256'], 'witness pin')
            price, _, masks, _ = measurements(folder / r['witness'], e.ranks, e.identity, e.columns)
            check(price == r['score'] == 629 and len(masks) == 2*e.n - 1, 'witness')
            history = rows(folder / 'batches.tsv')
            row = history[-1]
            counts[name] = int(row['optimum'])
            check(int(r['named_count']) == counts[name] and row['roots'] == '3', 'wrong roots')
            if name == 'target':
                check(history[0] == rows(out / 'union/batches.tsv')[0], 'target initial prices')
            produced, verified = [read(out / f'{name}-{task}.json') for task in ('produce', 'verify')]
            check(produced['complete'] and verified['complete'] and
                  verified['operation'] == 'verify-symbolic', 'unfinished')
            stats = dict(work=produced['work'], peak_bytes=produced['peak_bytes'],
                         elapsed_ns=produced['elapsed_ns'], verify_work=verified['work'],
                         verify_peak=verified['peak_bytes'], verify_ns=verified['elapsed_ns'])
            if not i:
                print('panel', *row, *stats, 'witness_score', sep='\t', file=stream)
            print(name, *row.values(), *stats.values(), price, sep='\t', file=stream)
    check(counts['union'] < counts['batch1'] < counts['batch2'] < counts['batch3'] < counts['combined']
          and counts['union'] < counts['target'] < counts['combined'], 'growth')
    check(sha(out / 'batch3/repriced.tsv') == sha(ref / 'closure.tsv'), 'changed pooled grammar')
    check(sha(out / 'target/repriced.tsv') == sha(out / 'union/repriced.tsv'), 'changed start')
    for what in ('strata', 'acquisition'):
        copyfile(out / f'{what}.tsv', out / f'{prefix}-{what}.tsv')
    with (out / f'{prefix}-screen.tsv').open('w') as stream:
        for i, name in enumerate(('union', 'target', 'combined')):
            lines = (out / f'{name}-screen.tsv').read_text().splitlines()
            if name == 'union':
                (out / f'{prefix}-sample.tsv').write_text('\n'.join(lines[:2]) + '\n')
                lines = lines[2:]
            check(len(lines) == 4 and lines[0] == lines[2], 'screen header')
            varied, cells = re.findall(r'\d+', (out / f'{name}-screen.log').read_text())
            if not i:
                print('panel', 'context', lines[0], 'varying_states', 'varying_cells', sep='\t', file=stream)
            for j, context in enumerate(('canonical', 'all')):
                line = lines[2*j + 1]
                check(line.endswith('\t0'), 'unresolved NNI')
                print(name, context, line, int(varied)*j, int(cells)*j, sep='\t', file=stream)
    with (out / f'{prefix}.sha256').open('w') as stream:
        for path in paths:
            print(sha(path), ' expansion/' + str(path.relative_to(out)), file=stream)


if __name__ == '__main__':
    mode, data, dest = argv[1:]
    exp = Experiment(Path(data))
    if mode == 'obs':
        observations(exp, Path(dest) / 'obs.txt')
    elif mode == 'collect':
        collect(exp, Path(data), Path(dest))
    else:
        raise ValueError(mode)
