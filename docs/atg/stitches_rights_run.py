"""Price every optional opening before dispatch, spend only the remaining units."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, require
from stitches_rights import (
    CAP,
    MINIMUM,
    collection,
    command,
    configuration,
    installed,
    owner,
    purchase,
    save,
)
from stitches_rights_choices import opening

MAIN = ("ordinary", "tbr", "label", "race", "both", "serial", "pick")
NATIVE = ("native", "native_serial")


def package(p):
    return int(p["work"]) + int(p["charge"])


def select(tbr, label):
    return "tbr" if int(tbr["price"]) <= int(label["price"]) else "label"


def proposal(mode, start, label, tbr, scan, serial, cap):
    chosen = select(tbr, label)
    cursor = ""
    donor = ""
    label_paid = mode in ("label", "pick", "both", "race", "serial", "native_serial")
    tbr_paid = mode in ("tbr", "pick", "both", "race")
    if mode in ("ordinary", "native"):
        restore = start
    elif mode == "tbr" or (mode == "pick" and chosen == "tbr"):
        restore = tbr
    else:
        restore = label
    if mode in ("both", "race", "serial"):
        offered = serial if mode == "serial" else scan
        if int(offered["best"]) < int(offered["start"]):
            donor = offered["path"]
    if mode == "race":
        cursor = "tl" if chosen == "tbr" else "lt"
    extra = package(label) * label_paid + package(tbr) * tbr_paid
    if mode == "serial":
        extra += int(serial["work"])
    spent = opening(start) + extra
    require(cap >= spent, "overcommitted opening")
    return {
        "group": start["group"],
        "case": start["case"],
        "mode": mode,
        "chosen": chosen,
        "forecast": min(int(tbr["price"]), int(label["price"])),
        "cursor": cursor,
        "donor": donor,
        "label": int(label_paid),
        "tbr": int(tbr_paid),
        "cap": cap,
        "spent": spent,
        "remaining": cap - spent,
        "snapshot": restore["checkpoint"],
        "restore_price": restore["price"],
    }


def dispatch(archive, pre, name, modes, cap, cpus, check, first=0):
    root = archive / "rights"
    verify_pins(root / "choices.json")
    starts = collection(root, "opening")
    paid = {(*owner(r), r["mode"]): r for r in read_rows(root / "choices.tsv")}
    scans = {(*owner(r), r["mode"]): r for r in read_rows(root / "scans.tsv")}
    folder = root / name
    folder.mkdir(exist_ok=True)
    tasks = [
        proposal(
            m,
            s,
            paid[*key, "label"],
            paid[*key, "tbr"],
            scans[*key, "original"],
            scans[*key, "serial"],
            cap,
        )
        for key, s in starts.items()
        if not first or (key[0] == "base" and int(key[1][-3:]) < first)
        for m in modes
    ]
    schedule = folder / "schedule.tsv"
    save(schedule, tasks, check)
    pins = [
        root / "choices.json",
        schedule,
        Path(__file__).resolve(),
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    seal(folder / "dispatch.json", pins, check)

    def pay(r, cpu):
        g, c = key = owner(r)
        m = r["mode"]
        start = starts[key]
        target = folder / g / c / m
        limit = r["remaining"]
        if limit < MINIMUM:
            return {
                **r,
                "price": r["restore_price"],
                "admission": r["restore_price"],
                "jobs": 0,
                "total": r["spent"],
                "stop": "guard",
                "work": 0,
            }
        lookup = {"t": paid[g, c, "tbr"], "l": paid[g, c, "label"]}
        cursors = [lookup[a]["witness"] for a in r["cursor"]]
        donors = [r["donor"]] if r["donor"] else []
        cmd = command(
            pre,
            target,
            start["source"],
            r["snapshot"],
            4,
            limit,
            donors,
            cursors,
            m in NATIVE,
        )
        stats, steps = purchase(pre, target, cmd, cpu, check, start)
        log = ledger(target / "run")
        require(
            steps[0]["total"] == int(r["restore_price"])
            and int(stats["work"]) + r["spent"] <= cap,
            "opening or budget",
        )
        for i, k in enumerate(cursors):
            require(
                digest(target / f"run/cursor-{i:06d}.pb") == digest(Path(k)), "cursor"
            )
        for i, k in enumerate(donors):
            require(
                digest(target / f"run/donor-{i:06d}.pb") == digest(Path(k)), "donor"
            )
        price = max_price = int(start["price"])
        for e in steps:
            require(e["total"] <= price, "price regression")
            price = e["total"]
        if m in ("both", "race"):
            require(
                min(e["total"] for e in steps if not e["jobs"]) <= r["forecast"],
                "joint admission",
            )
        stamps = {
            n: min(e["total"] for e in steps if e["jobs"] <= n) for n in (0, 2, 4, 6, 8)
        }
        require(
            stamps[8] == stats["price"] and 0 <= stats["jobs"] <= 8, "incomplete meter"
        )
        choices = [v for v in log if v["event"] == "search" and "cursor" in v]
        local = [int(lookup[k]["price"]) for k in r["cursor"]]
        for j, s in enumerate(choices):
            i = j if j < 2 else int(local[1] < local[0])
            require(i == s["cursor"] and local[i] == s["cursor_before"], "race choice")
            local[i] = s["cursor_after"]
        order = "".join(r["cursor"][s["cursor"]] for s in choices)
        total = r["spent"] + stats["work"]
        print(g, c, m, max_price, stamps[0], stamps[8], total, flush=True)
        return {
            **r,
            "opening": max_price,
            "admission": stamps[0],
            "job2": stamps[2],
            "job4": stamps[4],
            "job6": stamps[6],
            "job8": stamps[8],
            "total": total,
            "order": order,
            **stats,
        }

    outcomes = folder / "runs.tsv"
    save(outcomes, lanes(tasks, cpus, pay), check)
    seal(folder / "ready.json", [folder / "dispatch.json", outcomes], check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("--native", type=Path)
    args = cli.parse_args()
    base = args.archive.resolve()
    dispatch(
        base,
        args.native.resolve() if args.native else installed(base),
        "integrated" if args.native else "primary",
        NATIVE if args.native else MAIN,
        CAP,
        list(map(int, args.cpus.split(","))),
        args.check,
    )
