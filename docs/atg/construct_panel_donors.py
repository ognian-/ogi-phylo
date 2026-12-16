"""Generate constructive proposals on each representative, before chart or proof acquisition."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from construct_panel_snapshots import representatives, tree
from frontier_actions import digest, invoke, read, require, table
from geo_actions import affinity
from response_schedule import save
from survive_predict import read_rows

WORK = 500_000_000
BYTES = 536_870_912
MILLIS = 60_000
MODES = {
    "binary": ("ordered", "lookahead", "wide"),
    "ternary": ("ordinary", "resolve", "direct"),
    "unsupported": (),
}


def call(base, cmd, cpu, name, accepted, check):
    path = base / (name + ".json")
    if not check and not path.exists():
        base.mkdir(parents=True, exist_ok=True)
        invoke(base, cmd, cpu, name, accepted)
    result = read(path)
    want = list(map(str, cmd[1:] if name == "check" else cmd))
    require(
        result["returncode"] in accepted and result["argv"][-len(want) :] == want,
        ("call", path),
    )
    return result


def lanes(jobs, cpus, action):
    def lane(i):
        result = []
        for j in range(i, len(jobs), len(cpus)):
            result.append((j, action(jobs[j], cpus[i])))
            if len(result) % 50 == 0:
                print(i, len(result), flush=True)
        return result

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        return [
            r
            for _, r in sorted(
                pair for rows in pool.map(lane, range(len(cpus))) for pair in rows
            )
        ]


def propose(job, base, exe, cpu, check):
    row, mode = job
    witness = Path(row["snapshot"]) / "witness.pb"
    require(digest(witness) == row["sha256"], "changed snapshot")
    folder = base / row["case"] / row["candidate_id"] / mode
    output = folder / "donor.pb"
    cmd = [
        exe,
        "joint",
        "--construct-donor",
        witness,
        mode,
        output,
        WORK,
        BYTES,
        MILLIS,
    ]
    result = call(folder, cmd, cpu, "construct", (0, 2), check)
    tag, *values = (folder / "construct.stdout").read_text().split()
    data = dict(v.split("=", 1) for v in values)
    require(tag == "construct" and len(data) == len(values), "malformed quote")
    status = data["status"]
    require(
        status in ("offered", "skip", "limit")
        and (status == "limit") == bool(result["returncode"])
        and output.exists() == (status == "offered"),
        ("proposal", folder),
    )
    if status != "limit":
        require(
            data["literal"] == data["start"] == row["job4"]
            and (int(data["start"]) > int(data["terminal"])) == (status == "offered"),
            ("literal price", folder),
        )
    if output.exists():
        _, basis, total, _, kind = tree(output)
        require(
            basis == tree(witness)[1]
            and total == int(data["terminal"])
            and kind == "binary",
            ("literal replay", folder),
        )
    return {
        "case": row["case"],
        "candidate_id": row["candidate_id"],
        "mode": mode,
        **{k: data[k] for k in ("start", "sixth", "terminal")},
        "donor": str(output) if output.exists() else "",
        **{k: data[k] for k in ("status", "ties", "offers")},
        "source": row["source"],
        "snapshot": row["snapshot"],
        **data,
        "kind": row["kind"],
        "shape": row["shape"],
        "sha256": row["sha256"],
        "donor_sha256": digest(output) if output.exists() else "",
        "proposal_cpu": result["cpu_s"],
        "proposal_rss_kib": result["rss_kib"],
    }


def panels(panel):
    fresh = panel / "snapshots.tsv"
    if not any(r["kind"] == "ternary" for r in read_rows(fresh)):
        yield "historical-", panel / "historical.tsv"
    yield "", fresh


def seal(path, files, check):
    save(path, {str(f): digest(f) for f in files}, check)


def run(q, install, cpus, check):
    exe = install / "bin/larch3"
    base = q / "panel"
    files = [
        Path(__file__),
        exe,
        base / "plan.json",
        q / "schedule/producer/start.json",
    ]
    panels_in = list(panels(base))
    seal(base / "propose.json", [*files, *(path for _, path in panels_in)], check)
    for prefix, path in panels_in:
        rows = representatives(read_rows(path))
        jobs = [(r, m) for r in rows for m in MODES[r["kind"]]]
        folder = base / (prefix + "proposals")
        results = lanes(
            jobs,
            cpus,
            lambda job, cpu, folder=folder: propose(job, folder, exe, cpu, check),
        )
        out = base / (prefix + "donors.tsv")
        table(out, results, check=check or out.exists())
        print(out.name, len(rows), len(results), digest(out), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--install", required=True, type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.install.resolve(), affinity(args.cpus), args.check)
