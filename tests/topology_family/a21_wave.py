"""Generate wave ten only after sealing all 96 unsplit-parent decisions."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, pin, table
from a19_repack_branch import Queue
from a19_repack_rows import Bank
from a21_inputs import predecessor, N

LOCK = "1fcd7d4842631d7f755c4577749c72c9451c3f9ec7b8113bd62d60c67032db1e"
INPUTS = "9f97de8a6ee4e76bbcea2d107a276d9f754c2145c9a994d94c4ca3a91444ac4a"
FIELDS = "wave incoming visits marginals full prefix trim first strict pivots outgoing fraction_prev max_cells mass"


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--fit", action="store_true")
    args = parser.parse_args()
    pin(args.work / "parents.tsv", INPUTS)
    pin(args.work.parent / "modes/lock.tsv", LOCK)
    panel = predecessor(args.data)
    bank = Bank(args.data)
    fit = None
    if args.fit:
        from a19_repack_fit import Fit
        fit = Fit(bank, "trees")
    result, summary = Queue(bank, args.work, fit, 10).process(panel, N)
    if not args.fit:
        for key, (need, ban, mass, cells) in result.items():
            if key not in panel:
                check(independent(bank.proof.n, need, ban) == mass, "wave child count")
        table(args.work / "d10-wave.tsv", FIELDS, [summary])


if __name__ == "__main__":
    main()
