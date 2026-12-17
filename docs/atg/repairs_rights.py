"""Fresh natural complementary scaffolds and common native session controls."""

import argparse
from pathlib import Path
from time import process_time_ns

from alternatives_rights import (
    command,
    digest,
    invoke,
    lanes,
    read,
    require,
    seal,
    table,
)
from alternatives_rights_grade import publications
from construct_panel_donors import call
from foundry_policy import assign, encode_source, ft, menu, rooted, snapshot
from foundry_policy_common import layout
from foundry_policy_transfer import identify
from geo_actions import observations

SEED = 7719460
PRIOR = "atg-turns.jvVVmx1v"
CPU = "5,14"


def configuration():
    p = argparse.ArgumentParser()
    p.add_argument("archive", type=Path)
    p.add_argument("--cpus", default=CPU)
    p.add_argument("--check", action="store_true")
    return p


def prior(archive):
    return archive.parent / PRIOR


def install(archive):
    return prior(archive) / "release/install"


def argv(pre, folder, source, start, rounds, donors=(), cursors=(), policy=""):
    cmd = command(pre / "bin/larch3", {"source": source}, start, folder, rounds)
    if start is None:
        i = cmd.index("--grammar-snapshot")
        del cmd[i : i + 2]
    cmd[cmd.index("--verify-work") + 1] = 59_000_000
    cmd.extend(["--verify-total-work", 60_000_000])
    for name, paths in [("--donor", donors), ("--cursor", cursors)]:
        for path in paths:
            cmd.extend([name, path])
    if policy:
        cmd.extend(["--cursor-plan" if policy.isdigit() else "--cursor-policy", policy])
    return cmd


def paid(pre, folder, cmd, cpu, check, owner=None):
    if owner is None:
        call(folder, cmd, cpu, "solve", (0, 3), check)
        header = read(folder / "run/RESULT.json")
        owner = {
            "alignment": header["observations_sha256"],
            "reference": header["reference_sha256"],
        }
    stats, steps = invoke(pre, folder, cmd, owner, cpu, check)
    publications(folder, stats["receipt"], stats["work"])
    checkpoint = folder / "run" / steps[-1]["snapshot"]
    require(
        observations(checkpoint / "witness.pb")
        == observations(Path(cmd[cmd.index("--source") + 1])),
        "wrong tree owner",
    )
    return {
        "alignment": owner["alignment"],
        "reference": owner["reference"],
        "checkpoint": str(checkpoint),
        "price": steps[-1]["total"],
        "pin": digest(checkpoint / "COMMIT.txt"),
        **stats,
    }, steps


def inputs(case, multi=False):
    x = ft.data(f"literal-{SEED}/{case}")
    if multi:
        x["reference"] += "ACGT"
        for i, k in enumerate(sorted(x["leaves"])):
            x["leaves"][k] += "".join("ACGT"[(i + n) % 4] for n in range(4))
    return x


def prepare(root, case, check):
    tic = process_time_ns()
    x = inputs(case)
    init = assign(x, ft.tree(x, 0, 0))[1]
    shapes = menu(x, init, case)
    _, index = min((assign(x, t)[1], i) for i, t in enumerate(shapes) if len(t) == 2)
    s, a, k = identify(x, shapes[index])
    result = []
    for group in ["base", "multi"] if int(case[-3:]) < 16 else ["base"]:
        z = inputs(case, group == "multi")
        folder = root / "starts" / group / case
        files = []
        if not check:
            folder.mkdir(parents=True, exist_ok=True)
        for mask in [85, 170]:
            path = folder / f"{mask}.pb"
            tree = layout(s, ft.tree(z, a, k ^ mask))
            states, total = assign(z, tree)
            if not check and not path.exists():
                encode_source(path, z["reference"].encode(), [(tree, states)])
            shape, _, value = snapshot(path)
            require(shape == rooted(tree) and value == total, "assignment")
            files.append(path)
        key = observations(files[0])
        require(key == observations(files[1]), "donor observations")
        result.append(
            {
                "group": group,
                "case": case,
                "key": key,
                "source": str(files[0]),
                "partner": str(files[1]),
                "template": index,
                "anchor": a,
                "orientation": k,
            }
        )
    return result, process_time_ns() - tic


def run(archive, cpus, check):
    base = archive / "rights"
    pre = install(archive)
    peer = archive / "panel/fresh/actions/held/founders.json"
    previous = read(peer)
    occupied = set(previous["fresh"].values())
    for batch in previous["previous"].values():
        occupied.update(batch.values())
    rows = []
    times = []
    for i in range(64):
        case = f"test-{i:03d}"
        cases, elapsed = prepare(base, case, check)
        rows.extend(cases)
        times.append({"case": case, "cpu_ns": elapsed})
    keys = {r["key"] for r in rows}
    require(len(keys) == 80 and keys.isdisjoint(occupied), "founder overlap")
    roster = base / "founders.tsv"
    table(roster, rows, check=check or roster.exists())
    timings = base / "construction.tsv"
    if not timings.exists() and not check:
        table(timings, times)
    pins = [
        Path(__file__).resolve(),
        base / "plan.json",
        roster,
        timings,
        peer,
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
        *(Path(r[k]) for r in rows for k in ("source", "partner")),
    ]
    seal(base / "start.json", pins, check)
    print("disjoint", len(keys), len(occupied), flush=True)

    def pay(r, cpu):
        folder = base / "open" / r["group"] / r["case"]
        cmd = argv(pre, folder, r["source"], None, 0, [r["partner"]])
        data, steps = paid(pre, folder, cmd, cpu, check)
        require(
            len(steps) == 2 and steps[1]["accepted"] and not steps[1]["jobs"],
            "failed opening",
        )
        print(r["group"], r["case"], data["price"], flush=True)
        return {**r, **data}

    out = base / "opening.tsv"
    table(out, lanes(rows, cpus, pay), check=check or out.exists())
    seal(base / "opening.json", [base / "start.json", out], check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
