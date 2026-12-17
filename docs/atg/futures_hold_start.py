"""Fresh replication from a common founding protocol and frozen model files."""

from pathlib import Path
from unittest.mock import patch

import futures_rights as rights
from alternatives_rights import read_rows
from frontier_actions import require

SEED = 7719465


def run(study, cpus, check):
    cohort = study / "hold"
    with (
        patch.object(rights, "PRIOR", str(study.parent / rights.PRIOR)),
        patch.object(rights, "SEED", SEED),
    ):
        rights.run(cohort, cpus, check)
    original, hold = [
        {r["key"] for r in read_rows(p / "rights/founders.tsv")}
        for p in (study, cohort)
    ]
    require(len(hold) == 80 and not hold & original, "shared founder")


if __name__ == "__main__":
    cli = rights.configuration()
    opts = cli.parse_args()
    run(Path(opts.archive).resolve(), list(map(int, opts.cpus.split(","))), opts.check)
