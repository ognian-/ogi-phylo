"""Frozen dual ablation and a second fit withholding the conditional perfect-pair rows."""
import argparse
from math import ceil
from pathlib import Path

from a19_repack import ARCHIVES, check, records, table, parse
from a19_repack_rows import Bank, CAP, Conditions, terms, parse_terms
from a19_repack_check import verify
from a19_repack_branch import ledger


def driver(run, bank, fit):
    proof = run / "without-pairs.tsv"
    if not fit:
        receipts = records(proof)
    panel = ledger(run, 2)
    pairs = {j: q for q, j in bank.pair_id.items()}
    bills, rows = [], []
    for k in range(4):
        source = "prices.tsv" if not k else f"trials-{k}.tsv"
        used = strict = failed = reopened = probes = visits = 0
        for line, r in enumerate(records(run / source), 1):
            probes += 1
            w = parse_terms(r["packing"])
            part = {j: y for j, y in w.items() if j in pairs}
            if not part:
                continue
            used += 1
            if r["strict"] != "1":
                continue
            strict += 1
            if int(r["numerator"])-sum(part.values()) > CAP*int(r["denominator"]):
                continue
            failed += 1
            check(k == 3 and r["question"] == "trim", "changed retrospective subset")
            key = int(r["box"]), int(r["piece"]), r["path"]
            need, ban, _, _ = panel[key]
            need |= parse(r["present"]) | parse(r["additions"])
            ban |= parse(r["absent"])
            cond = Conditions(bank, need, ban)
            cond.strengthen()
            for j in part:
                bank.check_core(pairs[j], need, ban)
            check(verify(bank, cond, r, len(bank.rows)), "missing strict source")
            cond.raised.difference_update(pairs)
            if fit:
                num, den, weights = fit.fit(cond)
                if num > CAP*den:
                    witness, values = "dual", terms(weights)
                else:
                    # Round upward. Prices are integral and nonnegative.
                    den = 10**9
                    point = {i: max(cond.paid.get(i, 0), ceil(den*x-1e-4))
                             for i, x in fit.point.items() if i not in cond.perfect}
                    for j, (a, b) in enumerate(bank.rows):
                        deficit = den*(b+int(j in cond.raised))-sum(point.get(i, 0)*v for i, v in a)
                        if deficit > 0:
                            point[next(i for i, c in a if i in point)] += deficit
                    num = bank.base*den + sum(bank.copies[i]*x for i, x in point.items())
                    check(num <= CAP*den, "ambiguous LP endpoint")
                    witness, values = "primal", terms({i: x for i, x in point.items() if x})
                rows.append((line, *key, witness, num, den, int(witness == "dual"), fit.moves, values))
            else:
                claim = next(receipts)
                check((str(line), *map(str, key)) == tuple(claim[t] for t in ("trial", "box", "piece", "path")),
                      "foreign pair ablation")
                visits += int(claim["pivots"])
                if claim["kind"] == "dual":
                    check(verify(bank, cond, claim, len(bank.rows)), "non-strict ablation")
                    continue
                point = parse_terms(claim["packing"])
                den = int(claim["denominator"])
                check(claim["kind"] == "primal" and claim["strict"] == "0" and den > 0 and
                      point.keys() <= bank.copies.keys() and point.keys().isdisjoint(cond.perfect), "invalid point")
                check(all(point.get(i, 0) >= lb*den for i, lb in cond.paid.items()), "unpaid site")
                check(all(sum(point.get(i, 0)*c for i, c in a) >= den*(b+int(j in cond.raised))
                          for j, (a, b) in enumerate(bank.rows)), "violated inequality")
                # Post-selection test. The same point still works after restoring
                # all conditional rows except three sharing a single site.
                missing = {q for q in cond.pairs if sum(point.get(i, 0) for i in q) < den}
                check((30, 335) in missing and missing <= {(30, 335), (66, 335), (335, 624)},
                      "changed site-335 ablation")
                num = bank.base*den+sum(bank.copies[i]*x for i, x in point.items())
                check(num == int(claim["numerator"]) <= CAP*den, "wrong primal objective")
                reopened += 1
        bills.append((k, probes, used, strict, failed, reopened, visits))
    if fit:
        table(proof, "trial box piece path kind numerator denominator strict pivots packing", rows)
    else:
        check(next(receipts, None) is None, "foreign pair ablations")
        table(run / "d10-repack-ablation.tsv", "wave probes uses strict weakened reopened refit_pivots", bills)
        print("frozen ablations", bills, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    args = parser.parse_args()
    from a19_repack_fit import Fit
    problem = Bank(args.data)
    driver(args.run, problem, Fit(problem, "trees"))
    driver(args.run, problem, None)
