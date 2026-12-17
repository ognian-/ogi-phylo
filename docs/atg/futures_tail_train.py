"""Acquire both forced continuations after the same two paid cursor probes."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from stitches_rights import collection, command, owner, purchase, save

PRIOR = "atg-stitches.OhN7cZKH"
CAP = 56_000_000


def execute(pre, folder, basis, path, cursors, donor, spent, policy, cpu, check):
    limit = CAP - spent
    cmd = command(
        pre, folder, basis["source"], path, 4, limit, [donor] if donor else [], cursors
    )
    at = cmd.index("--cursor-policy")
    cmd[at : at + 2] = [
        "--cursor-plan" if policy.isdigit() else "--cursor-policy",
        policy,
    ]
    s, steps = purchase(pre, folder, cmd, cpu, check, basis)
    actual = folder / "run"
    require(
        all(
            digest(actual / f"cursor-{i:06d}.pb") == digest(Path(p))
            for i, p in enumerate(cursors)
        ),
        "changed cursor",
    )
    require(
        not donor or digest(actual / "donor-000000.pb") == digest(Path(donor)), "donor"
    )
    events = ledger(actual)
    order = "".join(str(e["cursor"]) for e in events if e["event"] == "search")
    require(not policy.isdigit() or policy.startswith(order), "changed plan")
    total = spent + s["work"]
    require(total <= CAP and s["jobs"] <= 8, "overrun")
    return dict(
        group=basis["group"],
        case=basis["case"],
        policy=policy,
        order=order,
        spent=spent,
        total=total,
        **{
            f"job{n}": min(r["total"] for r in steps if r["jobs"] <= n)
            for n in (0, 2, 4, 6, 8)
        },
        **s,
    )


def run(study, cpus, check):
    root = study.parent / PRIOR / "rights"
    pre = study / "release/install"
    target = study / "tail/train"
    target.mkdir(exist_ok=True, parents=True)
    verify_pins(root / "primary/dispatch.json")
    starts = collection(root, "opening")
    paid = {
        (*owner(r), r["mode"][0]): r
        for r in read_rows(root / "choices.tsv")
        if r["mode"] in ("tbr", "label")
    }
    tasks = [
        (r, policy)
        for r in read_rows(root / "primary/schedule.tsv")
        if r["mode"] == "race"
        for policy in ("0100", "0111")
    ]
    seal(
        target / "dispatch.json",
        [
            Path(__file__).resolve(),
            root / "primary/schedule.tsv",
            root / "opening.tsv",
            root / "choices.tsv",
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )

    def buy(task, cpu):
        r, p = task
        g, c = owner(r)
        cur = [paid[g, c, k]["witness"] for k in r["cursor"]]
        stats = execute(
            pre,
            target / g / c / p,
            starts[g, c],
            r["snapshot"],
            cur,
            r["donor"],
            int(r["spent"]),
            p,
            cpu,
            check,
        )
        print(g, c, p, stats["price"], stats["jobs"], stats["total"], flush=True)
        return stats

    save(target / "runs.tsv", lanes(tasks, cpus, buy), check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cpus", default="15")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), list(map(int, args.cpus.split(","))), args.check)
