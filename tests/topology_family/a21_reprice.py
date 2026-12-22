"""Reprice widely shared projection choices after wave ten. All proofs are local."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
import csv

from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_check import verify
from a19_repack_rows import Bank, CAP, Conditions, parse_terms, terms
from a20_allpairs import violated
from a20_crossprice import Atlas
from a20_separate import primal, verify_primal
from a21_support import Supports, inequality, prove

METHODS = {"base": 0, "pairs": 8, "triple": 4, "wide": 3}
FIELDS = ("box piece path mode solves tests pivots stalled numerator denominator strict "
          "packing witness previous added")
ROW = "box piece path ordinal hub debit neighbors"
LIMIT = 1536


def order(panel):
    mass = sorted(panel, key=lambda x: (-panel[x][2], x))[:48]
    width = sorted(panel, key=lambda x: (-panel[x][3], x))[:16]
    return list(dict.fromkeys(mass+width))


def discover(supports, panel, root):
    from a19_repack_fit import Fit
    atlas = supports.atlas
    b = atlas.b
    with (root/"stages.tsv").open("w") as steps, (root/"offers.tsv").open("w") as offers:
        def writer(file, fields):
            w = csv.writer(file, delimiter="\t", lineterminator="\n")
            w.writerow(fields.split())
            return w
        logs = writer(steps, FIELDS)
        proposals = writer(offers, ROW)
        for pos, k in enumerate(order(panel), 1):
            c = Conditions(b, *panel[k][:2])
            c.strengthen()
            f = Fit(b, "trees")
            catalog = set()
            for mode, budget in METHODS.items():
                previous, visits, cost, calls = len(catalog), supports.visits, f.pivots, f.calls
                exhausted = False
                while True:
                    if mode == "base" or f.calls == calls:
                        n, d, weights = f.fit(c)
                    strict = n > CAP*d
                    witness = "-" if strict else primal(b, c, f.point, f.rows)
                    if strict or witness == "-" or mode == "base":
                        break
                    if f.calls-calls > budget:
                        exhausted = True
                        break
                    point = parse_terms(witness)
                    new = supports.search(c, point, mode)
                    if not new:
                        break
                    check(not catalog.intersection(new), "duplicate violated row")
                    # All additions in a call use the same primal solution.
                    new = new[:LIMIT]
                    for spec in new:
                        h, debit, neighbors = spec
                        proposals.writerow((*k, len(catalog), h, debit, ",".join(map(str, neighbors))))
                        catalog.add(spec)
                    f.add([inequality(atlas, s) for s in new])
                    n, d, weights = f.fit(c)
                logs.writerow((*k, mode, f.calls-calls, supports.visits-visits, f.pivots-cost,
                               int(exhausted), n, d, int(strict), terms(weights), witness,
                               previous, len(catalog)-previous))
                if strict or witness == "-":
                    break
            print(pos, k, mode, len(catalog), n/d, strict, flush=True)
            steps.flush()
            offers.flush()


def read_spec(r, key, ordinal):
    check(list(r.values())[:4] == list(map(str, (*key, ordinal))), "wrong projection address")
    return int(r["hub"]), int(r["debit"]), tuple(map(int, r["neighbors"].split(",")))


def audit(atlas, panel, root):
    b = atlas.b
    logs = records(root/"stages.tsv", FIELDS.split())
    proposals = records(root/"offers.tsv", ROW.split())
    stats = defaultdict(Counter)
    dropped = []
    paid = []
    for pos, k in enumerate(order(panel), 1):
        need, ban, mass, _ = panel[k]
        c = Conditions(b, need, ban)
        c.strengthen()
        specs, cuts = [], []
        pair_feasible = False
        for mode, budget in METHODS.items():
            r = next(logs)
            check(list(r.values())[:4] == list(map(str, (*k, mode))), "invalid price order")
            check(int(r["previous"]) == len(specs) and 0 <= int(r["added"]) <= budget*LIMIT
                  and 0 < int(r["solves"]) <= budget+1 and r["stalled"] in ("0", "1")
                  and min(int(r["tests"]), int(r["pivots"])) >= 0, "invalid price work")
            for _ in range(int(r["added"])):
                spec = read_spec(next(proposals), k, len(specs))
                if mode != "wide":
                    check(spec[1] == 1 and len(spec[2]) <= (1 if mode == "pairs" else 2), "foreign event size")
                specs.append(spec)
                cuts.append(inequality(atlas, spec))
            for j, v in parse_terms(r["packing"]).items():
                if j >= len(b.rows):
                    check(j-len(b.rows) < len(specs), "unknown support row")
                    spec = specs[j-len(b.rows)]
                    prove(atlas, c, spec)
                    h, debit, ids = spec
                    paid.append((*k, mode, h, debit, ",".join(map(str, ids)), v, r["strict"]))
            strict = verify(b, c, r, len(b.rows), cuts)
            s = stats[mode]
            s.update(tested=1, strict=int(strict), beyond_pairs=int(strict and pair_feasible),
                     removed=mass if strict else 0)
            for col in ("solves", "tests", "pivots", "added", "stalled"):
                s[col] += int(r[col])
            if strict:
                check(r["witness"] == "-", "opposing certificates")
                dropped.append(k)
                break
            if r["witness"] == "-":
                s["ambiguous"] += 1
                break
            point = verify_primal(b, c, r["witness"], cuts)
            if mode == "pairs":
                pair_feasible = not violated(atlas, c, point)
                check(pair_feasible or int(r["stalled"]), "incomplete pair separation")
                s["pair_points"] += pair_feasible
        if pos % 8 == 0:
            print("verified", pos, len(dropped), flush=True)
    check(next(logs, None) is None and next(proposals, None) is None, "foreign adaptive rows")
    table(root/"adaptive-excluded.tsv", "box piece path", sorted(dropped))
    table(root/"d10-paid.tsv", "box piece path stage hub debit neighbors price strict", paid)
    columns = "tested solves tests added pivots stalled ambiguous pair_points strict beyond_pairs removed"
    table(root/"d10-stages.tsv", "mode "+columns,
          ((m, *(stats[m][col] for col in columns.split())) for m in METHODS))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    pin(args.work / "leaves-10.tsv", "3a81d837b7691a2ddee0a2b8335d8a79afa110aa32e0aacaa6368c8fc2499e81")
    base = ledger(args.work, 10)
    family = Atlas(Bank(args.data))
    if args.fit:
        discover(Supports(family), base, args.work)
    else:
        audit(family, base, args.work)
