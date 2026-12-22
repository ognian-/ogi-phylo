#!/usr/bin/env python3
"""Compute A23 integer marginals before weighted pairing."""
import argparse
import json
from pathlib import Path
from a21_joint import margins
from a23_joint_mixed import job


def compute(data, out, box):
    row, stages = job(data, box, '')
    tables = []
    for j, (counts, work) in enumerate(margins(row, stages, 4, True)):
        tables.append([[*k, v] for k, v in sorted(counts.items()) if v])
        print('scalar', box, j, len(counts), work, flush=True)
    (out/f'{box}-scalar.json').write_text(json.dumps(tables)+'\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('data', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('box', type=int)
    args = parser.parse_args()
    compute(args.data, args.out, args.box)
