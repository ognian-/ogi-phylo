"""Generate and independently recheck candidate excesses on eight proof bases."""

import argparse
import csv
import json
import warnings
from collections import defaultdict
from fractions import Fraction
from pathlib import Path
from random import Random

import numpy as np
from scipy.optimize import LinearConstraint, milp
from scipy.sparse import coo_matrix

import adapt_pack
import hybrid
import hybrid_refine as hr
import next_conflict_residue
import residue
from flow_records import read, require, sha
from response_proof import check_identity, native, parse_tree, receipt

BASE = "atg-native-adapt.VO62Qkr5"
PIN = "1b6c984926f1f77621a1b2eb6b5e683f091518a7f8622158193623c9662b1eb4"
CASES = ("d1", "d3", "d4", "d2", "d6", "d7", "d8", "d10")


def specs(archive):
    path = Path(__file__).with_name("next_records_intervals.tsv")
    read(archive / BASE / "records/grade/intervals.tsv", PIN)
    return {
        r["case"]: r
        for r in csv.DictReader(read(path, PIN).decode().splitlines(), delimiter="\t")
        if int(r["gap"]) > 0
    }


def basis(archive, spec):
    folder = archive / spec["lower_owner"]
    source, proof = folder / "source.pb", folder / "proof.txt"
    read(source, spec["lower_source_file_sha256"])
    h, all_rows = receipt(read(proof, spec["lower_proof_sha256"]).decode())
    require(
        h["lower_bound"] == int(spec["lower"])
        and h["site_coordinate_base"] == 1
        and h["observations_sha256"] == spec["observations_sha256"]
        and h["reference_sha256"] == spec["reference_sha256"],
        "wrong receipt",
    )
    if h["proof_version"] == 5:
        *_, base, rows = next_conflict_residue.equations(archive, spec)
        kind = "stored-v5"
    else:
        require(h["proof_version"] in (2, 3), "unrecognized proof")
        base, rows = ordinary(source, proof, h, all_rows)
        kind = "ordinary-wbc"
    return h["sites"], base, rows, kind


def ordinary(source, proof, h, all_rows):
    """Project ordinary block bridges onto sites, taking occurrences zero."""
    graph = native(source)
    raw, *_ = parse_tree(graph)
    check_identity(h, raw, graph.reference, graph.reference_id)
    states = defaultdict(set)
    for sample in raw.values():
        for s, mask in sample:
            states[s].add(mask)
    ref = [1 << b"ACGT".index(v) for v in graph.reference.upper()]
    single = {s: len(a | {ref[s - 1]}) - 1 for s, a in states.items()}
    base = sum(single.values())
    require(len(ref) == h["sites"] and base == h["distinct_floor"], "singleton")
    _, weights, *_ = residue.read_receipt(proof)
    rows = {("w", i): row for i, row in weights.items() if row[1]}
    owners = defaultdict(list)
    for entry in all_rows["topology_certify_structural_site"]:
        owners[entry["block"]].append(entry["site"])
    surplus = {}
    for block in all_rows["topology_certify_structural_block"]:
        i = block["ordinal"]
        surplus[i] = block["lower"] - sum(single.get(s, 0) for s in owners[i])
        require(surplus[i] >= 0, "negative block surplus")
        rows["b", i] = dict.fromkeys(owners[i], 1), surplus[i]
    for i, clause in enumerate(all_rows["topology_certify_structural_clause"]):
        a, b = {}, Fraction(1)
        for side in ("left", "right"):
            k = clause[side]
            rate = Fraction(1, clause[side + "_debit"])
            a.update(dict.fromkeys(owners[k], rate))
            b += surplus[k] * rate
        rows["c", i] = a, b
    return base, rows


def groups(rows):
    by_column = defaultdict(list)
    for r, (a, _) in rows.items():
        for i, coeff in a.items():
            if type(i) is int:
                by_column[i].append((r, coeff))
    classes = defaultdict(list)
    for i in sorted(by_column):
        classes[tuple(by_column[i])].append(i)
    return list(classes.values())


def orbit(rows, point, seed, count):
    """Change supports and loads without changing *any* row evaluation."""
    classes = groups(rows)
    rng = Random(seed)
    yield point
    for j in range(1, count):
        q = {k: v for k, v in point.items() if type(k) is tuple}
        for sites in classes:
            mass = sum(point.get(i, 0) for i in sites)
            if not mass:
                continue
            order = rng.sample(sites, len(sites))
            size = max(1, len(order) >> (j % 4))
            price, rem = divmod(mass, size)
            for k, i in enumerate(order[:size]):
                if price or k < rem:
                    q[i] = price + int(k < rem)
        yield q


def sample(rows, goal, seed, count):
    """Constrain site mass exactly while varying a bounded objective."""
    columns = {}
    entries, lower = [], []
    for r, (a, b) in enumerate(rows.values()):
        scale = hr.scaled(a, b)
        lower.append(int(scale * b))
        for key, value in a.items():
            entries.append(
                (r, columns.setdefault(key, len(columns)), int(scale * value))
            )
    for k, c in columns.items():
        if type(k) is int:
            entries.append((len(lower), c, 1))
    i, j, v = zip(*entries, strict=True)
    m = coo_matrix((v, (i, j)), shape=(len(rows) + 1, len(columns))).tocsc()
    constraint = LinearConstraint(m, [*lower, goal], [*[np.inf] * len(lower), goal])
    rng = Random(seed)
    for _ in range(count):
        obj = [rng.random() if type(k) is int else 0 for k in columns]
        with warnings.catch_warnings():
            warnings.filterwarnings(
                "ignore",
                message="Unrecognized options detected.*",
                category=RuntimeWarning,
            )
            sol = milp(
                obj,
                integrality=1,
                constraints=constraint,
                options={"time_limit": 6, "mip_rel_gap": 0.1, "threads": 1},
            )
        if sol.x is not None:
            yield {k: round(sol.x[i]) for k, i in columns.items() if sol.x[i] > 0.5}
        else:
            print("No candidate", sol.message, flush=True)
            return


def decode(encoded):
    point = {}
    for key, v in encoded:
        if isinstance(key, list):
            require(len(key) == 2 and all(type(j) is int for j in key), "occurrence")
            key = tuple(key)
        else:
            require(type(key) is int, "site")
        require(key not in point, "duplicate coordinate")
        point[key] = v
    return point


def checked(sites, rows, base, lower, points):
    """Enforce exact arithmetic and reconstruct the native wire input."""
    domain = {k for a, _ in rows.values() for k in a}
    require(1 <= len(points) <= 64, "invalid panel count")
    result = []
    for p in points:
        require(p.keys() <= domain, "alien variable")
        require(adapt_pack.prove_point(rows, base, p) == lower, "wrong budget")
        x = [0] * sites
        for i, v in p.items():
            if type(i) is int:
                require(1 <= i <= sites and v < 1 << 32, "invalid cell")
                x[i - 1] = v
        require(x not in result, "duplicate site vector")
        result.append(x)
    text = [f"POINTS1 {len(points)} {sites}", *(" ".join(map(str, x)) for x in result)]
    return ("\n".join(text) + "\n").encode()


def generate(root, name, kind, rows, base, lower):
    seed = 7719312 + int(name[1:])
    if kind == "stored-v5":
        prior = root / BASE / "conflicts/ceiling" / (name + ".json")
        p = decode(json.loads(prior.read_bytes())["point"])
        return list(orbit(rows, p, seed, 16))
    return list(sample(rows, lower - base, seed, 16))


def run(root, out, spec, check=False):
    name = spec["case"]
    sites, base, rows, kind = basis(root, spec)
    lower = int(spec["lower"])
    meta = {
        "case": name,
        "sites": sites,
        "base": base,
        "lower": lower,
        "receipt": spec["lower_proof_sha256"],
        "kind": kind,
        "observations": spec["observations_sha256"],
        "reference": spec["reference_sha256"],
        "constraints": len(rows),
        "site_classes": len(groups(rows)),
    }
    proof = out / (name + ".json")
    native_path = out / (name + ".txt")
    if check:
        previous = json.loads(proof.read_bytes())
        points = list(map(decode, previous["points"]))
    else:
        points = generate(root, name, kind, rows, base, lower)
    dense = checked(sites, rows, base, lower, points)
    meta.update(count=len(points), file_sha256=sha(dense))
    if check:
        require(
            {k: v for k, v in previous.items() if k != "points"} == meta,
            "metadata mismatch",
        )
        require(native_path.read_bytes() == dense, "native projection mismatch")
    else:
        with proof.open("x") as f:
            json.dump({**meta, "points": [list(p.items()) for p in points]}, f)
            print(file=f)
        with native_path.open("xb") as f:
            f.write(dense)
    print(name, kind, lower, len(rows), len(points), sha(dense), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--archive", type=Path, default=hybrid.ARCHIVE)
    parser.add_argument("--cases", nargs="+", choices=CASES, default=CASES)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    records = specs(args.archive)
    for name in args.cases:
        run(args.archive, args.out, records[name], args.check)


if __name__ == "__main__":
    main()
