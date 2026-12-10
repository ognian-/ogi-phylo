"""Replay the possible values of each block at the exact surplus-model minimum.

At a matching integer and doubled-flow optimum, forcing a block value fixes
its two adjacent threshold layers. Residual reachability decides whether a
minimum cut satisfies those choices. Its integer layer values can be exchanged
into a checked integer optimum, and the resulting allocation is rechecked.
Each marginal describes one block at a time.
"""

import argparse
from collections import Counter
from functools import lru_cache
from hashlib import sha256
import json
from pathlib import Path
import sys

from integer_surplus import Search, caps, check_model, threshold_relaxation, validate


def encoded(row):
    return json.dumps(row, separators=(',', ':'), sort_keys=True).encode('ascii')


def bindings(model, proof):
    check_model(model, with_scores=True)
    candidate = proof['candidate']
    minimum = proof['modeled_lower']
    if not validate(model, candidate):
        raise ValueError('invalid integer optimum allocation')
    candidate = list(candidate)
    total = sum(candidate)
    if (proof['model_minimum_proof']['status'] != 'excluded' or minimum != model['intrinsic_floor'] + total):
        raise ValueError('all-optimal bindings require a checked integer optimum')
    meter = Counter()
    count_blocks = len(candidate)
    search = Search(model, total, 1, 0)
    bounds = search.propagate([0] * count_blocks, caps(model))
    if bounds is None:
        raise ValueError('checked allocation excludes its own budget')
    lower, _ = bounds
    edges, heights, _, _ = search.remaining(lower)
    value, _, offsets, _, flow = threshold_relaxation(edges, heights, meter, retain_residual=True)
    exact_twice = value + 2 * sum(lower)
    if exact_twice != 2 * total:
        raise ValueError('cannot equate discrete minimizers with cuts at this relaxation gap')
    if any(not low <= x <= low + height for x, height, low in zip(candidate, heights, lower)):
        raise ValueError('optimal witness pays an unused threshold')
    count = offsets[-1]
    source, sink = 2 * count, 2 * count + 1
    residual = tuple(tuple(flow.target[arc] for arc in arcs if flow.capacity[arc]) for arcs in flow.edges)

    @lru_cache(maxsize=None)
    def reachable(start):
        wave = [start]
        reached = {start}
        for vertex in wave:
            for other in residual[vertex]:
                if other not in reached:
                    reached.add(other)
                    wave.append(other)
        mask = 0
        for vertex in reached:
            mask |= 1 << vertex
        return mask

    def sides(block, surplus):
        above, below = [source], [sink]
        start = offsets[block]
        if surplus:
            true_node = start + surplus - 1
            above.append(true_node)
            below.append(true_node + count)
        if surplus < heights[block]:
            false_node = start + surplus
            above.append(false_node + count)
            below.append(false_node)
        return above, below

    all_blocks = []
    verified = ruled = 0
    for block, height in enumerate(heights):
        cases = [dict(surplus=surplus, possible=False, reason='propagation') for surplus in range(lower[block])]
        ruled += len(cases)
        for extra in range(height + 1):
            surplus = lower[block] + extra
            above, below = sides(block, extra)
            blocked = next(((a, b) for a in above for b in below if reachable(a) & (1 << b)), None)
            if blocked:
                ruled += 1
                cases.append(dict(surplus=surplus, possible=False, residual_path=list(blocked)))
                continue
            side = 0
            for a in above:
                side |= reachable(a)
            if any(side & (1 << b) for b in below):
                raise ValueError('candidate minimum cut met a forbidden terminal')
            # This closure cuts no positive residual arc. Hence it is a
            # minimum cut. Exchange its integral layers into the witness;
            # keep the witness choice on layers still at one half.
            result = lower.copy()
            for i, old in enumerate(candidate):
                previous = True
                for position in range(offsets[i], offsets[i + 1]):
                    cost = int(bool(side & (1 << position))) + int(not (side & (1 << (position + count))))
                    chosen = position - offsets[i] < old - lower[i] if cost == 1 else cost == 2
                    if chosen and not previous:
                        raise ValueError('exchange violated a prefix relation')
                    previous = chosen
                    result[i] += chosen
            if result[block] != surplus or sum(result) != total or not validate(model, result):
                raise ValueError('a cut-feasible marginal did not lift to a checked allocation')
            verified += 1
            cases.append(dict(surplus=surplus, possible=True, allocation_sha256=sha256(encoded(result)).hexdigest(),
                              differs_from_input=result != candidate))
        allowed = [row['surplus'] for row in cases if row['possible']]
        if not allowed or candidate[block] not in allowed:
            raise ValueError('lost a validated optimum')
        all_blocks.append(dict(index=block, floor=model['floors'][block], allowed=allowed, cases=cases))
    ranges = Counter(len(row['allowed']) for row in all_blocks)
    return dict(kind='all_optimal_block_surplus_marginals_v1', dataset=model['dataset'], model_optimum=minimum,
                total_surplus=total, fixed_blocks=ranges[1], fixed_zero=sum(row['allowed'] == [0] for row in all_blocks),
                fixed_positive=sum(len(row['allowed']) == 1 and row['allowed'][0] > 0 for row in all_blocks),
                all_optimal_mandatory_surplus=sum(min(row['allowed']) for row in all_blocks),
                mandatory_positive=sum(min(row['allowed']) > 0 for row in all_blocks),
                alternate_block_values=dict(ranges), validated_marginals=verified, ruled_out_marginals=ruled,
                exact_relaxation_twice=exact_twice, graph_flow_arcs=meter['flow_arcs'], all_blocks=all_blocks)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('model', type=Path, help='path to the frozen block-surplus model JSON')
    parser.add_argument('optimum', type=Path, help='proof JSON from integer_surplus.py')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--output', type=Path, help='write binding JSON to this path (default is stdout)')
    mode.add_argument('--verify', type=Path, help='cold-replay this binding JSON')
    args = parser.parse_args()
    model, proof = args.model.read_bytes(), args.optimum.read_bytes()
    optimum = json.loads(proof)
    identity = sha256(model).hexdigest()
    if identity != optimum['model_sha256']:
        raise ValueError('wrong frozen model for this optimum')
    receipt = bindings(json.loads(model), optimum)
    receipt.update(model_sha256=identity, optimum_sha256=sha256(proof).hexdigest())
    if args.verify:
        if encoded(json.loads(args.verify.read_bytes())) != encoded(json.loads(encoded(receipt))):
            raise ValueError('replayed binding ledger changed')
        print(json.dumps(dict(verified=True, dataset=receipt['dataset'], model_optimum=receipt['model_optimum'],
                              fixed_blocks=receipt['fixed_blocks'], fixed_zero=receipt['fixed_zero'],
                              fixed_positive=receipt['fixed_positive'],
                              validated_marginals=receipt['validated_marginals'],
                              ruled_out_marginals=receipt['ruled_out_marginals'])))
        return
    document = json.dumps(receipt, indent=2, sort_keys=True) + '\n'
    if args.output:
        args.output.write_text(document)
    else:
        print(document, end='')


if __name__ == '__main__':
    sys.setrecursionlimit(10000)
    main()
