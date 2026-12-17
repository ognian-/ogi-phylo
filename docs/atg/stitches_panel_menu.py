"""Generate the prior locked paired controls on the new upstream founder panel."""

import argparse
import json
from pathlib import Path
from unittest.mock import patch

import bundles_paired as prior

SEED = 7719461


class Panel:
    """Keep new proposals beside the panel roster."""

    def __init__(self, archive):
        self.archive = archive

    def __truediv__(self, key):
        return self.archive / ("panel/paired" if key == "paired" else key)


def run(archive, check):
    root = archive / "panel/paired"
    base = archive.parent / "atg-repairs.F9LZ0XcE/panel/paired/plan.json"
    plan = {
        **json.loads(base.read_text()),
        "seed": SEED,
        "wrapper": prior.digest(Path(__file__)),
        "prior_plan": prior.digest(base),
    }
    file = root / "plan.json"
    if not check and not file.exists():
        root.mkdir(exist_ok=True)
        file.write_text(json.dumps(plan, sort_keys=True, indent=2) + "\n")
    prior.require(json.loads(file.read_text()) == plan, "generator changed")
    with patch.object(prior, "SEED", SEED):
        prior.run(Panel(archive), check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
