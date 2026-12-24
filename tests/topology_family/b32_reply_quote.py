"""Price the deposited physical vectors by whole local expansion, in Python."""
from collections import Counter
from itertools import product
from typing import NamedTuple

from b29_reply_verify import must_reject, pair


WITNESS = ('chart stage middle event reserved intact_before intact_after ties_before ties_after '
           'old_leads new_leads old_second best_second old_quote current_quote best_quote loss').split()


class Quote(NamedTuple):
    paid: tuple
    lower: dict
    upper: dict
    intact: tuple
    contacts: dict
    prices: dict
    ties: tuple
    leads: tuple
    joint: dict
    best: tuple
    sides: tuple


def quote(inside, outside, lower, upper, offers):
    """Expand local alternatives directly, including both possible continuations."""
    width = range(len(inside))
    assert len(inside) == len(outside) > 0
    assert min(*inside, *outside) >= 0
    for side in lower, upper:
        for v in side.values():
            assert len(v) == len(inside) and min(v) >= 0
    assert not lower.keys() & upper.keys()
    intact = tuple(sorted(offers))
    assert len(set(intact)) == len(intact) >= 2
    assert lower.keys() == {x for x, _ in intact}
    assert upper.keys() == {y for _, y in intact}
    base = sum(inside[s]*outside[s] for s in width)

    def gain(*ops):
        return sum((inside[s] + sum(lower[x][s] for x, _ in ops)) *
                   (outside[s] + sum(upper[y][s] for _, y in ops)) for s in width) - base

    cells = tuple(product(sorted(lower), sorted(upper)))
    contacts = {(x, y): sum(lower[x][s]*upper[y][s] for s in width) for x, y in cells}
    assert all(contacts[q] > 0 for q in intact)
    prices = {q: gain(q) for q in cells}
    ties = tuple((a, b) for b in cells if b not in intact and contacts[b] > 0
                 for a in intact if prices[a] == prices[b])
    leads = max(ties, key=lambda group: prices[group[0]], default=())
    joint = {}
    sides = []
    for j, (x, y) in enumerate(leads):
        choices = [q for q in intact if q != leads[0] and q[0] != x and q[1] != y]
        for q in sorted(choices, key=lambda b: -prices[b]):
            joint[j, q] = gain(leads[j], q)
        best = max((joint[j, q] for q in choices), default=0)
        sides.append(tuple(q for (i, q), value in joint.items() if i == j and value == best))
    top = max(joint.values(), default=0)
    return Quote((inside, outside), lower, upper, intact, contacts, prices, ties, leads, joint,
                 tuple(key for key, value in joint.items() if value == top), tuple(sides))


def raw(row, offered):
    def masses(item):
        return tuple(map(int, item.split(',')))

    def roles(label):
        items = row[label].split('|')
        assert items.pop() == '' and items
        sides = {int(name): masses(c) for name, c in (slot.split(':') for slot in items)}
        assert len(items) == len(sides)
        return sides

    return quote(masses(row['inside']), masses(row['outside']), roles('lower'), roles('upper'), offered)


def reuse(a, b):
    # Check every enabled price and contact, independently of native pretests.
    if a is None:
        return 2
    if a.intact != b.intact:
        return 3
    if a.contacts == b.contacts and a.prices == b.prices:
        return 0
    num, den = b.prices[b.intact[0]], a.prices[a.intact[0]]
    return int(all(all(y[k]*den == x[k]*num for k in x)
                   for x, y in ((a.contacts, b.contacts), (a.prices, b.prices)))) or 2


def match(r, model, prior, reserved):
    assert (pair(r['lead0']), pair(r['lead1'])) == model.leads
    assert (int(r['ordered']), (int(r['lower']), int(r['upper']))) == model.best[0]
    assert int(r['chosen']) == model.joint[model.best[0]]
    assert int(r['maxima']) == len(model.best) and int(r['paths']) == len(model.joint)
    assert int(r['mode']) == reuse(prior, model) and bool(int(r['reserved'])) == reserved
    for k in (0, 1):
        assert tuple(map(pair, r[f'second{k}'].split('|'))) == model.sides[k]


def solve(stage, it, active, mids, ties, records, before, totals):
    board = {}
    for i, middle in enumerate(mids):
        if middle not in active:
            continue
        row = next(it)
        assert row['stage'] == stage and int(row['market']) == i and row['middle'] == middle
        model = raw(row, active[middle])
        board[middle] = model
        if before is not None:
            old = before[middle]
            for a, b in zip((*old.paid, *(old.lower[x] for x in model.lower), *(old.upper[x] for x in model.upper)),
                            (*model.paid, *model.lower.values(), *model.upper.values()), strict=True):
                assert all(x <= y for x, y in zip(a, b, strict=True))
            assert all(old.contacts[q] <= v and old.prices[q] <= model.prices[q]
                       for q, v in model.contacts.items())

    rank = sorted((m for m, z in board.items() if z.ties),
                  key=lambda m: (-board[m].prices[board[m].leads[0]], int(m, 16)))
    reserved, taken, buys = set(), set(), []
    for middle in rank:
        model = board[middle]
        current = model.lower.keys() | model.upper.keys()
        if current & taken:
            continue
        taken.update(current)
        reserved.add(middle)
        if all(model.sides):
            side, q = model.best[0]
            buys.append((middle, *model.leads[side], *q, model.joint[side, q]))

    assert [r['middle'] for r in ties] == sorted(rank, key=lambda m: int(m, 16))
    for r in ties:
        m = r['middle']
        assert mids[int(r['market'])] == m and bool(int(r['retained'])) == (m in reserved)
        assert tuple(tuple(map(pair, part.split('/'))) for part in r['leads'].split('|')) == board[m].ties
    balanced = {m: model for m, model in board.items() if model.sides and all(model.sides)}
    assert list(balanced) == [r['middle'] for r in records]
    strict = 0
    for r in records:
        m = r['middle']
        current = balanced[m]
        assert mids[int(r['market'])] == m
        args = current, before[m] if before else None, m in reserved
        match(r, *args)
        if m in reserved:
            strict += current.joint[current.best[0]] > next(iter(current.joint.values()))
    if stage == 'start':
        must_reject(match, dict(r, chosen='0'), *args)
        must_reject(match, dict(r, reserved=str(1-int(r['reserved']))), *args)
    assert totals['positive'] == sum(v > 0 for z in board.values() for v in z.contacts.values())
    assert totals['strict'] == strict
    assert totals['cases'] == len(buys) and totals['accepted'] == len(reserved)
    return board, buys


def witness(chart, stage, m, event, reserved, a, b):
    def named(q):
        return ','.join(map(str, q))

    def labels(p):
        return '|'.join(map(named, p)) or '-'

    def selected(z):
        if not (z.sides and all(z.sides)):
            return '-', '-'
        side, second = z.best[0]
        return named((side, *second)), z.joint[side, second]

    choice, old_price = selected(a)
    best, price = selected(b)
    carried = b.joint[a.best[0]] if event == 'strict' else '-'
    loss = price - carried if event == 'strict' else '-'
    return [chart, stage, m, event, int(reserved), labels(a.intact), labels(b.intact),
            len(a.ties), len(b.ties), labels(a.leads), labels(b.leads), choice, best,
            old_price, carried, price, loss]


def effects(old, new, grants, reference, reserved, changes, chart, stage, examples):
    """Inventory zero, one and several surviving offers, including prior retirements."""
    c = Counter()
    for m, offers in reference.items():
        survivors = {q for q in offers if not grants.intersection(q)}
        n = len(survivors)
        assert (n >= 2) == (m in new)
        if m not in old:
            assert n <= 1
            c['already_one' if n else 'already_zero'] += 1
            continue
        a = old[m]
        have = 0
        for q in a.intact:
            c['scans'] += 1
            have += q in survivors
            if have == 2:
                break
        if n < 2:
            c['retired_one' if n else 'retired_zero'] += 1
            c['retired_tied'] += bool(a.ties)
            c['retired_balanced'] += bool(a.sides and all(a.sides))
            continue
        b = new[m]
        assert survivors == set(b.intact) <= set(a.intact)
        if a.intact != b.intact:
            assert a.paid != b.paid
            c['thinned'] += 1
        else:
            c['stable'] += 1
        c['cells'] += len(b.contacts)
        c['changed_contacts'] += sum(a.contacts[q] != b.contacts[q] for q in b.contacts)
        c['changed_prices'] += sum(a.prices[q] != b.prices[q] for q in b.prices)
        c['different_table'] += a != b
        c['different_ties'] += a.ties != b.ties
        c['different_leads'] += a.leads != b.leads
        c['untied'] += not b.ties
        if a.paid == b.paid:
            c['same_paid'] += 1
            c['stale'] += a != b
            c['stale_ties'] += a.ties != b.ties
        if not a.ties and b.ties:
            c['gained_tie'] += 1
            c['gained_balanced'] += all(b.sides)
            c['gained_reserved'] += m in reserved
            examples.append(witness(chart, stage, m, 'awoke', m in reserved, a, b))
        if a.ties and not all(a.sides) and b.sides and all(b.sides):
            c['gained_second'] += 1
            examples.append(witness(chart, stage, m, 'balanced', m in reserved, a, b))
        if (a.intact == b.intact and a.leads == b.leads and a.sides and all(a.sides)
                and all(b.sides) and a.best[0] not in b.best):
            assert b.joint[a.best[0]] < b.joint[b.best[0]]
            c['strict'] += 1
            examples.append(witness(chart, stage, m, 'strict', m in reserved, a, b))
        if a.ties and not b.ties:
            c['lost_tie'] += 1
        if len(b.contacts) == len(b.intact):
            c['rectangle'] += 1
        elif len(b.intact) <= 8 and len({l for l, _ in offers}) * len({u for _, u in offers}) <= 64:
            c['negative'] += not b.ties
            for q, v in b.contacts.items():
                if v and q not in b.intact:
                    for intact in b.intact:
                        c['comparisons'] += 1
                        if b.prices[q] == b.prices[intact]:
                            break
                    if b.prices[q] == b.prices[intact]:
                        break
    assert changes['menu_change'] == len(old)-c['stable']
    assert changes['vacant'] == len(reference)-len(old)
    assert changes['changed_h'] == c['changed_contacts']
    assert changes['changed_price'] == c['changed_prices']
    assert changes['strict_loss'] == c['strict']
    return c
