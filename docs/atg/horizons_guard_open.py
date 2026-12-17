"""Prospective second cohort for testing a more conservative stopping rule."""

from pathlib import Path
from unittest.mock import patch

import horizons_panel_admit as admit
import horizons_panel_start as cohort
from alternatives_rights import read_rows
from construct_panel_donors import seal
from frontier_actions import require

SEED = 7719468
PLAN = {
    "seed": SEED,
    "population": cohort.PLAN["population"],
    "timing": "56M allowance including a full 4M planning reserve, same founder generation, paid opening and K32 TBR. Charge alternative admissions only to dual methods. Final public installation with compact proofs. Keep all founders.",
    "pay": "Buy TBR24, native horizon commitment with review every slice, and reviewed native with --cursor-stop 500000 on each subject. Freeze the previously fitted value/native.txt unchanged.",
    "prediction": "At the first voluntary half-point stop, veto it if either local cursor's next four simulated greedy NNI steps predict a strict gain over the last published chart. Veto chooses the complete native review route. Compare to stopping without veto. No further stops after a veto. Charge only the departure actually taken and the full planning reserve. Check physical inputs and common history up to decision, including stopped cases.",
    "primary": "Total verified tree saving or loss, global retained lower delta and all-in work saved by the veto policy relative to full native review on 64 fresh base subjects. 5,000 paired whole-founder resamples, 95 percent descriptive. Secondary four-state controls, TBR24 and plain half-point stop. No rule fitted on this cohort.",
}


def install(root):
    return root.parent / "release/final"


def run(study, cpus, check):
    target = study / "guard"
    target.mkdir(exist_ok=True)
    with (
        patch.object(cohort, "SEED", SEED),
        patch.object(cohort, "PLAN", PLAN),
        patch.object(cohort, "install", install),
        # No selective admission in this replication. Only buyers construct
        # a menu, billed in full in addition to the 4M planning reserve.
        patch.object(cohort.old, "FORECAST", 0),
    ):
        admit.run(target, cpus, check)
    fresh = target / "rights/founders.tsv"
    prior = study / "panel/rights/founders.tsv"
    roster = {r["key"] for r in read_rows(fresh)}
    require(
        len(roster) == 80
        and not roster.intersection(r["key"] for r in read_rows(prior)),
        "new observations",
    )
    seal(
        target / "lock.json",
        [
            Path(__file__).resolve(),
            fresh,
            prior,
            target / "admitted.json",
            study / "value/native.txt",
            study / "value/training.json",
        ],
        check,
    )


if __name__ == "__main__":
    a = cohort.parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
