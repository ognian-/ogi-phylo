"""Count the conjunction of all replayed queues without multiplying out their cells."""
from argparse import ArgumentParser
from math import prod
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, count, masks, pin, records, table
from a19_repack_branch import ledger
from a20_allpairs import key
from a20_continue import excluded
from a21_inputs import parents
from a22_inputs import predecessor
from a22_join import SIGNED, read
from a22_search import ARMS, BUDGET, HALF, first
from a22_signed import pack, product


def run(root, data):
    pin(root/"leaves-12.tsv", SIGNED)
    prev = predecessor(data)
    common = first(ledger(root, 12), prev)
    folder = root.parent/"forecast"
    drop = excluded(folder/"ancestor-excluded.tsv") | excluded(folder/"excluded.tsv")
    check(drop <= {x for group in common.values() for x in group}, "unknown exclusion")
    assembled = {key(r): int(r["mass"]) for r in records(root/"d10-assembly.tsv")}
    check(assembled.keys() == common.keys(), "missing assembly")
    covers = {a: read(root, prev, a)[0] for a in ARMS}
    rows, terms = [], []
    for k in parents(prev):
        pieces = [[v[:2] for x, v in common[k].items() if x not in drop]]
        pieces += [covers[a][k, cap] for cap in (BUDGET, HALF) for a in ARMS]
        panel = pack(pieces[0])
        visits = 0
        for partition in pieces[1:]:
            right = pack(partition)
            visits += len(panel)*len(right)
            panel = product(panel, right)
        size = 0
        for (need, ban), coeff in sorted(panel.items(), key=lambda x: tuple(masks(y) for y in x[0])):
            m = independent(297, need, ban)
            check(m == count(297, need, ban), "disputed signed term")
            terms.append((*k, coeff, m, masks(need), masks(ban)))
            size += coeff*m
        check(0 <= size <= assembled[k], "invalid intersection")
        rows.append((*k, prod(map(len, pieces)), visits, len(panel), assembled[k], size))
    table(root/"conjunction.tsv", "box piece path coefficient mass required forbidden", terms)
    table(root/"d10-joint-roots.tsv", "box piece path full_product visits terms explicit mass", rows)
    # Outside the cohort the explicit ledger and implicit cover are identical.
    explicit = ledger(root, 13)
    carry = sum(v[2] for x, v in explicit.items() if "^" not in x[2])
    check(carry+sum(assembled.values()) == sum(v[2] for v in explicit.values()), "carry")
    table(root/"d10-joint-count.tsv", "roots better full_product visits terms explicit implicit carry total",
          [(len(rows), sum(t[-1] < t[-2] for t in rows),
            *(sum(t[i] for t in rows) for i in range(3, 8)), carry, carry+sum(t[-1] for t in rows))])
    pieces = {x: v[2] for group in common.values() for x, v in group.items()}
    outside = sum(v[2] for v in ledger(root, "outer").values())
    stages = [
        ("branch_only", sum(pieces.values())),
        ("priced", sum(m for x, m in pieces.items() if x not in drop)),
        ("explicit", sum(assembled.values())),
        ("implicit", sum(t[-1] for t in rows)),
    ]
    check(all(x[1] >= y[1] for x, y in zip(stages, stages[1:])), "increasing bound")
    table(root/"d10-margins.tsv", "method untouched outer focus total",
          ((name, carry-outside, outside, m, carry+m) for name, m in stages))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    args = p.parse_args()
    run(args.work, args.data)
