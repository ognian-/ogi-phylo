"""Check symbolic original-column scoring against exhaustive fixed-UA trees."""

from random import Random
from types import SimpleNamespace

from check_laminar_span_trees import cube
from check_refinement import Fixture, binary_trees, displayed, fixtures, site_cost
from laminar_full_chart import (ScoreBasis, intersect_language, scaffold_language, score_basis_from_columns,
                                score_full_language, union_language)
from laminar_port_grammar import compile_network_grammar, compile_port_grammar
from replay import Work
from signature_case_proof import Network


def brute(fixture, trees):
    return min((sum(site_cost(tree, observed, reference) for observed, reference in fixture.observations)
                for tree in trees), default=None)


def proper(tree, named):
    return {cut for cut in displayed(tree) if cut != named and cut.bit_count() > 1}


def scope_trials():
    random = Random(5383)
    checked = 0
    for fixture in fixtures():
        named = fixture.full
        basis = ScoreBasis(named, fixture.all_sites, fixture.profiles, fixture.ref_profile)
        topologies = binary_trees(named)
        displayed_splits = {tree: proper(tree, named) for tree in topologies}
        for sample in range(6):
            required = fixture.forced if sample == 0 else displayed_splits[random.choice(topologies)]
            required = random.sample(sorted(required), min(len(required), sample % 3 + 1))
            candidates = sorted(set.union(*displayed_splits.values()))
            forbidden = random.sample(candidates, min(len(candidates), sample % 4))
            legal = [tree for tree in topologies if set(required) <= displayed_splits[tree]
                     and not displayed_splits[tree].intersection(forbidden)]
            minimum = brute(fixture, legal)
            language = scaffold_language(named, required, forbidden, Work(10_000))
            result = score_full_language(basis, language, None, Work(3_000_000))
            assert result['complete'] and result['minimum'] == minimum, (fixture.label, required, forbidden, result)
            for cutoff in ((0,) if minimum is None else (minimum - 1, minimum)):
                for outside in (False, True):
                    result = score_full_language(basis, language, cutoff, Work(3_000_000), outside=outside)
                    assert result['complete'] and result['excluded'] == (minimum is None or cutoff < minimum), result
                    assert result['minimum'] == (None if result['excluded'] else minimum), result
                    checked += 1
    print(f'{checked} bounded scaffold cuts agree with exhaustive four-state scoring')


def correlated_products():
    fixture = list(fixtures())[2]
    named = fixture.full
    assert named == 63
    basis = ScoreBasis(named, fixture.all_sites, fixture.profiles, fixture.ref_profile)
    trees = (((0, 1), 2), ((3, 4), 5)), (((0, 2), 1), ((3, 5), 4))
    mixed = (trees[0][0], trees[1][1])

    def fixed(tree):
        return scaffold_language(named, proper(tree, named), (), Work(1000))

    joint = union_language(named, tuple(map(fixed, trees)))
    common = intersect_language(named, (joint, fixed(trees[1])))
    mixed_only = intersect_language(named, (joint, fixed(mixed)))
    unrestricted = scaffold_language(named, (), (), Work(1000))
    two_way = intersect_language(named, (unrestricted, joint))
    for language, permitted in ((joint, trees), (common, (trees[1],)), (mixed_only, ()), (two_way, trees)):
        result = score_full_language(basis, language, None, Work(100_000))
        assert result['complete'] and result['minimum'] == brute(fixture, permitted), result
    assert score_full_language(basis, mixed_only, 1000, Work(100_000))['excluded']
    capped = intersect_language(named, (joint, fixed(trees[1])), index_cap=0)
    result = score_full_language(basis, capped, None, Work(100_000))
    assert result['status'] == 'index_cap' and not result['excluded']
    print('union and synchronized intersections preserve sibling-choice correlation')


def limited_and_relaxed():
    # Reference differs at two original columns even though both leaves agree.
    basis = score_basis_from_columns({20: (0b0011, 0b0100), 91: (0b0100, 0b0011)}, 4, Work(1000))
    assert len(basis.terminals) == 2 and basis.all_sites == 0b11
    language = scaffold_language(basis.full, (), (), Work(1000))
    exhausted = score_full_language(basis, language, None, Work(1000))
    assert exhausted['attained'] and exhausted['minimum'] == 2
    any_score = score_full_language(basis, language, 2, Work(1000), find_any=True)
    assert any_score['attained'] and any_score['score'] == 2 and not any_score['exhausted']
    assert score_full_language(basis, language, 1, Work(1000))['excluded']

    covering = scaffold_language(basis.full, (), (), Work(1000), exact=False)
    report = score_full_language(basis, covering, 2, Work(1000))
    assert report['status'] == 'relaxed_survivor' and report['cover_minimum'] == 2 and not report['attained']
    assert score_full_language(basis, covering, 1, Work(1000))['excluded']
    incomplete = SimpleNamespace(complete=False, exact=False, root=None)
    report = score_full_language(basis, incomplete, 2, Work(1000))
    assert report['status'] == 'incomplete_language' and not report['complete'] and not report['excluded']
    closed = scaffold_language(7, (3,), (3,), Work(1000))
    assert intersect_language(7, (closed, incomplete)).complete
    for cap in ('production_cap', 'join_cap', 'cell_cap', 'row_cap'):
        report = score_full_language(basis, language, 2, Work(1000), **{cap: 0})
        assert report['status'] == cap and not report['complete'] and not report['excluded']
    report = score_full_language(basis, language, 2, Work(0))
    assert report['status'] == 'work_cap' and not report['complete'] and not report['excluded']

    # Large implicit binary space. No topology count or budget for a numeric
    # join is needed when the safe original-column exterior floor suffices.
    large = 1 << 16
    large_basis = score_basis_from_columns({8: (large - 1, large)}, large, Work(1000))
    large_language = scaffold_language(large - 1, (), (), Work(1000))
    report = score_full_language(large_basis, large_language, 0, Work(10000), production_cap=0, join_cap=0)
    assert report['excluded'] and report['root_lower'] == 1 and report['numeric_joins'] == 0


def connector_scoring():
    fixture, projected, universe = cube()
    named = fixture.full
    projected_graph = Network(projected, (), fixture.width, universe)
    grammar = compile_network_grammar(projected_graph, (), (), Work(2_000_000))
    assert grammar.complete and grammar.exact
    # Give the chart additional coordinates that were absent from the source
    # pattern block. All supplemental scores must use that same topology.
    full = Fixture('original-columns', fixture.reference + b'ACG',
                   tuple(a + b for a, b in zip(fixture.terminals, (b'AGG', b'GCC', b'CGT', b'GGT'), strict=True)))
    basis = ScoreBasis(named, full.all_sites, full.profiles, full.ref_profile)
    for required, forbidden in (((), ()), ((3,), ()), ((3,), (12,))):
        scoped = scaffold_language(named, required, forbidden, Work(1000))
        grammar_product = intersect_language(named, (scoped, grammar))
        expected = [tree for tree in binary_trees(named) if brute(fixture, (tree,)) == len(projected) - 1
                    and set(required) <= displayed(tree) and not displayed(tree).intersection(forbidden)]
        answer = score_full_language(basis, grammar_product, None, Work(2_000_000))
        assert answer['complete'] and answer['minimum'] == brute(full, expected), answer
    print('full-column scoring over an exact projected connector grammar passed')


def common_partition_lookup():
    fixture = list(fixtures())[2]
    named = fixture.full
    basis = ScoreBasis(named, fixture.all_sites, fixture.profiles, fixture.ref_profile)
    rng = Random(55609)
    topologies = binary_trees(named)
    clades = {tree: proper(tree, named) for tree in topologies}
    possible = sorted(set.union(*clades.values()))
    for trial in range(32):
        scopes = [(set(rng.sample(sorted(clades[rng.choice(topologies)]), trial % 4)),
                   set(rng.sample(possible, trial % 5))) for _ in range(2 + trial % 2)]
        members = [scaffold_language(named, required, forbidden, Work(10_000)) for required, forbidden in scopes]
        common = intersect_language(named, members)
        eligible = [tree for tree in topologies if all(required <= clades[tree] and not forbidden & clades[tree]
                                                       for required, forbidden in scopes)]
        result = score_full_language(basis, common, None, Work(4_000_000))
        assert result['complete'] and result['minimum'] == brute(fixture, eligible), result

    size = 208
    reference = 1 << size
    named = reference - 1
    universe = named | reference

    def fixed_clades(first, end):
        if end - first == 1:
            return
        yield ((1 << end) - 1) ^ ((1 << first) - 1)
        middle = (first + end) // 2
        yield from fixed_clades(first, middle)
        yield from fixed_clades(middle, end)

    required = tuple(cut for cut in fixed_clades(0, size) if cut != named)
    basis = score_basis_from_columns({27: (1, universe ^ 1)}, reference, Work(10_000))
    wide = compile_port_grammar({0: universe}, (), 1, universe, (), (), Work(1_000_000),
                                atom_limit=size, branch_limit=size * 3)
    narrow = compile_port_grammar({0: universe}, (), 1, universe, required, (), Work(1_000_000),
                                  atom_limit=size, branch_limit=size * 3)
    assert wide.complete and narrow.complete
    assert len(next(wide.branch_partitions(wide.root, Work(1000)))) == size
    assert len(next(narrow.branch_partitions(narrow.root, Work(1000)))) == 2
    for members in ((wide, narrow), (narrow, wide)):
        work = Work(400_000)
        common = intersect_language(named, members)
        probes_before = wide.metrics.branch_probes
        result = score_full_language(basis, common, None, work, production_cap=size - 1)
        assert result['complete'] and result['minimum'] == 1 and result['productions'] == size - 1, result
        assert wide.metrics.branch_probes - probes_before == size - 1
    print('32 exact coarsening controls and a 208-atom bounded direct product in both orders passed')


if __name__ == '__main__':
    scope_trials()
    correlated_products()
    limited_and_relaxed()
    connector_scoring()
    common_partition_lookup()
