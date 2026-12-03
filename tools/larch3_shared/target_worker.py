"""Private exact SPR batches inside a checked target's TREE carrier."""

import math
from pathlib import Path

from .worker import _run, _save_result, _score, quote, tagged


def search_target(binary, tree, directory, *, carrier, cpus, seed, seconds,
                  radius=2, max_radius=16, min_radius=0, source_batch=512, tail=9):
    if (type(carrier) is not int or not 0 <= carrier < (1 << 64) - 1 or min_radius != 0 or
            not math.isfinite(seconds) or not math.isfinite(tail) or seconds <= 0 or tail < 0 or
            not 1 <= radius <= max_radius or source_batch < 1):
        raise ValueError("invalid regional SPR geometry or allowance")
    tree = Path(tree).resolve(strict=True)
    millis = max(1, round(seconds * 1000))
    commands = [f"load(input,{quote(tree)});",
                f"spr_checkpoint(owner,input,scan({radius},1000000000,256,1),retain(256,0,{millis}));",
                'save(owner,"witness.pb");']
    options = {"spr-engine": "grammar", "spr-region-root": carrier,
               "spr-max-radius": max_radius, "spr-source-batch": source_batch, "spr-optimizer-passes": 16,
               "spr-pairs": 1_000_000_000, "spr-numeric-work": 1_000_000_000_000,
               "spr-publication-work": 1_000_000_000_000, "spr-neutral-seed": seed,
               "spr-neutral-pulses": 4, "spr-neutral-steps": 64, "spr-neutral-pairs": 100_000_000,
               "spr-neutral-cohort-reuse": "on", "spr-wide-regions": "on", "spr-new-graft-tail": "on",
               "spr-ancestor-targets": "on", "spr-normalize-zero": "off"}
    result, output = _run(binary, tree, directory, cpus=cpus, seconds=seconds + tail, commands=commands,
                          options=options, kind="regional_spr", output="witness.pb")
    row = tagged(output, "spr_checkpoint owner")
    result["optimizer"] = row
    result["target_carrier"] = carrier
    result["scope"] = "fixed_exterior_regional"
    if result["status"] == "complete":
        if (row.get("regional") == row.get("published") == row.get("verified") == row.get("score_known") == 1 and
                row.get("initial_region_root") == carrier and row.get("region_leaves", 0) > 1 and
                row.get("score") == row.get("verified_score") and row.get("ua_score") == row.get("verified_ua_score")):
            result["score"] = _score(row.get("score"), row.get("ua_score"))
        else:
            result.update(status="unverified", witness=None)
    return _save_result(directory, result)
