"""Plan same-topology endpoint repairs at opening or after ordinary continuation."""

import json
from pathlib import Path
from time import process_time_ns

from alternatives_rights import native, ordered, read_rows, verify_pins
from cursors_rights_bridge import materialize, replacements, select, target_edges
from foundry_policy import encode_source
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
    snapshot,
    table,
)
from repairs_rights_chart import DNA, SETUPS, Envelope
from turns_rights_screen import jobs


def paths(owner, row, terminal):
    yield Path(owner["source"])
    yield Path(owner["partner"])
    if terminal:
        yield from jobs(Path(row["folder"]) / "run", 4)


def emit(x, dna, existing, needed, sources, folder, check):
    """Materialize only substitutions selected by sparse coverage."""
    catalogue = []
    known = set()
    for path in sources:
        edges = rights(native(path), dna.tips)
        known.update(edges)
        for mask, added, trial in replacements(edges, needed, existing):
            t, states, cost, debt = materialize(x, path, trial)
            catalogue.append((mask, added, debt, path, t, states, cost, trial))
    require(known == existing, "physical provenance")
    _, selected = select(needed, catalogue)
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    records = []
    union = existing
    for i, k in enumerate(selected):
        _, _, debt, path, shape, states, cost, trial = catalogue[k]
        donor = folder / f"repair-{i:02}.pb"
        if not check and not donor.exists():
            encode_source(donor, x["reference"].encode(), [(shape, states)])
        original, basis, _ = snapshot(path)
        require(
            ordered(donor)[0] == shape
            and snapshot(donor) == (original, basis, cost)
            and rights(native(donor), dna.tips) == trial,
            "donor shape",
        )
        union = union | trial
        records.append(
            {
                "index": i,
                "original": str(path),
                "donor": str(donor),
                "literal": cost,
                "debt": debt,
                "added": len(union - existing),
                "sha": digest(donor),
            }
        )
    require(set(needed) <= union, "incomplete repair")
    return records


def plan(archive, terminal, check):
    root = archive / "rights"
    base = root / ("terminal" if terminal else "entry")
    base.mkdir(exist_ok=True)
    owners = {(r["group"], r["case"]): r for r in read_rows(root / "opening.tsv")}
    locks = [root / "opening.json"]
    if terminal:
        locks.append(root / "ordinary.json")
        rows = read_rows(root / "ordinary.tsv")
    else:
        rows = list(owners.values())
    for f in locks:
        verify_pins(f)
    script = Path(__file__).resolve()
    files = [
        *locks,
        script,
        script.with_name("repairs_rights_chart.py"),
        script.with_name("cursors_rights_bridge.py"),
    ]
    roster = []
    extras = []
    donors = []
    timing = []
    for r in rows:
        key = r["group"], r["case"]
        prefix = {"group": key[0], "case": key[1]}
        before = int(r["price"])
        snap = Path(r["checkpoint"])
        require(digest(snap / "COMMIT.txt") == r["pin"], "prefix")
        tic = process_time_ns()
        x = inputs(key[1], key[0] == "multi")
        dna = DNA(x)
        edges = rights(native(snap / "source.pb"), dna.tips)
        env = Envelope(dna, edges)
        tf = process_time_ns() - tic
        chosen, estimate, cpu = env.scan(*SETUPS[0])
        strict = estimate["price"] < before
        tic = process_time_ns()
        contact = (
            sorted(target_edges(edges, chosen) - edges, key=repr) if strict else []
        )
        require(not strict or len(contact) > 0, "existing target")
        picked = []
        if strict and len(contact) <= 12:
            picked = emit(
                x,
                dna,
                edges,
                contact,
                paths(owners[key], r, terminal),
                base / "files" / key[0] / key[1],
                check,
            )
        elapsed = process_time_ns() - tic
        timing.append(
            {
                **prefix,
                "parse_inside_outside_ns": tf,
                "beam_ns": cpu,
                "assembly_ns": elapsed,
            }
        )
        donors.extend({**prefix, **rec} for rec in picked)
        for width, ctx in SETUPS[1:]:
            _, line, _ = env.scan(width, ctx)
            extras.append({**prefix, **line})
        roster.append(
            {
                **prefix,
                "before": before,
                "missing": len(contact),
                "count": len(picked),
                "gain": max(0, before - estimate["price"]),
                "debt": sum(d["debt"] for d in picked),
                **estimate,
                "checkpoint": str(snap),
                "shape": json.dumps(chosen, separators=(",", ":")),
            }
        )
        files.extend(
            [
                snap / "COMMIT.txt",
                snap / "source.pb",
                snap / "witness.pb",
                *(Path(d["donor"]) for d in picked),
            ]
        )
    for name, records in [
        ("roster", roster),
        ("other", extras),
        ("donors", donors),
        ("timing", timing),
    ]:
        path = base / (name + ".tsv")
        if name != "timing" or not path.exists():
            table(path, records, check=check or path.exists())
        files.append(path)
    seal(base / "menu.json", files, check)
    print("screen", len(roster), len(donors), flush=True)


def purchase(archive, terminal, cpus, check):
    root = archive / "rights"
    base = root / ("terminal" if terminal else "entry")
    pre = install(archive)
    verify_pins(base / "menu.json")
    seal(
        base / "dispatch.json",
        [
            base / "menu.json",
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    owners = {(r["group"], r["case"]): r for r in read_rows(root / "opening.tsv")}
    entries = [r for r in read_rows(base / "roster.tsv") if int(r["count"])]
    donors = read_rows(base / "donors.tsv")

    def admission(r, cpu):
        g, c = r["group"], r["case"]
        folder = base / "paid" / g / c
        owner = owners[g, c]
        chosen = [q for q in donors if q["group"] == g and q["case"] == c]
        cmd = argv(
            pre,
            folder,
            owner["source"],
            r["checkpoint"],
            0,
            [d["donor"] for d in chosen],
        )
        data, steps = paid(pre, folder, cmd, cpu, check, owner)
        require(
            steps[0]["total"] == int(r["before"])
            and steps[-1]["total"] <= int(r["price"])
            and len(steps) == len(chosen) + 1,
            "unattained forecast",
        )
        for i, k in enumerate(chosen):
            require(
                digest(folder / f"run/donor-{i:06d}.pb") == k["sha"]
                and steps[i + 1]["offered_total"] == int(k["literal"]),
                "changed donor",
            )
        print(g, c, r["before"], r["price"], data["price"], flush=True)
        return {
            "group": g,
            "case": c,
            "old": str(Path(r["checkpoint"]) / "witness.pb"),
            "before": r["before"],
            "forecast": r["price"],
            "count": len(chosen),
            **data,
        }

    out = base / "paid.tsv"
    table(out, lanes(entries, cpus, admission), check=check or out.exists())
    seal(base / "paid.json", [base / "dispatch.json", out], check)


if __name__ == "__main__":
    cli = configuration()
    cli.add_argument("--terminal", action="store_true")
    args = cli.parse_args()
    plan(args.archive.resolve(), args.terminal, args.check)
    purchase(
        args.archive.resolve(),
        args.terminal,
        list(map(int, args.cpus.split(","))),
        args.check,
    )
