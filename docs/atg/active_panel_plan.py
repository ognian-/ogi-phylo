"""Preregister independent founder and donor draws, crossed with paid producer schedules."""

import argparse
from pathlib import Path

from frontier_actions import digest
from memory_panel_plan import CLOCKS
from response_schedule import save

SEED = 7719319
PREVIOUS = "atg-memory.Vqv2L2c4"
MODELS = (
    "price",
    "direct",
    "no-reply",
    "normalized",
    "spectral",
    "residual",
    "shuffle",
)
CONTROLS = ("ordinary",)
PLAN = {
    "seed": SEED,
    "n": 64,
    "input": "Fresh fixed hold then wide from previous installation. Restore exactly the checked grammar and ordered witness.",
    "preparation": "Launch ordinary for all founders as soon as the prefix is ready. Allow all sampled continuations to run blinded after the menu seal. No suffix opening, grading or model adaptation before the temporal forecast lock. Each solver call has an external replay.",
    "schedule": "Unguided seed 788039. Eight jobs in four pairs. Paths first or after five on each reset. Cap each path job at one or five million. Shared production budget 3M, verification 120M per attempt.",
    "sample": "Sample two eligible neutral parents without replacement per founder or all if fewer. Sort by SHA-256 of UTF-8 '7719319|case|parent', lexical parent for ties. Draw independent of any price, model or prior outcomes. Admit neutral then strict child as physical donors.",
    "responses": "Pay every sampled pair and ordinary on every clock. Keep empty founding menus via ordinary fallback. Track matched terminal and admission scores, publication stages, proof funding, actual visits and usage.",
    "models": list(MODELS),
    "controls": list(CONTROLS),
    "clocks": {k: list(v) for k, v in CLOCKS.items()},
    "primary": "Compare frozen selectors with no-reply direct, full direct, shuffled and no donor after eight jobs and at 64M suffix units using only affordable fully published stages. Per-clock score differences across whole founders. Price stays fixed for timing effects.",
    "secondary": "Matched work at 16,32,128 and 256M, total spend including hold and wide, separate offline acquisition and verification. Whole-founder percentile intervals from 5000 resamples seed 7719319. Independent equal funding at 3M production and 500M verification for all prefix and distinct terminal proof owners. No historical claims.",
}


def install(m):
    return m.parent / PREVIOUS / "release/install"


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
