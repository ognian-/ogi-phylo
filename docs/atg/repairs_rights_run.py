"""Pay the common AB probe, publication control, fixed and adaptive schedules."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from frontier_actions import ledger
from repairs_rights import (
    argv,
    configuration,
    digest,
    install,
    lanes,
    paid,
    require,
    seal,
    table,
)
from repairs_rights_predict import SEQUENCES

MODES = {
    "probe": ("probe",),
    "ordinary": ("ordinary",),
    "remaining": ("follow", "keep", "pin_new", "race", *SEQUENCES),
}


def route(mode, stored, entry):
    if mode == "ordinary":
        return stored, 4, (), ""
    new = Path(entry["checkpoint"]) / "witness.pb"
    old = Path(entry["old"])
    if mode == "follow":
        return entry, 4, (), ""
    if mode in ("keep", "pin_new"):
        return entry, 4, (old if mode == "keep" else new,), ""
    if mode == "probe":
        return entry, 2, (new, old), "01"
    require(mode in SEQUENCES or mode == "race", "schedule")
    return entry, 4, (new, old), mode


def run(archive, suite, cpus, check):
    root = archive / "rights"
    pre = install(archive)
    seals = [root / "model.json", root / "entry/paid.json"]
    if suite != "probe":
        seals.append(root / "forecast.json")
    for f in seals:
        verify_pins(f)
    file = root / (suite + "-dispatch.json")
    seal(
        file,
        [
            *seals,
            Path(__file__).resolve(),
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    owners = {(r["group"], r["case"]): r for r in read_rows(root / "opening.tsv")}
    entries = {(r["group"], r["case"]): r for r in read_rows(root / "entry/paid.tsv")}
    if suite != "probe":
        decisions = {
            (r["group"], r["case"]): r for r in read_rows(root / "decisions.tsv")
        }
        require(decisions.keys() == entries.keys(), "predictions incomplete")
    tasks = [
        (group, case, m)
        for group, case in sorted(owners if suite == "ordinary" else entries)
        for m in MODES[suite]
    ]

    def purchase(task, cpu):
        g, c, m = task
        owner = owners[g, c]
        folder = root / "continuation" / g / c / m
        start, rounds, cursors, policy = route(m, owner, entries.get((g, c)))
        cmd = argv(
            pre,
            folder,
            owner["source"],
            start["checkpoint"],
            rounds,
            cursors=cursors,
            policy=policy,
        )
        stats, steps = paid(pre, folder, cmd, cpu, check, owner)
        require(
            len(steps) == rounds + 1
            and steps[0]["total"] == int(start["price"])
            and steps[-1]["jobs"] == 2 * rounds,
            "truncated or changed prefix",
        )
        for i, k in enumerate(cursors):
            require(
                digest(folder / f"run/cursor-{i:06d}.pb") == digest(k), "cursor input"
            )
        searches = [r for r in ledger(folder / "run") if r["event"] == "search"]
        order = "".join(str(r["cursor"]) for r in searches if "cursor" in r)
        require(
            len(searches) == rounds and (not policy.isdigit() or order == policy),
            "order",
        )
        print(g, c, m, order, stats["price"], flush=True)
        return {
            "group": g,
            "case": c,
            "mode": m,
            "order": order,
            "start": steps[0]["total"],
            **{f"job{2 * i}": r["total"] for i, r in enumerate(steps) if i},
            **stats,
        }

    path = root / (suite + ".tsv")
    table(path, lanes(tasks, cpus, purchase), check=check or path.exists())
    seal(root / (suite + ".json"), [file, path], check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("suite", choices=MODES)
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        args.suite,
        list(map(int, args.cpus.split(","))),
        args.check,
    )
