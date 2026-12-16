"""Preregister fixed clocks and endpoint comparisons before any new founders are generated."""

import argparse
from pathlib import Path

from frontier_actions import digest
from response_schedule import save

SEED = 7719318
PREVIOUS = "atg-reach.AOhb4FEy"
CLOCKS = {
    "early1": (0, 1000000),
    "late1": (5, 1000000),
    "early5": (0, 5000000),
    "late5": (5, 5000000),
}
MODELS = ("price", "direct", "normalized", "spectral", "residual", "shuffle")
CONTROLS = ("ordinary", "larger")
PLAN = {
    "seed": SEED,
    "n": 64,
    "input": "Fresh fixed hold then wide. Preserve the verified grammar and ordered witness.",
    "preparation": "Ordinary and six-arm controls may run in isolation while the selectors train. Do not inspect new suffix outcomes, prices or grade before the immutable temporal lock. Replay each branch independently.",
    "schedule": "Unguided seed 788039. Eight jobs in four pairs. Paths first or after five on each reset. Cap a path job at one or five million. Shared production budget 3M, verification 120M per attempt. Native control construction 2B.",
    "responses": "Evaluate every nominated neutral and strict child pair by exact physical admission. Pay the union of all nominated parents across methods and schedules under all four clocks. Keep empty founding menus via ordinary fallback. Keep a lexical price control, no offer and six arms.",
    "models": list(MODELS),
    "controls": list(CONTROLS),
    "clocks": {k: list(v) for k, v in CLOCKS.items()},
    "primary": "Compare the frozen per-clock selectors after eight jobs, and the same at 64M suffix units using only affordable fully published stages. Include the effects of timing at fixed cap and fixed parent by holding the price choice constant. Report all four cells and signed differences across whole founders.",
    "secondary": "Retention of verified endpoints, regret relative to the tested union, job-level path uptake, matched work at 16,32,128 and 256M, and common spend including acquisition. Whole-founder percentile intervals from 5000 resamples seed 7719318. Describe expensive verification separately. No historical claims.",
}


def install(m):
    return m.parent / PREVIOUS / "final/install"


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    path = args.archive.resolve() / "panel/plan.json"
    if not args.check:
        path.parent.mkdir(exist_ok=True)
    save(path, PLAN, args.check)
    print(path, digest(path))
