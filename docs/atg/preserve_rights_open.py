"""Pay all grammar-only admissions, then verify the fixed-winner condition."""

import argparse
import sys
from itertools import batched
from pathlib import Path

from bundles_paired_live import METER, command, verify_pins
from bundles_paired_witness import identify, ordered
from construct_panel_donors import call, lanes, seal
from frontier_actions import ledger, read
from preserve_panel_prefix import install
from preserve_rights import SEED, digest, ft, native, read_rows, require, table
from reach_policy_language import grammar


def invoke(pre, folder, cmd, owner, cpu, check):
    exe = pre / "bin/larch3"
    replay = pre / "share/larch3/larch3_joint_replay.py"
    run = folder / "run"
    paid = call(folder, cmd, cpu, "solve", (0, 3), check)
    validation = call(
        folder,
        [sys.executable, "-B", replay, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    result = read(run / "RESULT.json")
    audit = read(folder / "check.stdout")
    steps = [e for e in ledger(run) if e["event"] == "commit"]
    require(
        result["observations_sha256"] == owner["alignment"]
        and result["reference_sha256"] == owner["reference"],
        "wrong alignment",
    )
    require(
        result["best_checked"]["TOTAL"]
        == steps[-1]["total"]
        == audit["best_checked"]["TOTAL"],
        "witness",
    )
    require(
        max((v["lower_bound"] for v in audit["evidence"]), default=None)
        == result["lower_bound"],
        "proof",
    )
    total = sum(steps[-1][f] for f in METER) + sum(
        result[f]
        for f in ("profile_work", "fresh_proof_work", "fresh_verify_work", "price_work")
    )
    return {
        "lower": result["lower_bound"],
        "proofs": len(audit["evidence"]),
        "work": total,
        "producer": steps[-1]["producer_work"],
        "verify": result["fresh_verify_work"],
        "paid_cpu": paid["cpu_s"],
        "replay_cpu": validation["cpu_s"],
        "peak_kib": max(paid["rss_kib"], validation["rss_kib"]),
        "receipt": digest(folder / "check.stdout"),
        "folder": str(folder),
    }, steps


def run(archive, cpus, check):
    root = archive / "rights"
    verify_pins(root / "lock.json")
    pre = install(archive)
    exe = pre / "bin/larch3"
    owners = {r["case"]: r for r in read_rows(archive / "panel/roster.tsv")}
    menu = read_rows(root / "menu.tsv")
    files = [
        Path(__file__).resolve(),
        root / "lock.json",
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
        *(archive / "panel/branches" / c / "shared/step0/solve.json" for c in owners),
    ]
    seal(root / "opening.json", files, check)

    def pay(r, cpu):
        c = r["case"]
        folder = root / "open" / c / r["arm"]
        cmd = command(archive, c, exe, folder)
        cmd[cmd.index("--rounds") + 1] = "0"
        cmd = cmd[: cmd.index("--paths-after")]
        cmd.extend(["--donor", r["first"], "--donor", r["second"]])
        data, steps = invoke(pre, folder, cmd, owners[c], cpu, check)
        require(
            len(steps) == 3
            and steps[0]["total"] == int(r["before"])
            and steps[2]["total"] == int(r["admission"]),
            "different opening",
        )
        require(
            steps[1]["accepted"] and steps[2]["accepted"] and not steps[2]["jobs"],
            "rejected",
        )
        path = folder / "run" / steps[2]["snapshot"]
        for i in [0, 1]:
            require(
                digest(folder / f"run/donor-{i:06d}.pb") == r[f"sha{i + 1}"],
                "different donor",
            )
        count = grammar(native(path / "source.pb")).paths
        require(
            count == int(r["paths"])
            and read(path / "RESULT.json")["terminal_chart_exact"],
            "incidence",
        )
        witness = path / "witness.pb"
        tree, value = ordered(witness)
        _, a, k = identify(ft.data(f"literal-{SEED}/{c}"), tree)
        require(
            a == int(r["anchor"]) and value == int(r["admission"]), "different optimum"
        )
        print(c, r["arm"], k, r["target"], count, flush=True)
        return {
            **r,
            "snapshot": str(path),
            "witness": str(witness),
            "winner": k,
            "sha256": digest(witness),
            "commit": digest(path / "COMMIT.txt"),
            "pin": digest(path / "source.pb"),
            **data,
        }

    rows = lanes(menu, cpus, pay)
    checks = []
    for a, b in batched(rows, 2):
        require(
            (a["arm"], b["arm"]) == ("thin", "broad")
            and a["case"] == b["case"]
            and a["debt"] == b["debt"],
            "bad pair",
        )
        same = ordered(Path(a["witness"])) == ordered(Path(b["witness"]))
        checks.append(
            {
                "case": a["case"],
                "winner": int(same),
                "same_bytes": int(a["sha256"] == b["sha256"]),
                "exposed": a["exposed"],
                "target": int(str(a["winner"]) == a["target"] == str(b["winner"])),
            }
        )
        for item in (a, b):
            item["same_bytes"] = checks[-1]["same_bytes"]
            item["eligible"] = int(same)
    dest = root / "eligibility.tsv"
    table(dest, checks, check=check or dest.exists())
    path = root / "roster.tsv"
    table(path, rows, check=check or path.exists())
    seal(root / "ready.json", [root / "opening.json", dest, path], check)
    print(
        "ordered",
        sum(r["winner"] for r in checks),
        "bytes",
        sum(r["same_bytes"] for r in checks),
        "exposed",
        sum(int(r["exposed"]) for r in checks),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="6,7")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
