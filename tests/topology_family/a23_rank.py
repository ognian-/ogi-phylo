"""Price candidate clades inside a signed parent or inside its surviving disjunction."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from a19_repack import ARCHIVES, check, count, crosses, parse, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank
from a20_allpairs import key
from a21_inputs import parents
from a22_search import first
from a22_signed import pack
from a23_inputs import predecessor

ARMS = ("marginal", "conditional", "reverse", "shuffle")
PROPOSALS = "box piece path clade marginal"
ORDERS = "box piece path rank " + " ".join(ARMS)


def candidates(root, data):
    panel = predecessor(data)
    b = Bank(data)
    options = sorted({x for s in b.copies for g in b.proof.single[s] for x in g})
    proposals = []
    for k in parents(panel):
        need, ban, mass, _ = panel[k]
        for x in options:
            if x in ban or x in need or any(crosses(x, t) for t in need):
                continue
            marginal = count(b.proof.n, need | {x}, ban)
            if 0 < marginal < mass:
                proposals.append((*k, format(x, "x"), marginal))
    table(root/"marginals.tsv", PROPOSALS, proposals)


def orders(root, data):
    old = predecessor(data)
    common = first(ledger(root, 14), old)
    omit = {k: set() for k in common}
    pool = {k: {} for k in common}
    for r in records(root/"trials-14.tsv"):
        if r["question"] == "first":
            omit[key(r)].update(parse(r["present"]))
    for r in records(root/"marginals.tsv", PROPOSALS.split()):
        pool[key(r)][int(r["clade"], 16)] = int(r["marginal"])
    plans, work = [], []
    for k, group in common.items():
        total = sum(v[2] for v in group.values())
        signed = pack([v[:2] for v in group.values()])
        check(omit[k] <= pool[k].keys(), "missing pivot")
        proposals = pool[k].keys()-omit[k]
        base = sorted(proposals, key=lambda x: (pool[k][x], x))
        def conditioned(x):
            m = sum(c*count(297, a | {x}, b) for (a, b), c in signed.items())
            check(0 <= m <= min(pool[k][x], total), "invalid conditioned marginal")
            return m
        values = {x: conditioned(x) for x in base}
        updated = sorted(base, key=lambda x: (values[x], pool[k][x], x))
        shuffled = sorted(base, key=lambda x: sha256(f"A23/{k}/{x}".encode()).digest())
        for n, items in enumerate(zip(base, updated, reversed(base), shuffled, strict=True)):
            plans.append((*k, n, *(format(x, "x") for x in items)))
        work.append((*k, len(pool[k]), len(omit[k]), len(group), len(signed),
                     len(signed)*len(base), sum(m == 0 for m in values.values()),
                     sum(a != b for a, b in zip(base, updated)),
                     len(set(updated[:8])-set(base[:8]))))
    table(root/"orders.tsv", ORDERS, plans)
    table(root/"d10-order-work.tsv", "box piece path targets held_out children terms "
          "intersections impossible moved replaced8", work)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--prepare", action="store_true")
    args = p.parse_args()
    (candidates if args.prepare else orders)(args.work, args.data)
