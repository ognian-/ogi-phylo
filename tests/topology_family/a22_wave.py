"""Generate wave twelve only after sealing all 96 unsplit-parent decisions."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, pin, table
from a19_repack_branch import Queue
from a19_repack_rows import Bank
from a21_inputs import N
from a22_inputs import predecessor

LOCK = "4af4c444dd8a642c5f6d352d9ae517707902bc15db6a3b5c2cf920a4898ecbb6"
INPUTS = "e05c3493349914a2d06c6377917eab03f8d3213f18e609047bde0dedf69c152b"
FIELDS = "wave incoming visits marginals full prefix trim first strict pivots outgoing fraction_prev max_cells mass"


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--fit", action="store_true")
    args = parser.parse_args()
    pin(args.work / "parents.tsv", INPUTS)
    pin(args.work.parent / "modes/lock.tsv", LOCK)
    pin(args.work.parent / "modes/seal.sha256", "9a3af4447d6032af799525a4dd52e0129ea8da86e37e7160353becc141685c87")
    pin(Path(__file__).with_name("a22_order_protocol.txt"),
        "889592f074ce54e91b7a24e354a663ad1f18b719f317b523293b9bd3a40009f2")
    panel = predecessor(args.data)
    bank = Bank(args.data)
    fit = None
    if args.fit:
        from a19_repack_fit import Fit
        fit = Fit(bank, "trees")
    result, summary = Queue(bank, args.work, fit, 12).process(panel, N)
    if not args.fit:
        for key, (need, ban, mass, cells) in result.items():
            if key not in panel:
                check(independent(bank.proof.n, need, ban) == mass, "wave child count")
        table(args.work / "d10-wave.tsv", FIELDS, [summary])


if __name__ == "__main__":
    main()
