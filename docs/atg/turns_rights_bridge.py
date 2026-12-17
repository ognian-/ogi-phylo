"""Turn one coherent chart witness into same-shape, existing-label physical donors."""

import argparse
import json
from pathlib import Path
from time import process_time_ns

from alternatives_rights import ft, native, ordered
from bundles_probe import compressed
from cursors_rights_bridge import (
    encode_source,
    materialize,
    replacements,
    select,
    target_edges,
)
from cursors_rights_physical import OLD_SEED, SEED
from cursors_rights_plan import owner
from memory_temporal_physical import rights
from phase_tie_repair import snapshot
from turns_rights import digest, previous, read_rows, require, seal, table, verify_pins
from turns_rights_screen import PRIMARY, jobs


def decode(raw):
    return int(raw) if isinstance(raw, int) else tuple(decode(v) for v in raw)


def provenance(source, row):
    first = owner(source, row["group"]) / "rights/open" / row["case"] / "broad/run"
    run = Path(row["checkpoint"]).parent
    yield first / "source.pb"
    for folder in (first, run):
        for i in [0, 1]:
            yield folder / f"donor-{i:06d}.pb"
    yield from jobs(run, int(row["jobs"]) // 2)


def construct(archive, row, case_id, check):
    start = process_time_ns()
    c, g = row["case"], row["group"]
    x = ft.data(f"literal-{SEED if g == 'fresh' else OLD_SEED}/{c}")
    tips = compressed(x)[0]
    target = decode(json.loads(row["target"]))
    source = Path(row["checkpoint"])
    current = rights(native(source / "source.pb"), tips)
    required = sorted(target_edges(current, target) - current, key=repr)
    require(0 < len(required) <= 12, "contact bound")
    pool = [(p, rights(native(p), tips)) for p in provenance(previous(archive), row)]
    require(set.union(*(edges for _, edges in pool)) == current, "offer provenance")
    library = []
    for path, edges in pool:
        for bits, extra, trial in replacements(edges, required, current):
            shape, states, cost, delta = materialize(x, path, trial)
            library.append((bits, extra, delta, path, shape, states, cost, trial))
    _, selected = select(required, library)
    folder = archive / "rights/bridge/files" / case_id
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    physical = current
    result = []
    for i, idx in enumerate(selected):
        _, _, delta, path, shape, states, cost, trial = library[idx]
        donor = folder / f"{i}.pb"
        if not check and not donor.exists():
            encode_source(donor, x["reference"].encode(), [(shape, states)])
        wire, values, actual = snapshot(donor)
        before, obs, _ = snapshot(path)
        require(
            wire == before
            and values == obs
            and cost == actual
            and ordered(donor)[0] == shape,
            "order or score",
        )
        require(rights(native(donor), tips) == trial, "wire mismatch")
        physical = physical | trial
        result.append(
            {
                "id": case_id,
                "index": i,
                "checkpoint": str(source),
                "case": c,
                "group": g,
                "method": row["method"],
                "jobs": row["jobs"],
                "original": str(path),
                "donor": str(donor),
                "literal": cost,
                "debt": delta,
                "absent": len(required),
                "added": len(physical - current),
                "library": len(library),
                "before": row["baseline"],
                "forecast": row["price"],
            }
        )
    require(
        set(required) <= physical and target_edges(physical, target) <= physical,
        "not realized",
    )
    return result, process_time_ns() - start


def run(archive, check):
    root = archive / "rights"
    base = root / "bridge"
    base.mkdir(exist_ok=True)
    by = {}
    roster = []
    rows = []
    times = []
    script = Path(__file__).resolve()
    files = [script, script.with_name("cursors_rights_bridge.py"), root / "plan.json"]
    for panel in ("historical", "dynamic"):
        lock = root / panel / "screen.json"
        verify_pins(lock)
        files.append(lock)
        for r in read_rows(root / panel / "screen.tsv"):
            if (
                not int(r["gain"])
                or (int(r["width"]), bool(int(r["context"]))) != PRIMARY
            ):
                continue
            directory = Path(r["checkpoint"])
            require(digest(directory / "COMMIT.txt") == r["pin"], "prefix mismatch")
            key = (
                r["group"],
                r["case"],
                r["jobs"],
                digest(directory / "source.pb"),
                digest(directory / "witness.pb"),
            )
            label = f"trial-{len(by):03d}"
            if key not in by:
                by[key] = (label, r["target"])
                records, cpu = construct(archive, r, label, check)
                rows.extend(records)
                times.append({"id": label, "cpu_ns": cpu})
                files.extend(
                    [
                        directory / "source.pb",
                        directory / "witness.pb",
                        directory / "COMMIT.txt",
                    ]
                )
            name, shape = by[key]
            require(shape == r["target"], "same state different target")
            roster.append({"id": name, "panel": panel, **r})
    for name, data in [("roster", roster), ("donors", rows), ("times", times)]:
        path = base / f"{name}.tsv"
        if name != "times" or not path.exists():
            table(path, data, check=check or path.exists())
        files.append(path)
    for r in rows:
        files.extend([Path(r["original"]), Path(r["donor"])])
    seal(base / "menu.json", files, check)
    print("triggers", len(roster), "calls", len(by), "donors", len(rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
