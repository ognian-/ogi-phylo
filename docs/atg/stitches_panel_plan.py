"""Fresh proof timing and job-four probe experiment, fixed before native initialization."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import read, require
from response_schedule import save
from stitches_panel_generate import CASES, OLD, SEED

CAP = 256_000_000
BOOT = 160_000_000
FINAL = 5_000_000
PREDICT_NS = 16_000_000_000
ARMS = ("shared", "compensation", "none")
INITIAL = ("leader", "guarded", "double", "triple")
VOTES = (
    "fixed",
    "hold",
    "strict",
    "static",
    "dynamic",
    "residual",
    "quarter",
    "spectral",
    "shuffle",
    "forced2",
    "random",
)
METHODS = INITIAL + VOTES
SHORT = ((128_000, 1_000_000), (256_000, 1_000_000))
FINISH = ((3_000_000, 1_000_000),)
MODES = ("finish", "short", "combined")
PLAN = {
    "seed": SEED,
    "n": len(CASES),
    "prefix": list(ARMS),
    "methods": list(METHODS),
    "timing": ["guarded", "double", "strict"],
    "modes": list(MODES),
    "cap": CAP,
    "charges": "Native hard cap of 256M per founder per policy. Bootstrap cap 160M. Full menu CPU and 16 CPU seconds prepaid for forecasts per cohort at 12.5M work per second. Every purchased call charged in full, including discarded alternatives, proof failures and all publications. External replay CPU separately.",
    "setup": "Unoptimized founder. Unguided, paths first 5M, seed 788039, two jobs per slice. Starts in prior shared via native complement, compensation, none order. Exposure guards as on repairs. Require 12M to dispatch new search. Automatic 3M, total verification up to 60M with first cap 59M. Stop on partial, keep best paid score and strongest verified global owner independently.",
    "proof": "Unresolved bootstrap with no owner reserves 5M upfront and suppresses further automatic proofs. Shared exposure on all three branches by price and one resident short terminal 128k/1M,256k/1M on winner. Ordinary primary suppresses automatic proofs on all calls after job2. If a global owner exists and >=8M remain, issue one paid 3M/1M final proof on the best literal. Otherwise retain all issued owners.",
    "probes": "Fix forecast source before starts. Seal initial plans from paid two-job receipts before issuing any probes. Continue leading branch and both legacy linear challengers for two jobs. Freeze choices from actually paid fourth jobs before tails. Leader, guarded, double controls each pay only their own fourth jobs, no use of unbought probes. All plans are sealed before any tails. On incomplete purchases retain all actually published results.",
    "timing_detail": "Primary timing comparison guarded finish vs earlier combined rule and double replication on choices fixed at opening. Combined sizes first verification as forecast less prior opening search cost (doubled on tails) and 3M, keeps 1M additional reserve, defers after a predicted veto if covered. Terminal short sequence when deferred with >=5M remaining. Short control defers after opening and issues only the short sequence. Strict timing comparison uses identical deferred probes for every arm and varies only subsequent proof policy. Its combined control resumes sized verification on the remaining tails unless vetoed.",
    "analysis": "Independent replay and work audit. Report scores, verified lower owners, changed endpoints, incomplete branches and mandatory charges. Compare whole-founder paired resamples, 5,000 draws seed 7719461. Supplementary diagnostics labeled separately.",
}


def install(d):
    return d.parent / OLD / "release/install"


def run(d, check):
    root = d / "panel"
    design = read(d / "race/plan.json")
    require(
        int(design["seed"]) == SEED
        and tuple(design["initial"]) == INITIAL
        and tuple(design["methods"]) == VOTES
        and "16 CPU" in design["scope"],
        "forecast mismatch",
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
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
