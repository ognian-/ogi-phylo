#!/usr/bin/env python3
"""Replay matched A17 d6 menus, all suffix orders and the native query bills."""

from collections import Counter
from itertools import permutations
from pathlib import Path
import csv
import json
import sys

from a17_stems import PUB, audited, bits, check, constraints, digest, fold, hierarchy, panel, records, table

MARK = 0x80400000000
COUNTERS = ('states edges lookups available reads unions tests validations hits joined marker '
            'attempts fallback menus tested').split()
SKIPPED = 'legal admissible direct final_legal final_admissible'.split()


def data_for(probe, order, n, cols, family, cut, keys):
    # Recover the fixed prefix and digit identities from the A17 receipt.
    # No success bit, price from a previous winner, or box ID enters the walk.
    need, forbidden = constraints(family, n)
    required = {m for m in need if m & cut == m}
    bans = []
    for token in family['forbidden'].split(','):
        if token == '-':
            continue
        x = int(token, 16)
        if x & cut == x and not any(x & y and x & ~y and y & ~x for y in required):
            bans.append(x)
    suffix = [int(x, 16) for x in order['suffix'].split(',')]
    digits = [suffix[order['order'].index(str(i))] for i in range(6)]
    prefix = cut ^ sum(digits)
    named = [int(x, 16) for x in probe['clades'].split(',')]
    check(len(set(named)) == len(named) == 94 and not forbidden.intersection(named), 'invalid A17 prefix')
    check(required.issubset(named), 'missing required clade')
    full = (1 << n) - 1
    junction = hierarchy(n, sorted(need | {full}))[cut]
    check(set(digits) <= set(junction) and len(set(digits)) == 6, 'changed terminal children')
    tree = hierarchy(n, sorted(named + [full]))
    ids = list(map(int, probe['ids'].split(',')))
    used = [s for s in range(len(cols)) if any(keys[i][1][s] for i in ids)]
    states = {b: tuple(cols[k][b.bit_length()] for k in used) for b in bits(cut)}
    for mask, children in tree.items():
        if mask != full:
            a, b = children
            states[mask] = fold(states[a], states[b])
    idx = used.index(165)
    entries = [(keys[i][0], tuple(keys[i][1][k] for k in used)) for i in ids]
    active = [j for j in range(len(used)) if len({labels[j] for _, labels in entries}) > 1]
    check(idx in active, 'missing binary gate')
    # Exhaustively check 720 permutations on all varying price coordinates.
    # The successful orders are only used to verify a completed query.
    values = {s: tuple(states[s][j] for j in active) for s in [prefix, *digits]}
    prices = [(p, tuple(label[j] for j in active)) for p, label in entries]
    classes = int(probe['functions'])

    def price(x, basis):
        return [p + sum(bool(b) and not a & b for a, b in zip(x, label, strict=True))
                for p, label in basis]

    def word(order):
        m, x, additions = prefix, states[prefix], []
        for digit in order:
            b = digits[int(digit)]
            m |= b
            check(m not in forbidden, 'illegal winning order')
            additions.append(m)
            x = fold(x, states[b])
        check(x[idx] == 8 and m == cut, 'wrong gate')
        raw = price(x, entries)
        check(len(set(raw)) == classes, 'failed to separate')
        return named[:-6] + additions, raw

    def audit(row, selected):
        actual, raw = word(selected)
        check(actual == [int(x, 16) for x in row['clades'].split(',')], 'changed prefix or suffix')
        check(raw == list(map(int, row['prices'].split(','))), 'wrong raw prices')

    def test(value):
        return len(set(price(value, prices))) == classes

    def exhaustive():
        answers = []
        legal = admissible = 0
        for perm in permutations(range(5, -1, -1)):
            m, x = prefix, values[prefix]
            for k in perm:
                m |= digits[k]
                if m in forbidden:
                    break
                x = fold(x, values[digits[k]])
            else:
                legal += 1
                admissible += x[active.index(idx)] == 8
                if test(x):
                    check(x[active.index(idx)] == 8, 'success outside gate')
                    answers.append(''.join(map(str, perm)))
        check(answers and answers[0] == order['order'], 'A17 first success')
        check([legal, admissible] == [int(order[k]) for k in ('legal', 'admissible')], 'A17 order counts')
        return answers

    audit(probe, order['order'])
    return digits, prefix, values, active.index(idx), bans, test, audit, exhaustive


def walk(menu, negative, any_witness, *, eager=False, reuse=True, marker=MARK):
    digits, start, values, index, bans, accepts, _, _ = menu
    bill = Counter()
    legal = {}
    possible = {}

    def available(rest):
        bill['available'] += 1
        if rest not in legal:
            bill['reads'] += 1
            bill['unions'] += rest.bit_count()
            u = start | sum(t for i, t in enumerate(digits) if not rest >> i & 1)
            bill['tests'] += bans.index(u) + 1 if u in bans else len(bans)
            legal[rest] = u not in bans
        return legal[rest]

    def decide(rest, value):
        bill['lookups'] += 1
        if (rest, value) in possible:
            return possible[rest, value]
        key = None
        if reuse and rest.bit_count() == 1:
            bill['validations'] += 1
            key = value, values[digits[rest.bit_length()-1]][index], available(0)
            if key in negative:
                bill['hits'] += 1
                possible[rest, value] = False
                return False
        bill['states'] += 1
        answer = not rest and value == 8
        for j, b in enumerate(digits):
            if not rest >> j & 1:
                continue
            bill['edges'] += 1
            next_rest = rest ^ (1 << j)
            if available(next_rest):
                target = values[b][index]
                answer |= decide(next_rest, (value & target) or (value | target))
                if answer and not eager:
                    break
        possible[rest, value] = answer
        if key and not answer:
            negative.add(key)
        return answer

    def search(rest, value, path, shortcut=None):
        if not rest:
            if value[index] == 8:
                bill['tested'] += 1
                return path if accepts(value) else None
            return None
        choices = [shortcut[len(path)]] if shortcut else range(5, -1, -1)
        for k in choices:
            if not rest & (1 << k):
                continue
            next_rest = rest ^ (1 << k)
            if not available(next_rest):
                continue
            joined = fold(value, values[digits[k]])
            if shortcut or decide(next_rest, joined[index]):
                bill['joined'] += 1
                result = search(next_rest, joined, path + str(k), shortcut)
                if result:
                    return result

    check(available(63), 'blocked prefix')
    if any_witness:
        for i, t in enumerate(digits):
            bill['marker'] += 1
            if t == marker:
                bill['attempts'] += 1
                trial = [i if k == 0 else 0 if k == i else k for k in (5, 4, 2, 1, 3, 0)]
                winner = search(63, values[start], '', trial)
                if winner:
                    return winner, bill
                break
        bill['fallback'] += 1
    bill['menus'] += 1
    check(decide(63, values[start][index]), 'no continuation')
    return search(63, values[start], ''), bill


def adverse(menu, first, selected, negative):
    """Counterfactual controls for the fallback, separate from native bills."""
    missing, bill = walk(menu, negative, True, marker=None)
    check(missing == first and not bill['attempts'] and bill['fallback'], 'absent marker')
    if first == selected:
        return
    digits, start, _, _, bans, *_ = menu

    def path(order):
        x = start
        out = set()
        for digit in order:
            x |= digits[int(digit)]
            out.add(x)
        return out

    # Forbid only a proper prefix specific to the shortcut. The original
    # first success is still legal and no earlier word can become legal.
    ban = min(path(selected) - path(first))
    changed = (*menu[:4], [*bans, ban], *menu[5:])
    restored, bill = walk(changed, negative, True)
    check(restored == first and bill['attempts'] == bill['fallback'] == 1, 'forbidden shortcut')


def run(root, out, mode, arms):
    folder = root/'larch3-A17-B17.qrfvZtIE/stems'/mode
    pins = {k: v for v, k in (line.split() for line in (PUB/'benchmark-a17-b17.sha256').read_text().splitlines())}
    for name in ('stem-conditions.tsv', 'stem-probes.tsv', 'stem-moments.tsv', 'pool.tsv', 'regions.json'):
        check(digest(folder/name) == pins[f'stems/{mode}/{name}'], 'unexpected A17 input')
    baseline = json.loads((folder/'regions.json').read_text())
    n, cols, boxes, _, cut = panel(root/'larch3-r21.e5SIe8JE', root/'larch3-A13-B13.Qmik1IPg/run/all')
    keys = {int(r['class']): (int(r['price']), tuple(int(x, 16) for x in r['joint_masks']))
            for r in records(folder/'pool.tsv') if int(r['class'])}
    old = list(records(folder/'stem-conditions.tsv'))
    probes = list(records(folder/'stem-probes.tsv'))
    menus = []
    for row, probe in zip(old, probes, strict=True):
        if row['order'] == '-':
            menus.append(None)
            continue
        menus.append(data_for(probe, row, n, cols, boxes[int(row['box'])], cut, keys))
    exact = [menu[-1]() if menu else [] for menu in menus]
    reference = []
    for eager in (True, False):
        costs = Counter()
        for menu, answers in zip(menus, exact, strict=True):
            if menu:
                result, bill = walk(menu, set(), False, eager=eager, reuse=False)
                check(result == answers[0], 'eager or lazy control mismatch')
                costs.update(bill)
        reference.append(costs)
    print(mode, 'eager and lazy uncached edges', *(c['edges'] for c in reference), flush=True)
    for arm in arms:
        current = out/f'{mode}-{arm}'
        audited(current, mode)
        check(digest(folder/'stem-moments.tsv') == digest(current/'stem-moments.tsv'), 'changed moments')
        if arm == 'lazy':
            check(digest(folder/'stem-probes.tsv') == digest(current/'stem-probes.tsv'), 'changed first witness')
        report = json.loads((current/'regions.json').read_text())
        for field in ('upper', 'candidates', 'stem_boxes', 'stem_functions', 'stem_questions',
                      'stem_equal', 'stem_unresolved', 'stem_separated', 'stem_audit_work', 'stem_conditioned'):
            check(report[field] == baseline[field], ('summary differs', field))
        check(report['stem_order_counts'] is False and 'stem_direct' not in report and
              'stem_admissible' not in report, 'lazy mode claimed counts')
        negative, counterfactual, bill, changed = set(), set(), Counter(), 0
        for row, probe, oldrow, oldprobe, menu, answers in zip(
                records(current/'stem-conditions.tsv'), records(current/'stem-probes.tsv'),
                old, probes, menus, exact, strict=True):
            box = row['box']
            check(all(row[k] == '-' for k in SKIPPED), 'missing order-count sentinel')
            check(all(row[k] == oldrow[k] for k in 'box pairs gate166 mass draws bad_prefix charts moment_work'.split()),
                  'different question')
            check(all(probe[k] == oldprobe[k] for k in oldprobe if k not in ('clades', 'prices')), 'changed menu')
            if not menu:
                check(row['order'] == row['suffix'] == '-' and not any(int(row[k]) for k in COUNTERS),
                      'singleton drew a suffix')
                continue
            order, cost = walk(menu, negative, arm == 'any')
            check(order in answers and row['order'] == order, 'invalid endpoint')
            if arm == 'any':
                adverse(menu, answers[0], order, counterfactual)
            check(row['suffix'] == ','.join(format(menu[0][int(k)], 'x') for k in order), 'wrong named suffix')
            menu[-2](probe, order)
            for k in COUNTERS:
                check(int(row[k]) == cost[k], (mode, arm, box, k, row[k], cost[k]))
            bill.update(cost)
            changed += order != answers[0]
        check(report['stem_tested'] == bill['tested'], 'wrong stem price total')
        check(report['stem_search_work'] == sum(int(r['search_work']) for r in records(current/'stem-conditions.tsv')),
              'wrong search work')
        details = []
        for stage in ('produce', 'verify'):
            log = json.loads((out/f'{mode}-{arm}-{stage}.json').read_text())
            check(log['complete'], 'incomplete replay')
            details.append(log['work'])
        print(mode, arm, changed, bill, flush=True)
        yield (mode, arm, sum(map(bool, menus)), changed, *(c['edges'] for c in reference),
               *(bill[k] for k in COUNTERS), baseline['stem_search_work'], report['stem_search_work'],
               baseline['stem_work'], report['stem_work'], *details, report['upper'])


def main(root, out, *options):
    csv.field_size_limit(1 << 28)
    arms = options or ('lazy', 'any')
    rows = [r for mode in ('palette', 'reroot') for r in run(root, out, mode, arms)]
    header = ('mode arm active changed eager_edges lazy_uncached_edges ' + ' '.join(COUNTERS) +
              ' old_search_work search_work old_stem_work stem_work produce_work verify_work upper')
    if not options:
        check(sum(r[4] for r in rows if r[1] == 'lazy') == 61284 and
              sum(r[5] for r in rows if r[1] == 'lazy') == 7304, 'XXXV panel mismatch')
        check(sum(r[3] for r in rows if r[1] == 'any') == 195, 'marker witness mismatch')
        table(out/'d6-probes.tsv', header, rows)


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]), *sys.argv[3:])
