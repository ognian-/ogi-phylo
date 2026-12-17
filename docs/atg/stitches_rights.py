"""Fresh natural openings and common hard-budget purchase routine."""

from pathlib import Path
from unittest.mock import patch

import repairs_rights as old
from alternatives_rights import read_rows
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, read, require, table
from repairs_rights import observations

SEED = 7719462
PRIOR = "atg-repairs.F9LZ0XcE"
CAP = 256_000_000
BOOT = 96_000_000
ADMISSION = 64_000_000
MINIMUM = 16_000_000
SCAN = 32_000_000
SHORT = "128000/1000000,256000/1000000"
FINAL = "3000000/1000000," + SHORT


def configuration():
    cli = old.configuration()
    cli.set_defaults(cpus="14,15")
    return cli


def installed(archive):
    return archive.parent / PRIOR / "release/install"


def owner(r):
    return r["group"], r["case"]


def collection(root, file):
    return {owner(r): r for r in read_rows(root / (file + ".tsv"))}


def fee(ns):
    # 12.5 M work units per second of measured CPU.
    return (int(ns) + 79) // 80


def budget(used, maximum=CAP):
    require(0 <= used <= CAP, "overspent prefix")
    limit = min(maximum, CAP - used)
    return limit if limit >= MINIMUM else 0


def command(
    pre, folder, source, start, rounds, limit, donors=(), cursors=(), integrated=False
):
    require(MINIMUM <= limit <= CAP, "reserve")
    cmd = old.argv(pre, folder, source, start, rounds)
    cmd = cmd[: cmd.index("--proof-work")]
    cmd.extend(["--online-work", limit, "--online-release"])
    for paths, flag in [(donors, "--donor"), (cursors, "--cursor")]:
        for path in paths:
            cmd.extend([flag, path])
    if cursors:
        cmd.extend(["--cursor-policy", "race"])
    if rounds:
        cmd.extend(
            ["--final-proofs", FINAL, "--paths-after", 0, "--path-work", 5_000_000]
        )
    elif start is None:
        cmd.extend(["--final-proofs", SHORT])
    else:
        cmd.extend(
            [
                "--proof-work",
                1,
                "--proof-total-work",
                1,
                "--verify-work",
                1,
                "--verify-total-work",
                1,
            ]
        )
    if integrated:
        cmd.extend(
            ["--construct", "tbr", "--tbr-positions", 32, "--construct-work", SCAN]
        )
    return cmd


def purchase(pre, folder, cmd, cpu, check, basis=None):
    if "--construct" in cmd:
        from preserve_rights_open import invoke

        stats, steps = invoke(pre, folder, cmd, basis, cpu, check)
        path = folder / "run" / steps[-1]["snapshot"]
        stats = {
            **stats,
            "checkpoint": str(path),
            "pin": digest(path / "COMMIT.txt"),
            "price": steps[-1]["total"],
            "reference": basis["reference"],
            "alignment": basis["alignment"],
        }
    else:
        stats, steps = old.paid(pre, folder, cmd, cpu, check, basis)
    log = ledger(folder / "run")
    header = read(folder / "run/RESULT.json")
    limit = cmd[cmd.index("--online-work") + 1]
    constructor = [e for e in log if e["event"] == "construct"]
    scans = sum(e["work"] for e in constructor)
    require(
        header["online_work"] == limit
        and stats["work"] + scans == header["online_used"] <= limit,
        "online meter",
    )
    stats["work"] = header["online_used"]
    proof = header["fresh_proof_work"]
    other = stats["work"] - stats["verify"] - stats["producer"] - scans - proof
    require(other >= 0 and len(constructor) <= 1, "negative meter")
    checkpoint = Path(stats["checkpoint"])
    require(
        observations(checkpoint / "witness.pb")
        == observations(Path(cmd[cmd.index("--source") + 1])),
        "basis",
    )
    return {
        **stats,
        "limit": limit,
        "jobs": steps[-1]["jobs"],
        "proof_work": proof,
        "other": other,
        "construction": scans,
        "constructor": constructor[0]["status"] if constructor else "",
        "stop": header["stop"],
    }, steps


def save(path, rows, check):
    table(path, rows, check=check or path.exists())


def run(archive, cpus, check):
    root = archive / "rights"
    pre = installed(archive)
    prior = archive.parent / PRIOR / "rights/founders.tsv"
    peer = archive / "panel/fresh/actions/held/founders.json"
    fingerprints = read(peer)
    occupied = (
        set(fingerprints["fresh"].values())
        | {v for items in fingerprints["previous"].values() for v in items.values()}
        | {r["key"] for r in read_rows(prior)}
    )
    rows = []
    timing = []
    with patch.object(old, "SEED", SEED):
        for i in range(64):
            case = f"test-{i:03d}"
            entries, cpu = old.prepare(root, case, check)
            rows.extend(entries)
            timing.append({"case": case, "cpu_ns": cpu})
    keys = {r["key"] for r in rows}
    require(len(keys) == 80 and keys.isdisjoint(occupied), "founder overlap")
    fees = root / "generation.tsv"
    if not check and not fees.exists():
        save(fees, timing, False)
    cpu = {r["case"]: fee(r["cpu_ns"]) for r in read_rows(fees)}
    for r in rows:
        r["generator"] = cpu[r["case"]]
        pilot = (
            root / "argument-pilot/open" / r["group"] / r["case"] / "run/RESULT.json"
        )
        r["pilot"] = read(pilot)["online_used"] if pilot.exists() else 0
    founders = root / "founders.tsv"
    save(founders, rows, check)
    pins = [
        Path(__file__).resolve(),
        Path(old.__file__).resolve(),
        root / "plan.json",
        peer,
        prior,
        fees,
        founders,
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
        *(Path(r[k]) for r in rows for k in ("source", "partner")),
    ]
    seal(root / "start.json", pins, check)
    print("disjoint", len(keys), len(occupied), flush=True)

    def pay(r, cpu):
        folder = root / "open" / r["group"] / r["case"]
        cmd = command(
            pre,
            folder,
            r["source"],
            None,
            0,
            budget(r["generator"] + r["pilot"], BOOT),
            [r["partner"]],
        )
        data, steps = purchase(pre, folder, cmd, cpu, check)
        require(
            len(steps) == 2 and steps[1]["accepted"] and not steps[1]["jobs"], "opening"
        )
        print(*owner(r), data["price"], data["work"], flush=True)
        return {**r, **data}

    out = root / "opening.tsv"
    save(out, lanes(rows, cpus, pay), check)
    seal(root / "opening.json", [root / "start.json", out], check)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), list(map(int, args.cpus.split(","))), args.check)
