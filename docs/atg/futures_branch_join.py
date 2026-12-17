"""Recompute the signed d10 transfers eliminated by standalone fiber receipts."""

import argparse
from pathlib import Path

import bundles_integer_audit as ba
import numpy as np
import response_proof as rp
from construct_records import encode, require, sha
from futures_branch_roster import read_layer
from stitches_branch import read


def charges(folder, verified, binary=None):
    proof = folder / "proof.txt"
    source = folder / "source.pb"
    replay = ba.replay(folder, binary) if binary else read(folder / "replay.json")
    require(
        replay["receipt"]["accepted"] == "1"
        and replay["proof"] == sha(proof.read_bytes()),
        "unverified supplement",
    )
    graph = rp.native(source)
    raw, *_ = rp.parse_tree(graph)
    header, data = rp.receipt(proof.read_text())
    rp.check_identity(header, raw, graph.reference, graph.reference_id)
    require(
        all(
            header[k] == verified[k]
            for k in (
                "observations_sha256",
                "reference_sha256",
                "distinct_floor",
                "sites",
            )
        ),
        "different premises",
    )
    obs = [{s: (1, 2, 4, 8).index(v) for s, v in x} for _, x in sorted(raw.items())]
    ref = [b"ACGT".index(v) for v in graph.reference.upper()]
    _, weights, *_ = rp.residue.read_receipt(proof)
    for row in data["topology_certify_hybrid"]:
        if row["kind"] != "f":
            continue
        coeff, rhs = rp.projection_fiber(
            obs,
            ref,
            weights,
            data["topology_certify_weight_row"],
            ba.terms(row),
            row["index"],
        )
        cost = np.zeros(667, dtype=np.int64)
        for k, v in coeff.items():
            require(1 <= k <= 667 and 0 < v < 100 and int(v) == v, "projection")
            cost[k - 1] = int(v)
        require(int(rhs) == rhs and 0 < rhs < 100000, "rhs")
        yield row["ordinal"], cost, int(rhs)


def run(a):
    proof = a.base / "proof.txt"
    header, _ = rp.receipt(proof.read_text())
    root = a.root
    primary = read(root / "final.json")
    require(
        primary["pairs"] == primary["prior"] == 0
        and primary["proof"] == sha(proof.read_bytes()),
        "uncertified primary",
    )
    moves = read(root / "final.triples")["moves"]
    if a.anchor:
        require(primary["anchor"] == sha(a.anchor.read_bytes()), "unmatched origin")
        t = np.loadtxt(a.anchor, dtype=np.int64)
        all3 = {"moves": moves}
        x = np.tile(t, (len(moves), 1))
        for i, row in enumerate(moves):
            require(len(row) == 7 and min(row) >= 0 and max(row) < 667, "transfer")
            for j, k in enumerate(row):
                x[i, k] += 1 if j < 3 else -1
        require(
            (x >= 0).all()
            and (x.sum(axis=1) == 253).all()
            and (np.maximum(x - t, 0).sum(axis=1) == 3).all(),
            "anchor",
        )
        panels = {"d3": x}
        ids = {
            "d3": np.arange(len(moves), dtype=np.int32),
            "d4": np.empty(0, dtype=np.int32),
        }
    else:
        all3 = read(root / "d3.json")
        panels = {"d3": read_layer(root, "d3"), "d4": read_layer(root, "d4")}
        stage = read(root / "later.json")
        ids = {k: np.array(stage[k], dtype=np.int32) for k in panels}
        require([all3["moves"][i] for i in ids["d3"]] == moves, "native E3 set")
    audit = []
    for folder in a.fiber:
        rows = list(charges(folder, header, a.binary))
        require(rows, "no claim")
        detail = {}
        for k, X in panels.items():
            mask = np.stack(
                [X[ids[k], :667] @ coeff < rhs for ordinal, coeff, rhs in rows]
            )
            detail[k] = {
                str(o): ids[k][x].tolist()
                for (o, _, _), x in zip(rows, mask, strict=True)
                if x.any()
            }
            ids[k] = ids[k][~mask.any(axis=0)]
        audit.append(
            {
                "proof": sha((folder / "proof.txt").read_bytes()),
                "folder": folder.name,
                "rows": len(rows),
                "hits": detail,
                "d3": ids["d3"].tolist(),
                "d4": len(ids["d4"]),
            }
        )
        print(folder.name, len(rows), ids["d3"].tolist(), len(ids["d4"]), flush=True)
    a.out.with_suffix(".json").write_bytes(
        encode(
            {
                "primary": primary["proof"],
                "supplements": audit,
                "d3": ids["d3"].tolist(),
                "moves": [all3["moves"][i] for i in ids["d3"]],
                "d4": ids["d4"].tolist(),
            }
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("root", "base", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("fiber", type=Path, nargs="+")
    cli.add_argument("--anchor", type=Path)
    cli.add_argument("--binary", type=Path)
    run(cli.parse_args())
