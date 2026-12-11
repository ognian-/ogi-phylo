"""Check conditional split cores, cold replay and explicit branch coverage."""

from check_refinement import binary_trees, displayed
from forced_block_bounds import Work
from laminar_split_obligations import (mine_split_obligation, propagate_split_obligations,
                                       replay_split_obligation, split_obligation_cases)


PROJECTED = {row: 1 << rank for rank, row in enumerate((0, 1, 4, 5, 16))}
SITES = (1, 2, 3)
UNIVERSE = 31


def checked_core():
    mined = mine_split_obligation(PROJECTED, SITES, UNIVERSE, 4, (3,), (6, 12), Work(100_000))
    receipt = mined['obligation']
    assert mined['status'] == 'proved' and mined['minimized']
    assert receipt['required'] == ['0x3'] and receipt['forbidden'] == ['0xc']
    verified = replay_split_obligation(PROJECTED, SITES, UNIVERSE, 4, receipt, Work(100_000))
    assert verified['status'] == 'verified' and verified['evidence']['spanning_trees'] == 4
    for key in ('required', 'forbidden'):
        altered = dict(receipt, **{key: []})
        assert replay_split_obligation(PROJECTED, SITES, UNIVERSE, 4, altered,
                                       Work(100_000))['status'] == 'falsified'
    changed = PROJECTED.copy()
    changed[0], changed[1] = changed[1], changed[0]
    try:
        replay_split_obligation(changed, SITES, UNIVERSE, 4, receipt, Work(100_000))
    except ValueError as error:
        assert 'observation pin' in str(error)
    else:
        raise AssertionError('foreign named observations passed cold replay')
    return receipt, verified['checked']


def propagation_and_coverage(checked):
    ceilings = {SITES: 4}

    def propagate(required, forbidden, caps=ceilings):
        return propagate_split_obligations((checked,), required, forbidden, caps, Work(1000))

    assert propagate((), ())['forced'] == []
    assert propagate((3,), ())['required'] == (3, 12)
    assert propagate((), (12,))['forbidden'] == (3, 12)
    assert propagate((3,), (12,))['excluded']
    assert not propagate((5,), (12,))['excluded']
    assert propagate((3,), (12,), {SITES: 5})['debits'] == {SITES: 5}
    assert propagate((3,), (), {SITES: 5})['forced'] == []

    for truth_table in (False, True):
        for required, forbidden in (((), ()), ((3,), ()), ((5,), ())):
            cover = split_obligation_cases(checked, required, forbidden, Work(1000), truth_table=truth_table)
            assert cover['complete']
            for tree in binary_trees(UNIVERSE >> 1):
                cuts = displayed(tree)
                if not set(required) <= cuts or set(forbidden) & cuts:
                    continue
                accepted = [case for case in cover['cases'] if set(case['required']) <= cuts
                            and not set(case['forbidden']) & cuts]
                assert len(accepted) == 1 and accepted[0]['active'] == (3 in cuts and 12 not in cuts)
    all_assignments = split_obligation_cases(checked, (), (), Work(1000), truth_table=True)
    assert len(all_assignments['cases']) == 4
    assert all(3 in row['required'] + row['forbidden'] and 12 in row['required'] + row['forbidden']
               for row in all_assignments['cases'])
    assert not split_obligation_cases(checked, (), (), Work(1000), case_limit=2)['complete']
    assert not split_obligation_cases(checked, (), (), Work(1000), case_limit=3, truth_table=True)['complete']
    assert not split_obligation_cases(checked, (), (), Work(0), truth_table=True)['complete']


def capped_controls(receipt):
    tiny = mine_split_obligation(PROJECTED, SITES, UNIVERSE, 4, (3,), (6, 12), Work(0))
    assert tiny['status'] == 'work_cap' and tiny['obligation'] is None
    short = mine_split_obligation(PROJECTED, SITES, UNIVERSE, 4, (3,), (6, 12), Work(100_000), check_limit=1)
    assert short['status'] == 'proved' and not short['minimized']
    assert len(short['obligation']['forbidden']) == 2
    short = replay_split_obligation(PROJECTED, SITES, UNIVERSE, 4, receipt, Work(100_000), trial_limit=4)
    assert short['status'] == 'trial_cap' and short['checked'] is None

    latent = {0: 3, 5: 28}
    mined = mine_split_obligation(latent, (1, 2), UNIVERSE, 2, (5,), (), Work(100_000))
    assert mined['obligation']['catalogue_cases'] == 2
    incomplete = replay_split_obligation(latent, (1, 2), UNIVERSE, 2, mined['obligation'], Work(100_000),
                                         catalog_limits={'network_limit': 1})
    assert incomplete['status'] == 'network_cap' and incomplete['checked'] is None


if __name__ == '__main__':
    found, checked = checked_core()
    propagation_and_coverage(checked)
    capped_controls(found)
    print('split core minimization, falsification, complete catalog replay, disjoint branch coverage and caps passed')
