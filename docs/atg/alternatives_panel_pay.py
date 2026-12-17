"""One ordered portfolio charged to complete native publications and to whole calls."""

from functools import cache
from pathlib import Path

from bundles_panel_grade import order
from frontier_actions import read, require
from response_schedule_lock import tariff


@cache
def initial(path):
    receipt = read(path.parent.parent / "check.stdout")
    proof = max(
        (p for p in receipt["evidence"] if p["lower_bound"] is not None),
        key=lambda r: r["lower_bound"],
        default=None,
    )
    return (
        (proof["lower_bound"], str(path.parent / proof["dir"] / "proof.txt"))
        if proof
        else (0, "")
    )


def assemble(spec, lookup, menu, fit, prefix, suffix, components):
    """Make every call start, price publication, proof owner and end explicit."""
    case = spec["case"]
    path = Path(spec["snapshot"])
    lower, file = initial(path)
    require(lower == int(spec["floor"] or 0), "initial certificate")
    calls = []
    native = jobs = attempted = 0
    replay = solve = 0.0
    paid = 0
    for segment, arm in [("initial", "initial"), *order(prefix, suffix)]:
        if segment == "initial":
            r = spec
            part = {**components, "coordinate": 0}
            states = [
                {
                    "work": spec["work"],
                    "price": spec["admission"],
                    "lower": lower,
                    "snapshot": path.name,
                    "evidence": "",
                    "jobs": 0,
                }
            ]
            run = path.parent
        else:
            r, states = lookup[case, arm, segment]
            run = Path(r["folder"]) / "run"
            paid = menu + (fit if segment != "step0" else 0)
            part = {k: int(r[k]) for k in (*components, "coordinate")}
        require(sum(part.values()) == int(r["work"]), "invocation cost components")
        replay += float(r["check_cpu"])
        solve += float(r["solve_cpu"])
        checkpoints = []
        for state in states:
            proof = (
                file
                if segment == "initial"
                else (
                    str(run / state["evidence"] / "proof.txt")
                    if state["evidence"]
                    else ""
                )
            )
            at = native + int(state["work"])
            proposed = at + tariff(paid)
            checkpoints.append(
                {
                    "native": at,
                    "planned": proposed,
                    "full": proposed + tariff(round(replay * 1e9)),
                    "price": int(state["price"]),
                    "jobs": jobs + int(state["jobs"]),
                    "witness": str(run / state["snapshot"] / "witness.pb"),
                    "lower": int(state["lower"] or 0),
                    "proof": proof,
                    "arm": arm,
                    "segment": segment,
                }
            )
        native += int(r["work"])
        jobs += int(states[-1]["jobs"])
        require(checkpoints[-1]["native"] == native, "terminal charge")
        discarded = segment == "step0" and arm not in suffix
        if discarded:
            attempted += int(r["work"])
        calls.append(
            {
                "arm": arm,
                "segment": segment,
                "checkpoints": checkpoints,
                "discarded": discarded,
                "order": len(calls),
                "charges": part,
            }
        )
    totals = {
        k: sum(c["charges"][k] for c in calls) for k in (*components, "coordinate")
    }
    require(
        sum(totals.values()) == native and jobs == 2 * len(prefix) + 6 * len(suffix),
        "portfolio totals",
    )
    return calls, {
        "work": native,
        "jobs": jobs,
        "solve_cpu": solve,
        "check_cpu": replay,
        "menu_cpu": menu / 1e9,
        "model_cpu": fit / 1e9,
        "discarded": attempted,
        **totals,
    }


def settle(calls, start, limit, clock="native", hard=False):
    """A started call finishes. Hard sensitivity refuses the entire first over-budget call."""
    used = launched = published = jobs = n = 0
    score = kept = start
    witness = "source"
    lower = retained = 0
    proof = ""
    last = ""
    discarded = lost = 0
    sum_verify = 0
    for call in calls:
        end = call["checkpoints"][-1]
        if used >= limit or (hard and end[clock] > limit):
            break
        n += 1
        sum_verify += call["charges"]["verify_work"]
        if call["discarded"]:
            discarded += end[clock] - used
            lost += call["charges"]["proof_work"] + call["charges"]["verify_work"]
        used = end[clock]
        last = call["arm"] + "/" + call["segment"]
        launched = end["jobs"]
        for p in call["checkpoints"]:
            if p[clock] > limit:
                break
            published = p[clock]
            jobs = p["jobs"]
            if p["price"] < score or witness == "source":
                witness, score = p["witness"], p["price"]
            if p["lower"] > lower:
                proof, lower = p["proof"], p["lower"]
            if not call["discarded"]:
                kept = min(kept, p["price"])
                retained = max(retained, p["lower"])
    overrun = max(0, used - limit)
    require(
        lower <= score <= kept
        and retained <= lower
        and published <= min(limit, used)
        and jobs <= launched
        and (not hard or used == published)
        and bool(lower) == bool(proof),
        "unreconciled timed portfolio",
    )
    return {
        "score": score,
        "witness": witness,
        "lower": lower or "",
        "proof": proof,
        "jobs": jobs,
        "paid": published,
        "used": used,
        "calls": n,
        "launched": launched,
        "overrun": overrun,
        "last": last,
        "dropped": discarded,
        "dropped_proof": lost,
        "verify": sum_verify,
        "kept": kept,
        "retained": retained or "",
    }


def endpoints(calls, start, cap):
    limit = cap * 1_000_000
    result = {}
    for clock, tag in (
        ("native", "score"),
        ("planned", "planned"),
        ("full", "full"),
        ("hard", "hard"),
    ):
        hard = clock == "hard"
        d = settle(calls, start, limit, "native" if hard else clock, hard)
        label = f"{tag}{cap}"
        result[label] = d["score"]
        for k in ("jobs", "lower", "paid"):
            result[label + "_" + k] = d[k]
        if clock == "native" or hard:
            for k in (
                "used",
                "calls",
                "overrun",
                "launched",
                "last",
                "witness",
                "proof",
                "retained",
                "kept",
                "dropped",
                "dropped_proof",
                "verify",
            ):
                result[("hard_" if hard else "") + k + str(cap)] = d[k]
    require(
        result[f"score{cap}"] <= result[f"hard{cap}"]
        and (result[f"score{cap}_lower"] or 0) >= (result[f"hard{cap}_lower"] or 0),
        "whole-call credit is not nested",
    )
    return result
