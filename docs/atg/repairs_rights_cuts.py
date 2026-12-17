"""Exploratory earlier publication cuts using only already paid ordinary prefixes."""

from pathlib import Path
from time import process_time_ns

from alternatives_rights import native, verify_pins
from cursors_rights_bridge import target_edges
from cursors_rights_grade import History
from memory_temporal_physical import rights
from repairs_rights import (
    argv,
    configuration,
    digest,
    inputs,
    install,
    lanes,
    paid,
    require,
    seal,
    table,
)
from repairs_rights_chart import DNA, Envelope
from repairs_rights_grade import index
from repairs_rights_menu import emit
from turns_rights_screen import jobs


def candidate(base, owner, ordinary, through, check):
    tic = process_time_ns()
    run = Path(ordinary["folder"]) / "run"
    snap = run / f"search-{through // 2 - 1:06d}"
    g, c = owner["group"], owner["case"]
    x = inputs(c, g == "multi")
    dna = DNA(x)
    edges = rights(native(snap / "source.pb"), dna.tips)
    before = int(ordinary[f"job{through}"])
    env = Envelope(dna, edges)
    shape, best, _ = env.scan(2, True)
    _, direct, _ = env.scan(2, False)
    _, wider, _ = env.scan(8, True)
    records = []
    contacts = 0
    if best["price"] < before:
        missing = sorted(target_edges(edges, shape) - edges, key=repr)
        contacts = len(missing)
        if contacts <= 12:
            pool = [Path(owner[k]) for k in ("source", "partner")] + list(
                jobs(run, through // 2)
            )
            records = emit(
                x,
                dna,
                edges,
                missing,
                pool,
                base / "files" / g / c / str(through),
                check,
            )
    row = {
        "group": g,
        "case": c,
        "through": through,
        "before": before,
        "price": min(best["price"], before),
        "direct": min(direct["price"], before),
        "wide": min(wider["price"], before),
        "contacts": contacts,
        "count": len(records),
        "snapshot": str(snap),
        "pin": digest(snap / "COMMIT.txt"),
    }
    elapsed = process_time_ns() - tic
    exact = dna.verify(edges, before)
    return {**row, **exact}, records, elapsed


def run(archive, cpus, check, plan_only):
    root = archive / "rights"
    base = root / "cuts"
    pre = install(archive)
    base.mkdir(exist_ok=True)
    records = []
    times = []
    donors = []
    arms = {}
    owners = index(root, "opening")
    ordinary = index(root, "ordinary")
    files = [root / "ordinary.json", root / "terminal/audit.json"]
    for p in files:
        verify_pins(p)
    files.extend([Path(__file__).resolve(), pre / "bin/larch3"])
    for key, r in ordinary.items():
        for through in [2, 4, 6]:
            row, extra, cpu = candidate(base, owners[key], r, through, check)
            records.append(row)
            times.append(
                {"group": key[0], "case": key[1], "through": through, "ns": cpu}
            )
            donors.extend(
                {"group": key[0], "case": key[1], "through": through, **item}
                for item in extra
            )
            arms[(*key, through)] = extra
            files.extend(Path(e["donor"]) for e in extra)
        if len(records) % 60 == 0:
            print("priced", len(records), len(donors), flush=True)
    for name, rows in [("roster", records), ("donors", donors), ("timing", times)]:
        path = base / (name + ".tsv")
        if name != "timing" or not path.exists():
            table(path, rows, check=check or path.exists())
        files.append(path)
    seal(base / "menu.json", files, check)
    if plan_only:
        return

    def execute(r, cpu):
        key = r["group"], r["case"]
        n = r["through"]
        entries = arms[(*key, n)]
        owner = owners[key]
        h = History()
        h.add(owner, 0, 0)
        h.add(ordinary[key], n, 0)
        before = {"prefix": h.paid, "initial_lower": h.floor, "initial_proof": h.proof}
        data = {}
        if entries:
            folder = base / "runs" / key[0] / key[1] / str(n)
            cmd = argv(
                pre,
                folder,
                owner["source"],
                r["snapshot"],
                0,
                [e["donor"] for e in entries],
            )
            data, steps = paid(pre, folder, cmd, cpu, check, owner)
            require(
                steps[0]["total"] == r["before"]
                and steps[-1]["total"] <= r["price"]
                and len(steps) == 1 + len(entries),
                "admission",
            )
            for i, k in enumerate(entries):
                require(
                    digest(folder / f"run/donor-{i:06d}.pb") == k["sha"]
                    and steps[i + 1]["offered_total"] == k["literal"],
                    "donor",
                )
            h.add(data, 0, n)
            print(*key, n, r["before"], h.score, flush=True)
        return {
            **r,
            **before,
            **{"suffix_" + k: v for k, v in data.items()},
            **h.events[-1],
        }

    receipts = base / "paid.tsv"
    table(receipts, lanes(records, cpus, execute), check=check or receipts.exists())
    seal(base / "audit.json", [base / "menu.json", receipts], check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("--plan-only", action="store_true")
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        list(map(int, args.cpus.split(","))),
        args.check,
        args.plan_only,
    )
