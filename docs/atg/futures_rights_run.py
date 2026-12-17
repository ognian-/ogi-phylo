"""Schedule the five controls before buying any fresh continuation."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from futures_rights import CAP, RESERVE, configuration, installed
from futures_rights_choices import tbr_cost
from stitches_rights import MINIMUM, collection, command, owner, purchase, save
from stitches_rights_run import package, select

POLICIES = {"tbr8": 4, "race": 4, "both": 4, "tbr10": 5, "tbr12": 6}


def proposal(mode, start, tbr, label, scan):
    dual = mode in ("race", "both")
    order = ""
    paths = []
    if mode == "race":
        order = "tl" if select(tbr, label) == "tbr" else "lt"
        paths = [{"t": tbr, "l": label}[k]["witness"] for k in order]
    spent = tbr_cost(start, tbr)
    if dual:
        spent += package(label)
    allowance = CAP - RESERVE - spent
    require(allowance >= MINIMUM, "insufficient reserve")
    restore = label if dual else tbr
    donor = scan["path"] if dual and int(scan["best"]) < int(scan["start"]) else ""
    return {
        "group": start["group"],
        "case": start["case"],
        "mode": mode,
        "rounds": POLICIES[mode],
        "cap": CAP,
        "reserve": RESERVE,
        "spent": spent,
        "remaining": allowance,
        "source": start["source"],
        "snapshot": restore["checkpoint"],
        "donor": donor,
        "cursor": order,
        "cursor0": paths[0] if paths else "",
        "cursor1": paths[1] if paths else "",
        "opening": int(start["price"]),
        "restore_price": int(restore["price"]),
        "current": int(tbr["price"]),
        "challenger": int(label["price"]) if dual else "",
    }


def argv(archive, destination, row):
    cursors = [row["cursor0"], row["cursor1"]] if row["cursor"] else []
    donors = [row["donor"]] if row["donor"] else []
    return command(
        installed(archive),
        destination,
        row["source"],
        row["snapshot"],
        int(row["rounds"]),
        int(row["remaining"]),
        donors,
        cursors,
    )


def schedule(archive, check):
    root = archive / "rights"
    pre = installed(archive)
    files = [
        root / p
        for p in ["opening.json", "tbr.json", "label.json", "label-dispatch.json"]
    ]
    for f in files:
        verify_pins(f)
    starts, tbr, label, scan = [
        collection(root, f) for f in ["opening", "tbr", "label", "scans"]
    ]
    jobs = [
        proposal(m, s, tbr[k], label[k], scan[k])
        for k, s in starts.items()
        for m in POLICIES
    ]
    require(len(jobs) == 400, "coverage")
    path = root / "schedule.tsv"
    save(path, jobs, check)
    seal(
        root / "dispatch.json",
        [
            *files,
            root / "plan.json",
            archive / "race/lock.json",
            Path(__file__).resolve(),
            path,
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    print("sealed", len(jobs), min(j["remaining"] for j in jobs), flush=True)


def update_order(row, events):
    cursor = row["cursor"]
    local = {"t": int(row["current"])}
    if cursor:
        local["l"] = int(row["challenger"])
    stamps = ""
    for s in events:
        if s["event"] != "search" or "cursor" not in s:
            continue
        i = len(stamps) if len(stamps) < 2 else int(local[cursor[1]] < local[cursor[0]])
        c = cursor[i]
        require(s["cursor"] == i and s["cursor_before"] == local[c], "cursor choice")
        local[c] = s["cursor_after"]
        stamps += c
    return stamps


def execute(archive, cpus, check):
    root = archive / "rights"
    pre = installed(archive)
    verify_pins(root / "dispatch.json")
    starts = collection(root, "opening")
    jobs = read_rows(root / "schedule.tsv")

    def submit(r, cpu):
        g, c = key = owner(r)
        m = r["mode"]
        target = root / "live" / g / c / m
        cmd = argv(archive, target, r)
        stats, steps = purchase(pre, target, cmd, cpu, check, starts[key])
        run = target / "run"
        if r["cursor"]:
            for i in [0, 1]:
                require(
                    digest(run / f"cursor-{i:06d}.pb") == digest(Path(r[f"cursor{i}"])),
                    "cursor bytes",
                )
        if r["donor"]:
            require(
                digest(run / "donor-000000.pb") == digest(Path(r["donor"])),
                "donor bytes",
            )
        require(steps[0]["total"] == int(r["restore_price"]), "restore")
        epochs = [v["total"] for v in steps]
        require(epochs == sorted(epochs, reverse=True), "price increase")
        at = {
            n: min(e["total"] for e in steps if e["jobs"] <= n) for n in range(0, 13, 2)
        }
        require(
            at[0] <= int(r["current"]) and at[12] == stats["price"], "admission price"
        )
        order = update_order(r, ledger(run))
        used = int(r["spent"]) + stats["work"]
        require(
            stats["work"] <= int(r["remaining"])
            and used + RESERVE <= CAP
            and stats["jobs"] <= 2 * int(r["rounds"]),
            "hard budget",
        )
        print(
            g, c, m, at[0], at[8], at[12], stats["jobs"], used, order or "-", flush=True
        )
        return {
            **r,
            "admission": at[0],
            **{f"job{n}": q for n, q in at.items() if n},
            "order": order,
            "total": used,
            **stats,
        }

    outcomes = root / "runs.tsv"
    save(outcomes, lanes(jobs, cpus, submit), check)
    seal(root / "ready.json", [root / "dispatch.json", outcomes], check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("phase", choices=["schedule", "execute"])
    args = cli.parse_args()
    if args.phase == "schedule":
        schedule(args.archive.resolve(), args.check)
    else:
        execute(
            args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check
        )
