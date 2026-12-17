"""Cross historical fan and nearby-source offers on one retained grammar."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes, seal
from foundry_schedule import request
from frontier_actions import digest, read, require, table
from preserve_rights_open import invoke
from survive_predict import read_rows


def purchase(w, task, cpu, check):
    case, mode, donors = task
    out = w / "history" / case / mode
    install = w / "release/install"
    src = w.parent / "atg-foundry.uqqJNBeF/history/inputs" / (case + ".pb")
    old = w.parent / "atg-alternatives.IorJGfXi/integrated" / case / "run"
    prior = old / "grammar-000002"
    initial = read(old / "RESULT.json")
    owner = {
        "reference": initial["reference_sha256"],
        "alignment": initial["observations_sha256"],
    }
    cmd = request(install / "bin/larch3", src, out, "early5", prior)
    cmd[cmd.index("--seed") + 1] = 788039
    cmd[cmd.index("--rounds") + 1] = 4
    for r in donors:
        require(digest(Path(r["donor"])) == r["sha256"], "changed proposal")
        cmd.extend(["--donor", r["donor"]])
    if mode == "alternate":
        for r in donors:
            cmd.extend(["--cursor", r["donor"]])
    audit, steps = invoke(install, out, cmd, owner, cpu, check)
    require(len(steps) == 7 and [s["jobs"] for s in steps[3:]] == [2, 4, 6, 8], case)
    require(
        [s["offered_total"] for s in steps[1:3]] == [int(r["price"]) for r in donors],
        case,
    )
    print(case, mode, [s["total"] for s in steps], audit["work"], flush=True)
    return dict(
        case=case,
        mode=mode,
        first=donors[0]["arm"],
        second=donors[1]["arm"],
        admission=steps[2]["total"],
        grammar=steps[2]["source_sha256"],
        **{f"job{e['jobs']}": e["total"] for e in steps[3:]},
        **audit,
    )


def study(w, check):
    out = w / "history"
    out.mkdir(exist_ok=True)
    source = w / "signal/native.tsv"
    files = [
        Path(__file__).resolve(),
        source,
        w / "release/install/bin/larch3",
        w / "release/install/share/larch3/larch3_joint_replay.py",
    ]
    rows = read_rows(source)
    tasks = []
    for case in ["d2", "d10", "d6", "d3", "d4"]:
        arms = {r["arm"]: r for r in rows if r["case"] == case}
        donors = [arms["prefix"], arms.get("direct", arms["size"])]
        donors.sort(key=lambda r: int(r["price"]))
        require(donors[0]["price"] != donors[1]["price"], "indifferent opening")
        for mode in ("merged", "alternate"):
            tasks.append((case, mode, donors))
    seal(out / "pins.json", files, check or (out / "pins.json").exists())
    results = lanes(tasks, [2, 3], lambda task, cpu: purchase(w, task, cpu, check))
    for a, b in zip(results[::2], results[1::2], strict=True):
        require(
            (a["grammar"], a["admission"]) == (b["grammar"], b["admission"]), a["case"]
        )
    table(out / "scores.tsv", results, check=check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study(args.archive.resolve(), args.check)
