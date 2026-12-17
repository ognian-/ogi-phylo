"""Pay the prespecified high-contrast NNI examples and two subsequent producer jobs."""

import argparse
from pathlib import Path

from foundry_policy import encode_source
from preserve_rights_open import command, install, invoke, verify_pins
from preserve_signal import (
    TEST,
    Landscape,
    assign,
    digest,
    ft,
    gate,
    materialize,
    native,
    read_rows,
    require,
    rights,
    seal,
    snapshot,
    table,
)
from preserve_signal_stress import alternatives


def purchase(root, cpu, check):
    out = root / "signal"
    verify_pins(out / "stress-grade.json")
    pre = install(root)
    exe = pre / "bin/larch3"
    src = root / "rights/roster.tsv"
    founders = {r["case"]: r for r in read_rows(root / "panel/roster.tsv")}
    arms = {(r["case"], r["arm"]): r for r in read_rows(src)}
    lock = out / "stress-paid.json"
    seal(
        lock,
        [
            out / "stress-grade.json",
            src,
            Path(__file__),
            Path(__file__).with_name("preserve_rights_open.py"),
            exe,
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check or lock.exists(),
    )
    paid = []
    for r in read_rows(out / "stress-selected.tsv"):
        c, arm = r["case"], r["arm"]
        old = arms[c, arm]
        current = Path(old["snapshot"])
        require(
            digest(current / "COMMIT.txt") == old["commit"]
            and digest(current / "source.pb") == old["pin"],
            "prefix mismatch",
        )
        x = ft.data(f"literal-{TEST}/{c}")
        g = Landscape(x)
        w, _, value = snapshot(current / "witness.pb")
        rank = int(r["rank"])
        _, split, (_, shape) = alternatives(g, w)[rank - 5]
        require(split == int(r["split"]), "challenge drift")
        start = out / "paid" / c
        donor = start / "new.pb"
        states, literal = assign(x, shape)
        if not (donor.exists() or check):
            start.mkdir(parents=True, exist_ok=True)
            encode_source(donor, x["reference"].encode(), [(shape, states)])
        merged = rights(native(donor), g.names)
        require(
            merged == materialize(x, g, shape) and literal == int(r["literal"]),
            "proposal differs",
        )
        folder = start / arm
        cmd = command(root, c, exe, folder)
        cmd[cmd.index("--grammar-snapshot") + 1] = current
        cmd.extend(["--donor", donor])
        info, steps = invoke(pre, folder, cmd, founders[c], cpu, check)
        require(
            len(steps) == 3
            and steps[0]["total"] == value
            and steps[1]["accepted"]
            and steps[1]["reason"] == "donor"
            and steps[1]["total"] == int(r["score"])
            and steps[1]["offered_total"] == literal
            and steps[2]["jobs"] == 2,
            "acceptance mismatch",
        )
        state = folder / "run" / steps[1]["snapshot"]
        deployed = rights(native(state / "source.pb"), g.names)
        require(
            deployed == merged | rights(native(current / "source.pb"), g.names)
            and gate([deployed])[0] == int(r["total"]),
            "new rights mismatch",
        )
        paid.append(
            {
                **r,
                "winner": digest(state / "witness.pb"),
                "job2": steps[2]["total"],
                "donor": digest(donor),
                **info,
            }
        )
        print(c, arm, r["score"], steps[2]["total"], flush=True)
    dst = out / "paid.tsv"
    table(dst, paid, check=check or dst.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--cpu", type=int, default=13)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    purchase(args.root.resolve(), args.cpu, args.check)
