#!/usr/bin/env python3
"""Compute A21 d2 root profiles and scalar marginals."""
import argparse
import json
from pathlib import Path
from a20_d2 import geometry
from a21_joint import check, pair, margins


def marked_tips(row, stages):
    """Exhibit fixed terminal observations certifying each induced score."""
    sites = {s: m for s, m, cuts in row["probes"]}
    parts = dict(row["parts"])
    for stage in stages:
        owner, x, y = stage["mark"]
        for site in stage["remove"]:
            masks = sites[site]
            branches = [*parts[owner], (1 << len(masks)) - 1 ^ owner]
            check((x | y).bit_length() <= len(branches), "extraneous marked branch")
            valid = False
            for color in range(1, 8):
                out = sum(1 << j for j, t in enumerate(masks) if not t & color)
                inside = sum(1 << j for j, t in enumerate(masks) if t & color == t)
                a = sum(1 << j for j, t in enumerate(branches) if t & out)
                b = sum(1 << j for j, t in enumerate(branches) if t & inside)
                if (not x & ~a and not y & ~b) or (not x & ~b and not y & ~a):
                    valid = True
                    break
            check(valid, "missing binary observation witness")


def sources(data):
    base = data / 'larch3-A19-B19.eMcgLgLA/d2'
    inputs = json.loads((base / 'anchors.json').read_text())
    for b in ('5', '3'):
        row = inputs[b]
        stages = json.loads((base / f'oracle/{b}.json').read_text())['stages'][:-1]
        sites = [s for item in stages for s in item['remove']]
        check(len(stages) == 5 and len(sites) == len(set(sites)), "overlapping marks")
        check(geometry(row, stages) > 0 and all(len(v['remove']) == 1 for v in stages[:2]), "mark geometry")
        marked_tips(row, stages)
        yield b, row, stages


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('data', type=Path)
    p.add_argument('out', type=Path)
    p.add_argument('mode', choices=('pair', 'scalar', 'extend', 'corner'))
    args = p.parse_args()
    for b, row, stages in sources(args.data):
        print('box', b, flush=True)
        if args.mode in ('extend', 'corner'):
            if b == "3":
                i, j = (4, 3) if args.mode == "extend" else (2, 4)
                out, work = pair(row, stages, row["target"]+6, i, j, True, True)
                print("done", b, len(out), work, flush=True)
                (args.out/f"{b}-{i}-{j}.json").write_text(json.dumps([[*k, v] for k, v in out.items()]))
        elif args.mode == 'pair':
            out, work = pair(row, stages, row['target']+6, 3, 3, True)
            print('done', b, len(out), work, flush=True)
            (args.out/f'{b}-3-3.json').write_text(json.dumps([[*k, v] for k, v in out.items()]))
        else:
            tables = []
            for j, (counts, work) in enumerate(margins(row, stages, 4, True)):
                tables.append([[*k, v] for k, v in sorted(counts.items()) if v])
                print('scalar', b, j, len(counts), work, flush=True)
                (args.out/f'{b}-scalar.json').write_text(json.dumps(tables))
