"""Exploratory live race with cached coefficients and a 60M verification purse per call.

Reuse the frozen unguarded experiment verbatim except for the scoped
bindings below. Keep the 120M per-attempt limit and the original bootstrap.
"""

from pathlib import Path
from unittest.mock import patch

import preserve_live as live
import preserve_fit
import preserve_online
from construct_panel_donors import call, seal
from frontier_actions import read, require

PURSE = 60_000_000


def guarded(folder, args, cpu, name, codes, check):
    if name == "solve":
        args = [*args, "--verify-total-work", PURSE]
    result = call(folder, args, cpu, name, codes, check)
    if name == "solve":
        data = read(folder / "run/RESULT.json")
        require(
            data["settings"]["verify_total_work"] == PURSE
            and 0 <= data["fresh_verify_work"] <= PURSE,
            "incorrect replay budget",
        )
    return result


def controller(study):
    model = study / "fit/coefficients.npz"
    require(
        preserve_fit.digest(model) == read(study / "fit/audit.json")["model"],
        "stale coefficients",
    )
    return preserve_fit.load(model), {}


def policy(study, case, cap, method, paid, bootstrap, state):
    models, planners = state
    if not paid:
        require(case not in planners, "duplicate case")
        planners[case] = preserve_online.Planner(models, case, bootstrap, cap, method)
    planner = planners[case]
    if paid:
        require(len(planner.paid) == len(paid) - 1, "missing receipt")
        planner.observe(paid[-1])
    return planner.choose()


def main():
    def pin(lock, files, check):
        seal(
            lock,
            [
                *files,
                Path(__file__).resolve(),
                Path(preserve_online.__file__),
                Path(preserve_fit.__file__),
            ],
            check,
        )

    with (
        patch.object(live, "policy", policy),
        patch.object(live, "training", controller),
        patch.object(live, "call", guarded),
        patch.object(live, "seal", pin),
    ):
        live.main()


if __name__ == "__main__":
    main()
