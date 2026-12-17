"""Frozen two-decision producer and optional donor controller for raw founders."""

from math import isfinite


def choose(state):
    """Decide on a fresh two-job menu using only already settled observations.

    The transferred hybrid models were learned after hold + wide. Require
    positive upside after a one-point charge for likely loss of a donor's
    novel material. Value a late admission only after a stalled second job.
    """
    t = state["stage"]
    jobs = state["history"]
    if t not in (0, 2) or len(jobs) != t:
        raise ValueError("expected initial state or two settled jobs")
    plans = {}
    for r in state["forecasts"]:
        if r["case"] != state["case"]:
            raise ValueError("foreign founder")
        if r["method"] != "hybrid" or r["schedule"] not in ("early1", "early5"):
            continue
        if r["schedule"] in plans:
            raise ValueError("duplicate hybrid forecast")
        gain = float(r["gain"])
        keep, win, use = (float(r[k]) for k in ("protect", "p_win", "p_reply"))
        if not isfinite(gain) or not all(0 <= p <= 1 for p in (keep, win, use)):
            raise ValueError("invalid forecast")
        # A structural opportunity can survive directly or as a reply.
        margin = gain - (1 - keep) * (1 - use)
        parent = r["parent"]
        if parent == "ordinary" or margin <= 0 or win < 0.25:
            parent = None
        plans[r["schedule"]] = (margin if parent else 0.0, parent)
    if set(plans) != {"early1", "early5"}:
        raise ValueError("missing hybrid forecast")
    if t == 0:
        # The more expensive opening is the prior baseline. Shorten it
        # only with a full point of predicted additional donor benefit.
        small, large = plans["early1"], plans["early5"]
        if small[0] > large[0] + 1:
            return 0, 1_000_000, small[1]
        return 0, 5_000_000, large[1]

    # Reconstruct the individual responses rather than attributing
    # a two-job gain to the first path.
    ends = [int(jobs[1]["input_TOTAL"]), int(state["score"])]
    gains = [int(j["input_TOTAL"]) - end for j, end in zip(jobs, ends, strict=True)]
    if min(gains) < 0:
        raise ValueError("nonmonotone grammar")
    stalled = gains[1] == 0
    candidate = plans["early5"][1] if stalled and not state["previous"] else None
    if candidate:
        return 0, 5_000_000, candidate
    if jobs[-1]["kind"] == "paths" and gains[1] >= 2:
        # Strong repeated path responses. Give pure one reserved visit,
        # then a short path if the ordinary head has not reset the menu.
        return 1, 1_000_000, None
    if not any(j["kind"] == "paths" and g for j, g in zip(jobs, gains, strict=True)):
        # No productive path yet. Let other producers move the grammar.
        return 5, 1_000_000, None
    return 0, 5_000_000, None
