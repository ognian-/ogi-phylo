"""Diagnose d8's first ordinary proof on the fixed founder at 25–60M work."""

import argparse
from pathlib import Path

import frontier_natural as base
from survive_long_grade import check_run, write
from survive_natural import execute


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    root = args.dest.resolve()
    spec = base.read(root / "PLAN.json")
    source = spec["tasks"]["series/d8"]
    out = root / "d8"
    out.mkdir(exist_ok=True)
    tasks = {}
    for m in range(25, 61, 5):
        tag = str(m)
        task = {k: v.copy() if isinstance(v, list) else v for k, v in source.items()}
        cmd = task["solve"]
        cmd.remove("--proof-reserve")
        cmd[cmd.index("--rounds") + 1] = "0"
        cmd[cmd.index("--proof-work") + 1] = str(m * 1000000)
        run = out / "runs" / tag / "run"
        cmd[cmd.index("--out") + 1] = str(run)
        task["replay"][3] = task["legacy"][3] = str(run)
        tasks[tag] = task
    base.store(out / "PLAN.json", {"tasks": tasks, "pins": spec["pins"]})
    base.require(
        all(
            base.pin(Path(file)) == expected for file, expected in spec["pins"].items()
        ),
        "changed inputs",
    )
    rows = []
    for tag, task in tasks.items():
        if not args.check:
            execute(out, tag, task)
        folder = out / "runs" / tag
        r, _ = check_run(folder, task)
        logs = base.lines(folder / "run/LEDGER.jsonl")
        proofs = [e for e in logs if e["event"] == "proof"]
        base.require(len(proofs) == 1 and proofs[0]["reason"] == "incumbent", proofs)
        with (folder / "run/proof-000000/proof.txt").open() as f:
            h = base.fields(next(f))
        base.require(r["searches"] == 0 and r["fresh_verify_work"] <= base.VERIFY, tag)
        base.require(
            int(h["upper_bound"]) == 2311 and int(h["work"]) <= int(tag) * 1000000, tag
        )
        rows.append(
            {
                "cap_m": tag,
                "status": r["status"],
                "L": r["lower_bound"],
                "U": r["upper_bound"],
                "produce": r["fresh_proof_work"],
                "verify": r["fresh_verify_work"],
                **{
                    k: h[k]
                    for k in (
                        "lower_phase",
                        "lower_bound",
                        "multiblock_rows",
                        "multiblock_lower",
                        "structural_lower",
                        "repartition_swaps",
                        "weight_rows",
                    )
                },
            }
        )
    write(out / "first.tsv", rows)


if __name__ == "__main__":
    main()
