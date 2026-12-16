"""Publish candidate packings from the union via native topology_verify."""

import argparse
import json
from math import ceil
from pathlib import Path

import adapt_face_bank as bank
import flow_records as history
import hybrid
import hybrid_search
import native_hybrid
from adapt_separate_trial import controls
from flow_records import read, require, sha
from response_records import encode, ingredients, prior


def collect(root, case, steps):
    pool = {}
    shapes = bank.PREVIOUS / "records-pool" / case / "shapes.json"
    bank.add(pool, json.loads(shapes.read_text()))
    for method, _ in controls([{}, {}, {}]):
        bank.add(
            pool, json.loads((root / "trial" / case / f"{method}.json").read_text())
        )
    for step in range(steps):
        bank.add(
            pool,
            json.loads((root / "union" / case / f"spread{step}.json").read_text())[
                "proposals"
            ],
        )
    return pool


def run(root, case, steps, binary, out):
    dst = out / case
    dst.mkdir(parents=True)
    (dst / "logs").mkdir()
    x, rows, old = bank.load(case, dst)
    pool = collect(root, case, steps)
    rows.update(pool)
    print(case, len(pool), "pricing", flush=True)
    z, masses, _ = hybrid_search.propose(x, rows)
    print(case, z, ceil(z), "new", sum(k[0] == "q" for k in masses), flush=True)
    ordinary = {k: m for k, m in masses.items() if k[0] != "q"}
    subtotal = hybrid.exact(x.base, {k: (*rows[k], m) for k, m in ordinary.items()})[0]
    proposal = hybrid_search.encode(x, rows, ordinary, subtotal)
    proposal["terms"].extend(
        [*k, m.numerator, m.denominator] for k, m in masses.items() if k[0] == "q"
    )
    proposal["total"] = str(z)
    (dst / "selected.json").write_bytes(encode({case: proposal}))
    spec = bank.spec_for(case)
    folder, pin = prior.COLD[case]
    source = spec["lower_source_file_sha256"]
    (dst / "source.pb").write_bytes(read(bank.ROOT / folder / "source.pb", source))
    original = read(bank.ROOT / folder / "certify.stdout", pin)
    receipt = native_hybrid.attach(original.decode(), proposal).encode()
    (dst / "proof.txt").write_bytes(receipt)
    result = history.verify(out, binary, dst, spec, case, source, sha(receipt))
    require(result["lower"] == ceil(z), "unexpected native bound")
    record = {
        "case": case,
        "starting": old["total"],
        "packing": str(z),
        "steps": steps,
        "pool": len(pool),
        "gain": result["lower"] - int(spec["lower"]),
        "binary": sha(binary.read_bytes()),
        "replay": result,
        **ingredients(dst / "proof.txt"),
    }
    (dst / "checked.json").write_bytes(encode(record))
    print(record, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("case", choices=bank.CASES)
    cli.add_argument("steps", type=int)
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path, default=bank.PREVIOUS / "build2/larch3")
    args = cli.parse_args()
    run(args.root, args.case, args.steps, args.binary.resolve(), args.out)
