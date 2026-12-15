"""Frozen synthetic donor comparison. Generate the entire panel before grading."""

import argparse
import csv
import hashlib
import json
import sys
from pathlib import Path
from random import Random

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests/topology_certify"))
from joint_cli import invoke
from repl import load_fixture, require
from root_repair import Oracle, ordered

SEED, COUNT = 74219053, 96


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def generate(i):
    rng = Random(SEED + i)
    n = 2 + i % 2
    mode = "iid" if i % 4 < 2 else "noisy"
    names = [f"leaf-{j:02}" for j in range(3 * (8 - n))]
    rng.shuffle(names)
    groups = [names[j : j + 3] for j in range(0, len(names), 3)]
    trees = [[] for _ in range(n)]
    for a, b, c in groups:
        options = [((a, b), c), ((a, c), b), ((b, c), a)]
        rng.shuffle(options)
        for t, option in zip(trees, options):
            t.append(option)
    for j, forest in enumerate(trees):
        while len(forest) > 1:
            rng.shuffle(forest)
            k = rng.randint(2, min(len(forest), 4))
            forest[:k] = [tuple(forest[:k])]
        trees[j] = forest[0]

    alphabet = "ACGT"[: 2 + (i // 4) % 3]
    rows = {name: "" for name in names}
    reference = ""
    if mode == "noisy":
        for group in groups:
            pair = rng.sample(group, 2)
            ref, alt = rng.sample(alphabet, 2)
            weight = rng.randint(1, 2)
            reference += ref * weight
            for name in rows:
                rows[name] += (alt if name in pair else ref) * weight
    for _ in range(6 if mode == "iid" else 2):
        reference += rng.choice(alphabet)
        for name in rows:
            rows[name] += rng.choice(alphabet)
    return {
        "id": i,
        "mode": mode,
        "trees": trees,
        "reference": reference,
        "leaves": rows,
    }


def grade(case, out, binary):
    folder = out / f"{case['id']:03}"
    folder.mkdir()
    trees = case["trees"]
    leaves = {n: s.encode() for n, s in case["leaves"].items()}
    reference = case["reference"].encode()
    files = [
        load_fixture(folder / f"{i}.pb", reference, leaves, [t])
        for i, t in enumerate(trees)
    ]
    oracle = Oracle(trees, leaves, reference)
    costs = list(oracle.prices.values())

    def limit(k):
        return min(s for _, marks, s, _ in costs if len(marks) <= k)

    base = oracle.baseline
    row = {
        "id": case["id"],
        "trees": len(trees),
        "mode": case["mode"],
        "parses": len(costs),
        "marks": oracle.counts[1],
        "source": oracle.prices[ordered(trees[0])][2],
        "donor": min(oracle.prices[ordered(t)][2] for t in trees),
        "baseline": base,
        "best1": limit(1),
        "best2": limit(2),
        "best4": limit(4),
        "best": oracle.best,
        "optimal_trees": sum(s == oracle.best for _, _, s, _ in costs),
    }
    for degree, arm in enumerate(("exchange", "d1", "d2")):
        dest = folder / arm
        command = [
            binary,
            "joint",
            "--root-repair" if degree else "--root-exchange",
            "--source",
            files[0],
            "--out",
            dest,
            "--seconds",
            "30",
            "--memory-mib",
            "1024",
            "--root-work",
            "60000000000",
        ]
        for path in files[1:]:
            command.extend(["--donor", path])
        if degree:
            command.extend(
                [
                    "--root-degree",
                    str(degree),
                    "--root-contacts",
                    "4",
                    "--root-trials",
                    "512",
                    "--root-combinations",
                    "1000000",
                ]
            )
        invoke(command, folder, 0)
        result = json.loads((dest / "RESULT.json").read_bytes())
        require(result["verified"] and result["scope"] == "witness_only", result)
        witness = oracle.witness(dest / "witness.pb", leaves, reference, result)
        row[arm] = result["total"]
        row[arm + "_work"] = result["work"]
        if not degree:
            require(row[arm] == oracle.best, result)
            continue
        offers = oracle.trace(dest / "trace.json", result, witness, degree, 4, 512)
        priced = [x for x in offers if x["total"] is not None]
        stats = {
            "offers": len(offers),
            "rejected": len(offers) - len(priced),
            "truncated": int(result["truncated"]),
            "optimistic": sum(x["forecast"] < x["total"] for x in priced),
            "pessimistic": sum(x["forecast"] > x["total"] for x in priced),
            "false_gain": sum(x["total"] >= base for x in priced),
            "fallback": int(result["exact_row"] is not None),
        }
        row.update({arm + "_" + k: v for k, v in stats.items()})
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    out = args.out.resolve()
    out.mkdir()
    cases = [generate(i) for i in range(COUNT)]
    paths = [
        Path(__file__).resolve(),
        *[
            ROOT / "tests/topology_certify" / f"{name}.py"
            for name in ["root_repair", "repl", "replay", "joint_cli"]
        ],
    ]
    plan = {
        "seed": SEED,
        "count": COUNT,
        "python": sys.version,
        "binary_sha256": digest(binary),
        "code": {str(p.relative_to(ROOT)): digest(p) for p in paths},
        "cases": cases,
    }
    (out / "PLAN.json").write_text(json.dumps(plan, sort_keys=True, indent=1) + "\n")
    with (out / "table.tsv").open("x", newline="") as stream:
        for i, case in enumerate(cases):
            row = grade(case, out, binary)
            if not i:
                writer = csv.DictWriter(
                    stream, fieldnames=row, delimiter="\t", lineterminator="\n"
                )
                writer.writeheader()
            writer.writerow(row)
            stream.flush()
    require(digest(binary) == plan["binary_sha256"], "binary changed")
    print(f"{COUNT} exhaustive comparisons passed")


if __name__ == "__main__":
    main()
