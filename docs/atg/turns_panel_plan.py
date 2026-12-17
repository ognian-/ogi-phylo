"""Prespecify a held competition with no unpurchased continuation labels."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import read, require
from response_schedule import save
from turns_panel_generate import CASES, OLD, SEED

CAP = 256_000_000
BOOT = 160_000_000
PREDICT_NS = 8_000_000_000
ARMS = ("shared", "compensation", "none")
METHODS = (
    "single",
    "leader",
    "price",
    "price-rank",
    "linear",
    "strict",
    "strict-linear",
    "strict-shrunk",
    "strict-full",
    "strict-shuffle",
)
LADDER = ((128_000, 1_000_000), (256_000, 2_000_000), (384_000, 4_000_000))
PLAN = {
    "seed": SEED,
    "n": len(CASES),
    "prefix": list(ARMS),
    "methods": list(METHODS),
    "cap": CAP,
    "opening": "Raw initial source. Native 160M hard bootstrap, charged at actual cost. Prepay full measured donor menu and fixed planning reserve of 8 CPU seconds per cohort amortized at 12.5M work per second. Fixed historical binary, ordinary 3M automatic proof, 59M verifier and 60M total clamped to half call allowance net of proof. Shared via native complement, compensation and no donor, each from bootstrap, path first at 5M and unguided seed 788039. Two jobs per slice.",
    "rule": "Guard ordinary starts and suffix calls at 12M minimum and empirical cost from previous cohorts. Continue past a predicted shortfall when a checked lower owner already exists and 12M remains by suppressing automatic proof for the remaining calls. Stop on a partial call. After such an override buy a 3M automatic proof on the best paid winner when 12M or more remains. Charge every acquisition including discontinued arms, intake, coordination, production, verification and aborted proof attempts. Carry upper and lower owners independently. Unresolved bootstrap without any owner triggers the common deferral instead.",
    "trigger": "Reserve 5M for one terminal proof, suppress automatic proofs on all three starts and their job4 and job8 calls in price order. Forecast costs of 12M for two jobs and 20M for tails. Pay 128k/1M proof on the winner. Compare the next 256k/2M and 384k/4M rungs in order on all triggered founders with sufficient remaining work. Each proof retains its best predecessor.",
    "controls": "Historic guard, ordinary verifier clamp past forecast veto and primary common deferral past veto with paid final proof. Linear additionally sizes every ordinary continuation verification by predicted call bill less observed opening non-proof work (doubled on 4-job tails) and 3M production, with 1M replay reserve and standard clamp. All controls share the paid openings. Report all deadlines. Buy both candidate routes on complete nontrigger starts to estimate post-choice effects, without training on these outcomes.",
    "grade": "Live hard 256M. Primary strict vs linear and strict-full vs strict-linear. Paired whole-founder 95% resampling intervals, seed 7719458 n=5000. Record physical verification separately and never credit failed evidence. Reuse identical purchases with full charges.",
}


def install(d):
    return d.parent / OLD / "release/final-install"


def run(d, check):
    root = d / "panel"
    design = read(d / "race/plan.json")
    require(
        design["seed"] == SEED and tuple(design["methods"]) == METHODS,
        "mismatched forecast registration",
    )
    save(root / "plan.json", PLAN, check)
    seal(
        root / "registration.json",
        [
            Path(__file__),
            root / "plan.json",
            d / "race/plan.json",
            root / "generator.json",
            install(d) / "bin/larch3",
            install(d) / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.check)
