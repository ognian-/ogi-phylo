"""Off-protocol tests of missing upper placements and a remote continuation."""
from collections import defaultdict

from b29_reply_verify import rows
from b32_reply_quote import quote


PLACEMENTS = ('stage market middle upper active product term exact_mass cells_reduced '
              'intact_lost changed_tie changed_joint').split()
REMOTE = ('trial market path lower upper second_lower second_upper products before tied '
          'increment gain count').split()
INTACT = 608053, 608054
LOCAL = 404286, 404287
CROSSED = 608053, 404287
OTHER = 926140, 608054


def remote_input(appearance, splits):
    assert all(q in appearance for q in (INTACT, LOCAL, OTHER)) and CROSSED not in appearance
    m, sibling = splits[INTACT[0]][0], splits[OTHER[0]][0]
    assert m != sibling and {m, sibling} == set(splits[INTACT[1]][1:])
    assert splits[LOCAL[0]][0] == m and m in splits[LOCAL[1]][1:]


def remote_rows(source, plan, mids, board, rows_):
    if not rows_:
        assert 'D1' not in plan.rights
        return []
    trial, = [r for r in rows(source/'roles/trials.tsv') if r['remote_change'] == '1']
    assert trial['trial'] == '13236' and trial['retained'] == trial['local_change'] == '1'
    assert trial['legal0'] == '1' and trial['legal1'] == '0'
    z = board[trial['middle']]
    assert z.leads == (INTACT, CROSSED)
    assert z.sides == ((LOCAL,), ())
    value = z.prices[INTACT]
    assert value == z.prices[CROSSED] == int(trial['tied_value'])
    first = plan.flow[0]
    before = int(first['new'])
    result = []
    for r, path, lead, continuation in zip(rows_, ('local', 'remote'), z.leads, (LOCAL, OTHER), strict=True):
        assert r['path'] == path
        ids = tuple(int(r[k]) for k in ('lower', 'upper', 'second_lower', 'second_upper'))
        assert ids == (*lead, *continuation) and len(set(ids)) == 4
        products = int(r['products'])
        count = int(r['count'])
        assert products >= int(first['active'])+4 and count > before+value
        if path == 'local':
            assert count-before == z.joint[0, LOCAL]
        result.append([13236, mids.index(trial['middle']), path, *ids, products, before, value,
                       count-before-value, count-before, count])
    return result


def roles(stage, board, mids, catalog, terms):
    """Keep only one physical placement at a time in each duplicated role."""
    grouped = defaultdict(list)
    for r in terms:
        if r['stage'] == stage:
            grouped[r['middle'], int(r['upper'])].append(r)
    wanted = {k for k, v in catalog[1].items() if len(v) > 1}
    assert grouped.keys() == wanted
    for (m, role), terms in grouped.items():
        market = mids.index(m)
        assert all(int(r['market']) == market for r in terms)
        assert {int(r['product']): int(r['parent']) for r in terms} == catalog[1][m, role]
        active = m in board and role in board[m].upper
        mass = sum(int(r['term']) for r in terms)
        if active:
            z = board[m]
            assert z.upper[role] == (mass,) and mass > 0
        for r in terms:
            only = int(r['term'])
            cells = lost = 0
            tie = joint = -1
            if active:
                cells = len(z.lower) if only < mass else 0
                if not only:
                    lost = sum(y == role for _, y in z.intact)
                    assert lost > 0
                else:
                    reduced = quote(*z.paid, z.lower, z.upper | {role: (only,)}, z.intact)
                    assert sum(reduced.prices[k] < z.prices[k] for k in z.prices) == cells
                    tie = int(z.ties != reduced.ties)
                    joint = int(z.joint != reduced.joint)
            yield [stage, market, m, role, int(active), int(r['product']), only, mass, cells, lost, tie, joint]
