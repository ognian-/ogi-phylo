#!/usr/bin/env python3
"""Independent wave-continuation proofs, retaining frozen working ancestry.

The compact assigned output is never used as the next wave's input.  Replay
keeps the original sparse genomes, ordered active inventory and all appended
stable-ID tombstones across wave boundaries.  The existing independently tested
SPR model supplies the local edit/undo rules; this module supplies the session
continuation contract rather than calling the production session implementation.
"""
import copy
import csv
import io
from pathlib import Path

import benchmark_retained_spr as retained
from benchmark_sampling_session import require_ints
from scored_spr_evidence import draw, keyed_seed

TRIAL_FIELDS = ("wave", *retained.JOURNAL_FIELDS)
WAVE_FIELDS = ("wave", "generation", "first_trajectory", "trajectory_count", "valid_trials",
               "query_count", "accepted", "ties", "worse", "merge_graphs_before", "merge_graphs_after")


def journal_text(rows, fields):
    stream = io.StringIO(newline="")
    writer = csv.DictWriter(stream, fields, delimiter="\t", lineterminator="\n")
    writer.writeheader(); writer.writerows(rows)
    return stream.getvalue()


def read_journal(path, fields):
    with Path(path).open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != tuple(fields):
            raise ValueError("unknown retained-session journal grammar")
        rows = list(reader)
    if any(None in row or any(value is None for value in row.values()) for row in rows):
        raise ValueError("ragged retained-session journal")
    return [{key: int(value) for key, value in row.items()} for row in rows]


def epochs(execution, waves):
    """Every actual native epoch and every fully scored wave in that epoch."""
    if execution == "persistent":
        return [(0, tuple(range(waves)))]
    if execution == "fresh-prefix":
        return [(epoch, tuple(range(epoch + 1))) for epoch in range(waves)]
    raise ValueError("unknown retained-session execution policy")


def useful_epoch(execution, wave):
    return 0 if execution == "persistent" else wave


def sample_prefix(epoch, wave, logical):
    return f"epoch_{epoch}_wave_{wave}_sample_{logical}_"


def trial_rows(values, recipe, epoch, wave, logical):
    prefix = sample_prefix(epoch, wave, logical)
    return [{"wave": wave, "id": logical, "trial": trial,
             **{field: int(values[f"{prefix}trial_{trial}_{field}"]) for field in retained.TRIAL_FIELDS}}
            for trial in range(1, recipe["trials"] + 1)]


def useful_trials(values, recipe, execution):
    return [row for wave in range(recipe["waves"]) for logical in retained.logical_ids(recipe)
            for row in trial_rows(values, recipe, useful_epoch(execution, wave), wave, logical)]


def useful_waves(values, recipe, execution):
    result = []
    for wave in range(recipe["waves"]):
        epoch = useful_epoch(execution, wave)
        prefixes = [sample_prefix(epoch, wave, logical) for logical in retained.logical_ids(recipe)]
        result.append({"wave": wave, "generation": recipe["generation"], "first_trajectory": recipe["start"],
            "trajectory_count": recipe["count"], "valid_trials": recipe["count"] * recipe["trials"],
            "query_count": recipe["count"] * (recipe["trials"] + 1),
            **{name: sum(int(values[prefix + name]) for prefix in prefixes) for name in ("accepted", "ties", "worse")},
            "merge_graphs_before": 1 + wave * recipe["count"],
            "merge_graphs_after": 1 + (wave + 1) * recipe["count"]})
    return result


def begin_trajectory(initial, boundary):
    return {"state": retained.initial_state(initial, boundary), "rng": None, "score": None, "ua_score": None,
            "completed_waves": 0, "trials": 0, "accepted": 0, "ties": 0, "worse": 0, "invalid_proposals": 0}


def replay_wave(trajectory, rows, values, prefix, logical, wave, recipe, tiny=False):
    """Verify every pair draw and strict decision against the preceding owner.

    All comparisons use original scalar observations, including per-wave initial
    score/RNG/slots.  No normalized publication is substituted for frozen state.
    """
    if trajectory["completed_waves"] != wave or len(rows) != recipe["trials"]:
        raise ValueError("retained session wave order/trial coverage differs")
    state = trajectory["state"]
    rng = keyed_seed(recipe["spr_seed"], logical) if wave == 0 else trajectory["rng"]
    score, ua = int(values[prefix + "initial_score"]), int(values[prefix + "initial_ua_score"])
    require_ints(values, {prefix + "initial_rng_state": rng,
        prefix + "initial_node_slots": state["node_slots"], prefix + "initial_edge_slots": state["edge_slots"]})
    if wave and (score, ua) != (trajectory["score"], trajectory["ua_score"]):
        raise ValueError("wave baseline does not equal the preceding retained minimum")
    if tiny and (score, ua) != retained.tiny_score(state)[:2]:
        raise ValueError("wave initial score differs from independent tiny optimum")
    accepted = ties = worse = invalid = 0
    for ordinal, row in enumerate(rows, 1):
        if (row["wave"], row["id"], row["trial"], row["state_before"]) != (wave, logical, ordinal, rng):
            raise ValueError("session trajectory/wave/trial/RNG order differs")
        valid = False
        for attempt in range(1, recipe["attempts"] + 1):
            rng, first = draw(rng); rng, second = draw(rng)
            src = state["inventory"][first % len(state["inventory"])]
            dst = state["inventory"][second % len(state["inventory"])]
            if not retained.rejection(state, src, dst):
                valid = True; break
        if not valid or (row["attempts"], row["invalid_proposals"], row["state_after"], row["src"], row["dst"]) != (
                attempt, attempt - 1, rng, src, dst):
            raise ValueError("complete continued active-inventory RNG/rejection replay differs")
        if (row["incumbent_score"], row["incumbent_ua_score"]) != (score, ua):
            raise ValueError("session trial incumbent differs from preceding retained minimum")
        preimage = {key: copy.deepcopy(state[key]) for key in ("active", "inventory", "children", "edges")}
        edit = retained.apply_trial(state, src, dst)
        if any(row[key] != item for key, item in edit.items()):
            raise ValueError("continued SPR endpoints/suppression/stable appended IDs differ")
        if (row["node_slots"], row["edge_slots"], row["candidate_nodes"], row["candidate_edges"]) != (
                state["node_slots"], state["edge_slots"], len(state["active"]), len(state["edges"])):
            raise ValueError("continued candidate active topology/tombstone slots differ")
        candidate = row["candidate_score"], row["candidate_ua_score"]
        if tiny and candidate != retained.tiny_score(state)[:2]:
            raise ValueError("session candidate score differs from independent tiny optimum")
        improves = candidate[0] < score
        if row["accepted"] != int(improves):
            raise ValueError("session strict improvement / incumbent-on-tie decision differs")
        invalid += attempt - 1
        if improves:
            score, ua = candidate; accepted += 1
        else:
            ties += int(candidate[0] == score); worse += int(candidate[0] > score)
            for key, item in preimage.items():
                state[key] = item
        if (row["retained_nodes"], row["retained_edges"]) != (len(state["active"]), len(state["edges"])):
            raise ValueError("session rollback did not preserve exact active topology")
    require_ints(values, {prefix + "final_score": score, prefix + "final_ua_score": ua,
        prefix + "final_rng_state": rng, prefix + "completed_trials": recipe["trials"],
        prefix + "accepted": accepted, prefix + "ties": ties, prefix + "worse": worse,
        prefix + "node_slots": state["node_slots"], prefix + "edge_slots": state["edge_slots"],
        prefix + "retained_nodes": len(state["active"]), prefix + "retained_edges": len(state["edges"])})
    trajectory.update(rng=rng, score=score, ua_score=ua, completed_waves=wave + 1)
    for key, amount in (("trials", len(rows)), ("accepted", accepted), ("ties", ties), ("worse", worse), ("invalid_proposals", invalid)):
        trajectory[key] += amount
    return {"logical_id": logical, "wave": wave, "trials": len(rows), "accepted": accepted,
        "ties": ties, "worse": worse, "invalid_proposals": invalid,
        "final_score": score, "final_ua_score": ua, "final_rng_state": rng,
        "node_slots": state["node_slots"], "edge_slots": state["edge_slots"],
        "status": "exact_continued_rng_ordered_inventory_frozen_genomes_tombstones_and_tiny_sankoff" if tiny else
                  "exact_continued_rng_ordered_inventory_frozen_genomes_tombstones_and_control_scores"}
