"""Generate wave fourteen only after sealing all 96 unsplit-parent decisions."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, pin, table
from a19_repack_branch import Queue
from a19_repack_rows import Bank
from a21_inputs import N
from a23_inputs import INPUTS, predecessor

LOCK = "a8336429a7391053a74142d6fe07a42426ee053f4c9ed29ce8ad3e316f248f29"
FIELDS = "wave incoming visits marginals full prefix trim first strict pivots outgoing fraction_prev max_cells mass"


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--fit", action="store_true")
    args = parser.parse_args()
    pin(args.work / "parents.tsv", INPUTS)
    pin(args.work.parent / "modes/lock.tsv", LOCK)
    pin(args.work.parent / "modes/seal.sha256", "09a079ce1dd4d24ea61f0ed2cd2d67d134cfaf563081ff0ba39a4652306faaf5")
    pin(Path(__file__).with_name("a23_order_protocol.txt"),
        "33c52419e3a81d4d45105f12e74ee32d8850d023ba1e167fc51135972482c4f8")
    panel = predecessor(args.data)
    bank = Bank(args.data)
    fit = None
    if args.fit:
        from a19_repack_fit import Fit
        fit = Fit(bank, "trees")
    result, summary = Queue(bank, args.work, fit, 14).process(panel, N)
    if not args.fit:
        for key, (need, ban, mass, cells) in result.items():
            if key not in panel:
                check(independent(bank.proof.n, need, ban) == mass, "wave child count")
        table(args.work / "d10-wave.tsv", FIELDS, [summary])


if __name__ == "__main__":
    main()
