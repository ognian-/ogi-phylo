"""Reissue matched 3M/500M certificates for each physical owner of the current panel."""

import argparse
from pathlib import Path
from unittest.mock import patch

import memory_panel_proofs as proof
from active_panel_plan import install
from construct_panel_donors import seal
from geo_actions import affinity


def main(u, cpus, terminal, check):
    def commit(file, paths, flag):
        seal(
            file,
            [*paths, Path(__file__), Path(__file__).with_name("active_panel_plan.py")],
            flag,
        )

    with patch.multiple(proof, install=install, seal=commit):
        proof.main(u, cpus, terminal, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--final", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.final, args.check)
