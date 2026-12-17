"""Reissue all 212 historical checks and grade further native challengers."""

from turns_ledger import Baseline, main

PREVIOUS = Baseline(
    archive="atg-stitches.OhN7cZKH",
    intervals="0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121",
    receipts="ef4e169e0dd6abf281f9ed8023faca7c857c3ef158efbd95348cad2b2228ea78",
    table="stitches_intervals.tsv",
    owners=212,
)


if __name__ == "__main__":
    main(PREVIOUS, __doc__)
