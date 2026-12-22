"""One-terminal relaxation for d2 box 91. Preserve the leading mark exactly."""
from collections import Counter
import json
from a20_d2_once import setup, solve
from a22_joint_run import check, geometry, marked_tips, pair


def project(row, stages):
    owner, x, y = stages[0]["mark"]
    other, u, v = stages[2]["mark"]
    # Exactly one incident branch is restricted at mark three and
    # indifferent at mark one. Release it only at the third mark.
    lost = u & ~y
    check(owner == other and not (lost & (x | y)) and lost.bit_count() == 1
          and not (x & ~v), "projection is not a one-branch release")
    modified = list(stages)
    modified[2] = dict(stages[2], mark=[owner, u & y, v])
    geometry(row, modified)
    marked_tips(row, modified)
    return modified


def trim(data, out, hi, tool):
    from a22_joint_run import load
    row, stages = load(data, 91)
    projected = project(row, stages)
    cap = len(row['probes'])
    if tool is None:
        counts, work = pair(row, [projected[0], projected[2]], cap, hi, 2, True, True)
    else:
        from a22_d2 import encode, invoke, text
        owner, x, y = projected[0]['mark']
        _, u, v = projected[2]['mark']
        counts = Counter({(0, 0, 0): row['factor']})
        for part, junction in setup(row).items():
            if part == owner:
                labels, events = encode(junction, ((x, y), (u, v)))
                raw = text(labels, events, hi, 2, cap, True)
                local, work = invoke(tool, raw)
            else:
                local = {(s, 0, 0): w for (s, _), w in solve(junction, (0, 0), cap, ()).items()}
            previous, counts = counts, Counter()
            for (a, i, j), f in previous.items():
                for (b, r, s), g in local.items():
                    counts[a+b, i+r, j+s] += f*g
    print('trim', hi, work, flush=True)
    records = [[*k, v] for k, v in sorted(counts.items()) if v]
    (out/f'91-trim{hi}2.json').write_text(json.dumps(records)+'\n')


if __name__ == '__main__':
    import argparse
    from pathlib import Path
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('data', type=Path)
    p.add_argument('out', type=Path)
    p.add_argument('hi', type=int)
    p.add_argument('tool', type=Path, nargs='?')
    args = p.parse_args()
    trim(args.data, args.out, args.hi, args.tool)
