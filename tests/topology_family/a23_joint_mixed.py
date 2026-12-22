"""Generate one-change options after a compulsory branch forces an extra change."""
from copy import deepcopy
from functools import cache
from collections import Counter
import json
from pathlib import Path
from math import prod
from a18_d2 import candidate_groups, trees
from a20_d2 import geometry
from a20_d2_once import setup, forbids
from a21_joint_run import marked_tips, check
from a23_d2 import encode, text, invoke


def local_masks(masks, branches, color):
    # A branch with forced representatives on both sides must pay at least
    # one change internally. Leave its connecting slot unconstrained.
    left = sum(1 << i for i, t in enumerate(masks) if not t & color)
    right = sum(1 << i for i, t in enumerate(masks) if t & color == t)
    a = sum(1 << i for i, t in enumerate(branches) if t & left)
    b = sum(1 << i for i, t in enumerate(branches) if t & right)
    return a & ~b, b & ~a, a & b


def mixed_sites(row, owner):
    children = dict(row['parts'])[owner]
    n = len(children)
    selected = {}
    for site, masks, options in row['probes']:
        if options:
            continue
        branches = children + [((1 << len(masks))-1) ^ owner]
        for color in range(1, 8):
            x, y, both = local_masks(masks, branches, color)
            if not both or min(x.bit_count(), y.bit_count()) < 2:
                continue
            if (n+1)-(x | y).bit_count() > 4:
                continue
            cuts = [sum(v for j, v in enumerate(children) if bits >> j & 1)
                    for bits in sorted(forbids(n, x, y))]
            selected[site] = (color, x, y, both, cuts)
            break
    return selected


def refine(row, owner, sites):
    out = deepcopy(row)
    events = {node: Counter(dict(cuts)) for node, cuts in out['events']}
    chosen = mixed_sites(out, owner)
    for site, masks, cuts in out['probes']:
        if site not in sites:
            continue
        check(not cuts and site in chosen, 'missing mixed character')
        cuts.extend(chosen[site][-1])
        events[owner].update(cuts)
        out['target'] += 1
    check(set(sites) <= chosen.keys(), 'unknown mixed character')
    out['events'] = [(node, list(counts.items())) for node, counts in events.items()]
    return out


@cache
def anchors(base):
    return json.loads((base / 'anchors.json').read_text())


def basis(data, b):
    base = data / 'larch3-A19-B19.eMcgLgLA/d2'
    row = anchors(base)[str(b)]
    stages = json.loads((base / f'oracle/{b}.json').read_text())['stages'][:-1]
    return row, stages


def job(data, b, mode):
    mode, _, extra = mode.partition('x')
    mode, _, projected = mode.partition('r')
    row, stages = basis(data, b)
    owner = stages[0]['mark'][0]
    if mode.startswith('m'):
        mixed = mixed_sites(row, owner)
        chosen = list(mixed) if mode == 'm' else [int(k) for k in mode[1:].split('_')]
        row = refine(row, owner, chosen)
        for stage in stages:
            stage['remove'] = [s for s in stage['remove'] if s not in chosen]
    if projected:
        x, y = map(int, projected)
        u, v = stages[x-1], stages[y-1]
        owner, i, j = u['mark']
        other, k, l = v['mark']
        lost, a, b1, c, d = min(((a & ~d).bit_count()+(c & ~b1).bit_count(), a, b1, c, d)
                                  for a, b1 in ((i, j), (j, i)) for c, d in ((k, l), (l, k)))
        check(owner == other and lost == 1, 'unexpected projection')
        u['mark'] = [owner, a & d, b1]
        v['mark'] = [owner, c & b1, d]
    if mode.startswith('e') or extra:
        sites = set(int(k) for k in (extra or mode[1:]).split('_'))
        raw = row['factor'] * prod(trees(len(ch)) for part, ch in row['parts'])
        for group in candidate_groups(dict(row['parts']), raw, row['probes']):
            if group[0][1] in sites:
                stages.append(dict(remove=[v[1] for v in group], mark=group[0][-1]))
                sites.remove(group[0][1])
        check(not sites, 'missing new stage')
    sites = [s for item in stages for s in item['remove']]
    if mode.startswith('m'):
        check(not set(chosen).intersection(sites), 'double activation')
    check(len(sites) == len(set(sites)), "overlapping marks")
    check(geometry(row, stages) > 0, "missing incidence")
    marked_tips(row, stages)
    return row, stages


def solve(tool, data, out, case, forced=False):
    b, xy, h, mode = case.split('-')
    row, stages = job(data, int(b), mode)
    x, y = map(int, xy)
    # An unmarked chart gives the full mixed-credit population at each slack.
    unmarked = xy == '00'
    first, second = stages[x-1], stages[y-1]
    owner, l, r = first['mark']
    other, q, z = second['mark']
    weights = (len(first['remove']), len(second['remove']))
    if unmarked:
        owner, weights = None, (1, 1)
    else:
        check(0 < x < y <= len(stages) and owner == other and min(weights), 'invalid pair')
    counts = Counter({(0, 0, 0, 0): row['factor']})
    cap = len(row['probes'])
    for j, (part, junction) in enumerate(setup(row).items()):
        labels, grants = encode(junction, ((l, r), (q, z)) if part == owner else None)
        raw = text(labels, grants, *weights, int(h) if part == owner else 0, cap, True)
        local, work = invoke(tool, raw, forced=forced)
        print(case, j, work, flush=True)
        previous, counts = counts, Counter()
        for (c, a, b, p), v in previous.items():
            for (s, i, k, dp), w in local.items():
                counts[c+s, a+i, b+k, p+dp] += v*w
    result = [[*k, v] for k, v in sorted(counts.items()) if v]
    (out/f'{case}.json').write_text(json.dumps(result)+'\n')


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tool', type=Path)
    parser.add_argument('data', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('cases', nargs='+')
    parser.add_argument('--forced', action='store_true')
    args = parser.parse_args()
    for case in args.cases:
        solve(args.tool.resolve(), args.data, args.out, case, args.forced)
