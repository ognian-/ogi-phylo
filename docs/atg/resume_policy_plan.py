"""Prespecify a matched online budget and checkpoint experiment."""

import argparse
from pathlib import Path

from frontier_actions import digest, read, require, write

PLAN = {
    "seed": 7719316,
    "n": 64,
    "selection": "Every new fixed hold founder at job four followed by a wide proposal. Keep unchanged and unsupported cases. Reuse exactly that paid checkpoint for every continuation.",
    "schedules": {
        "ordinary": [5, 500000000, 0],
        "one": [0, 1000000, 0],
        "five": [0, 5000000, 0],
        "resume": [0, 5000000, 1000000],
    },
    "jobs": 8,
    "slices": [1, 2],
    "search_seed": 788039,
    "budget": "Each suffix receives 64 million online native work after the common acquisition. Record both paid prefix costs separately and in total work. Account for publication, proof, verification and failed attempts. Report overruns and preserve interrupted cases. A fixed schedule uses no forecast. Separate targeted controls can probe tighter and larger limits.",
    "primary": "Compare ordinary minus resumable final checked tree with one-job checkpoints at the common suffix work allowance on all founders. Paired whole-founder percentile interval using 5000 resamples seed 2784. Compare resume versus fixed and one versus two separately.",
    "proof": "Retain independently checked tree and proof owners at each interruption. Report live lower coverage, verified gains and work separately from any terminal-only repricing.",
    "historical": "Keep d1 to d10 historical records as controls. Compare all policies and both checkpoint lengths on their original owners separately under a common allowance appropriate to their scale.",
}


def seal(q):
    root = q / "policy"
    root.mkdir(exist_ok=True, parents=True)
    file = root / "plan.json"
    rec = {**PLAN, "script_sha256": digest(Path(__file__))}
    if not file.exists():
        write(file, rec)
    require(read(file) == rec, "changed policy registration")
    print(digest(file))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    seal(cli.parse_args().archive.resolve())
