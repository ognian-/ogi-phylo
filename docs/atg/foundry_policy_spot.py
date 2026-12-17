"""Pay the strongest opening response on the original guided-arm producer clock."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from foundry_policy_live import (
    PREVIOUS,
    digest,
    grammar,
    ledger,
    native,
    read,
    read_rows,
    require,
    table,
)


def run(archive, cpus, check):
    root = archive / "policy/transfer"
    menu = read_rows(root / "menu.tsv")
    best = min(menu, key=lambda r: int(r["admission"]) - int(r["best_original"]))
    case = best["case"]
    panel = archive / "panel"
    control = panel / "branches" / case / "greedy/step0"
    pre = archive.parent / PREVIOUS / "release/install"
    exe = pre / "bin/larch3"
    replay = pre / "share/larch3/larch3_joint_replay.py"
    source = read(control / "solve.json")["argv"]
    original = source[source.index(str(exe)) :]
    require(
        original[-4::2] == ["--donor", "--donor"]
        and original[original.index("--path-work") + 1] == "5000000",
        "unexpected baseline",
    )
    require(
        all(digest(Path(p)) == h for p, h in read(root / "lock.json").items()),
        "stale comparison",
    )
    out = root / "spot"
    out.mkdir(exist_ok=True)
    seal(
        out / "dispatch.json",
        [
            Path(__file__).resolve(),
            root / "lock.json",
            exe,
            replay,
            control / "solve.json",
            control / "check.json",
            control / "check.stdout",
        ],
        check,
    )

    def pay(r, cpu):
        folder = control if r is None else out / r["mode"] / r["rule"]
        run = folder / "run"
        cmd = list(original)
        if r:
            cmd[cmd.index("--out") + 1] = run
            donors = root / case / r["mode"] / r["rule"]
            cmd[-3], cmd[-1] = donors / "1.pb", donors / "2.pb"
        paid = call(folder, cmd, cpu, "solve", (0, 3), check or r is None)
        replayed = call(
            folder,
            [sys.executable, "-B", replay, run, "--larch3", exe],
            cpu,
            "check",
            (0,),
            check or r is None,
        )
        for i, k in enumerate([-3, -1]):
            require(
                digest(run / f"donor-{i:06d}.pb") == digest(Path(cmd[k])),
                "donor replacement",
            )
        audit = read(folder / "check.stdout")
        owner = read(run / "RESULT.json")
        commits = [e for e in ledger(run) if e["event"] == "commit"]
        require(len(commits) == 4 and commits[-1]["jobs"] == 2, "jobs")
        require(
            audit["best_checked"]["TOTAL"]
            == owner["best_checked"]["TOTAL"]
            == commits[-1]["total"],
            "witness",
        )
        require(
            max([v["lower_bound"] for v in audit["evidence"]], default=None)
            == owner["lower_bound"],
            "proof",
        )
        snap = run / commits[2]["snapshot"]
        count = grammar(native(snap / "source.pb")).paths
        require(
            commits[2]["total"] == int(r["admission"] if r else best["greedy"]),
            "admission",
        )
        require(
            (not r or count == int(r["paths"]))
            and read(snap / "RESULT.json")["terminal_chart_exact"],
            "incidence",
        )
        work = sum(
            owner[f]
            for f in (
                "profile_work",
                "price_work",
                "fresh_proof_work",
                "fresh_verify_work",
            )
        ) + sum(
            commits[-1][f]
            for f in (
                "chart_work",
                "trace_work",
                "producer_work",
                "membership_work",
                "publication_work",
            )
        )
        return {
            "case": case,
            "mode": r["mode"] if r else "original",
            "rule": r["rule"] if r else "greedy",
            "paths": count,
            "admission": commits[2]["total"],
            "job2": commits[-1]["total"],
            "lower": owner["lower_bound"],
            "work": work,
            "paid_cpu": paid["cpu_s"],
            "replay_cpu": replayed["cpu_s"],
            "receipt": digest(folder / "check.stdout"),
        }

    jobs = [r for r in menu if r["case"] == case]
    rows = [pay(None, cpus[0]), *lanes(jobs, cpus, pay)]
    dest = out / "native.tsv"
    table(dest, rows, check=check or dest.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="6,7")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
