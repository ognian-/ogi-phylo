"""Check joint cutoffs, subsumption and stopping against tiny exhaustive cases."""

from itertools import combinations
from random import Random

from check_refinement import binary_trees, displayed, site_cost
from laminar_cutoff_join import Case, Family, join_families
from laminar_network_scope import possible
from replay import Work
from signature_case_proof import Network, compatible_signatures


def triplet():
    named = 0b111
    x, y, z = (0b011, 0b101, 0b110)
    blocks = ((x, y), (y, z), (x, z))
    families = tuple(Family(i, tuple(Case(j, (cut,)) for j, cut in enumerate(block)))
                     for i, block in enumerate(blocks))
    for pair in combinations(families, 2):
        assert not join_families(pair, (), (), named, Work(10_000))['excluded']
    result = join_families(families, (), (), named, Work(10_000))
    assert result['complete'] and result['excluded']

    # Each block contains two original binary columns with reference state 0.
    # The independent fixed-UA scorer checks that every allowed resolution is
    # necessary for its block minimum and that no tree attains all three minima.
    trees = binary_trees(named)
    table = {tree: tuple(sum(site_cost(tree, [(cut >> tip) & 1 for tip in range(3)], 0)
                             for cut in block) for block in blocks) for tree in trees}
    floors = tuple(map(min, zip(*table.values())))
    assert floors == (3, 3, 3)
    assert min(map(sum, table.values())) == 10
    for tree, scores in table.items():
        for block, floor, score in zip(blocks, floors, scores):
            assert (score == floor) == any(cut in displayed(tree) for cut in block)
    print('triplet: all pairs survive, joint cutoff 9 excluded, exhaustive minimum 10')


def subsumption():
    a, b = 0b00011, 0b00111
    c, d = 0b10001, 0b11001
    families = (Family(8, (Case(100, (a, b)), Case(200, (a,)))),
                Family(2, (Case(300, (a,)), Case(400, (a, b)), Case(500, (c, d)))))
    result = join_families(families, (), (), 0b11111, Work(10_000))
    assert result['complete'] and result['surviving'] == dict(cuts=[a], cases=[[2, 300], [8, 200]])
    assert [row['family_subsumed'] for row in result['stages']] == [1, 1]
    assert result['stages'][1]['crossings'] == 1

    # Two local row languages are incomparable. The intersection with the
    # second family makes one of the resulting unions wholly redundant.
    families = (Family(0, (Case(4, (a,)), Case(5, (b,)))), Family(1, (Case(6, (b,)),)))
    result = join_families(families, (), (), 0b11111, Work(10_000))
    assert result['surviving'] == dict(cuts=[b], cases=[[0, 5], [1, 6]])
    assert result['stages'][1]['join_subsumed'] == 1


def stopping_and_scope():
    named = 0b111
    x, y, z = (0b011, 0b101, 0b110)
    family = Family(7, (Case(0, (x,)), Case(4, (y,))))
    for result, status in (
            (join_families((family,), (), (), named, Work(0)), 'work_cap'),
            (join_families((family,), (), (), named, Work(1000), state_cap=1), 'state_cap'),
            (join_families((Family(7, (), False),), (), (), named, Work(1000)), 'incomplete_family')):
        assert result['status'] == status and not result['complete'] and not result['excluded']
    assert join_families((Family(7, ()),), (), (), named, Work(1000))['excluded']
    assert join_families((family,), (x,), (x,), named, Work(1000))['excluded']
    assert join_families((family,), (x, y), (), named, Work(1000))['excluded']

    # No binary refinement can avoid all three triplet resolutions. The
    # bridge-only test leaves such a scope open until the callback checks it.
    open_family = Family(9, (Case(0, ()),))
    assert join_families((open_family,), (), (x, y, z), named, Work(1000))['status'] == 'surviving'
    result = join_families((open_family,), (), (x, y, z), named, Work(1000),
                           check=lambda cuts, banned, _: any(not displayed(tree).intersection(banned)
                                                             for tree in binary_trees(named)))
    assert result['excluded'] and result['checked'] == 1

    for required, families in (((0b1001,), (family,)), ((), (family, family)),
                               ((), (Family(7, (Case(9, (x,)), Case(9, (y,)))),))):
        try:
            join_families(families, required, (), named, Work(1000))
        except ValueError:
            pass
        else:
            raise AssertionError('foreign cut or duplicate identity accepted')


def exhaustive():
    random = Random(8299)
    named = 0b11111
    topologies = [displayed(tree) - {named, 1, 2, 4, 8, 16} for tree in binary_trees(named)]
    masks = sorted(set.union(*(set(topology) for topology in topologies)))

    def realizes(topology, family):
        return any(topology.issuperset(case.cuts) for case in family.cases)

    for trial in range(160):
        families = tuple(Family(block_id, tuple(
            Case(case_id, tuple(random.sample(sorted(random.choice(topologies)), random.randrange(1, 4))))
            for case_id in range(random.randrange(1, 7)))) for block_id in range(2 + trial % 4))
        left, right = families[:2]
        pair = join_families((left, right), (), (), named, Work(100_000))
        expected = any(compatible_signatures(a.cuts, b.cuts) for a in left.cases for b in right.cases)
        assert pair['complete'] and pair['excluded'] == (not expected)

        required = frozenset(random.sample(sorted(random.choice(topologies)), trial % 3))
        forbidden = frozenset(random.sample(masks, trial % 6))
        expected = any(required <= topology and not forbidden & topology and
                       all(realizes(topology, family) for family in families) for topology in topologies)
        weaker = join_families(families, required, forbidden, named, Work(100_000))
        assert weaker['complete'] and (not weaker['excluded'] or not expected)

        def exact_scope(cuts, banned, work):
            for topology in topologies:
                work.take()
                if topology.issuperset(cuts) and not topology.intersection(banned):
                    return True
            return False

        exact = join_families(families, required, forbidden, named, Work(100_000), check=exact_scope)
        assert exact['complete'] and exact['excluded'] == (not expected)
        if exact['surviving']:
            fixed = dict(exact['surviving']['cases'])
            for family in families:
                case = next(case for case in family.cases if case.case_id == fixed[family.block_id])
                assert set(case.cuts) <= set(exact['surviving']['cuts'])
    print('160 pair comparisons and 320 exhaustive joint scope controls passed')


def simultaneous_scope():
    # This projected square has a unit spanning tree, so its exact floor is
    # three. Every individual cut can occur in an exact-floor realization.
    network = Network({2: 0x4, 3: 0x11, 14: 0x22, 15: 0x8}, (), 2, 0x3f)
    required = (0x11, 0x6, 0x17)
    assert all(network.cut_possible(cut, Work(10_000)) for cut in required)
    assert all(possible(network, (cut,), Work(10_000)) for cut in required)
    assert not possible(network, required, Work(10_000))
    print('simultaneous scoping excludes a graph that passes each required cut')


if __name__ == '__main__':
    triplet()
    subsumption()
    stopping_and_scope()
    exhaustive()
    simultaneous_scope()
