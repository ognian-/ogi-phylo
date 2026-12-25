"""Recompute every ordered quote and all repeated payment identities."""
from collections import Counter

import b29_reply_verify as prior
from b29_reply_verify import key_table, must_reject, record, rows
from b30_reply_verify import panels
from b32_reply_quote import solve
from b32_reply_shape import reservation
from b33_reply_books import shared
from b33_reply_physical import vectors
from b33_reply_verify import purchases
from b34_reply_check import gates, pricing, start_checks
from b34_reply_physical import marks
from b35_reply_inputs import WINDOWS
from b35_reply_trace import remote_rows, roles
from b35_reply_windows import WindowAudit


ANSWER = ('stage class live ties reserved kept kept_cells held matched same_basis stale purchases '
          'sum_of_quotes').split()
TRACE = 'stage market middle times prior_offers lower1 upper1 lower2 upper2 price'.split()
LIFETIME = 'paid_rounds middles purchases'.split()
INVALID = ('stage parent same_targets same_closure changed_marked previous consumed retired '
           'replaced repriced identical new_middles current').split()
STOP = ('stage terminal_count unrestricted_count remaining_rights live_menus live_offers tied '
        'balanced reserved_balanced best_market lower upper best_unpaired_gain').split()
REVISIT = ('stage method kept probed exact quoted missed extra ordered_equal first_missed').split()


def revisit(name, earlier, board, keep, links, selected, mids):
    """Unregistered control. Can the preceding purchased middles suffice?"""
    last = {m for m, *_ in earlier[2]}
    subset = keep & last
    owners = {}
    for m in keep:
        if links[m]:
            for x in links[m] & (board[m].lower.keys() | board[m].upper.keys()):
                owners.setdefault(x, set()).add(m)
    closed = set(subset)
    while True:
        size = len(closed)
        for component in owners.values():
            if not closed.isdisjoint(component):
                closed.update(component)
        if len(closed) == size:
            break
    for method, candidates in (('previous', subset), ('linked', closed)):
        _, predicted = reservation(board, candidates)
        missed = set(selected)-set(predicted)
        extra = set(predicted)-set(selected)
        assert (selected == predicted) == (not missed and not extra)
        if method == 'linked':
            assert not extra
        witness = next((mids.index(x[0]) for x in selected if x in missed), -1)
        yield [name, method, len(keep), len(candidates), len(selected), len(predicted),
               len(missed), len(extra), int(selected == predicted), witness]


def stopping(source, output, plan, mids, stage, board, allowed):
    """Distinguish stopping under this rule from exhausting the grammar."""
    tied = {m for m, z in board.items() if z.ties}
    complete = {m for m, z in board.items() if z.sides and all(z.sides)}
    assert complete <= tied and not complete & allowed
    alternatives = [(z.prices[x, y], m, x, y) for m, z in board.items() for x, y in z.intact]
    best, middle, x, y = min(alternatives, key=lambda a: (-a[0], int(a[1], 16), a[2], a[3]))
    full = record(source/'full/batches.tsv')['optimum']
    permissions = record(output/'build.tsv')['permissions']-len(plan.rights[plan.terminal])
    assert 0 < best <= full-int(stage['new']) and permissions >= 2
    return [plan.terminal, int(stage['new']), full, permissions, len(board), len(alternatives), len(tied),
            len(complete), 0, mids.index(middle), x, y, best]


def invalidation(name, prev, earlier, cover, block, bought, rights, r):
    """How wrong would a cache keyed only by the outside mask be?"""
    old_cover, old_block, old = earlier
    before = {m: q for m, *q in old}
    after = {m: q for m, *q in bought}
    consumed = sum(bool(rights.intersection(q[:-1])) for q in before.values())
    common = before.keys() & after.keys()
    identical = sum(before[m] == after[m] for m in common)
    replaced = sum(before[m][:-1] != after[m][:-1] for m in common)
    repriced = len(common)-identical-replaced
    retired, new = len(old)-len(common), len(bought)-len(common)
    assert consumed <= retired+replaced
    if name.startswith('P'):
        assert consumed == len(old)
    requested = bytes(int(bool(i & 3)) for i in range(256))
    changed = r['inherited']-r['same']
    return [name, prev, int(old_block.translate(requested) == block.translate(requested)),
            int(old_cover == cover), changed, len(old), consumed, retired, replaced, repriced,
            identical, new, len(bought)]


def kind(name):
    if name.startswith('P'):
        return 'payments'
    if name.startswith('D'):
        return 'draws'
    if name.startswith('A'):
        return 'prefixes'
    assert name == 'start'
    return name


def series(plan, output, source, mids, active_counts, quantities):
    flow = {r['stage']: r for r in plan.flow}
    history = Counter()
    seen = previous = set()
    paid, track = [], []
    for k, batch in plan.payments.items():
        here = {t[0] for t in batch}
        assert len(here) == len(batch)
        before = flow[k]['from']
        history.update(here)
        gain = int(flow[k]['new'])-int(flow[k]['old'])
        isolated = sum(t[-1] for t in batch)
        paid.append([k, int(flow[k]['new']), len(batch), 4*len(batch), int(flow[k]['edges']),
                     len(here-seen), len(here & seen), len(here & previous), len(here & (seen-previous)),
                     isolated, gain-isolated, gain, quantities[k]])
        assert quantities[before] == len(batch)
        previous = here
        seen = seen | here
    assert quantities[plan.terminal] == 0
    histogram = Counter(history.values())
    lifetime = [[t, n, t*n] for t, n in sorted(histogram.items())]
    assert sum(r[2] for r in lifetime) == sum(r[2] for r in paid)
    ids = {m: j for j, m in enumerate(mids)}
    # All histories of at least three visits. Include a longest history
    # even if no middle on the new chart reaches three payments.
    leaders = {m for m, n in history.items() if n >= 3}
    leaders.add(min((m for m in history if history[m] == max(histogram)), key=ids.get))
    for k, batch in plan.payments.items():
        for m, *q in batch:
            if m in leaders:
                track.append([k, ids[m], m, history[m], active_counts[flow[k]['from']][m], *q])
    if output.name == 'B34':
        control, = rows(source.parent/'replies/reply-extra.tsv')
        middle = control['middle']
        assert mids[4640] == middle and history[middle] >= 3
        assert [x[:2] for x in track if x[2] == middle][:3] == [['P1',4640], ['P2',4640], ['P3',4640]]
        third, = plan.payments['P3']
        assert third == (middle, *(int(control[k]) for k in ('lower1','upper1','lower2','upper2','gain')))
        fourth, = plan.payments['P4']
        assert fourth[-1] == int(control['next_gain'])
    return dict(purchases=paid, trace=track, lifetime=lifetime)


def verify(source, output, plan, projection, proof, strata, terms, alternatives):
    start = prior.archived(source/'roles', True)
    index = record(source/'roles/index.tsv')
    n = record(output/'build.tsv')['states']
    requests = key_table(output/'requests.tsv', 'stage')
    local = key_table(output/'local.tsv', 'stage')
    ties, paths = panels(output/'ties.tsv', True), panels(output/'decisions.tsv', True)
    menus, prices = panels(output/'menus.tsv'), panels(output/'prices.tsv')
    offers = plan.banks[2]
    mids = sorted(offers, key=lambda x: int(x, 16))
    links = shared(offers)
    held = rows(output/'kept.tsv')
    choices = rows(output/'choices.tsv')
    basket = rows(output/'basket.tsv')
    vectors_it = vectors(output)
    cases, quantities, active_counts, losses = [], {}, {}, []
    previous = {r['from']: r['stage'] for r in plan.flow if r['stage'] in plan.payments}
    uses = Counter(r['from'] for r in plan.flow)
    parents = {}
    role_receipt = False
    placements, repeats = [], []
    windows = WindowAudit(output, plan, proof, strata)
    with (output/'mask.bin').open('rb') as file:
        catalog, envelope = start_checks(output, n, plan, mids, file)
        for stage in plan.flow:
            name, prev = stage['stage'], stage['from']
            fresh = name == 'start'
            r, charge = requests.pop(name), local.pop(name)
            old, available, earlier = parents[prev] if not fresh else ({}, {}, ())
            assert charge['rebuild'] == fresh
            assert r['bank'] == 2 and r['reset'] == 0
            edges = int(stage['edges'])
            assert r['mode'] == (0 < edges <= 256)
            key = name, 'unpaid'
            menu, price = menus.pop(key), prices.pop(key)
            active = prior.live_offers(offers, plan.rights[name], menu)
            keep, core = gates(offers, links, active, available, fresh, charge)
            ordered = ','.join(f'{i}:{int(m in core)}' for i, m in enumerate(mids) if m in keep) or '-'
            assert next(held) == dict(stage=name, markets=ordered)
            block = file.read(n)
            cover = marks(block, n, catalog, active, keep, r, envelope, charge)
            if not fresh:
                prior_marks = earlier[0]
                assert r['inherited'] == (cover & prior_marks).bit_count() == r['copied']
                assert r['restored'] == (cover & ~prior_marks).bit_count()
                assert r['dropped'] == (prior_marks & ~cover).bit_count()
                assert r['same'] <= r['inherited']
            lead, records = ties.pop(key, []), paths.pop(key, [])
            snapshot, crosses = prior.decisions('unpaid', menu, lead, records, active, None, start if fresh else None)
            if fresh:
                assert crosses == index['tied_crosses'] and len(lead) == index['selected_ties']
                assert menu['paths'] == index['paths']
            board, bought = solve(name, vectors_it, active, mids, lead, records, None, menu)
            if fresh:
                remote = remote_rows(source, plan, mids, board, alternatives)
            if fresh or name == plan.terminal:
                placements.extend(roles(name, board, mids, catalog, terms))
            allowed, selected = reservation(board, keep)
            assert selected == bought and allowed == snapshot.admitted & keep
            assert {m for m, z in board.items() if z.sides and all(z.sides)} <= core
            purchases(choices, name, selected, mids)
            quantities[name] = len(selected)
            if name in previous:
                payment = previous[name]
                assert selected == plan.payments[payment]
                purchases(basket, payment, selected, mids)
                active_counts[name] = {m: len(active[m]) for m, *_ in selected}
            if name in WINDOWS:
                windows.next(name, mids, links, catalog, board, envelope, block, file)
            if projection['stage'] == name:
                names = {x for z in board.values() for x in (*z.lower, *z.upper)}
                role_count = sum(len(z.lower)+len(z.upper) for z in board.values())
                assert not selected and not bought
                assert int(projection['menus']) == len(board)
                assert int(projection['names']) == len(names)
                assert int(projection['roles']) == role_count
                assert int(projection['terms']) == price['terms']
                stop = stopping(source, output, plan, mids, stage, board, allowed)
                role_receipt = True
            guarded = 0 < edges <= 8
            cells, c = pricing(charge, board, old, keep, len(selected), guarded)
            if name == 'P1':
                bad = dict(charge, held=len(keep)+1)
                must_reject(pricing, bad, board, old, keep, len(selected), guarded)
            if not fresh:
                assert keep <= available.keys()
                loss = invalidation(name, prev, earlier, cover, block, bought, plan.rights[name], r)
                losses.append(loss)
                repeats.extend(revisit(name, earlier, board, keep, links, selected, mids))
                if output.name == 'B34' and name == 'P3':
                    assert loss[2:4] == [1, 1] and loss[4] > 0 and loss[8] == 1
                    assert earlier[1] == block
                uses[prev] -= 1
                if not uses[prev]:
                    del parents[prev]
            cases.append([name, kind(name), len(board), len(lead), len(snapshot.admitted), len(keep), cells,
                          charge['held'], c['matched'], c['same_basis'], c['stale'], len(selected),
                          sum(t[-1] for t in selected)])
            if uses[name]:
                parents[name] = ({m: board[m] for m in keep}, {m: active[m] for m in keep}, (cover, block, bought))
        assert not file.read(1)
    assert all(next(it, None) is None for it in (held, choices, basket, vectors_it))
    assert role_receipt and not any((requests, local, ties, paths, menus, prices, parents))
    data = series(plan, output, source, mids, active_counts, quantities)
    print(output.name, len(cases), 'charts,', sum(r[2] for r in cases), 'full prices,',
          sum(r[-2] for r in cases), 'ordered quotes,', len(plan.payments), 'paid rounds and empty terminal', flush=True)
    return dict(answers=cases, revisit=repeats, placements=placements, remote=remote, stopping=[stop],
                invalidation=losses, **data, **windows.finish())
