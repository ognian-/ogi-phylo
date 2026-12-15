"""Re-run the same native schedules on two held founders per hub rule."""

import argparse
import shutil
from pathlib import Path

import rank_trials as driver
from rank_trials import PAID, digest, read, receipt, save, tools, validate


def repeat(folder, dest, pins):
    plan = validate(folder)
    tokens = read(folder / "models.json")["tokens"]
    selected = plan["held"][:2]
    arms = (*PAID, "heuristic", *tokens)
    dest.mkdir()
    save(
        dest / "repeat.json",
        {
            "models": digest(folder / "models.json"),
            "tools": pins,
            "cases": selected,
            "arms": arms,
        },
    )
    driver.SETTINGS = plan["settings"]
    for case in selected:
        shutil.copytree(folder / "inputs" / case, dest / "inputs" / case)
        for arm in arms:
            driver.trial(dest, pins, tokens, case, arm)
            old, reference = receipt(folder / "runs" / case / arm)
            new, current = receipt(dest / "runs" / case / arm)
            for k in (
                "grammar",
                "proofs",
                "lower_bound",
                "upper_bound",
                "gap",
                "searches",
                "route_work",
                "rank_work",
                "decision_work",
                "root_work",
                "exchange_work",
                "request_work",
                "conditional_work",
            ):
                if old[k] != new[k]:
                    raise ValueError((folder, case, arm, k))
            if (
                reference != current
                or old["best_checked"]["literal_sha256"]
                != new["best_checked"]["literal_sha256"]
            ):
                raise ValueError(f"changed decision or witness {case} {arm}")
    print(folder.name, len(selected) * len(arms), "trajectories matched", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("interaction", type=Path)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--install", type=Path, required=True)
    args = parser.parse_args()
    args.dest.mkdir()
    for folder in (args.study, args.interaction):
        repeat(
            folder.resolve(),
            args.dest.resolve() / folder.name,
            tools(args.install.resolve()),
        )


if __name__ == "__main__":
    main()
