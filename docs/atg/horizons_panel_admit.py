"""Bind all admission paths to the registered installation, including imported aliases."""

from pathlib import Path
from unittest.mock import patch

import horizons_panel_start as cohort
from construct_panel_donors import seal


def run(root, cpus, check):
    with patch.object(cohort.choices, "installed", cohort.install):
        cohort.run(root, cpus, check)
    seal(
        root / "admitted.json",
        [
            Path(__file__).resolve(),
            root / "registered.json",
            root / "race/lock.json",
            *(
                root / "rights" / (k + ".json")
                for k in (
                    "start",
                    "opening",
                    "menu",
                    "tbr",
                    "tbr-dispatch",
                    "label",
                    "label-dispatch",
                )
            ),
        ],
        check,
    )


if __name__ == "__main__":
    a = cohort.parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
