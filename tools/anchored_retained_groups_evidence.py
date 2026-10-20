#!/usr/bin/env python3
"""Bounded grouped-trajectory proofs built on the independent retained model."""
import copy

from anchored_retained_session_evidence import (TRIAL_FIELDS as SESSION_TRIAL_FIELDS,
    WAVE_FIELDS as SESSION_WAVE_FIELDS, begin_trajectory, journal_text, replay_wave, sample_prefix)
import benchmark_retained_spr as retained

TRIAL_FIELDS = (*SESSION_TRIAL_FIELDS, "group", "trajectory_wave", "physical_slot")
WAVE_FIELDS = (*SESSION_WAVE_FIELDS, "group", "trajectory_wave")


def trajectory_ids(recipe, group=None):
    first = recipe["start"] + (group * recipe["width"] if group is not None else 0)
    count = recipe["width"] if group is not None else recipe["groups"] * recipe["width"]
    return range(first, first + count)


def steps(recipe):
    for group in range(recipe["groups"]):
        for local in range(recipe["waves"]):
            yield group * recipe["waves"] + local, group, local


def publication_requested(recipe, local):
    stride = recipe.get("publication_stride", 1)
    if not isinstance(stride, int) or not 1 <= stride <= recipe["waves"]:
        raise ValueError("publication stride must be within the planned trajectory")
    return (local + 1) % stride == 0 or local + 1 == recipe["waves"]


def publications(recipe):
    return recipe["count"] * sum(publication_requested(recipe, local) for local in range(recipe["waves"]))


def trial_rows(values, recipe, wave, logical):
    group, local = divmod(wave, recipe["waves"])
    prefix = sample_prefix(0, wave, logical)
    return [{"wave": wave, "id": logical, "trial": trial,
        **{field: int(values[f"{prefix}trial_{trial}_{field}"]) for field in retained.TRIAL_FIELDS},
        "group": group, "trajectory_wave": local, "physical_slot": logical - recipe["start"] - group * recipe["width"]}
        for trial in range(1, recipe["trials"] + 1)]


def all_trials(values, recipe):
    return [row for wave, group, _ in steps(recipe) for logical in trajectory_ids(recipe, group)
        for row in trial_rows(values, recipe, wave, logical)]


def all_waves(values, recipe):
    result = []; merged = 1
    for wave, group, local in steps(recipe):
        prefixes = [sample_prefix(0, wave, logical) for logical in trajectory_ids(recipe, group)]
        result.append({"wave": wave, "generation": recipe["generation"],
            "first_trajectory": recipe["start"] + group * recipe["width"], "trajectory_count": recipe["width"],
            "valid_trials": recipe["width"] * recipe["trials"],
            "query_count": recipe["width"] * (recipe["trials"] + 1),
            **{name: sum(int(values[prefix + name]) for prefix in prefixes) for name in ("accepted", "ties", "worse")},
            "merge_graphs_before": merged,
            "merge_graphs_after": merged + (recipe["width"] if publication_requested(recipe, local) else 0),
            "group": group, "trajectory_wave": local})
        merged = result[-1]["merge_graphs_after"]
    return result


def replay_group_wave(trajectory, rows, values, prefix, logical, wave, recipe, tiny=False):
    """Replay local continuation while retaining the actual global event identity."""
    group, local = divmod(wave, recipe["waves"])
    slot = logical - recipe["start"] - group * recipe["width"]
    if not 0 <= slot < recipe["width"] or any((row["wave"], row["group"], row["trajectory_wave"], row["physical_slot"])
            != (wave, group, local, slot) for row in rows):
        raise ValueError("group/global-wave/local-wave/physical-slot identity differs")
    result = replay_wave(trajectory, [{**row, "wave": local} for row in rows], values, prefix,
        logical, local, recipe, tiny)
    return {**result, "wave": wave, "group": group, "trajectory_wave": local, "physical_slot": slot}


def root_geometry(clades, roots, recipe):
    """Only selected bounded sparse clades; global topology was packed by source_clades."""
    details = []
    union_leaves, union_nodes = set(), set()
    for root in roots:
        source = clades[root]
        nodes = set(source["node_map"][1:])
        parents = {edge[2] for edge in source["payloads"].values()}
        leaves = nodes - parents
        sites = set(source["boundary"])
        for node in leaves:
            sites.update(source["genomes"][node])
        if len(nodes) + 1 > recipe["max_nodes"] or not 3 <= len(leaves) <= recipe["max_leaves"]:
            raise ValueError("selected root is not a bounded eligible attached SPR clade")
        union_nodes.update(nodes); union_leaves.update(leaves)
        details.append({"root": root, "parent": source["parent"], "edge": source["edge"],
            "preorder_begin": source["begin"], "preorder_end": source["end"],
            "local_nodes": len(nodes) + 1, "leaves": len(leaves), "direct_active_sites": len(sites),
            "boundary_entries": len(source["boundary"])})
    nested = [[i, j] for i, first in enumerate(details) for j, second in enumerate(details)
        if i < j and first["root"] != second["root"] and (
            first["preorder_begin"] <= second["preorder_begin"] < first["preorder_end"] or
            second["preorder_begin"] <= first["preorder_begin"] < second["preorder_end"])]
    return {"roots": details, "unique_roots": len(set(roots)), "unique_clade_nodes": len(union_nodes),
        "unique_clade_leaves": len(union_leaves), "nested_root_index_pairs": nested,
        "coverage_policy": "union of selected original source leaves; repeated roots and four waves do not multiply coverage"}


class AssignmentCache:
    """Exact-content proof reuse, never a path/digest/scalar-only shortcut."""
    def __init__(self):
        self.proofs = {}
        self.obligations = self.executions = self.reuses = 0

    def check(self, working, assigned, boundary, score, ua_score, tiny, checker):
        key = (working.read_bytes(), assigned.read_bytes(), tuple(sorted(boundary.items())), score, ua_score, tiny)
        self.obligations += 1
        reused = key in self.proofs
        if reused:
            self.reuses += 1
        else:
            self.proofs[key] = checker(working, assigned, boundary, score, ua_score, tiny)
            self.executions += 1
        return copy.deepcopy(self.proofs[key]), reused

    def statistics(self):
        return {"chosen_assignment_obligations": self.obligations,
            "unique_chosen_assignment_dp_executions": self.executions,
            "exact_content_chosen_assignment_reuses": self.reuses,
            "key": "full working bytes, full assigned bytes, sorted boundary, score, UA score, tiny flag"}
