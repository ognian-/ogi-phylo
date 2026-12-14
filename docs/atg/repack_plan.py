"""Generate a private v2 proof proposal from a pinned Larch3 receipt and optionally replay it."""

import argparse
import json
import subprocess
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

from residue import REPO, packing, read_receipt, repack


def plan(path, name, rows, slate, discover):
    markers, components, blocks, cuts = (
        defaultdict(list),
        defaultdict(list),
        defaultdict(list),
        defaultdict(int),
    )
    floors, records, clauses, ranks = {}, {}, [], []
    with path.open() as lines:
        for line in lines:
            if not line.startswith(
                (
                    "topology_certify_structural_",
                    "topology_certify_weight_row ",
                    "topology_certify_weight_marker ",
                    "topology_certify_weight_component ",
                )
            ):
                continue
            tag, _, *fields = line.split()
            tag = tag.removeprefix("topology_certify_")
            r = {k: int(v) for k, v in (x.split("=") for x in fields)}
            if tag == "structural_site":
                blocks[r["block"]].append(r["site"])
            elif tag == "structural_block":
                floors[r["ordinal"]] = r["lower"]
            elif tag == "structural_cut":
                cuts[r["cut"]] |= r["mask"] << (64 * r["word"])
            elif tag == "structural_rank":
                ranks.append(r)
            elif tag == "structural_clause":
                clauses.append(r)
            elif tag == "weight_row":
                records[r["ordinal"]] = r
            elif tag == "weight_marker":
                markers[r["row"]].append(r["site"])
            elif tag == "weight_component":
                components[r["row"]].append(r["block"])

    yield ("topology_certify_plan", 2)
    if discover:
        yield ("discover",)
    # The d3 run used the 169 explicit multiblocks. The remaining singleton blocks
    # are regenerated automatically in increasing coordinate order.
    limit = 169 if name == "d3" else len(blocks)
    tail = [blocks[i] for i in range(limit, len(blocks))]
    if any(len(x) != 1 for x in tail) or tail != sorted(tail):
        raise ValueError("singleton order changed")
    for i in range(limit):
        yield ("count_block", len(blocks[i]), *blocks[i])
    for i, floor in floors.items():
        if floor:
            yield ("floor", i, floor)
    for r in ranks:
        yield ("rank", r["left"], r["right"], r["rank"])
    for r in clauses:
        rule = ["bridge", "opposite", "crossing", "repeat", "network"][r["rule"]]
        masks = [hex(cuts[r[k]]) if r[k] in cuts else "-" for k in ("left_cut", "right_cut")]
        yield ("clause", rule, r["left"], r["left_debit"], r["right"], r["right_debit"], *masks)

    for i in slate:
        r = records[i]
        a, b = r["left"], r["right"]
        kind = r["kind"]
        row, rhs = rows[i]
        if kind == 1:
            yield ("weight_term", "block", a, floors[a])
        elif kind == 2:
            yield ("weight_term", "rank", a, b, r["witness"], floors[a], floors[b])
        elif kind == 3:
            yield (
                "weight_term",
                "clause",
                a,
                floors[a],
                1 / row[blocks[a][0]],
                b,
                floors[b],
                1 / row[blocks[b][0]],
            )
        elif kind == 4:
            if records[a]["kind"] != 1 or records[a]["left"] != a:
                raise ValueError("unexpected anchor")
            # Each outside marker in these receipts is binary. Its singleton cost is one.
            absolute = rhs + floors[a] - rows[a][1] + len(markers[i])
            yield (
                "weight_term",
                "markers",
                a,
                floors[a],
                absolute,
                len(markers[i]),
                *sorted(markers[i]),
            )
        elif kind == 5:
            yield ("weight_term", "triangle", *sorted(row))
        elif kind == 6:
            yield ("weight_term", "component", rhs, len(components[i]), *sorted(components[i]))
        elif kind == 0 and len(row) == 2 and rhs == 1:
            # Propose the binary pair floor. The native producer checks the projection.
            yield ("weight_term", "projection", 3, 2, *sorted(row))
        else:
            raise ValueError("not a supported proposal")
    for j, w in enumerate(slate.values()):
        yield ("weight_pick", 0, j, w.numerator, w.denominator)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("case", choices=["d1", "d3", "d4", "d7", "d8"])
    parser.add_argument("out", type=Path, help="new output directory")
    parser.add_argument("--results", type=Path, default=REPO.parent / "ogi-phylo-results")
    parser.add_argument("--discover", action="store_true")
    parser.add_argument(
        "--selected", action="store_true", help="control using original weight_selection rows"
    )
    parser.add_argument(
        "--run", action="store_true", help="also run the archived private native binary"
    )
    args = parser.parse_args()
    root = args.results.resolve()
    folder = root / "topology-native-port.XbBPZMJT/panel-private-qualified"
    case = next(
        c
        for c in json.loads((folder / "summary.json").read_text())["cases"]
        if c["dataset"] == args.case
    )
    source = folder / args.case / "source.pb"
    receipt = source.with_name("certify.stdout")
    h, rows, selected, _, digest = read_receipt(receipt)
    if (
        digest != case["native"]["receipt"]["sha256"]
        or sha256(source.read_bytes()).hexdigest() != case["source"]["sha256"]
    ):
        raise ValueError("input or receipt mismatch")
    slate = selected if args.selected else next(repack(rows))
    value, _, _ = packing(int(h["distinct_floor"]), rows, slate)
    text = "".join(
        " ".join(map(str, line)) + "\n"
        for line in plan(receipt, args.case, rows, slate, args.discover)
    )
    args.out.mkdir()
    (args.out / "repack.plan").write_text(text)
    print(
        args.case, "proposed", value, "terms", len(slate), "plan", sha256(text.encode()).hexdigest()
    )
    scripts = {
        "certify": f'topology_certify(S,{case["work"]},{case["bytes"]},{case["millis"]},"repack.plan")',
        "verify": f'topology_verify(S,"certify.stdout",120000000000,{case["bytes"]},120000)',
    }
    for k, command in scripts.items():
        (args.out / f"{k}.l3").write_text(f'load(S,"{source}"); {command};\n')
    if args.run:
        binary = root / "topology-certify.lD1gEaw1/release/larch3"
        if (
            sha256(binary.read_bytes()).hexdigest()
            != "7fdf260da3d87e74702f7ced561ac21c41fce3090cd184c8f01a0ca312aae93c"
        ):
            raise ValueError("binary mismatch")
        for k in scripts:
            with (args.out / f"{k}.stdout").open("wb") as stdout:
                subprocess.run(
                    [
                        binary,
                        "--workers",
                        "1",
                        "--script-mode",
                        "submission",
                        "--script",
                        f"{k}.l3",
                    ],
                    cwd=args.out,
                    stdout=stdout,
                    check=True,
                )
        result = (args.out / "verify.stdout").read_text()
        print(result)
        if "status=verified" not in result or "accepted=1" not in result:
            raise ValueError("native verification unresolved or rejected")


if __name__ == "__main__":
    main()
