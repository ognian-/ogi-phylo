"""Check threshold solving and marginal replay against small exhaustive models."""

from hashlib import sha256
from itertools import combinations, product
import json

from integer_surplus import caps, replay, run, search
from integer_surplus_bindings import bindings


def model(size, ranks=(), clauses=()):
    return dict(dataset='control', floors=[7] * size, intrinsic_floor=7 * size,
                incoming=7 * size, checked_upper=7 * size + 100, ranks=ranks, clauses=clauses)


def exhaustive(problem):
    choices = (range(limit + 1) for limit in caps(problem))
    feasible = [row for row in product(*choices)
                if all(row[i] + row[j] >= rank for i, j, rank in problem['ranks'])
                and all(any(row[i] >= threshold for i, threshold in clause) for clause in problem['clauses'])]
    minimum = min(map(sum, feasible))
    return minimum, [row for row in feasible if sum(row) == minimum]


def expect_bad(action, expected):
    try:
        action()
    except ValueError as error:
        if expected not in str(error):
            raise
    else:
        raise AssertionError('invalid proof was accepted')


def main():
    full_rank = model(2, ranks=[(0, 1, 41)], clauses=[((0, 3), (1, 5))])
    unary = model(3, ranks=[(0, 1, 3), (1, 2, 2)], clauses=[((0, 2),), ((0, 4), (2, 2))])
    unit_odd = model(5, clauses=[((i, 1), (j, 1)) for i, j in combinations(range(5), 2)])
    for problem in (model(1), full_rank, unary, unit_odd):
        minimum, optimal = exhaustive(problem)
        assert search(problem, minimum, cover_cap=0)['allocation'] in [list(row) for row in optimal]
        assert search(problem, minimum - 1, cover_cap=0)['status'] == 'excluded'
    stopped = search(unit_odd, 3, node_limit=1, cover_cap=0)
    assert stopped['status'] == 'node_cap' and stopped['allocation'] is None

    options = dict(node_limit=200, cover_cap=0)
    for problem in (full_rank, unary):
        minimum, optimal = exhaustive(problem)
        original = json.dumps(problem).encode('ascii')
        proof = run(problem, list(optimal[0]), **options)
        proof.update(model_sha256=sha256(original).hexdigest(), options=options)
        assert proof['modeled_lower'] == problem['intrinsic_floor'] + minimum
        assert replay(original, proof) == proof
        expect_bad(lambda: replay(original + b'\n', proof), 'different frozen model')
        tampered = proof | {'modeled_lower': proof['modeled_lower'] + 1}
        expect_bad(lambda: replay(original, tampered), 'differs after cold replay')
        actual = bindings(problem, proof)
        expected = [sorted({allocation[i] for allocation in optimal}) for i in range(len(problem['floors']))]
        assert [row['allowed'] for row in actual['all_blocks']] == expected
    minimum, optimal = exhaustive(unit_odd)
    gap = run(unit_odd, list(optimal[0]), **options)
    assert gap['modeled_lower'] == unit_odd['intrinsic_floor'] + minimum
    expect_bad(lambda: bindings(unit_odd, gap), 'relaxation gap')
    print(json.dumps(dict(verified=True, fixtures=4, rank=41, cutoff_and_marginals=True)))


if __name__ == '__main__':
    main()
