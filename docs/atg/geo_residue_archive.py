"""Reconstruct selected mixed and weighted banks and screen finite cokernels."""

import argparse
import json
import time
from fractions import Fraction
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

import hybrid
import residue
from geo_residue import dot, free_form, quotient

HERE = Path(__file__).resolve().parent
WIDTH = "atg-ab.AcpRA1PF/new-extension/premise"
ALTERNATE = "atg-d-series.LJznLdHb/combined/d4"
PINS = {
    WIDTH: (
        "6dd3a0e3957272fe13bed834c1d9dfb432acba8d65909d01022c4fb01ebb5789",
        "9e37dc1c7c4cd1d3ea5e29ff02d1b0f005e030cb13a9b75cbb83d81ce47df66c",
    ),
    ALTERNATE: (
        "6f5903d8d0eff71d7b2f5fa2a87b223c4c14b94cf03d74a89fb0ccd9d1a7793f",
        "8d01b61a2e616528c10b84efb6aa9cea4a95dd26c331bd9a37e1528803634f24",
    ),
}


def alternate(root, path, out):
    """Supply the panel loader with separately pinned historical d4 receipts."""
    source, receipt = PINS[path]
    case = {
        "dataset": "d4",
        "staged_source": {"sha256": source},
        "native": {"receipt": {"sha256": receipt}},
    }
    with TemporaryDirectory(dir=out) as name:
        panel = Path(name) / "topology-native-port.XbBPZMJT/panel-private-qualified"
        panel.mkdir(parents=True)
        (panel / "d4").symlink_to((root / path).resolve(), target_is_directory=True)
        raw = json.dumps({"cases": [case]}).encode()
        (panel / "summary.json").write_bytes(raw)
        with patch.object(hybrid, "SUMMARY", sha256(raw).hexdigest()):
            return hybrid.Ledger("d4", Path(name))


def packing(x, path):
    record = json.loads(path.read_text())[x.name]
    val, prices, slacks, cols, b = hybrid.exact(x.base, x.decode(record["terms"]))
    assert val == Fraction(record["total"])
    return val, slacks + [(v, prices[k]) for k, v in cols.items()], b


def systems(root, out):
    for name in hybrid.PANEL:
        x = hybrid.Ledger(name, root)
        yield name, "mixed", packing(x, HERE / "hybrid.json")
        if name == "d3":
            yield name, "control", packing(x, HERE / "hybrid-control.json")
        folder = root / "topology-native-port.XbBPZMJT/panel-private-qualified" / name
        _h, rows, selected, banks, _ = residue.read_receipt(folder / "certify.stdout")
        if selected:
            yield name, "weighted", residue.packing(x.base, rows, selected)
        if banks:
            yield name, "average", residue.packing(x.base, rows, residue.average(banks))
    x = alternate(root, WIDTH, out)
    yield "d4", "width", packing(x, HERE / "d4-width.json")
    x = alternate(root, ALTERNATE, out)
    for path in sorted((root / "atg-d-series.LJznLdHb/extension").glob("*.json")):
        yield "d4", path.stem, packing(x, path)


def extract(root, out):
    for dataset, label, (total, cols, b) in systems(root, out):
        start = time.process_time()
        form = free_form(len(b), cols)
        diag = [(d, dot(row, b)) for d, row in form if d != 1]
        q = form[-1][0] if form else 1
        print(dataset, label, total, len(cols), len(b), diag[:5], len(diag), flush=True)
        data = {
            "dataset": dataset,
            "label": label,
            "total": str(total),
            "rows": len(b),
            "cols": len(cols),
            "smith": diag,
            "exponent": q,
        }
        if not q:
            # Rank deficient. Retain the joint quotient only for this bounded menu.
            q = 8 * 9 * 25 * 7
        if q:
            mod, target, paid = quotient(form, cols, b, q)
            data["group"] = mod
            data["b"] = target
            data["paid"] = [(key, str(v)) for key, v in paid]
        data["smith_and_projection_s"] = time.process_time() - start
        (out / f"{dataset}-{label}.json").write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--archive", type=Path, default=hybrid.ARCHIVE)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    extract(args.archive, args.out)
