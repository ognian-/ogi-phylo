"""Publish recovered whole-score ties and compare them with the native tree scorer."""

import argparse
import runpy
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from active_shared import MEMORY
from active_shared_spr import extract, score
from directed_oracle import native
from frontier_actions import digest, read, require, table
from memory_shared_blocks import REACH, Oracle, prepare
from reach_policy_sites import observations
from survive_predict import read_rows


def literal(tree, names, obs, graph):
    wire = runpy.run_path(
        str(Path(__file__).resolve().parents[2] / "tools/generate_workloads.py")
    )
    integer, message, text, varint = (
        wire[k] for k in ("integer", "message", "text", "varint")
    )
    nodes = [message(2, integer(1, 0))]
    edges = []
    masks = {}

    def inside(t):
        if isinstance(t, int):
            s = obs[t]
        else:
            children = np.stack(list(map(inside, t)))
            freq = np.stack(
                [np.count_nonzero(children & b, axis=0) for b in (1, 2, 4, 8)]
            )
            best = freq.max(axis=0)
            s = sum((c == best).astype(np.uint8) << i for i, c in enumerate(freq))
        masks[t] = s
        return s

    inside(tree)

    def visit(t, parent, prev, slot):
        v = len(nodes)
        nodes.append(
            message(
                2, integer(1, v) + (message(2, names[t]) if isinstance(t, int) else b"")
            )
        )
        row = masks[t]
        state = np.where(prev & row, prev, row & (-row))
        edge = (
            integer(1, len(edges))
            + integer(2, parent)
            + integer(3, slot)
            + integer(4, v)
        )
        for j in np.flatnonzero(prev != state):
            old = int(prev[j]).bit_length() - 1
            new = int(state[j]).bit_length() - 1
            edge += message(
                5,
                integer(1, int(j) + 1)
                + integer(2, old)
                + message(3, varint(new))
                + text(5, "chromosome_1"),
            )
        edges.append(message(1, edge))
        if not isinstance(t, int):
            for i, c in enumerate(t):
                visit(c, v, state, i)

    visit(tree, 0, obs[-1], 0)
    return b"".join(
        [*edges, *nodes, message(3, graph.reference_id), message(4, graph.reference)]
    )


def run(archive, case, check):
    root = archive / "shared" / case
    exe = archive.parent / MEMORY / "release/install/bin/larch3"
    source = (
        archive.parent
        / REACH
        / "policy/dag/main/runs"
        / case
        / "release/run/RESULT.json"
    )
    owner = read(source)
    ref, tips, graphs, active, _lo, _hi, literal_vector = prepare(archive, case)
    observations_matrix = np.vstack([*(tips[t] for t in sorted(tips)), ref])
    oracle = Oracle(
        archive.parent / MEMORY / "shared/block.so",
        graphs["release"],
        ref,
        tips,
        active,
    )
    traces = np.load(root / "spr12.npz")
    trial = read_rows(root / "spr12.tsv")
    rows = []
    for label in ("flat", "new"):
        record = next(r for r in trial if r["family"] == label)
        tree = extract(oracle, traces[record["key"]])
        material = literal(tree, sorted(tips), observations_matrix, graphs["release"])
        path = root / f"{label}.pb"
        if not check and not path.exists():
            path.write_bytes(material)
        require(path.read_bytes() == material, "changed witness")
        basis, leaves, total = observations(native(path))
        require(
            total == literal_vector.sum()
            and total == score(tree, observations_matrix).sum(),
            "wrong literal",
        )
        require(
            np.array_equal(ref, basis)
            and set(tips) == set(leaves)
            and all(np.array_equal(tips[t], leaves[t]) for t in tips),
            "observations",
        )
        with TemporaryDirectory() as temp:
            out = Path(temp) / "run" if check else root / f"native-{label}"
            if not out.exists():
                result = subprocess.run(
                    [
                        exe,
                        "joint",
                        "--source",
                        path,
                        "--out",
                        out,
                        "--unguided",
                        "--rounds",
                        "0",
                        "--proof-candidates",
                        "0",
                        "--proof-work",
                        "3000000",
                        "--verify-work",
                        "7000000",
                        "--seconds",
                        "60",
                    ],
                    check=False,
                    capture_output=True,
                    text=True,
                    timeout=120,
                )
                require(result.returncode in (0, 3), result.stderr)
            actual = read(out / "RESULT.json")
            require(
                all(
                    actual[k] == owner[k]
                    for k in ("reference_sha256", "observations_sha256")
                )
                and actual["best_checked"]["TOTAL"] == total,
                "native mismatch",
            )
            rows.append(
                {
                    "case": case,
                    "label": label,
                    "key": record["key"],
                    "score": total,
                    "ua": actual["best_checked"]["actual_UA"],
                    "tree_sha": digest(path),
                    "binary": digest(exe),
                }
            )
            print(rows[-1], flush=True)
    file = root / "native.tsv"
    table(file, rows, check=check or file.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=("d3", "d4"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.case, args.check)
