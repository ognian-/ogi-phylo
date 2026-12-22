"""Follow both d10 covers with the same marginal-ordered search. Requires verified predecessor ledgers."""
import argparse
from pathlib import Path

from a19_binary import independent
from a19_repack import ARCHIVES, check, parse, records, table
from a19_repack_branch import CHILD, Queue, ledger
from a19_repack_rows import Bank


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    base = args.out
    run = base / "follow"
    if not args.verify:
        from a19_repack_fit import Fit
        run.mkdir()
    bank = Bank(args.data)
    results = []
    for arm in ("direct", "product"):
        if arm == "direct":
            incoming = ledger(base / "repacking", 3)
        else:
            incoming = {(int(r["box"]), int(r["piece"]), r["path"]):
                        (parse(r["required"]), parse(r["forbidden"]), int(r["mass"]), int(r["max_cells"]))
                        for r in records(base / "intersection/binary.tsv", CHILD.split())}
        check(len(incoming) == (199 if arm == "direct" else 1031), "wrong input panel")
        fit = None if args.verify else Fit(bank, "trees")
        fresh, summary = Queue(bank, run, fit, arm).process(incoming, 16)
        results.append(summary)
        if args.verify:
            # Unchanged entries were already checked in the predecessor audit.
            for addr, (must, ban, mass, cells) in fresh.items():
                if addr not in incoming:
                    check(independent(bank.proof.n, must, ban) == mass, "independent product child mass")
    if args.verify:
        table(run / "d10-follow.tsv", "arm incoming visits marginals full prefix trim first strict "
              "pivots outgoing fraction_prev max_cells mass", results)


if __name__ == "__main__":
    main()
