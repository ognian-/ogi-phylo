"""Exact topology and cap oracles for the Boolean connector precheck."""

from dataclasses import replace
from itertools import combinations

from check_laminar_span_trees import cube
from check_refinement import binary_trees, displayed, site_cost
from laminar_connector_feasibility import connector_feasibility
from laminar_near_floor import AttachmentFamily, ScoreCases, connector_realizations
from laminar_port_grammar import compile_network_languages
from replay import Work


def solve(case, required=(), forbidden=(), **caps):
    return connector_feasibility(case, required, forbidden, Work(caps.pop('work_limit', 1_000_000)), **caps)


def tiny_oracle():
    fixture, projected, universe = cube()
    topology_scores = [(displayed(tree), sum(site_cost(tree, observed, reference)
                                             for observed, reference in fixture.observations))
                       for tree in binary_trees(fixture.full)]
    cases = connector_realizations(projected, fixture.width, universe, 4, 5, Work(500_000),
                                   expand_placements=False, minimum_score=True)
    assert len(cases) == 2 and all(case.complete for case in cases)
    scopes = [(), *((cut,) for cut in range(1, fixture.full) if cut.bit_count() > 1)]
    required_scopes = scopes + list(combinations([row[0] for row in scopes[1:]], 2))
    for required in required_scopes:
        for forbidden in scopes:
            answers = [solve(case, required, forbidden) for case in cases]
            want = any(score <= 5 and set(required) <= splits and not set(forbidden) & splits
                       for splits, score in topology_scores)
            assert all(answer.complete for answer in answers)
            assert any(answer.status == 'surviving' for answer in answers) == want, (required, forbidden, answers)
            for answer in answers:
                if answer.witness is None:
                    assert answer.excluded and answer.status == 'excluded'
                    continue
                # These attached occurrences also admit a complete, nonempty
                # named connector language with the same cut scope.
                grammar = compile_network_languages((answer.witness.network,), required, forbidden, Work(500_000))
                assert grammar.complete and grammar.root is not None, (required, forbidden, answer)


def zero_and_repeat_controls():
    family = AttachmentFamily(0, (0,), ((0b11111, (0,)),), (0,), 0b11111)
    flat = ScoreCases(0, True, 'complete', (), (family,), 0, False)
    proof = solve(flat, (0b0011, 0b0111))
    assert proof.witness is not None and proof.necessary_survivors == 1
    bans = (0b0011, 0b0101, 0b0110, 0b1001, 0b1010, 0b1100)
    proof = solve(flat, forbidden=bans)
    assert proof.excluded and proof.necessary_survivors == 1
    assert proof.metrics.zero_searches == proof.metrics.rejected_zero == 1
    partial = solve(flat, forbidden=bans, branch_limit=0)
    assert partial.status == 'open' and partial.reason == 'branch_cap' and partial.witness is None
    assert partial.necessary_survivors == 1
    for limit in range(proof.metrics.work):
        capped = solve(flat, forbidden=bans, work_limit=limit)
        assert not capped.complete and not capped.excluded and capped.reason == 'work_cap'
        assert capped.metrics.work <= limit
    assert solve(flat, forbidden=bans, work_limit=proof.metrics.work).excluded

    # The single occurrence of p straddles each clade, so repeated q cannot
    # straddle any of them on one occurrence. Three joint signatures need
    # three q occurrences, although each individual cut permits two.
    family = AttachmentFamily(2, (0, 1, 1), ((0b1010101, (0,)), (0b0101010, (1, 2))), (6, 1, 1), 0b1111111)
    repeated = ScoreCases(2, True, 'complete', (), (family,), 0, False)
    required = (0b11, 0b1100, 0b110000)
    assert all(solve(repeated, (cut,)).witness is not None for cut in required)
    excluded = solve(repeated, required)
    assert excluded.excluded and excluded.metrics.families_required_veto == 1 and not excluded.metrics.placements
    partial = solve(replace(repeated, complete=False, reason='catalog_cap'), required)
    assert partial.status == 'open' and partial.reason == 'catalog_cap' and not partial.excluded
    assert solve(replace(repeated, complete=False), required[:1]).status == 'surviving'


if __name__ == '__main__':
    tiny_oracle()
    zero_and_repeat_controls()
    print('Boolean connector cutoff feasibility controls passed')
