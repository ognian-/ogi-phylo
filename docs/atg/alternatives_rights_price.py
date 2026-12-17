"""Price every frozen alternative-NNI control before opening a search trajectory."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path
from queue import Empty, Queue

from alternatives_rights import (
    SEED,
    SEED_JOBS,
    digest,
    ft,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)
from bundles_paired import assign, snapshot
from construct_panel_donors import call

MODES = {
    "incumbent": ("incumbent", 0, 4),
    "ranked2": ("ranked", 2, 4),
    "random2": ("random", 2, 4),
    "ranked4": ("ranked", 4, 4),
    "all4": ("all", 4, 52),
    "oracle": ("all", 999, 52),
}
LIMITS = (4096, SEED_JOBS, 500000000, 536870912, 30000)


def workers(tasks, cpus, pay):
    """Keep CPU affinity without assigning all large cases to one worker."""
    queue = Queue()
    for i, job in enumerate(tasks):
        queue.put((i, job))
    results = [None] * len(tasks)

    def loop(cpu):
        while True:
            try:
                i, job = queue.get_nowait()
            except Empty:
                return
            results[i] = pay(job, cpu)

    require(cpus and len(set(cpus)) == len(cpus), "invalid worker set")
    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(loop, cpus))
    return results


def validate_owner(row):
    snapshot_path = Path(row["snapshot"])
    require(
        digest(snapshot_path / "source.pb") == row["pin"]
        and digest(snapshot_path / "witness.pb") == row["sha256"]
        and digest(snapshot_path / "COMMIT.txt") == row["commit"],
        "stale source",
    )


def format_command(row, exe, path, method):
    return [
        exe,
        "joint",
        "--alternative-nni",
        Path(row["snapshot"]) / "source.pb",
        row["witness"],
        path,
        *MODES[method],
        *LIMITS,
    ]


def read_quote(path):
    tag, *values = path.read_text().split()
    require(tag == "alternative_nni", "unexpected producer receipt")
    record = dict(v.split("=", 1) for v in values)
    require(
        len(record) == len(values) and record.get("status") == "complete",
        "incomplete producer",
    )
    return record


def produce(archive, cpus, check, pilot=False):
    base = archive / "rights"
    verify_pins(base / "ready.json")
    verify_pins(base / "opening.json")
    root = base / ("pilot" if pilot else "quotes")
    root.mkdir(exist_ok=True)
    exe = archive / "release/install/bin/larch3"
    rows = read_rows(base / "roster.tsv")
    if pilot:
        rows = rows[:1]
    seal(
        root / "dispatch.json",
        [exe, Path(__file__).resolve(), base / "ready.json", base / "plan.json"],
        check,
    )

    def pay(job, cpu):
        row, method = job
        case = row["case"]
        validate_owner(row)
        folder = root / case / method
        path = folder / "winner.pb"
        cmd = format_command(row, exe, path, method)
        record = call(folder, cmd, cpu, "price", (0,), check)
        data = read_quote(folder / "price.stdout")
        shape, obs, price = snapshot(path)
        _, basis, start = snapshot(Path(row["witness"]))
        require(
            start == int(data["start"]) == int(row["admission"]) and obs == basis,
            "different owner",
        )
        require(
            price == int(data["best"]) <= start
            and assign(ft.data(f"literal-{SEED}/{case}"), shape)[1] == price,
            "literal",
        )
        require(
            0 < int(data["work"]) <= LIMITS[2]
            and 0 < int(data["peak_bytes"]) <= LIMITS[3]
            and int(data["truncated"]) == 0,
            "producer limit",
        )
        require(int(data["source"]) <= start + MODES[method][1], "ineligible")
        require(
            int(data["scanned"])
            == (0 if method == "incumbent" else int(row["paths"]) - 1),
            "missing binary source",
        )
        return {
            "case": case,
            "method": method,
            "mode": MODES[method][0],
            "slack": MODES[method][1],
            "k": MODES[method][2],
            "snapshot": row["snapshot"],
            "witness": row["witness"],
            "donor": str(path),
            "sha256": digest(path),
            "topology": sha256(repr(shape).encode()).hexdigest(),
            "cpu_s": record["cpu_s"],
            "wall_ns": record["wall_ns"],
            "rss_kib": record["rss_kib"],
            **data,
        }

    output = workers([(row, method) for row in rows for method in MODES], cpus, pay)
    path = root / "price.tsv" if pilot else base / "price.tsv"
    table(path, output, check=check or path.exists())
    print("priced", len(output), digest(path), flush=True)


def allocate(row, native, spectral):
    case = row["case"]
    start = int(row["admission"])
    memo = {}
    out = []
    for method in ("none", *MODES, "spectral"):
        if method == "none":
            price, donor, sha, work, cpu, proxy = start, "", "", 0, 0.0, 0
        elif method == "spectral":
            p = spectral[case]
            require(
                p["method"] == "spectral" and int(p["input"]) == start,
                "wrong model owner",
            )
            price, donor, sha = int(p["price"]), p["donor"], p["sha256"]
            work, cpu, proxy = 0, int(p["cpu_ns"]) / 1e9, int(p["work"])
        else:
            p = native[case, method]
            price, donor, sha = int(p["best"]), p["donor"], p["sha256"]
            work, cpu, proxy = int(p["work"]), float(p["cpu_s"]), 0
        require(price <= start, "nonmonotone")
        if price == start:
            donor = sha = ""
        if donor:
            require(
                digest(Path(donor)) == sha and snapshot(Path(donor))[2] == price,
                "different donor",
            )
        else:
            require(price == start, "missing winner")
        actual = memo.setdefault(sha, method)
        out.append(
            {
                "case": case,
                "method": method,
                "branch": actual,
                "admission": start,
                "price": price,
                "donor": donor,
                "sha256": sha,
                "producer_work": work,
                "producer_cpu": cpu,
                "proxy": proxy,
            }
        )
    return out


def assign_branches(archive, check):
    root = archive / "rights"
    verify_pins(root / "quotes/dispatch.json")
    model = archive / "signal"
    verify_pins(model / "lock.json")
    spectral = {
        r["case"]: r for r in read_rows(model / "menu.tsv") if r["method"] == "spectral"
    }
    native = {(r["case"], r["method"]): r for r in read_rows(root / "price.tsv")}
    roster = read_rows(root / "roster.tsv")
    records = [entry for row in roster for entry in allocate(row, native, spectral)]
    path = root / "mapping.tsv"
    table(path, records, check=check or path.exists())
    pins = [
        Path(__file__).resolve(),
        root / "quotes/dispatch.json",
        root / "price.tsv",
        root / "ready.json",
        model / "lock.json",
        model / "menu.tsv",
        path,
    ]
    seal(
        root / "purchases.json",
        [*pins, *sorted({Path(r["donor"]) for r in records if r["donor"]})],
        check,
    )
    print(
        "assignments",
        len(records),
        "distinct",
        sum(r["method"] == r["branch"] for r in records),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="13,14")
    cli.add_argument("--pilot", action="store_true")
    cli.add_argument("--map", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    if args.map:
        assign_branches(args.archive.resolve(), args.check)
    else:
        produce(
            args.archive.resolve(),
            [int(x) for x in args.cpus.split(",")],
            args.check,
            args.pilot,
        )
