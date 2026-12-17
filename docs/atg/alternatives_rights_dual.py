"""Exploratory joint admission of both named NNI proposals in either order."""

import argparse
from pathlib import Path

from alternatives_rights import (
    command,
    digest,
    invoke,
    ordered,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)
from alternatives_rights_pay import STAGES, validate_owner, workers
from preserve_rights_open import grammar, native

ORDERS = {"prior_first": ("incumbent", "all4"), "best_first": ("all4", "incumbent")}


def choose(proposals):
    return int(proposals["all4"]["price"]) < int(proposals["incumbent"]["price"])


def run(archive, cpus, check):
    root = archive / "rights"
    base = root / "dual"
    pre = archive / "release/install"
    exe = pre / "bin/larch3"
    files = [
        root / "purchases.json",
        root / "grade/audit.json",
        root / "quotes/dispatch.json",
        root / "ready.json",
    ]
    for path in files:
        verify_pins(path)
    seal(
        base / "dispatch.json",
        [
            *files,
            base / "plan.json",
            Path(__file__).resolve(),
            exe,
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    broad = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    owners = {r["case"]: r for r in read_rows(archive / "panel/roster.tsv")}
    all_rows = read_rows(root / "mapping.tsv")
    candidates = {
        c: {r["method"]: r for r in all_rows if r["case"] == c} for c in broad
    }
    jobs = [(c, order) for c in broad if choose(candidates[c]) for order in ORDERS]
    require(len(jobs) == 28, "population")

    def pay(job, cpu):
        c, order = job
        before = broad[c]
        donors = [candidates[c][m] for m in ORDERS[order]]
        require(all(r["donor"] for r in donors), "unmatched pair")
        out = []
        for n, (_, stage, _, rounds) in STAGES.items():
            validate_owner(before)
            folder = base / "runs" / c / order / stage
            cmd = command(exe, broad[c], before["snapshot"], folder, rounds)
            if n == 2:
                for r in donors:
                    cmd += ["--donor", r["donor"]]
            stats, steps = invoke(pre, folder, cmd, owners[c], cpu, check)
            require(
                len(steps) == 1 + (2 if n == 2 else 0) + rounds
                and steps[-1]["jobs"] == 2 * rounds,
                "interrupted",
            )
            live = folder / "run"
            require(
                steps[0]["total"]
                == int(before["admission"] if n == 2 else before["score"]),
                "restore",
            )
            row = {
                "case": c,
                "method": order,
                "stage": n,
                "delivery": steps[-rounds - 1]["total"],
                "score": steps[-1]["total"],
                **stats,
            }
            if n == 2:
                for index, r in enumerate(donors):
                    offer = steps[index + 1]
                    require(
                        digest(live / f"donor-{index:06d}.pb") == r["sha256"]
                        and offer["offered_total"] == int(r["price"]),
                        "offer",
                    )
                    row[f"offer{index}"] = int(r["price"])
                    row[f"accepted{index}"] = int(offer["accepted"])
                adm = live / steps[2]["snapshot"]
                row["paths"] = grammar(native(adm / "source.pb")).paths
                row["grammar"] = digest(adm / "source.pb")
                row["winner"] = digest(adm / "witness.pb")
                row["ordered"] = repr(ordered(adm / "witness.pb")[0])
            if n == 8:
                row["job6"] = steps[-2]["total"]
            final = live / steps[-1]["snapshot"]
            before = {
                **row,
                "snapshot": str(final),
                "sha256": digest(final / "witness.pb"),
                "pin": digest(final / "source.pb"),
                "commit": digest(final / "COMMIT.txt"),
            }
            out.append(before)
        print(c, order, out[0]["delivery"], out[-1]["score"], flush=True)
        return out

    output = base / "native.tsv"
    rows = [r for group in workers(jobs, cpus, pay) for r in group]
    table(output, rows, check=check or output.exists())
    seal(base / "ready.json", [base / "dispatch.json", output], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="13,14")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
