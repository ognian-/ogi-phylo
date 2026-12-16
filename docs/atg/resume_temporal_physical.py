"""Reconcile each fused active offer with the separate physical neutral and continuation."""

import argparse
import subprocess
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_panel_snapshots import tree
from directed_geometry import check
from resume_temporal import MODES, evaluate
from shift_temporal import encode, ref, sha, table
from shift_temporal_report import read

ACTIVE = {"band": "active-band", "propagate": "active", "wide": "active-wide"}


def batch(source):
    t, (reference, obs), _, _, kind = tree(source)
    check(kind == "binary", "unexpected shape")
    x = {"reference": reference.decode(), "leaves": {}}
    for name, deviations in obs.items():
        bases = list(x["reference"])
        for site, mask in deviations:
            bases[site - 1] = ref.ALPHABET[mask]
        x["leaves"][name.decode()] = "".join(bases)
    return encode(x, [t])


def propose(exe, source, mode, target):
    cmd = [
        exe,
        "joint",
        "--construct-donor",
        source,
        mode,
        target,
        "500000000",
        "536870912",
        "60000",
    ]
    name, *values = subprocess.check_output(cmd).decode().split()
    data = dict(v.split("=", 1) for v in values)
    check(name == "construct" and len(values) == len(data), "malformed output")
    check(
        data["status"] in ("offered", "skip")
        and target.exists() == (data["status"] == "offered"),
        "publication",
    )
    _, basis, initial, _, _ = tree(source)
    check(data["start"] == data["literal"] == str(initial), "wrong starting owner")
    if target.exists():
        _, obs, price, _, kind = tree(target)
        check(
            kind == "binary" and price == int(data["terminal"]) and obs == basis,
            "unverified donor",
        )
    else:
        check(initial == int(data["terminal"]), "unreported change")
    return data


def acquire(job):
    exe, driver, spec = job
    original = Path(spec["snapshot"]) / "witness.pb"
    check(sha(original.read_bytes()) == spec["literal"], "snapshot drift")
    rows = []
    with TemporaryDirectory() as temp:
        root = Path(temp)
        neutral = root / "neutral.pb"
        quote = propose(exe, original, "neutral", neutral)
        check(
            quote["reason"] == "neutral"
            and quote["literal"] == quote["terminal"] == spec["admission"],
            "expected a tie",
        )
        for arm, source in (("initial", original), ("neutral", neutral)):
            if arm == "initial" and tree(original)[-1] != "binary":
                check(
                    spec["case"] == "test-062" and tree(original)[-1] == "ternary",
                    "unexpected incumbent shape",
                )
                continue
            expected, _ = evaluate((driver, spec["case"], batch(source)))
            for row, mode in zip(expected, MODES, strict=True):
                target = root / (arm + "-" + mode + ".pb")
                data = propose(exe, source, mode, target)
                for k in (
                    "terminal",
                    "sixth",
                    "selected",
                    "low",
                    "high",
                    "offers",
                    "ties",
                    "scans",
                    "reserved",
                    "far_checks",
                    "local_checks",
                    "stable",
                ):
                    check(
                        row[k] == int(data[k]),
                        ("path disagreement", spec["case"], arm, mode, k),
                    )
                final = target if target.exists() else source
                digest = sha(final.read_bytes())
                fused = ""
                if arm == "neutral":
                    output = root / (ACTIVE[mode] + ".pb")
                    other = propose(exe, original, ACTIVE[mode], output)
                    check(
                        output.read_bytes() == final.read_bytes(),
                        "different physical continuation",
                    )
                    fused = other["work"]
                rows.append(
                    {
                        "case": spec["case"],
                        "arm": arm,
                        "policy": mode,
                        "digest": digest,
                        "source": sha(source.read_bytes()),
                        "initial": int(data["start"]),
                        "terminal": int(data["terminal"]),
                        "first": int(data["sixth"]),
                        "work": int(data["work"]),
                        "scans": row["scans"],
                        "far_checks": row["far_checks"],
                        "stable": row["stable"],
                        "neutral_work": int(quote["work"]) if arm == "neutral" else 0,
                        "fused_work": fused,
                    }
                )
    return rows


def run(args):
    q = args.archive.resolve()
    target = q / "temporal"
    driver = args.driver or target / "run"
    exe = args.engine or q / "active-build/install/bin/larch3"
    roster = q / "policy/roster.tsv"
    check(
        sha(roster.read_bytes())
        == "c66d977337cf67a1f0d76f502a9a04ee93ba2045a010e6c0ede2a6e69cbdc144",
        "changed fresh panel",
    )
    jobs = [(exe, driver, r) for r in read(roster)]
    rows = []
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        for i, result in enumerate(pool.map(acquire, jobs)):
            rows.extend(result)
            if i % 16 == 0:
                print(i, len(rows), flush=True)
    check(len(rows) == (64 + 63) * 3, "wrong panel")
    table(target / "physical.tsv", rows, args.check)
    print("verified", len(rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=2)
    cli.add_argument("--driver", type=Path)
    cli.add_argument("--engine", type=Path)
    cli.add_argument("--check", action="store_true")
    run(cli.parse_args())
