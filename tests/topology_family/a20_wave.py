"""Wave 8 for the prospective conditional-pricing experiment, after the forecast lock."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, pin, table
from a19_repack_branch import Queue, ledger
from a19_repack_rows import Bank


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("forecast", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    pin(args.forecast / "lock-8.tsv", "4e692c6410a90b1eed6a5f28adaf88391cf27e2f98ce20b350738091e8fbf819")
    pin(args.forecast / "inputs-8.tsv", "d356d55e2c0e3eeffbf4250ab1ab0b4afdce205ea50ad0b0852e1af189a52e5c")
    source = args.data / "larch3-A19-B19.eMcgLgLA/preserve"
    pin(source / "leaves-7.tsv", "1ccadd7b672f0b34bf2eb8e59444f9e7c69eb32a2aa31fb9bc9525e6e5dab27e")
    panel = ledger(source, 7)
    bank = Bank(args.data)
    if args.verify:
        fit = None
    else:
        from a19_repack_fit import Fit
        fit = Fit(bank, "trees")
    check(len(panel) == 1077, "unexpected A19 population")
    result, summary = Queue(bank, args.work, fit, 8).process(panel, 96)
    if args.verify:
        for key, (need, ban, mass, cells) in result.items():
            if key not in panel:
                check(independent(bank.proof.n, need, ban) == mass, "wave child count")
        table(args.work / "d10-wave.tsv", "wave incoming visits marginals full prefix trim first strict "
              "pivots outgoing fraction_prev max_cells mass", [summary])


if __name__ == "__main__":
    main()
