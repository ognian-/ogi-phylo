"""Look for a shared-index obstruction invisible to all three pair tests."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path

from a19_repack import ARCHIVES, check, crosses, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, CAP, Conditions, parse_terms, terms
from a19_repack_check import verify
from a20_crossprice import Atlas
from a20_separate import FIELDS, UNIT, cut, primal, verify_primal


def find(atlas, cond, point):
    # For each event, keep the options consistent with the signing. A second
    # event may be compatible with only some of these options. Two nonempty
    # and disjoint supports on this same index imply a joint debit.
    options = {}
    slack = {}
    for j, choices in atlas.groups.items():
        body, rhs = atlas.event(j)
        gap = sum(point.get(i, 0)*c for i, c in body)-UNIT*rhs
        check(gap >= 0, "negative slack")
        if gap < UNIT:
            live = [x for x in choices if not (x & cond.drop)]
            if live:
                options[j] = live
                slack[j] = gap
    order = sorted(options, key=lambda x: (slack[x], x))
    cases = set()
    tested = candidates = 0
    for hub in order:
        centers = options[hub]
        if len(centers) == 1:
            continue
        bad = [atlas.kills(x) for x in centers]
        union = 0
        common = bad[0]
        for value in bad:
            union |= value
            common &= value
        partial = []
        left = UNIT-slack[hub]
        for j in order:
            if slack[j] >= left:
                break
            if j == hub:
                continue
            tested += 1
            right = options[j]
            # One option admissible everywhere, or no option admissible
            # anywhere, cannot yield a proper nonempty support.
            if any(not (x & union) for x in right) or all(x & common for x in right):
                continue
            mask = sum(1 << k for k, forbidden in enumerate(bad)
                       if any(not (x & forbidden) for x in right))
            if mask and mask.bit_count() < len(bad):
                partial.append((j, mask))
        for (i, a), (j, b) in combinations(partial, 2):
            if a & b or slack[i] + slack[j] >= left:
                continue
            candidates += 1
            if any(not (atlas.kills(x) & y) for x in options[i] for y in options[j]):
                cases.add(tuple(sorted((i, j, hub))))
    return sorted(cases), (len(order), tested, candidates)


def literal(atlas, cond, ids):
    """Check all three nonempty binary projections and rule out the full join."""
    def options(j):
        return [atlas.decode(x) for x in atlas.groups[j]
                if all(t not in cond.ban and atlas._compatible(t, frozenset(cond.need))
                       for t in atlas.decode(x))]

    def compatible(a, b):
        return all(atlas._compatible(x, b) for x in a)

    a, b, c = sorted(map(options, ids), key=len)
    def neighbors(x):
        return {k for k, z in enumerate(c) if compatible(x, z)}
    ac, bc = list(map(neighbors, a)), list(map(neighbors, b))
    ab = [(i, j) for i, x in enumerate(a) for j, y in enumerate(b) if compatible(x, y)]
    check(ab and any(ac) and any(bc), "binary contradiction")
    check(all(ac[i].isdisjoint(bc[j]) for i, j in ab), "common option survived")


def coherent(atlas, ids):
    # The cliques in the first experiment charge two. A pairwise
    # supported triple has only a single justified debit.
    body, price = cut(atlas, ids)
    check(len(ids) == 3, "wrong multiplicity")
    return body, price-1


FORMAT = ("box piece path mode extra triples pivots numerator denominator "
          "strict packing witness")


def experiment(root, probe, atlas, audit):
    if audit:
        source = records(root / "coherent-prices.tsv", FORMAT.split())
    else:
        from a19_repack_fit import Fit
        receipts = []
    b = atlas.b
    rows, catalog, removed = [], [], []
    for r in records(root / "separation.tsv", FIELDS.split()):
        if r["method"] != "triangles" or r["witness"] == "-":
            continue
        key = int(r["box"]), int(r["piece"]), r["path"]
        cond = Conditions(b, *probe[key][:2])
        cond.strengthen()
        v = parse_terms(r["witness"])
        cases, work = find(atlas, cond, v)
        catalog.extend((*key, *ids) for ids in cases)
        rows.append((*key, *work, len(cases)))
        # Retain exactly the preceding pair and triangle menu. Also include
        # any new pair violations of the last point before testing triples.
        old = [] if r["clauses"] == "-" else [tuple(map(int, x.split(",")))
                                              for x in r["clauses"].split(";")]
        extra = sorted(set(atlas.select(cond, {i: v.get(i, 0)/UNIT for i in b.copies}))-set(old))
        base = old+extra
        cuts = [cut(atlas, ids) for ids in base]
        addition = [coherent(atlas, ids) for ids in cases]
        if not audit:
            f = Fit(b, "trees")
            if cuts:
                f.add(cuts)
        for stage in ("edges", "shared"):
            head = (*key, stage, len(extra), len(cases))
            if stage == "shared":
                cuts.extend(addition)
                if not audit and addition:
                    f.add(addition)
            if audit:
                record = next(source)
                check(list(record.values())[:6] == list(map(str, head)), "wrong triple panel")
                check(int(record["pivots"]) >= 0, "negative work")
                for j in parse_terms(record["packing"]):
                    k = j-len(b.rows)
                    if 0 <= k < len(base):
                        check(all(atlas.conflict(cond, *pair) for pair in combinations(base[k], 2)),
                              "unlicensed clique")
                    elif k >= len(base):
                        check(k < len(cuts), "missing triple")
                        literal(atlas, cond, cases[k-len(base)])
                strict = verify(b, cond, record, len(b.rows), cuts)
                if strict:
                    check(record["witness"] == "-", "opposing certificates")
                else:
                    verify_primal(b, cond, record["witness"], cuts)
            else:
                num, den, weights = f.fit(cond)
                strict = num > CAP*den
                witness = "-" if strict else primal(b, cond, f.point, f.rows)
                receipts.append((*head, f.moves, num, den, int(strict), terms(weights), witness))
            if strict:
                removed.append(key)
                break
        print(len(rows), key, len(cases), len(extra), stage, int(strict), flush=True)
    if audit:
        check(next(source, None) is None, "foreign triple")
        table(root / "d10-coherence.tsv", "box piece path available tests disjoint violated", rows)
        table(root / "triples.tsv", "box piece path i j k", catalog)
        table(root / "coherent-excluded.tsv", "box piece path", sorted(removed))
    else:
        table(root / "coherent-prices.tsv", FORMAT, receipts)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    root = args.work
    pin(root / "separation.tsv", "89dfce398573dae92c9c40c75616f08ef1de0b1c4f9e56bf8d044504d50feeb3")
    source = root.parent / "forecast"
    pin(source / "leaves-probe.tsv", "1b21d369491d018b325e4a0f9325ea695c9f53bf5decdb512fd0d286de24d679")
    experiment(root, ledger(source, "probe"), Atlas(Bank(args.data)), args.verify)


if __name__ == "__main__":
    main()
