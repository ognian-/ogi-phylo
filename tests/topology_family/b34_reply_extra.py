"""Pay the single remaining choice after the frozen two-round study."""
import csv
import hashlib

from b29_reply_verify import rows
from b32_reply_quote import raw
from b32_reply_shape import reservation, screen

EXTRA = ('stage market middle prior_paid_rounds lower1 upper1 lower2 upper2 before gain count products live '
         'kept ties purchases next_gain vectors_sha256').split()


def prepare(tmp, output, plan):
    if output.name != 'B34':
        return None
    post, = [r for r in rows(output/'choices.tsv') if r['stage'] == 'follow']
    first, second = ({r[0] for r in plan.payments[k]} for k in ('joint', 'follow'))
    assert second < first and post['middle'] in second
    current, = [(i, f) for i, f in enumerate(plan.flow, 1) if f['stage'] == 'follow']
    bit, branch = current
    names = [int(post[k]) for k in ('l0', 'u0', 'l1', 'u1')]
    rights = plan.rights['follow'].union(names)
    assert len(rights) == len(plan.rights['follow'])+4
    before, price = int(branch['new']), int(post['quote'])
    stock = plan.banks[2]
    mids = sorted(stock, key=lambda x: int(x, 16))
    menus = {}
    with (tmp/'extra.tsv').open('w') as f:
        print(bit, before+price, *names, file=f)
        for i, m in enumerate(mids):
            active = {q for q in stock[m] if not rights.intersection(q)}
            if len(active) < 2:
                continue
            menus[m] = active
            print(i, m, end=' ', file=f)
            for k in (0, 1):
                ids = sorted({q[k] for q in active})
                print(len(ids), *ids, end=' ', file=f)
            print(file=f)
    return mids, menus, post['middle'], names, before, price


def verify(tmp, extra):
    if extra is None:
        return []
    mids, menus, m, names, before, gain = extra
    terminal = tmp/'terminal.tsv'
    board = {}
    with terminal.open() as f:
        total, result = map(int, next(f).split())
        for row in csv.DictReader(f, delimiter='\t'):
            key = row['middle']
            assert mids[int(row['market'])] == key and key not in board
            board[key] = raw(row, menus[key])
    assert result == before+gain and board.keys() == menus.keys()
    keep, core, _, _ = screen(menus)
    reserved, chosen = reservation(board, board)
    assert reservation(board, keep) == (reserved & keep, chosen)
    assert {k for k, z in board.items() if z.sides and all(z.sides)} <= core
    ties = sum(bool(z.ties) for z in board.values())
    return [['third', mids.index(m), m, 2, *names, before, gain, result, total, len(board), len(keep), ties,
             len(chosen), sum(v[-1] for v in chosen), hashlib.sha256(terminal.read_bytes()).hexdigest()]]
