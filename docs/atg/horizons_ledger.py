"""Reissue all 224 historical checks and grade further native challengers."""

from turns_ledger import Baseline, main

PREVIOUS = Baseline(
    archive="atg-reversals.kWiz1OWq",
    intervals="0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121",
    receipts="268c93d8db825eed1aea3ebc854dbdbe87557e62d8b2b12bf80eef8d7e7ea22d",
    table="reversals_intervals.tsv",
    owners=224,
    challenger_install="final",
)


if __name__ == "__main__":
    main(PREVIOUS, __doc__)
