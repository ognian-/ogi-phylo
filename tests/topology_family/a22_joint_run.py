#!/usr/bin/env python3
"""Compute A22 single- and two-character histograms on the next three d2 boxes."""
import argparse
import json
from pathlib import Path
from a20_d2 import geometry
from a21_joint import check, pair, margins
from a21_joint_run import marked_tips

BOXES = (53, 52, 91, 3, 97, 43, 111)


def load(data, b):
    base = data / 'larch3-A19-B19.eMcgLgLA/d2'
    row = json.loads((base / 'anchors.json').read_text())[str(b)]
    stages = json.loads((base / f'oracle/{b}.json').read_text())['stages'][:-1]
    sites = [s for item in stages for s in item['remove']]
    check(len(stages) == (5 if b in (3, 43, 111) else 4) and len(sites) == len(set(sites)), "overlapping marks")
    check(geometry(row, stages) > 0, "missing incidence")
    marked_tips(row, stages)
    return row, stages


def compute(data, out, b, mode):
    row, stages = load(data, b)
    if mode == "scalar":
        tables = []
        for j, (counts, work) in enumerate(margins(row, stages, 4, True)):
            tables.append([[*k, v] for k, v in sorted(counts.items()) if v])
            print("scalar", b, j, len(counts), work, flush=True)
        result = tables
    else:
        x, y, i, j = map(int, mode)
        check(1 <= x < y <= 4 and min(i, j) >= 1, "invalid pair")
        marks = [stages[x-1], stages[y-1]]
        counts, work = pair(row, marks, len(row['probes']), i, j, True, True)
        result = [[*k, v] for k, v in sorted(counts.items()) if v]
        print("pair", b, mode, len(counts), work, flush=True)
    (out / f"{b}-{mode}.json").write_text(json.dumps(result)+"\n")


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('data', type=Path)
    p.add_argument('out', type=Path)
    p.add_argument('box', choices=BOXES, type=int)
    p.add_argument('mode')
    args = p.parse_args()
    compute(args.data, args.out, args.box, args.mode)
