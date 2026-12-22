"""Wave eleven parents for the A22 prospective study."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, pin
from a19_repack_branch import ledger
from a19_repack_rows import Bank
from a21_inputs import points

A21 = "larch3-A21-B21.zMYXFzug"


def predecessor(data):
    source = data / A21 / "proof"
    pin(source / "leaves-11.tsv", "7b3d6506c2af50b8659715265b1255a4446c14980cddb304f453f0b4da3c9429")
    panel = ledger(source, 11)
    check(len(panel) == 1126, "incomplete A21 partition")
    return panel


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    points(Bank(args.data), predecessor(args.data), args.work/"parents.tsv", args.fit)
