"""Can *any* pair of the indexed tight events break the weaker LP witness?"""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_check import verify
from a19_repack_rows import Bank, CAP, Conditions, parse_terms, terms
from a20_crossprice import Atlas
from a20_separate import UNIT, cut, primal, verify_primal

FIELDS = "box piece path rounds pivots numerator denominator strict packing edges witness"
ROUNDS = 16


def violated(atlas, cond, point):
    """Integer separation. High-slack events cannot participate in any violated pair."""
    low = []
    for j, choices in atlas.groups.items():
        body, rhs = atlas.event(j)
        gap = sum(point.get(i, 0)*c for i, c in body)-UNIT*rhs
        check(gap >= 0, "violated individual projection")
        if gap < UNIT:
            options = [x for x in choices if not x & cond.drop]
            check(options, "unpaid impossible floor")
            low.append((gap, j, options))
    low.sort()
    result = []
    for index, (s, i, left) in enumerate(low):
        if 2*s >= UNIT:
            break
        bad = [atlas.kills(g) for g in left]
        for t, j, right in low[index+1:]:
            if s+t >= UNIT:
                break
            if all(x & mask for x in right for mask in bad):
                result.append((min(i, j), max(i, j)))
    return sorted(result)


def key(r):
    return int(r["box"]), int(r["piece"]), r["path"]


def run(root, atlas, probe, audit):
    b = atlas.b
    trigger = [key(r) for r in records(root / "coherent-prices.tsv")
               if r["mode"] == "shared" and r["strict"] == "1"]
    check(len(trigger) == len(set(trigger)) == 18 and len(atlas.groups) == 2578,
          "changed ablation population")
    previous = {key(r): r["clauses"] for r in records(root / "separation.tsv")
                if r["method"] == "triangles"}
    if audit:
        source = records(root / "all-pairs.tsv", FIELDS.split())
        summary = []
    else:
        from a19_repack_fit import Fit
        receipts = []
    for k in trigger:
        cond = Conditions(b, *probe[k][:2])
        cond.strengthen()
        old = [] if previous[k] == "-" else [tuple(map(int, x.split(",")))
                                              for x in previous[k].split(";")]
        cuts = [cut(atlas, x) for x in old]
        if not audit:
            f = Fit(b, "trees")
            if cuts:
                f.add(cuts)
            extra = []
            for step in range(ROUNDS):
                num, den, weights = f.fit(cond)
                strict = num > CAP*den
                witness = "-" if strict else primal(b, cond, f.point, f.rows)
                if witness == "-":
                    break
                new = violated(atlas, cond, parse_terms(witness))
                if not new:
                    break
                if step+1 == ROUNDS:
                    witness = "-"
                    break
                f.add([cut(atlas, e) for e in new])
                extra.extend(new)
            tags = ";".join(f"{i},{j}" for i,j in extra) or "-"
            receipts.append((*k, step+1, f.pivots, num, den, int(strict), terms(weights), tags, witness))
            print(k, step+1, len(extra), strict, witness != "-", flush=True)
            continue
        r = next(source)
        check(key(r) == k and 1 <= int(r["rounds"]) <= ROUNDS and int(r["pivots"]) >= 0, "bad ablation")
        extra = [] if r["edges"] == "-" else [tuple(map(int, x.split(","))) for x in r["edges"].split(";")]
        check(all(len(x)==2 and x[0]<x[1] and set(x)<=atlas.groups.keys() for x in extra)
              and len(set(extra)) == len(extra) and not set(old).intersection(extra), "bad edge list")
        cuts.extend(cut(atlas, x) for x in extra)
        ids = old+extra
        for j in parse_terms(r["packing"]):
            if j >= len(b.rows):
                check(j-len(b.rows)<len(ids) and all(atlas.conflict(cond, *pair)
                      for pair in combinations(ids[j-len(b.rows)], 2)), "invalid conflict")
        strict = verify(b, cond, r, len(b.rows), cuts)
        feasible = r["witness"] != "-"
        check(feasible and not strict, "missing all-pair feasibility witness")
        p = verify_primal(b, cond, r["witness"], cuts)
        check(not violated(atlas, cond, p), "remaining violated pair")
        summary.append((*k, len(atlas.groups), len(extra), r["rounds"], r["pivots"], int(strict), int(feasible)))
    if not audit:
        table(root / "all-pairs.tsv", FIELDS, receipts)
    else:
        check(next(source, None) is None, "foreign witness")
        table(root / "d10-all-pairs.tsv", "box piece path events added rounds pivots pair_strict feasible", summary)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    source = args.work.parent / "forecast"
    pin(source / "leaves-probe.tsv", "1b21d369491d018b325e4a0f9325ea695c9f53bf5decdb512fd0d286de24d679")
    pin(args.work / "coherent-prices.tsv", "83509a81557c0d7510a5def944c7b5b5333626d8a89e6b144b764f0340e79548")
    pin(args.work / "separation.tsv", "89dfce398573dae92c9c40c75616f08ef1de0b1c4f9e56bf8d044504d50feeb3")
    run(args.work, Atlas(Bank(args.data)), ledger(source, "probe"), args.verify)
