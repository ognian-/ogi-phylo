"""Check integer obstructions on the exact historical and five-pass pricing banks."""

import argparse
import json
import tempfile
from pathlib import Path

import adapt_pack as pack
from flow_records import require


def read_vector(path):
    data = json.loads(path.read_bytes())
    point = {k if type(k) is int else tuple(k): v for k, v in data}
    require(len(point) == len(data), "repeated coordinate")
    return point


def verify(name, root, out):
    x, rows, _ = pack.bank.load(name, out)
    settings = [
        (
            "prior",
            pack.bank.PREVIOUS / "records-pool",
            root / "pack" / f"{name}-int.json",
        ),
        ("face", root / "face", root / "pack" / f"{name}-fix.json"),
    ]
    for label, bank, path in settings:
        active = rows.copy()
        pack.bank.add(active, json.loads((bank / name / "shapes.json").read_bytes()))
        point = read_vector(path)
        total = pack.prove_point(active, x.base, point)
        target = int(pack.bank.spec_for(name)["lower"])
        require(total >= target, "inconsistent bank or historical floor")
        print(
            name,
            label,
            len(active),
            total,
            "tight" if total == target else "open",
            flush=True,
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--cases", nargs="+", default=["d1", "d3", "d4"])
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as d:
        for name in args.cases:
            verify(name, args.root, Path(d))


if __name__ == "__main__":
    main()
