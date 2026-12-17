"""Reissue all 189 checks from the 628 register and grade further native challengers."""

from turns_ledger import Baseline, main

PREVIOUS = Baseline(
    archive="atg-turns.jvVVmx1v",
    intervals="49962e6d733402b7a1b67349690651e2d7f4e68a8ec366dc4fd3ebd350d11e96",
    receipts="1c6bcbb109b9c91d6fd6bab414c1764ac92fe0676d8251de929ebb7ee53e816f",
    table="turns_intervals.tsv",
    owners=189,
)


if __name__ == "__main__":
    main(PREVIOUS, __doc__)
