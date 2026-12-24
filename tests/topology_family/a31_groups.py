"""Common prices and aggregation of disjoint signed children."""
from argparse import ArgumentParser
from dataclasses import dataclass
from pathlib import Path

from a19_repack import check, masks
from a28_reprice import Results
from a30_measure import distinct
from a30_price import GROUP
from a31_audit import panel_walks
from a31_data import Panel
from a31_frontier import MAIN, NEXT
from a31_price import Tickets

COMMON = (750000, 4000000, 400000)
RANKS = MAIN+NEXT


@dataclass
class Entry:
    cap: int
    single: int
    local: tuple
    joint: tuple


def minimum(upper, *tails):
    return min([upper]+[v for v in tails if v is not None])


def common(root, data, panel, walks, mode):
    sheet = Results(root/'groups.tsv', GROUP, mode in ('check', 'ledger'))
    tickets = Tickets(root, data, panel, walks, 'common-', mode)
    result = {}
    for g in panel.groups:
        a = g.address
        n = a[0]
        if not walks[n].pending or not panel.initial[a]:
            continue
        sheet.add((*a, ','.join(map(str, g.members)), g.visits, g.pieces,
                   g.mass, masks(g.need), masks(g.ban)))
        key = *a, 0, 'g'
        parent = tuple(tickets.rounded(key, label, panel.parents[n][0], cert)
                       for label, cert in zip(('block', 'soft'), panel.certs[n], strict=True))
        local = tickets.post(key, 'common', g.need, g.ban)
        first = tickets.issue(key, 'common', 'single', g.need, (local,), COMMON)
        second = None
        joint = distinct((local, *parent))
        if first != 0 and len(joint) > 1:
            second = tickets.issue(key, 'common', 'joint', g.need, joint, COMMON)
            if second is not None and first is not None:
                check(second <= first, 'joint count exceeds marginal')
        result[a] = Entry(minimum(panel.initial[a], first, second),
                          minimum(panel.initial[a], first), local, joint)
    tickets.finish()
    sheet.finish()
    return result, tickets


def ledger(panel, walks, bounds):
    """Regroup via the signed child identities, capping each whole parent once."""
    current = panel.limits.copy()
    for n, walk in walks.items():
        total = 0
        for (_, _, path), (mass, _, _) in panel.children[n].items():
            subtotal = arithmetic = 0
            for g in panel.groups:
                a = g.address
                if a[0] != n or a[4] != path:
                    continue
                arithmetic += g.mass
                v = bounds.get(a, panel.initial[a])
                check(0 <= v <= panel.initial[a], 'unlicensed group')
                subtotal += v
            check(arithmetic == mass and subtotal <= mass, 'lost child arithmetic')
            total += subtotal
        current[n] = min(current[n], total) if walk.pending else 0
    return current


def run(root, data, mode):
    panel = Panel(data, RANKS)
    walks = panel_walks(root, data, panel)
    entries, _ = common(root, data, panel, walks, mode)
    current = ledger(panel, walks, {a: e.cap for a, e in entries.items()})
    print('positive parents', sum(current[n] > 0 for n in RANKS),
          'groups', sum(e.cap > 0 for e in entries.values()), 'total', sum(current.values()))


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('mode', choices=('fit', 'measure', 'check', 'ledger'))
    a = cli.parse_args()
    run(a.out, a.data, a.mode)
