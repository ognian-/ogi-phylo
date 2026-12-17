"""Cross strong branching and working-set eviction under a common LP pivot allowance."""

import argparse
import json
from pathlib import Path
from types import SimpleNamespace

import preserve_branch as br
from construct_records import encode, require


def trial(root, bank, data, seed, name, probes, keep, pivots, seconds):
    args = SimpleNamespace(
        root=root,
        name=name,
        probes=probes,
        seconds=seconds,
        keep=keep,
        pivots=pivots,
        near=True,
        rounds=3,
        batch=32,
        target=624,
        cached=False,
    )
    tree = br.search(args, bank, data, seed)
    stats = json.loads((root / (name + ".stats")).read_bytes())
    summary = stats["counts"]
    summary.update(
        probes=probes,
        keep=keep,
        elapsed=stats["clock"][-1]["t"] if stats["clock"] else 0.0,
    )
    if tree is None:
        summary["status"] = "unresolved"
    else:
        leaves = br.bi.assess(bank, 624, tree)
        output = encode(tree)
        (root / (name + ".json")).write_bytes(output)
        summary.update(
            status="complete",
            bound=min(x["n"] for x in leaves),
            rows=len(br.bi.terms(tree)),
            leaf_count=len(leaves),
        )
    print("summary", name, summary, flush=True)
    return summary


def controls(root, prefix, seed_path, pivots, seconds):
    bank, _, _, data = br.bi.problem(root, prefix)
    seed = br.banks.decode(seed_path.read_bytes(), b"POINTS2")[0]
    require(len(bank.rhs) == 391632, "expected U6")
    summary = {}
    for probes, keep in [(6, 470), (1, 470), (6, len(bank.rhs)), (1, len(bank.rhs))]:
        name = f"u6-{probes}-{keep}"
        summary[name] = trial(
            root, bank, data, seed, name, probes, keep, pivots, seconds
        )
        (root / "controls.json").write_bytes(encode(summary))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("seed_path", type=Path)
    cli.add_argument("--pivots", type=int, default=105000)
    cli.add_argument("--seconds", type=float, default=80)
    controls(**vars(cli.parse_args()))
