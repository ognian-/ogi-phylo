"""Prespecify a matched restart experiment on the enrichment clock."""

import argparse
from pathlib import Path

from frontier_actions import digest, read, require, write

PLAN = {
    "seed": 7719314,
    "selection": "Every held founder's fixed hold action after four jobs. Give each a wide constructive proposal, comparing every arm from that same admission. Separate the subgroup flat over the first four jobs in ordinary. Keep all founders.",
    "arms": {"advance": 0, "ordinary": "native default", "delay": 7, "omit": "off"},
    "settings": {
        "seed": 788039,
        "rounds": 4,
        "slice_jobs": 2,
        "production": 3000000,
        "verification": 120000000,
    },
    "timing": "Position the paths job after the named number of jobs on every fresh generation after restart. Immediate eligibility contrasts with waiting and omission. Measure event realization independently from assignment. A lack of positive proposals remains an outcome.",
    "primary": "Verified ordinary minus advance terminal score on all 64 founders. Paired whole-founder percentile interval, 5000 resamples seed 2782. Other contrasts descriptive.",
    "secondary": "Trajectory, score gain after restart, proof coverage and change on paired verified endpoints, producer and total work, memory, CPU. Compare at common charged work using completed checkpoints. Match initial source, exact snapshot, search seed and nominal limits.",
    "locks": "Require spectral/freeze.json before intervention dispatch. Prior outcomes used only as historical evidence.",
}


def seal(q):
    root = q / "policy"
    root.mkdir(exist_ok=True)
    file = root / "plan.json"
    rec = {**PLAN, "script_sha256": digest(Path(__file__))}
    if not file.exists():
        write(file, rec)
    require(read(file) == rec, "changed protocol")
    print(digest(file))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    seal(cli.parse_args().archive.resolve())
