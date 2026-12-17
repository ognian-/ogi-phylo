"""Reissue incumbent owners, then scan complete rooted one-cut reattachments."""

import argparse
from pathlib import Path

from construct_panel_donors import call, lanes
from cursors_signal import BASE, Forest, require
from cursors_signal_attach import scan
from cursors_signal_native import encode
from frontier_actions import digest, table
from preserve_rights_open import invoke
from survive_predict import read_rows


def price(root, job, cpu, check):
    case = job["case"]
    source = root.parent / job["tree_owner"] / "source.pb"
    pre = root.parent / BASE / "release/final"
    exe = pre / "bin/larch3"
    base = root / "signal" / "late" / case
    cmd = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--out",
        base / "run",
        "--unguided",
        "--rounds",
        0,
        "--proof-candidates",
        0,
        "--proof-work",
        128000,
        "--proof-total-work",
        128000,
        "--proof-preflight",
        "--verify-work",
        1000000,
        "--seed",
        788039,
    ]
    owner = {
        "reference": job["reference_sha256"],
        "alignment": job["observations_sha256"],
    }
    invoice, steps = invoke(pre, base, cmd, owner, cpu, check)
    g = Forest(base / "run/grammar-000000")
    require(g.literal == steps[-1]["total"], "wrong owner")
    rows, final, elapsed = scan(
        root / "signal/spr-scan", g, [g.witness], 4, 788039, base / "walk.log", check
    )
    path = base / "winner.pb"
    cost, ua = encode(g, final[0], path, check)
    audit = [
        exe,
        "joint",
        "--alternative-nni",
        source,
        path,
        base / "next.pb",
        "incumbent",
        0,
        4,
        128,
        788039,
        500000000,
        536870912,
        120000,
    ]
    issued = call(base, audit, cpu, "price", (0,), check)
    quote = dict(
        k.split("=", 1) for k in (base / "price.stdout").read_text().split()[1:]
    )
    require(int(quote["literal"]) == int(quote["start"]) == cost, "wrong endpoint")
    print(
        case, job["upper"], g.literal, g.start, cost, quote["best"], elapsed, flush=True
    )
    return dict(
        case=case,
        upper=job["upper"],
        raw=g.literal,
        initial=g.start,
        **{f"scan{i}": r["best"] for i, r in enumerate(rows, 1)},
        **{
            k: sum(r[k] for r in rows)
            for k in ["queries", "selected", "strict", "recovered", "ties", "different"]
        },
        ua=ua,
        next=quote["best"],
        sha256=digest(path),
        receipt=invoice["receipt"],
        work=invoice["work"],
        price_work=quote["work"],
        price_cpu=issued["cpu_s"],
    )


def run(root, check):
    cases = read_rows(Path(__file__).with_name("alternatives_intervals.tsv"))
    ordered = sorted(cases, key=lambda r: r["case"] not in ("d3", "d4"))
    data = lanes(ordered, [7, 8], lambda job, cpu: price(root, job, cpu, check))
    path = root / "signal/late.tsv"
    table(path, data, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
