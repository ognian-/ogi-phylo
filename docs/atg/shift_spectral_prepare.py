"""Lock training histories and pre-decision features."""

import argparse
from pathlib import Path

import geo_panel as ep
from shift_spectral_data import held, training


def prepare(q, check):
    root = q / "spectral"
    inputs = {}
    rows = {"history": training(q, inputs), "held": held(q, inputs), "inputs": inputs}
    files = {"features.json": ep.encode(rows)}
    ep.publish(root, files, check)
    print(ep.sha(files["features.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    prepare(args.archive.resolve(), args.check)
