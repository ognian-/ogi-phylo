"""Reissue all 200 historical checks and grade further native challengers."""

from turns_ledger import Baseline, main

PREVIOUS = Baseline(
    archive="atg-repairs.F9LZ0XcE",
    intervals="0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121",
    receipts="67c46813aabeaff158c2dca1ca86767698aefd2fc7727a9f97f266ab7a6d75e2",
    table="repairs_intervals.tsv",
    owners=200,
)


if __name__ == "__main__":
    main(PREVIOUS, __doc__)
