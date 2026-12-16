"""Reoptimize the same C3 and adaptive shape rows as selected ingredients are restored."""

import argparse
from fractions import Fraction
from math import ceil
from pathlib import Path

import adapt_face_bank as bank
import adapt_face_check as check
import hybrid_search
from adapt_pack_union import add_support
from adapt_separate_replay import collect
from frontier_actions import digest, read, require, table, write


def triangle(key, rows):
    if key[0] != "g":
        return False
    div, ingredients = key[1]
    a, h = rows[key]
    return (
        div == 2
        and len(ingredients) == 3
        and h == 2
        and len(a) == 3
        and set(a.values()) == {1}
        and all(k[0] == "q" and v == 1 and len(rows[k][0]) == 2 for k, v in ingredients)
    )


def ablate(root, checkpoint, folder, spread):
    name = checkpoint.parent.name
    folder.mkdir(parents=True)
    ledger, rows, prior = bank.load(name, folder)
    shapes = root / "face" / name / "shapes.json"
    bank.add(rows, read(shapes))
    if spread:
        rows.update(collect(root / "separate", name, spread))
    proposal = read(checkpoint)
    full = rows.copy()
    add_support(ledger, full, proposal)
    added = [k for k in full if k not in rows]
    require(all(k[0] in ("q", "g") for k in added), "unexpected support")
    write(
        folder / "inputs.json",
        {
            "checkpoint": str(checkpoint.relative_to(root)),
            "sha256": digest(checkpoint),
            "shapes": digest(shapes),
            "old": prior["total"],
            "selected": proposal["total"],
            **({"spread": spread} if spread else {}),
        },
    )
    trace = []
    steps = [("spread", [])] if spread else []
    for label, group in (
        *steps,
        ("pairs", [k for k in added if k[0] == "q"]),
        ("triangles", [k for k in added if triangle(k, full)]),
        ("other_cuts", [k for k in added if k[0] == "g" and not triangle(k, full)]),
    ):
        for k in group:
            rows[k] = full[k]
        if group or not trace:
            z, masses, prices = hybrid_search.propose(ledger, rows)
            top, point = check.dual(ledger, rows, prices, z)
            check.verify_dual(ledger, rows, point, top)
            require(top >= z, "impossible dual")
            write(
                folder / (label + ".json"),
                {
                    "upper": str(top),
                    "point": point,
                    "payments": [[k, str(v)] for k, v in masses.items()],
                },
            )
        info = {
            "case": name,
            "step": label,
            "added": len(group),
            "packing": str(z),
            "dual": str(top),
            "lower": ceil(z),
            "ceiling": ceil(top),
            "price": float(z),
        }
        trace.append(info)
        print(info, flush=True)
    require(rows == full and top >= Fraction(proposal["total"]), "incomplete union")
    table(folder / "stages.tsv", trace)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("checkpoints", type=Path, nargs="+")
    cli.add_argument("--spread", type=int, default=0)
    args = cli.parse_args()
    for path in args.checkpoints:
        ablate(
            args.archive.resolve(),
            path.resolve(),
            args.out / path.parent.name,
            args.spread,
        )
