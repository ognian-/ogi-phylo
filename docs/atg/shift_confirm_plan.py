"""Prespecify a separate validation cohort for immediate limited paths jobs."""

import argparse
from pathlib import Path

from frontier_actions import digest, read, require, write

PLAN = {
    "seed": 7719315,
    "n": 64,
    "sample": "Every fixed hold founder at job four, then one wide proposal using the previous release. Run each schedule on its own copy of this admission.",
    "schedules": {
        "ordinary": [5, 500000000],
        "one": [0, 1000000],
        "five": [0, 5000000],
    },
    "settings": "Same as the initial study. Four rounds x two jobs, seed 788039, 3 million fresh proof work per suffix, 120 million verification per attempt.",
    "primary": "Compare ordinary minus one million immediate final checked score at eight jobs for all 64 matched founders and report total native work for both. Whole-founder percentile interval, 5000 resamples seed 2783.",
    "budget": "Also compare completed prefixes at 64 million native work per founder, counting acquisition of hold, wide admission, bootstrap and internal verification. Include secondary 16 million and 256 million envelopes. Fall back to the last fully affordable published checkpoint, including hold when wide is unaffordable. Record cases with no affordable checkpoint. Charge and report full execution separately. These comparisons are retrospective.",
    "secondary": "Five million versus ordinary, path and repair stops, numbers of verified offers, check actual per-job charge against cap. Live proof coverage, then independent 3 million production and 500 million verification per terminal outside the schedule cost. No reuse of another owner's proof.",
}


def seal(q):
    root = q / "policy"
    root.mkdir(exist_ok=True, parents=True)
    file = root / "plan.json"
    rec = {**PLAN, "script_sha256": digest(Path(__file__))}
    if not file.exists():
        write(file, rec)
    require(read(file) == rec, "changed validation protocol")
    print(digest(file))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    seal(cli.parse_args().archive.resolve())
