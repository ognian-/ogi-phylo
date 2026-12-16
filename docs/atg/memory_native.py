"""Reproduce the d6 and d10 proofs using a prior bank and the installed CLI only.

Input directory contains source.pb, prior.txt and points.txt. The bank
argument names the expanded pre-discovery BANK1 checkpoint. No optimizer,
Python LP solver or later bank is used by this driver.
"""

import argparse
import hashlib
import json
import shutil
import subprocess
from pathlib import Path

D6 = (
    (
        848,
        "--modular 12 16 --parity 12 16 --separate-projections 12 64 --growth 12 16 180 0 --carry",
    ),
    (
        850,
        "--modular 12 16 --parity 12 16 --separate-projections 12 64 --growth 12 6 300 120 --carry",
    ),
    (
        851,
        "--modular 10 16 --parity 10 16 --separate-projections 10 64 --growth 10 12 300 449 --carry",
    ),
    (
        852,
        "--modular 8 24 --parity 6 8 --separate-projections 6 64 --growth 20 9 300 139 --carry --pivots 65536",
    ),
    (853, "--exchange-growth 5 24000 --carry --devex --pivots 65536"),
)


D10 = (
    (605, "--growth 24 32 180 19 --carry"),
    (
        606,
        "--modular 12 16 --parity 12 16 --separate-projections 12 64 --growth 24 16 180 73 --carry --pivots 48000",
    ),
    (
        608,
        "--modular 4 32 --parity 4 16 --exchange-growth 12 1024 --carry --devex --pivots 65536",
    ),
    (
        609,
        "--modular 4 32 --parity 4 16 --exchange-growth 14 2048 --carry --devex --pivots 65536",
    ),
    (
        610,
        "--modular 4 32 --parity 4 16 --exchange-growth 8 1024 --carry --devex --pivots 65536",
    ),
)
CASES = {"d6": (D6, 853), "d10": (D10, 629)}


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def run(case, binary, inputs, bank, out):
    steps, upper = CASES[case]
    out.mkdir(parents=True)
    total = 0
    for name in ("source.pb", "prior.txt", "points.txt"):
        shutil.copyfile(inputs / name, out / name)
    shutil.copyfile(bank, out / "start.bank")
    base = "start.bank"
    for i, (target, flags) in enumerate(steps, 1):
        next_bank = f"{i}.bank"
        proof = "proof.txt" if i == len(steps) else f"proof-{i}.txt"
        args = [
            "joint",
            "--widen-counter",
            "source.pb",
            "prior.txt",
            proof,
            "16",
            "24000",
            "0",
            "200000000000",
            "4294967296",
            "720000",
            "--bank-out",
            next_bank,
            "--bank-in",
            base,
            *flags.split(),
            "--converge",
            "--points",
            "points.txt",
        ]
        record = {"binary": digest(binary), "bank": digest(out / base), "command": args}
        (out / f"{i}.json").write_text(json.dumps(record, indent=2) + "\n")
        result = subprocess.run(
            [binary, *args], cwd=out, capture_output=True, check=False, text=True
        )
        (out / f"{i}.stdout").write_text(result.stdout)
        (out / f"{i}.stderr").write_text(result.stderr)
        result.check_returncode()
        v = dict(t.split("=", 1) for t in result.stdout.split()[1:])
        if (v["status"], v["published"], v["bank_published"]) != (
            "verified",
            "1",
            "1",
        ) or int(v["lower"]) < target:
            raise ValueError(result.stdout)
        total += int(v["work"])
        print(i, v["lower"], total, digest(out / proof), flush=True)
        if int(v["lower"]) == upper:
            if proof != "proof.txt":
                shutil.copyfile(out / proof, out / "proof.txt")
            break
        base = next_bank
    (out / "verify.l3").write_text(
        'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,300000);\n'
    )
    result = subprocess.run(
        [binary, "--script-mode", "submission", "--script", "verify.l3"],
        cwd=out,
        capture_output=True,
        check=True,
        text=True,
    )
    (out / "verify.stdout").write_text(result.stdout)
    fields = set(result.stdout.split())
    if (
        not {
            "accepted=1",
            f"globally_optimal={int(int(v['lower']) == upper)}",
            f"lower_bound={v['lower']}",
            f"upper_bound={upper}",
            "actual_ua=0",
        }
        <= fields
    ):
        raise ValueError(result.stdout)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("case", choices=CASES)
    for var in ("binary", "inputs", "bank", "out"):
        cli.add_argument(var, type=Path)
    opt = cli.parse_args()
    run(opt.case, opt.binary.resolve(), opt.inputs, opt.bank, opt.out)
