"""Which strict decisions actually needed the new projection family?"""
import argparse
from collections import Counter
from pathlib import Path

from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, CAP, Conditions
from a20_crossprice import FIELDS, SEEDS
from a20_separate import primal, verify_primal

SCHEMA = "box piece path pivots witness"


def run(root, data, audit):
    b = Bank(data)
    training = ledger(data / "larch3-A19-B19.eMcgLgLA/preserve", 7)
    seeds = sorted(training, key=lambda x: (-training[x][2], x))[:SEEDS]
    panel = ledger(root, 8)
    if audit:
        source = records(root / "witnesses.tsv", SCHEMA.split())
    else:
        from a19_repack_fit import Fit
        f = Fit(b, "trees")
        rows = []
    summary = {k: Counter() for k in ("same_piece", "other_piece", "other_box")}
    stream = records(root / "transfer.tsv", FIELDS.split())
    for key in sorted(panel, key=lambda x: (-panel[x][2], x)):
        need, ban, mass, cells = panel[key]
        a, c = next(stream), next(stream)
        for record, arm in [(a, "base"), (c, "joint")]:
            check(list(record.values())[:4] == list(map(str, (*key, arm))), "wrong pair domain")
        group = ("same_piece" if key[:2] in {x[:2] for x in seeds} else
                 "other_piece" if key[0] in {x[0] for x in seeds} else "other_box")
        s = summary[group]
        s.update(domains=1, mass=mass, base=int(a["strict"]), joint=int(c["strict"]))
        if c["strict"]!="1" or a["strict"]!="0":
            continue
        s["removed"] += mass
        cond = Conditions(b, need, ban)
        cond.strengthen()
        if not audit:
            num, den, _ = f.fit(cond)
            check(num <= CAP*den, "strict refit on the weak side")
            rows.append((*key, f.moves, primal(b, cond, f.point, b.rows)))
            continue
        r = next(source)
        check(list(r.values())[:3] == list(map(str, key)), "moved weak witness")
        verify_primal(b, cond, r["witness"])
        check(int(r["pivots"]) >= 0, "negative work")
        s["necessary"] += 1
        s["pivots"] += int(r["pivots"])
    check(next(stream, None) is None, "foreign transfer rows")
    if audit:
        check(next(source, None) is None, "unrelated weak witness")
        columns = "domains base joint necessary pivots mass removed"
        table(root / "d10-generalize.tsv", "relation "+columns,
              ((k, *(s[x] for x in columns.split())) for k, s in summary.items()))
    else:
        table(root / "witnesses.tsv", SCHEMA, rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    run(args.work, args.data, args.verify)
