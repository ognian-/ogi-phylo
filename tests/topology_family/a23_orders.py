"""Generate and validate the queries in four predeclared marginal orders."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import ledger, TRIAL
from a19_repack_rows import Bank
from a21_inputs import parents
from a22_search import Bounded, BUDGET, first, orders
from a23_inputs import predecessor
from a23_rank import ARMS


def run(root, data, arm, fit):
    panel = predecessor(data)
    common = first(ledger(root, 14), panel)
    proposals = orders(root, arm)
    bank = Bank(data)
    solver = None
    if fit:
        from a19_repack_fit import Fit
        solver = Fit(bank, "trees")
    queue = Bounded(bank, root, solver, arm)
    rows = []
    for i, k in enumerate(parents(panel), 1):
        if not common[k]:
            rows.append((*k, 0, 0, 0))
            continue
        result = queue.search(k, panel[k], proposals[k])
        rows.append((*k, *result[BUDGET][:3]))
        if i % 16 == 0:
            print(arm, i, queue.calls, flush=True)
    if fit:
        queue.out.close()
    else:
        check(next(queue.log, None) is None, "foreign trial")
        check(sum(x[3] for x in rows) == sum(1 for _ in records(root/f"trials-{arm}.tsv", TRIAL.split())),
              "incorrect work")
        table(root/f"work-{arm}.tsv", "box piece path tests strict pivots", rows)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("arm", choices=ARMS)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.arm, args.fit)
