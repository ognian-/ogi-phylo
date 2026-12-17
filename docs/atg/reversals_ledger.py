"""Reissue all 223 historical checks and grade further native challengers."""

from turns_ledger import Baseline, main

PREVIOUS = Baseline(
    archive="atg-futures.nXwQj86H",
    intervals="0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121",
    receipts="ac198d265dab58bcdf0e518b62a9e28ff37b073cc95e9ead1c0a1b6e389579b6",
    table="futures_intervals.tsv",
    owners=223,
)


if __name__ == "__main__":
    main(PREVIOUS, __doc__)
