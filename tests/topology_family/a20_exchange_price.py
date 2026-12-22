"""Feed exact single-column exchange prices back into the d10 signed packing."""
import argparse
from collections import defaultdict
from pathlib import Path

from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_check import verify
from a19_repack_rows import Bank, CAP, Conditions, pack, parse_terms, terms
from a20_crossprice import Atlas, wave8

FIELDS = "box piece path mode locks new numerator denominator strict pivots packing"
MODES = ("base", "lower", "equal", "coupled", "both")


def locks(root, bank, panel):
    # This file is the output of the separate exchange and tight-premise audit.
    source = root.parent / "partitions/wave/chai-wave-prices.tsv"
    pin(source, "e16e52a688fc86367e89e02dd19dff662d9c9b8252bed92deab7dc7a99af981c")
    grouped = defaultdict(dict)
    for r in records(source):
        key = int(r["box"]), int(r["piece"]), r["path"]
        i = bank.owner[int(r["site"])]
        price = int(r["excess"])
        check(key in panel and int(r["owner"]) == i and price >= 0 and
              grouped[key].get(i, price) == price, "bad projected price")
        grouped[key][i] = price
    return grouped


def run(atlas, panel, root, audit):
    b = atlas.b
    grouped = locks(root, b, panel)
    atlas.install(root)
    if audit:
        source = records(root / "lock-prices.tsv", FIELDS.split())
    else:
        from a19_repack_fit import Fit
        fits = {m: Fit(b, "trees", rows=b.rows if m in ("coupled", "both") else None)
                for m in MODES}
        receipts = []
    results = defaultdict(set)
    work = defaultdict(int)
    for key, fixed in sorted(grouped.items()):
        for mode in MODES:
            cond = Conditions(b, *panel[key][:2])
            cond.strengthen()
            if mode in ("coupled", "both"):
                atlas.transfer(cond)
            check(all(v >= cond.paid.get(i, 0) and (not v or i not in cond.perfect)
                      for i, v in fixed.items()), "inconsistent price")
            gain = sum(v > cond.paid.get(i, 0) for i, v in fixed.items())
            header = (*key, mode, len(fixed), gain)
            if mode in ("lower", "equal", "both"):
                cond.paid.update(fixed)
            equality = mode in ("equal", "both")
            if audit:
                row = next(source)
                check(list(row.values())[:6] == list(map(str, header)), "misplaced lock")
                if equality:
                    # After subtracting the paid floor, this variable is identically zero.
                    cond.perfect.update(fixed)
                limit = len(b.rows) if mode in ("coupled", "both") else atlas.offset
                for j in parse_terms(row["packing"]).keys() & atlas.indices.keys():
                    check((j in cond.raised) == atlas.prove(cond, j), "unproved edge")
                strict = verify(b, cond, row, limit)
                check(int(row["pivots"]) >= 0, "negative work")
                work[mode] += int(row["pivots"])
                if strict:
                    results[mode].add(key)
            else:
                f = fits[mode]
                if equality:
                    # Preload the exact column bounds into this mode's private model.
                    # Keep Fit's change detector in sync or a new floor would unpin the upper bound.
                    f.lo = {**f.lo, **fixed}
                    f.hi = (f.hi-fixed.keys()) | (cond.perfect & fixed.keys())
                    for i, v in fixed.items():
                        check(f.h.changeColBounds(f.cols[i], v, v) == f.ok, "cannot pin cost")
                num, den, weights = f.fit(cond)
                if equality:
                    check(f.h.getModelStatus() == f.optimal and
                          all(abs(f.point[i]-v) < 1e-6 for i, v in fixed.items()), "lost exact price")
                    # Restore solver bounds on exit, even if the next floor is unchanged.
                    for i, v in fixed.items():
                        check(f.h.changeColBounds(f.cols[i], v, 0 if i in cond.perfect else float("inf"))
                              == f.ok, "cannot restore cost")
                    cond.perfect = cond.perfect.union(fixed)
                    num, den = pack(b, cond, weights)
                receipts.append((*header, num, den, int(num > CAP*den), f.moves, terms(weights)))
    if audit:
        check(next(source, None) is None, "foreign lock")
        table(root / "d10-locks.tsv", "arm tried pivots strict beyond_coupled removed",
              ((m, len(grouped), work[m], len(results[m]), len(results[m]-results["coupled"]),
                sum(panel[k][2] for k in results[m])) for m in MODES))
        table(root / "lock-excluded.tsv", "box piece path", sorted(set().union(*results.values())))
    else:
        table(root / "lock-prices.tsv", FIELDS, receipts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    run(Atlas(Bank(args.data)), wave8(args.work), args.work, args.verify)


if __name__ == "__main__":
    main()
