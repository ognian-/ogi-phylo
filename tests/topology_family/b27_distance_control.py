"""Independent Sankoff enumeration on six meaningful tips, including losses."""
from collections import defaultdict
from pathlib import Path
from random import Random
from subprocess import check_output
from sys import argv
from tempfile import TemporaryDirectory

from b20_distance_report import check, emit
from b21_distance_literal import clades, trees
from b23_distance_sankoff import prices, write_language


def run(tool, output):
    pool = trees(range(6))
    cuts = [clades(t)[1] for t in pool]
    starts = [i for i, labels in enumerate(cuts) if 15 in labels]
    check(len(pool) == 945 and len(starts) == 45, 'six-tip topology count')
    rng = Random(2703)
    report = []
    with TemporaryDirectory(dir=output.parent) as tmp:
        path = Path(tmp)
        for case in range(64):
            score = [0]*len(pool)
            columns = []
            for draw in range(3+case%9):
                states = 2+rng.randrange(3)
                pattern = tuple(rng.randrange(states) for _ in range(6))
                if case % 2 == 0 and draw < 2:
                    pattern = [(0, 0, 1, 1, 2, 2), (0, 1, 0, 1, 0, 1)][draw]
                weight = rng.randrange(1, 4)
                columns.extend([pattern]*weight)
                for i, v in enumerate(prices(pattern, pool)):
                    score[i] += weight*v
            # Keep one named interior and allow multiple equal-price
            # exteriors through genuine tied root alternatives.
            groups = defaultdict(list)
            for i in starts:
                internal = tuple(sorted(m for m in cuts[i] if m & 15 == m))
                groups[score[i], internal].append(i)
            options = sorted(groups)
            key = options[0] if case % 4 == 0 else rng.choice(options)
            chosen = groups[key][:1+case%4]
            write_language(path, [pool[i] for i in chosen], columns, key[0])
            prices3 = [score[i] for i, labels in enumerate(cuts)
                       if any(len(labels-cuts[j]) <= 3 for j in chosen)]
            expect = 629+min(prices3)-key[0]
            args = [tool, path/'obs.txt', path/'grammar.tsv', str(len(chosen))]
            raw = check_output(args, text=True).split()
            actual, exposed, retained, resolved, screened, pairs, projected, plain, strong = map(int, raw)
            check(actual == expect, f'cut control {case} returned {actual}, expected {expect}')
            minimum = 629+min(score)-key[0]
            check(plain <= strong <= minimum, f'unsafe floor on case {case}')
            report.append(dict(case=case, starts=len(chosen), eligible=len(prices3), expected=expect,
                               observed=actual, open=exposed, closed=retained, resolved=resolved,
                               screened=screened, pairs=pairs, projected=projected,
                               plain=plain, strong=strong, minimum=minimum))
    emit(output, report)


if __name__ == '__main__':
    run(Path(argv[1]), Path(argv[2]))
