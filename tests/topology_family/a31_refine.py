"""Focus fitting on the largest remaining licensed upper, then rejoin every split."""
from argparse import ArgumentParser
from dataclasses import dataclass
from pathlib import Path

from a19_repack import check, crosses
from a24_volume import Factors
from a28_reprice import Results
from a30_data import ADDR
from a31_audit import panel_walks
from a31_data import Panel
from a31_groups import RANKS, common, minimum, ledger
from a31_price import Tickets
from a31_screen import screen

BUDGET = 96
DEPTH = 18
TAIL = (75000, 400000, 40000)
ACTION = ADDR+' route kind mark members prior first second after group_before group_after'


@dataclass
class Node:
    cells: tuple
    need: frozenset
    ban: frozenset
    cap: int
    fees: dict
    kids: tuple = ()

    def upper(self):
        if self.kids:
            return min(self.cap, sum(node.upper() for node in self.kids))
        return self.cap

    def request(self):
        must = self.need | frozenset.intersection(*(c.need for c in self.cells))
        avoid = self.ban | frozenset.intersection(*(c.ban for c in self.cells))
        if must != self.need or avoid != self.ban:
            return 'restrict', 0
        if len(self.cells) > 1:
            return 'regions', 0
        if not self.fees:
            return None
        x = min(self.fees, key=lambda x:(-self.fees[x], x))
        check(x not in self.need|self.ban and not any(crosses(x, u) for u in self.need),
              'inactive display')
        return 'display', x

    def children(self, action):
        kind, x = action
        if kind == 'display':
            yield self.cells, self.need, self.ban|{x}
            yield self.cells, self.need|{x}, self.ban
            return
        if kind == 'restrict':
            partition = (self.cells,)
        else:
            mid = len(self.cells)//2
            partition = (self.cells[:mid], self.cells[mid:])
        for cells in partition:
            u = self.need | frozenset.intersection(*(c.need for c in cells))
            v = self.ban | frozenset.intersection(*(c.ban for c in cells))
            yield cells, u, v

    def priorities(self, path, cap):
        available = min(cap, self.upper())
        if not available or len(path) >= DEPTH+1:
            return
        if not self.kids:
            act = self.request()
            if act:
                yield -available, -self.cap, len(path), path, self, act
        for bit, child in enumerate(self.kids):
            yield from child.priorities(path+str(bit), available)


def refine(root, data, panel, walks, entries, cells, caps, mode):
    tickets = Tickets(root, data, panel, walks, 'node-', mode)
    board = Results(root/'actions.tsv', ACTION, mode in ('check', 'ledger'))
    agenda = {g.address:Node(tuple(cells[g.address]), g.need, g.ban,
                             caps[g.address], entries[g.address].local[1])
              for g in panel.groups if caps.get(g.address, 0)}
    totals = {a: caps.get(a, e.cap) for a, e in entries.items()}
    for step in range(BUDGET):
        current = ledger(panel, walks, totals)
        queue = ((x, y, d, a, path, node, act) for a, family in agenda.items()
                 for x, y, d, path, node, act in family.priorities('r', current[a[0]]))
        best = min(queue, default=None)
        if best is None:
            break
        _, _, _, a, path, node, act = best
        kind, x = act
        sub = []
        for digit, (members, u, v) in enumerate(node.children(act)):
            check(members and node.need <= u and node.ban <= v and not u&v, 'wrong licences')
            key = *a, 0, path+str(digit)
            upper = min(node.cap, sum(c.upper for c in members), Factors(297, u, frozenset()).total)
            if (u, v) == (node.need, node.ban):
                # The same fit and bound are already in force here.
                fees = node.fees
            else:
                price = tickets.post(key, kind, u, v)
                tail = tickets.issue(key, kind, 'single', u, (price,), TAIL)
                upper = minimum(upper, tail)
                fees = price[1]
            sub.append(Node(members, u, v, upper, fees))
        node.kids = tuple(sub)
        old, fresh = totals[a], agenda[a].upper()
        check(0 <= fresh <= old, 'lost ancestor price')
        board.add((*a, path, kind, x, len(node.cells), node.cap, sub[0].cap,
                   sub[1].cap if len(sub) == 2 else '-', node.upper(), old, fresh))
        totals[a] = fresh
    tickets.finish()
    board.finish()
    return totals, tickets


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('mode', choices=('fit', 'measure', 'check', 'ledger'))
    a = cli.parse_args()
    p = Panel(a.data, RANKS)
    walks = panel_walks(a.out, a.data, p)
    entries, _ = common(a.out, a.data, p, walks, 'ledger')
    cells, caps, _ = screen(a.out, p, entries, 'ledger')
    totals, _ = refine(a.out, a.data, p, walks, entries, cells, caps, a.mode)
    current = ledger(p, walks, totals)
    print('positive parents', sum(current[n] > 0 for n in RANKS), 'total', sum(current.values()))
