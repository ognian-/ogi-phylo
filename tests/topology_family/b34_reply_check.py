"""Audit unpaid offers, first-stage filtering and actual ordered purchases."""
from collections import Counter

import b29_reply_verify as prior
from b29_reply_verify import key_table, must_reject, record, rows
from b30_reply_verify import panels
from b32_reply_quote import solve
from b32_reply_shape import reservation
from b33_reply_books import gate, shared
from b33_reply_physical import vectors
from b33_reply_verify import purchases
from b34_reply_physical import marks, targets


ANSWER = ('stage class live ties reserved kept kept_cells held matched same_basis stale newly_kept '
          'restored_live purchases lost_if_carried extra_if_carried').split()


def group(name):
    if name in ('start', 'expand', 'repeat', 'reset', 'union'):
        return name
    if name in ('hide', 'reveal', 'recover'):
        return 'bank'
    if name in ('one', 'joint', 'follow'):
        return 'purchase'
    if name.startswith('A') or name == 'double':
        return 'small'
    return 'pooled' if name.endswith('-all') else 'individual'


def gates(stock, links, active, available, cold, charge):
    base = available if not cold else stock
    keep, core, effort = gate(base, active, links, not cold)
    if not cold:
        assert gate(stock, active, links, False)[:2] == (keep, core)
    translated = {'scans': 'filter_scans', 'conflict': 'conflicts', 'link_tests': 'links'}
    for k in ('scans', 'input', 'eligible', 'retained', 'degree_tests', 'candidates', 'conflict',
              'link_tests', 'joins', 'cached'):
        assert charge[translated.get(k, k)] == effort[k], (k, charge, effort)
    assert charge['request_scans'] == sum(len(stock[m]) for m in keep)
    return keep, core


def pricing(charge, board, old, taken, qty, guarded):
    assert charge['guard'] == guarded
    c = Counter()
    cells = terms = 0
    for m in taken:
        model = board[m]
        cells += len(model.contacts)
        terms += len(model.lower)+len(model.upper)
        if not guarded or m not in old:
            continue
        c['seen'] += 1
        prev = old[m]
        if model.intact == prev.intact:
            c['matched'] += 1
            if model.paid == prev.paid:
                c['same_basis'] += 1
                c['stale'] += model != prev
    assert charge['purchases'] == qty and charge['matched'] == c['matched'] and charge['seen'] == c['seen']
    assert 0 <= charge['held'] <= c['same_basis'] - c['stale']
    assert charge['state_tests'] >= c['matched']
    assert charge['input_tests'] >= 4*charge['held']
    assert charge['singles'] <= charge['terms'] and charge['singles'] <= terms
    if not charge['held']:
        assert cells == charge['dots'] and terms == charge['singles']
    if not guarded:
        assert charge['state_tests'] == charge['input_tests'] == 0
    return cells, c


def start_checks(output, n, plan, mids, file):
    inventory = plan.banks[2]
    key = targets(mids, inventory, output, n)
    block = file.read(n)
    bound = record(output/'envelope.tsv')
    envelope = marks(block, n, key, inventory, inventory, bound)
    must_reject(marks, bytes(n), n, key, inventory, inventory, bound)
    return key, envelope


def verify(source, output, plan, projection):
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
    cases = []
    uses = Counter(r['from'] for r in plan.flow)
    parents = {}
    repeats = {}
    role_receipt = False
    old_chart = output.name == 'B33'
    if old_chart:
        dev = key_table(source.parent/'replies/B33/menus.tsv', 'stage', 'panel')
    with (output/'mask.bin').open('rb') as file:
        catalog, envelope = start_checks(output, n, plan, mids, file)
        for stage in plan.flow:
            name, prev = stage['stage'], stage['from']
            fresh = name == 'start'
            r, charge = requests.pop(name), local.pop(name)
            bank = {'hide': 0, 'reveal': 1}.get(name, 2)
            assert r['bank'] == bank and r['reset'] == (name == 'reset')
            stock = plan.banks[bank]
            old, available, earlier, prior_marks, prior_bank = parents[prev] if not fresh else ({}, {}, {}, 0, -1)
            cold = prior_bank != bank or name == 'reset'
            assert charge['rebuild'] == cold
            guarded = name not in ('start', 'reset') and int(stage['edges']) <= 8
            assert r['mode'] == (int(guarded)+(guarded and not int(stage['edges'])))
            key = name, 'unpaid'
            menu, price = menus.pop(key), prices.pop(key)
            active = prior.live_offers(stock, plan.rights[name], menu)
            keep, core = gates(stock, links, active, available, cold, charge)
            ordered = ','.join(f'{i}:{int(m in core)}' for i, m in enumerate(mids) if m in keep) or '-'
            assert next(held) == dict(stage=name, markets=ordered)
            cover = marks(file.read(n), n, catalog, active, keep, r, envelope, charge)
            if not fresh:
                assert r['inherited'] == (cover & prior_marks).bit_count()
                assert r['restored'] == (cover & ~prior_marks).bit_count()
                assert r['dropped'] == (prior_marks & ~cover).bit_count()
                assert r['copied'] == (r['inherited'] if name != 'reset' else 0)
                assert r['same'] <= r['inherited']
            lead, records = ties.pop(key, []), paths.pop(key, [])
            snapshot, crosses = prior.decisions('unpaid', menu, lead, records, active, None, start if fresh else None)
            if fresh:
                assert crosses == index['tied_crosses'] and len(lead) == index['selected_ties']
                assert menu['paths'] == index['paths']
            board, bought = solve(name, vectors_it, active, mids, lead, records, None, menu)
            allowed, selected = reservation(board, keep)
            assert selected == bought and allowed == snapshot.admitted & keep
            assert {m for m, z in board.items() if z.sides and all(z.sides)} <= core
            purchases(choices, name, selected, mids)
            if name == 'start' and not old_chart:
                assert selected[:1] == plan.payments.pop('one') and selected == plan.payments.pop('joint')
                purchases(basket, 'one', selected[:1], mids)
                purchases(basket, 'joint', selected, mids)
            if name == 'joint':
                assert selected == plan.payments.pop('follow', [])
                purchases(basket, 'follow', selected, mids)
            if projection['stage'] == name:
                names = {x for z in board.values() for x in (*z.lower, *z.upper)}
                roles = sum(len(z.lower)+len(z.upper) for z in board.values())
                assert int(projection['menus']) == len(board)
                assert int(projection['names']) == len(names)
                assert int(projection['roles']) == roles
                assert int(projection['terms']) == price['terms']
                role_receipt = True
            if name in ('start', 'Y0'):
                repeats[name] = (menu, selected, cover)
            if name in ('recover', 'reset', 'expand'):
                assert (menu, selected, cover) == repeats['Y0' if name == 'expand' else 'start']
            if old_chart:
                before = {'start': 'start', 'A8': 'A0-8', 'Y0': 'I0', 'expand': 'I0', 'recover': 'start'}.get(name)
                if before:
                    assert menu == dev[before, 'unpaid']
            cells, c = pricing(charge, board, old, keep, len(selected), guarded)
            if name == 'recover':
                bad = dict(charge, held=len(keep)+1)
                must_reject(pricing, bad, board, old, keep, len(selected), guarded)
            new = revived = lost = extra = 0
            if not fresh:
                new = len(keep-available.keys())
                revived = len(active.keys()-earlier.keys())
                _, naive = reservation(board, keep & available.keys())
                lost = len(set(selected)-set(naive))
                extra = len(set(naive)-set(selected))
                if not cold:
                    assert not any((new, revived, lost, extra))
                uses[prev] -= 1
                if not uses[prev]:
                    del parents[prev]
            cases.append([name, group(name), len(board), len(lead), len(snapshot.admitted), len(keep), cells,
                          charge['held'], c['matched'], c['same_basis'], c['stale'], new, revived, len(selected),
                          lost, extra])
            if uses[name]:
                parents[name] = ({m: board[m] for m in keep}, {m: active[m] for m in keep}, active, cover, bank)
        assert not file.read(1)
    assert all(next(it, None) is None for it in (held, choices, basket, vectors_it))
    assert role_receipt and not any((requests, local, ties, paths, menus, prices, plan.payments, parents))
    print(output.name, len(cases), 'states of the grammar,', sum(row[2] for row in cases),
          'full price rows,', sum(row[-3] for row in cases), 'ordered purchases,',
          plan.matched, 'matched acquisition endpoints', flush=True)
    return cases
