"""Reproduce a frozen owner arm of the host replacement pilot."""

import argparse
import sys
from pathlib import Path
from time import process_time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.larch3_shared import adaptive_pairs as paid
from tools.larch3_shared import repair


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("witness", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "arm",
        choices=(
            "baseline",
            "low-ordinary",
            "low-repairs",
            "low-archive",
            "wide-ordinary",
            "wide-repairs",
            "chains-ordinary",
            "chains-repairs",
        ),
    )
    parser.add_argument("--loss-rows", type=int, default=1)
    parser.add_argument("--cpu", type=int, required=True)
    parser.add_argument("--seconds", type=float, default=600)
    args = parser.parse_args()
    policy = None
    if args.arm not in ("baseline", "low-ordinary"):
        enabled = not args.arm.endswith("-ordinary")
        policy = repair.RepairPolicy(
            replacement=enabled,
            wide=not args.arm.startswith("low-"),
            chains=args.arm.startswith("chains-"),
            work_limit=500_000_000 if enabled else 20_000_000,
            archive_limit=512 if args.arm == "low-archive" else 16,
            loss_rows=args.loss_rows,
        )
    start = process_time()
    job = paid.produce_pairs(
        args.binary,
        args.witness,
        None,
        args.out,
        cpus=(args.cpu,),
        seconds=args.seconds,
        memory_bytes=2 << 30,
        work_limit=1_000_000_000,
        verify_memory_bytes=6 << 30,
        scope=None if args.arm == "baseline" else 3,
        repair_policy=policy,
    )
    print(
        args.arm,
        job["status"],
        job["stop"],
        job["work"],
        "host CPU seconds",
        process_time() - start,
    )
    print([x["score"] for x in job["offers"]])
    if job["status"] not in ("flat", "verified_strict_offer"):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
