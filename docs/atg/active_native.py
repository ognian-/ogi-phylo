"""Run a metered d10 native checkpoint branch and independently verify any receipt."""

import argparse
import json
import resource
import shutil
import subprocess
from pathlib import Path
from time import monotonic

from memory_native import digest


def run(binary, inputs, out, bank, flags, active=None, points=None):
    binary = binary.resolve()
    out.mkdir(parents=True)
    for name in ("source.pb", "prior.txt", "points.txt"):
        source = points if points and name == "points.txt" else inputs / name
        shutil.copyfile(source, out / name)
    shutil.copyfile(bank, out / "input.bank")
    args = [
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "proof.txt",
        "16",
        "24000",
        "0",
        "300000000000",
        "4294967296",
        "1200000",
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "input.bank",
        *flags.split(),
    ]
    if active:
        if "--compact-out" not in args:
            raise ValueError("compact input requires compact output")
        shutil.copyfile(active, out / "input.active")
        i = args.index("--compact-out") + 2
        args[i:i] = ["--compact-in", "input.active"]
    args.extend(
        [
            "--carry",
            "--devex",
            "--pivots",
            "65536",
            "--converge",
            "--points",
            "points.txt",
        ]
    )
    files = {f.name: digest(f) for f in sorted(out.iterdir())}
    record = {"binary": digest(binary), "inputs": files, "args": args}
    (out / "command.json").write_text(json.dumps(record, indent=2) + "\n")

    def child(prefix, command):
        start = monotonic()
        before = resource.getrusage(resource.RUSAGE_CHILDREN)
        p = subprocess.run(
            [binary, *command], cwd=out, capture_output=True, text=True, check=False
        )
        after = resource.getrusage(resource.RUSAGE_CHILDREN)
        cost = {
            "wall": monotonic() - start,
            "cpu": after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime,
        }
        (out / (prefix + "time.json")).write_text(
            json.dumps(cost, sort_keys=True) + "\n"
        )
        (out / (prefix + "stdout")).write_text(p.stdout)
        (out / (prefix + "stderr")).write_text(p.stderr)
        p.check_returncode()
        return dict(x.split("=", 1) for x in p.stdout.split() if "=" in x)

    v = child("", args)
    if v["status"] != "verified" or v["bank_published"] != "1":
        raise ValueError(v)
    if sum(
        int(v[key + "_work"]) for key in ("intake", "discovery", "replay", "write")
    ) != int(v["work"]):
        raise ValueError("missing work")
    if "--compact-out" in args:
        head = (out / args[args.index("--compact-out") + 1]).read_text().splitlines()[0]
        if head.split() != [
            "ACTIVE1",
            digest(out / "bank.txt"),
            v["bank_rows"],
            v["compact_kept"],
        ]:
            raise ValueError(head)
    if v["published"] == "1":
        (out / "verify.l3").write_text(
            'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,300000);\n'
        )
        check = child(
            "verify.", ["--script-mode", "submission", "--script", "verify.l3"]
        )
        if (
            check["accepted"],
            check["lower_bound"],
            check["upper_bound"],
            check["actual_ua"],
        ) != ("1", v["lower"], "629", "0"):
            raise ValueError(check)
    print(
        out.name,
        v["lower"],
        int(v["pack_n"]) / int(v["pack_d"]),
        v["work"],
        v.get("compact_kept", "-"),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("binary", "inputs", "out", "bank"):
        cli.add_argument(k, type=Path)
    cli.add_argument("flags")
    cli.add_argument("--active", type=Path)
    cli.add_argument("--points", type=Path)
    run(**vars(cli.parse_args()))
