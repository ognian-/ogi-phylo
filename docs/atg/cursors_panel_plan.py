"""Lock acquisition, publication and spending rules on the held three-arm panel."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_generate import CASES, SEED
from frontier_actions import read, require
from reach_panel_runs import pin
from response_schedule import save

ARMS = ("shared", "compensation", "none")
CAPS = (64, 128, 256, 512)
METHODS = (
    "single",
    "leader",
    "price",
    "price-rank",
    "linear",
    "incidence",
    "shrunk",
    "full",
    "shuffle",
    "paired",
)
LIVE_CAP = 256_000_000
FINAL = 5_000_000
PLAN = {
    "seed": SEED,
    "n": len(CASES),
    "prefix": list(ARMS),
    "methods": list(METHODS),
    "caps_m": list(CAPS),
    "allocation": "Counterfactual reserve panel with matched old release, source only then all 192 starts, freeze and then suffixes. Live hard execution at 256M on budget-enabled engine, schedule from paid entries only and guard each dispatch. Both panels unguided seed 788039, paths 5M first in each call. Two jobs per slice.",
    "charges": "Native production, coordination and proof replay through each publication, including discarded purchases and failed verification attempts. 3M automatic proof work, 59M verifier per attempt, 60M total per call including bootstrap. For hard native fit clamp verification purse to half the call minus proof, preserving up to 1M replay after first. Charge full menu and amortized measured forecast cost at 12.5M units per CPU second before openings. Keep external replay CPU separate. Keep best physical tree and global evidence independently.",
    "trigger": "If bootstrap has no retained lower and a proof stopped with verification_unresolved, suppress repeated verification via one-unit preflight, continue all openings then their job4 and job8 calls in price order. Reserve 5M throughout for a fresh winner literal with 128k/1M automatic production/replay, and always retain any stronger endpoint.",
    "guard": "For ordinary openings use prior frozen per-arm estimates, for suffixes the paid deadline model. On deferral use 12M starts and second calls, 20M tails from rounded prior maxima. Require 12M remaining for a search dispatch, stop before a predicted shortfall. After any partial restart keep its publications and stop search. Dispatch with actual remaining native allowance, net of terminal reservation. Acquire identical physical calls once per matching input and allowance, bill in full to every using policy.",
    "primary": "At 256M compare linear, normalized incidence and quarter-shrunk spectral correction with common abstention. Include price controls, full, shuffled and paired contrast. Report repeated reserve, full hard portfolios including the status rule, proof owners, overruns and retained-only opportunities. Matched reserve 64M,128M,512M sensitivities. Bootstrap whole founders, 5000 resamples seed 7719457.",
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
