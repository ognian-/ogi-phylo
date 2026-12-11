"""Brute controls for generic projected connector coverage and relaxation."""
from itertools import product
from random import Random

from check_refinement import binary_trees, displayed, site_cost
from forced_block_bounds import Work
from laminar_cutoff_continue import ProjectionBudget
from laminar_symbolic_connector import symbolic_connector, _ban_index, _survives


def basis(observations):
    leaves = len(observations) - 1
    groups = {}
    for site, values in enumerate(zip(*observations, strict=True), 1):
        packed = tuple(sum(1 << tip for tip, observed in enumerate(values) if observed == state)
                       for state in sorted(set(values)))
        groups[site] = packed
    return dict(columns=groups, reference_bit=1 << leaves, universe=(2 << leaves) - 1,
                required=frozenset(), forbidden=frozenset(), proof_target=100)


def budget(state, floor, lower, maximum):
    return ProjectionBudget(tuple(state['columns']), floor, lower, maximum, ('exhaustive_control',))


def connector_controls():
    rng = Random(97201)
    checked = 0
    nontrivial = 0
    for tips in (3, 4, 5):
        allowed = tuple(product(range(2), repeat=3))
        trees = binary_trees((1 << tips) - 1)
        scope = tuple(mask for mask in range(1, (1 << tips)-1) if mask.bit_count() > 1)
        for trial in range(24):
            selected = rng.choice(allowed)
            rows = [selected]
            for _ in range(tips):
                source = rng.choice(rows)
                changed = rng.randrange(3)
                rows.append(tuple(allele ^ (index == changed) for index, allele in enumerate(source)))
            rng.shuffle(rows)
            problem = basis(rows)
            floor = len(set(rows)) - 1
            by_score = {tree: sum(site_cost(tree, observed[:-1], observed[-1])
                                  for observed in zip(*rows, strict=True)) for tree in trees}
            required = frozenset(rng.sample(sorted(displayed(rng.choice(trees)) & set(scope)), trial % (tips - 1)))
            forbidden = frozenset(rng.sample(scope, trial % min(4, len(scope))))
            scopes = (('keep', required, forbidden), ('unrestricted', (), ()))
            for lower, upper in ((floor, floor), (floor + 1, floor + 1), (floor, floor + 1)):
                proof = symbolic_connector(problem, budget(problem, floor, lower, upper), Work(3_000_000), scopes=scopes)
                assert proof['complete'], proof
                for item in proof['scopes']:
                    cut, ban = set(item['required']), set(item['forbidden'])
                    eligible = [tree for tree in trees if lower <= by_score[tree] <= upper
                                and cut <= displayed(tree) and not ban & displayed(tree)]
                    if item['excluded']:
                        assert not eligible, (rows, item, proof, eligible)
                        nontrivial += bool(required or forbidden)
                    assert item['status'] != 'attained'
                    checked += 1
    assert nontrivial
    print(checked, 'scoped interval controls on unit-connected original observations')


def status_controls():
    problem = basis(((1,), (1,), (0,), (0,)))
    b = budget(problem, 1, 1, 1)
    result = symbolic_connector(problem, b, Work(1000), scopes=(('present', (3,), ()), ('absent', (), (3,))))
    assert result['status'] == 'relaxed_survivor' and result['complete'] and not result['excluded'], result
    assert {row['label']: row['status'] for row in result['scopes']} == {
        'present': 'relaxed_survivor', 'absent': 'excluded'}
    for work, kwargs, outcome in ((0, {}, 'work_cap'), (1000, {'limits': {'edge_sets': 0}}, 'edge_cap'),
                                 (1000, {'limits': {'scopes': 0}}, 'scope_cap')):
        answer = symbolic_connector(problem, b, Work(work), **kwargs)
        assert answer['status'] == outcome and not answer['excluded'] and not answer['complete']
    high = symbolic_connector(problem, budget(problem, 1, 1, 3), Work(1000))
    assert high['status'] == 'score_range_cap' and not high['excluded']
    disconnected = basis(((0, 0), (1, 1), (0, 0), (0, 0)))
    answer = symbolic_connector(disconnected, budget(disconnected, 1, 1, 1), Work(1000))
    assert answer['status'] == 'disconnected_observations' and not answer['excluded']
    constant = basis(((0,), (0,), (0,), (0,)))
    report = symbolic_connector(constant, budget(constant, 0, 0, 0), Work(1000), forbidden=(3,5,6))
    assert report['complete'] and report['status'] == 'relaxed_survivor' and not report['excluded']
    print('scope union, zero forbidden relaxation, score range and refusal guards passed')


def assignment_controls():
    rng = Random(189)
    for _ in range(240):
        variable = sum(1 << i for i in rng.sample(range(6), rng.randrange(6)))
        fixed = 63 ^ variable
        possible = tuple((mark & fixed, rng.choice((1, 2))) for mark in rng.sample(range(63), rng.randrange(1, 7)))
        required = tuple(rng.sample(range(1, 63), rng.randrange(5)))
        forbidden = frozenset(rng.sample(range(1, 63), rng.randrange(9)))
        point, matched = variable, False
        while True:
            cuts = [side | (point if tag == 1 else variable ^ point) for side, tag in possible]
            matched |= (not forbidden.intersection(cuts)
                        and all(side & cut in (0, side, cut) for side in cuts for cut in required))
            if not point:
                break
            point = (point - 1) & variable
        work = Work(50_000)
        assert _survives(required, _ban_index(forbidden, variable, work), possible, variable, 128, work) == matched
    print('240 symbolic clause decisions match brute clone placements')


if __name__ == '__main__':
    connector_controls()
    status_controls()
    assignment_controls()
