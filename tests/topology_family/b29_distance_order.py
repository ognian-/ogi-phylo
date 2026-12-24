"""Enumerate the complete proof orders and charge each active exterior."""
from itertools import permutations
from pathlib import Path
from sys import argv

from b20_distance_report import check, records


def plan(path):
    rows = [{k: int(v) for k, v in row.items()} for row in records(path)]
    edges = {(r['set'], r['index']): r for r in rows}
    initial = [r for r in rows if not r['set']]
    count = len(initial)
    check(2 <= count <= 8 and len(rows) == len(edges) == count*2**(count-1), 'plan size')
    for s in range(1 << count):
        for i, original in enumerate(initial):
            if s & (1 << i):
                continue
            e = edges[s, i]
            check(all(e[k] == original[k] for k in ('index','state','image','tips','donor_rules'))
                  and e['base'] + e['donors'] == e['exterior'] > 0 and e['base'] > 0
                  and (s or not e['donors']), 'changed edge cost or cut')

    def visit(order):
        s, costs = 0, []
        for i in order:
            costs.append(edges[s, i]['exterior'])
            s |= 1 << i
        return sum(costs), max(costs), tuple(initial[i]['state'] for i in order), order, costs

    alternatives = sorted(visit(v) for v in permutations(range(count)))
    ranked = {r[3]: i+1 for i, r in enumerate(alternatives)}
    best = alternatives[0]
    by_size = tuple(sorted(range(count), key=lambda i: (initial[i]['tips'], initial[i]['state'])))
    by_rules = tuple(sorted(range(count), key=lambda i: (initial[i]['donor_rules'], initial[i]['state'])))
    by_exterior = tuple(sorted(range(count), key=lambda i: (initial[i]['exterior'], initial[i]['state'])))
    choices = [('minimum', best), ('increasing_tips', visit(by_size)),
               ('increasing_donor', visit(by_rules)), ('increasing_first_exterior', visit(by_exterior)),
               ('reverse', visit(best[3][::-1])), ('maximum', alternatives[-1])]
    summary = []
    for label, (total, peak, states, order, costs) in choices:
        serial = lambda values: ','.join(map(str, values))
        summary.append(dict(order=label, rank=ranked[order], permutations=len(alternatives),
                            states=serial(states), tips=serial(initial[i]['tips'] for i in order),
                            costs=serial(costs), total=total, peak=peak))
    return [initial[i] for i in best[3]], summary


if __name__ == '__main__':
    items, _ = plan(Path(argv[1]))
    for r in items:
        print(r['state'], r['image'])
