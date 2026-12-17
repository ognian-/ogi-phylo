"""Lock acquisition, publication and spending rules on the held three-arm panel."""

import argparse
from pathlib import Path

from alternatives_panel_generate import CASES, SEED
from construct_panel_donors import seal
from frontier_actions import read, require
from reach_panel_runs import pin
from response_schedule import save

ARMS = ("shared", "compensation", "none")
CAPS = (64, 128, 256, 512)
METHODS = (
    "single",
    "leader",
    "price",
    *(
        m + "-" + clock
        for m in ("price", "linear", "residual", "shuffle")
        for clock in ("repeat", "deadline")
    ),
)
PLAN = {
    "seed": SEED,
    "n": len(CASES),
    "prefix": list(ARMS),
    "methods": list(METHODS),
    "caps_m": list(CAPS),
    "allocation": "Common original bootstrap. Pin the training model prior to all 192 openings. Shared first via one natural donor and native complement, compensation via two supplied donors, then no donor. Two jobs per opening, no callbacks. Freeze the choice of retained challengers before any suffix. Step2 on each selected arm then tail4 in same order. Counterfactual purchase of each trajectory through eight jobs. Static fixed pair and full three-arm comparison.",
    "charges": "Native production, coordination and proof replay through each publication, including discarded purchases and failed verification attempts. 3M proof work, 59M verifier per attempt, 60M total per call including bootstrap. Unguided seed 788039 and 5M paths first. Credit independent best affordable tree and proof. Dispatch while cumulative bill is below cap, count whole call and overrun. Retrospective hard stop admits only complete affordable calls in sequence. Report measured menu, forecast and external replay cost tariff separately.",
    "primary": "Residual-repeat against linear-repeat and shuffle-repeat at 256M, recalculating other caps per the temporal design. Charge the 256M route to completion as an uncapped sensitivity. Bootstrap whole founders, 5000 resamples seed 7719323.",
}


def run(q, check):
    root = q / "panel"
    design = read(q / "race/plan.json")
    require(
        design["seed"] == SEED and tuple(design["methods"]) == METHODS,
        "design mismatch",
    )
    save(root / "plan.json", PLAN, check)
    for lock in [root / "initial.json", q / "paired/lock.json"]:
        pin(lock)
    seal(
        root / "registration.json",
        [
            Path(__file__),
            root / "plan.json",
            root / "initial.json",
            root / "roster.tsv",
            q / "paired/lock.json",
            q / "race/plan.json",
        ],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
