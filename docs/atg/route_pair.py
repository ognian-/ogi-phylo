"""Exploratory menu restriction after grading the main study. No refitting."""

import argparse
import csv
import shutil
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from route_grade import predict
from route_trials import ARMS, CAP, digest, read, receipt, save, trial, validate


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--workers", type=int, default=3)
    args = parser.parse_args()
    folder, dest, install = (
        args.study.resolve(),
        args.dest.resolve(),
        args.install.resolve(),
    )
    plan = validate(folder)
    token = read(folder / "models.json")["tokens"]["joint"].split(",")
    for j, arm in enumerate(ARMS):
        if arm not in ("wide", "exchange"):
            # Exclude by cost even before paying the first decision.
            token[1 + 14 * j] = str(CAP + 1)
    token = ",".join(token)
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    plan.update(
        exe=str(exe), helper=str(helper), binary=digest(exe), replay=digest(helper)
    )
    dest.mkdir()
    save(
        dest / "pair.json",
        {
            "exe": digest(exe),
            "replay": digest(helper),
            "model": token,
            "driver": digest(Path(__file__)),
            "study": digest(folder / "held.tsv"),
        },
    )

    def run(case):
        shutil.copytree(folder / "inputs" / case, dest / "inputs" / case)
        trial(dest, plan, case, "pair", {"pair": token})
        result, schedule = receipt(dest / "runs" / case / "pair")
        arm = predict(token, schedule[0])
        if arm not in ("wide", "exchange") or schedule[0]["selected"] != arm:
            raise ValueError(case)
        earlier, control = receipt(folder / "runs" / case / arm)
        if (
            any(
                result[k] != earlier[k]
                for k in (
                    "grammar",
                    "lower_bound",
                    "upper_bound",
                    "gap",
                    "route_work",
                    "proofs",
                )
            )
            or result["best_checked"]["literal_sha256"]
            != earlier["best_checked"]["literal_sha256"]
            or [a["selected"] for a in schedule] != [a["selected"] for a in control]
        ):
            raise ValueError((case, arm))
        return [
            case,
            arm,
            result["best_checked"]["TOTAL"],
            result["lower_bound"],
            result["upper_bound"],
            result["gap"],
            result["route_work"],
            len(result["proofs"]),
        ]

    with ThreadPoolExecutor(args.workers) as pool, (dest / "pair.tsv").open("x") as f:
        writer = csv.writer(f, delimiter="\t")
        writer.writerow(
            ["case", "first", "total", "lower", "upper", "gap", "work", "proofs"]
        )
        writer.writerows(pool.map(run, plan["held"]))


if __name__ == "__main__":
    main()
