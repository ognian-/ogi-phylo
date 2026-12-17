"""Fresh initial-founder experiment with conditional proof work and a protected terminal pair."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import read, require
from repairs_panel_generate import CASES, OLD, SEED
from response_schedule import save

CAP = 256_000_000
BOOT = 160_000_000
FINAL = 5_000_000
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
    "strict-full",
    "guarded",
    "mode",
    "temporal",
    "spectral",
    "shuffle",
)
CHAMPION = "guarded"
MODES = ("guard", "clamp", "sized", "defer", "full", "combined")
SHORT = ((128_000, 1_000_000), (256_000, 1_000_000))
LONG = ((128_000, 1_000_000), (256_000, 2_000_000), (384_000, 4_000_000))
PLAN = {
    "seed": SEED,
    "n": len(CASES),
    "prefix": list(ARMS),
    "methods": list(METHODS),
    "controls": list(MODES),
    "control_order": CHAMPION,
    "cap": CAP,
    "start": "One entered founder, 160M hard initialization maximum. Charge actual menu CPU plus a fixed eight CPU seconds shared equally over 64 forecasts at 12.5M work per second. Native 256M total per case incl intake, coordination, search, proof production and verification. Each matched launch billed in full, external replay CPU reported separately.",
    "exposure": "Acquire shared via native complement, compensation, and no donor in order from that founder. Unguided seed 788039, paths 5M first, two jobs per slice. Same survivor order for two more jobs then four further jobs. All eligible and ineligible challenger pairs on complete nontrigger starts paid as controls before grading, after forecasts fixed.",
    "proof": "Automatic 3M, verifier 60M total with first attempt no more than 59M. Clamp production plus verification to at most half the remaining call allowance. On every ordinary continuation further size first verification as the predicted bill less observed opening non-proof work (doubled on tails) and 3M production, with 1M minimum and 1M additional reserve. After the first predicted shortfall with an owned lower bound defer automatic proof work through the remaining purchases. Guard each new search at 12M. If a partial call returns, retain earned publications, stop search and pay applicable final proof. Retain the best tree and best evidence independently.",
    "terminal": "At unresolved bootstrap with no retained lower, reserve 5M upfront, suppress repeated proof attempts through all three openings and all continuations in initial price order. Forecast 12M two jobs and 20M tail for these. After any deferral, if 5M remains issue a single native final-proofs command for the winner, 128000/1000000,256000/1000000. Retain a stronger prior bound even if the second attempt fails. Price the 3-step sequence in a separate matched terminal arm where affordable on initial triggers, with its own hard allowance. Include all failed work.",
    "controls_detail": "Compare stopping before an unaffordable quote, normal clamp, ordinary sized, defer on the first forecast veto under ordinary clamp, full automatic deferral on all continuations after entry, and the primary combined rule. All use guarded rank. Common deferral on unproved entries overrides every ranker and every timing variant.",
    "grade": "Prepaid founder-paired score, verified lower, work and opportunity costs, dropped owners. Whole-founder 95% resampling intervals, 5000 draws seed 7719459. Contrasts as preregistered in race/plan.json. Earlier data only for model fitting.",
}


def install(d):
    return d.parent / OLD / "release/install"


def run(d, check):
    root = d / "panel"
    design = read(d / "race/plan.json")
    require(
        int(design["seed"]) == SEED and tuple(design["methods"]) == METHODS,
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
