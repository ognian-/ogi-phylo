"""Exploratory audit of every raw vs resolvent nomination disagreement."""

import argparse
import sys
from pathlib import Path

import frontier_trials as ft
import geo_panel as ep
from construct_panel_donors import lanes
from construct_spectral import ARMS, SEED, shape_id
from construct_spectral_grade import extract
from construct_spectral_graph import Landscape
from construct_spectral_nominate import measure
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from phase_tie_repair import snapshot


def main(q, cpus, check):
    sys.path.insert(0, str(ft.TESTS))
    import repl  # noqa: F401

    root = q / "spectral"
    freeze = read(root / "freeze.json")
    ep.require_pins(root, freeze["files"])
    ep.require_pins(ep.SOURCE, freeze["source"])
    ep.require_pins(q, freeze["inputs"])
    install = q / "final/install"
    rows = extract(
        root / "predictions.tsv", ("case", "candidate_id", "method", "model")
    )
    donors = extract(q / "panel/donors.tsv", ("case", "candidate_id", "mode"))
    tasks = {}
    aliases = {}
    for key, donor in donors.items():
        case, action, arm = key
        if arm not in ARMS:
            continue
        direct = rows[(*key, "raw")]
        spectral = rows[(*key, "spectral")]
        if direct["chosen"] == spectral["chosen"]:
            continue
        label = (case, action, direct["donor"])
        aliases.setdefault(label, []).append(arm)
        if label in tasks:
            continue
        t, _, cost = snapshot(Path(donor["donor"]))
        require(shape_id(t) == label[2], "wrong donor")
        graph = Landscape(ft.data(f"literal-{SEED}/{case}"))
        selected = graph.features(t)[0]
        known = {r["donor"] for r in rows.values() if r["case"] == case}
        pair = []
        for model in ("raw", "spectral"):
            _, tree, gain = selected[model]
            locked = rows[(*key, model)]
            require(
                shape_id(tree) == locked["chosen"]
                and gain == int(locked["chosen_gain"]),
                "nomination drift",
            )
            pair.append(
                {
                    "case": case,
                    "candidate_id": action,
                    "tree": tree,
                    "cost": cost - gain,
                    "shape": shape_id(tree),
                    "selection": model,
                    "outside_donor_menu": shape_id(tree) not in known,
                }
            )
        tasks[label] = (donor, pair)
    work = [(key, donor, r) for key, (donor, pair) in tasks.items() for r in pair]
    files = [
        root / "freeze.json",
        Path(__file__),
        Path(__file__).with_name("construct_spectral_nominate.py"),
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
    ]
    dest = root / "filter"
    lock = {
        "launch.json": ep.encode(
            {"inputs": {str(p): digest(p) for p in files}, "tasks": work}
        )
    }
    ep.publish(dest, lock, check or (dest / "launch.json").exists())

    def evaluate(task, cpu):
        label, donor, row = task
        outcome = measure(dest, install, [row], donor, cpu, check)
        outcome["seed_price"] = outcome.pop("wide")
        outcome["starting_arms"] = ",".join(aliases[label])
        return outcome

    results = lanes(work, cpus, evaluate)
    path = dest / "sensitivity.tsv"
    table(path, results, check=check or path.exists())
    print(len(results), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
