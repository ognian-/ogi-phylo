"""Price subsets of the d1 union, preserving the original bank and old supports."""

import argparse
import json
from pathlib import Path
from types import SimpleNamespace

import construct_points as c
import construct_records_pack as records
import phase_points_residue as residues
from flow_records import require, sha


def run(root, name, out, binary):
    base, rows, decode = residues.restore(c.ROOT, name)
    folder = root / "points"
    hashes = json.loads((folder / "joint" / name / "inputs.json").read_bytes())
    for path, digest in hashes.items():
        require(sha((c.ROOT / path).read_bytes()) == digest, "input hash")
    native = root / "records" / name / "first" / "bank.txt"
    require(
        sha(native.read_bytes()) == sha((root / "pilot" / name / "bank1").read_bytes()),
        "pilot mismatch",
    )
    keys, _ = records.names(native)
    for k in keys:
        decode(*c.describe(k))
    baseline = rows.copy()
    pooled = {}
    deltas = []
    for path in sorted(hashes):
        if path.endswith("bank1"):
            continue
        entry = json.loads((c.ROOT / path).read_bytes())
        if "delta" in entry:
            deltas.append({decode(k, j): None for k, j in entry["delta"]})
        else:
            for k, j, _, __ in entry["terms"]:
                pooled[decode(k, j)] = None

    # Terms that occur only as zero-mass ingredients must accompany their cuts.
    def close(groups):
        keys = dict.fromkeys(k for group in groups for k in group)
        for k in list(keys):
            if k[0] == "g":
                keys.update(dict.fromkeys(t for t, _ in k[1][1]))
        return {k: rows[k] for k in keys}

    old = close([pooled])
    all_new = close(deltas)
    cases = {
        "native": {},
        "historical": old,
        "old-projections": {k: r for k, r in old.items() if k[0] == "q"},
        "old-incidences": {k: r for k, r in old.items() if k[0] == "m"},
        "old-primitive": {k: r for k, r in old.items() if k[0] != "g"},
        "old-cuts": close([[k for k in old if k[0] == "g"]]),
        "regenerated": all_new,
        "projections": {k: r for k, r in all_new.items() if k[0] == "q"},
        "cuts": close([[k for k in all_new if k[0] == "g"]]),
        "penultimate": old | close(deltas[:-1]),
        "union": old | all_new,
    }
    output = {}
    for tag, extra in cases.items():
        bank = baseline | extra
        z, m, _ = c.pack_lp(bank, base)
        obj = c.charge(bank, base, m)
        print(name, tag, len(bank), z, obj["bonus"], obj["endpoint"], flush=True)
        output[tag] = {"rows": len(bank), "packing": obj}
    require(bank == rows, "incomplete union")
    (out / name).mkdir()
    (out / name / "ablate.json").write_bytes(c.pack.encode(output))
    c.publish(
        SimpleNamespace(out=out, binary=binary), name, output["historical"]["packing"]
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--cases", nargs="+", default=["d1"])
    args = parser.parse_args()
    (args.out / "logs").mkdir(parents=True)
    for name in args.cases:
        run(
            args.root,
            name,
            args.out,
            args.binary or args.root / "final/install/bin/larch3",
        )
