"""Replay the three half-edge substitutions and two above-premise deletions."""

import argparse
from collections import defaultdict
from fractions import Fraction as Q
from math import ceil
from pathlib import Path

from native_hybrid import attach
from next_records import history, inputs, prior, read, require, sha, table
from next_records_triangles import measure


def terms(source, keep):
    descriptors = {}
    masses = defaultdict(Q)
    for line in source:
        if not line.startswith("topology_certify_hybrid S "):
            continue
        row = dict(item.split("=", 1) for item in line.split()[2:])
        i = int(row["ordinal"])
        k = row["kind"]
        n = int(row["index"])
        value = Q(int(row["n"]), int(row["d"]))
        cells = [
            tuple(map(int, t.split(":"))) for t in row.get("terms", "").split(",") if t
        ]
        if k == "m":
            groups = defaultdict(list)
            for block, tip in cells:
                groups[block].append(tip)
            index = (list(groups.items()), n)
        elif k == "q":
            index = ([r for _, r in cells[:n]], cells[n:])
            if not keep:
                value = Q(0)
        elif k == "g":
            if any(descriptors[j][0] == "q" for j, _ in cells):
                require(all(descriptors[j][0] == "q" for j, _ in cells), "mixed cut")
                if keep:
                    for j, m in cells:
                        masses[j] += value * m / n
                continue
            index = (n, [[*descriptors[j], m] for j, m in cells])
        else:
            index = n
        descriptors[i] = (k, index)
        masses[i] += value
    return [
        [*descriptors[i], v.numerator, v.denominator] for i, v in masses.items() if v
    ]


def replay(root, study, out, binary):
    specs = {s["case"]: s for s in inputs(root)}
    for row in measure(study):
        case = row["case"]
        spec = specs[case]
        path, pin = prior.COLD[case]
        premise = read(root / path / "certify.stdout", pin).decode()
        source = spec["lower_source_file_sha256"]
        old = (study / "cold/conflicts" / case / "proof.txt").read_text().splitlines()
        for keep in [True, False]:
            label = "half_edges" if keep else "omit_q"
            debit = (
                Q(row["rounding_gain"])
                if keep
                else Q(row["direct_debit"]) + Q(row["triangle_debit"])
            )
            value = Q(row["packing"]) - debit
            if ceil(value) <= row["prior"]:
                require(row[label] == row["prior"], "weak deletion")
                continue
            folder = out / label / case
            folder.mkdir(parents=True)
            selected = {"total": str(value), "terms": terms(old, keep)}
            proof = attach(premise, selected).encode()
            (folder / "source.pb").write_bytes(read(root / path / "source.pb", source))
            (folder / "proof.txt").write_bytes(proof)
            receipt = history.verify(
                out, binary, out, spec, f"{label}/{case}", source, sha(proof)
            )
            require(receipt["lower"] == row[label], "wrong ablation")
            yield receipt


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    a = cli.parse_args()
    (a.out / "logs").mkdir(parents=True)
    table(
        a.out / "replay.tsv",
        list(replay(a.archive, a.study, a.out, a.binary.resolve())),
    )
