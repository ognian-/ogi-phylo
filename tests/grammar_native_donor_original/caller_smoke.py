#!/usr/bin/env python3
"""Three finite public-only donor-generation CLI controls; retain failure artifacts."""
import argparse
from pathlib import Path
import shutil
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "grammar_native_port_original"))
from caller_smoke import integer, one, read_report, require, run

MAX = (1 << 64) - 1
FIXED, DIRECTED = "fixed_four_demand", "directed_donors"
BASE_FIELDS = ("parent", "clade", "root", "nested_edge", "variant", "second_nested_edge", "topology")
DONOR_FIELDS = ("donor0_parent", "donor0_clade", "donor1_parent", "donor1_clade")
ROLES = {"source", "witness", "baseline", "base_chart", "repair_chart", "outside", "candidate0", "candidate1",
         "query", "metadata", "witness_preparation", "local_graph", "local_chart", "local_scratch", "raw", "assigned",
         "verification", "writer", "patch_preparation", "profile_bank", "response_novelty"}
EXTRA = {"patch_preparation", "profile_bank", "response_novelty"}


def typed(row, *keys):
    require(all(integer(row.get(k)) and row[k] <= MAX for k in keys), "uint64 fields", keys, row)


def bools(row, *keys):
    require(all(type(row.get(k)) is bool for k in keys), "boolean fields", keys, row)


def records(rows, kind):
    return [r for r in rows if r["kind"] == kind]


def split(rows, names):
    common, arms, active = [], {}, None
    for row in rows:
        if row["kind"] == "arm_begin":
            name = row.get("arm")
            require(active is None and name in names and name not in arms, "unique sequential arm", row)
            active = name
            arms[name] = [row]
        elif row["kind"] == "arm_end":
            require(active == row.get("arm"), "matching arm end", row)
            arms[active].append(row)
            active = None
        elif active is not None:
            require("arm" not in row or row["arm"] == active, "borrowed arm scope", row)
            arms[active].append(row)
        elif row.get("arm") in arms:
            arms[row["arm"]].append(row)
        else:
            common.append(row)
    require(active is None and set(arms) == set(names), "complete arm markers", arms.keys())
    return common, arms


def group_map(rows):
    result = {}
    for r in records(rows, "family_group"):
        typed(r, "parent", "clade", "leaf_mask")
        key = (r["parent"], r["clade"])
        require(key not in result and r["leaf_mask"] > 0, "exact unique public group", r)
        result[key] = r["leaf_mask"]
    return result


def common_checks(rows, mode, bank, work):
    baseline = one(rows, "baseline_witness")
    require(baseline.get("total") == 3 and baseline.get("whole_verified") is True
            and baseline.get("original_observations_verified") is True, "verified original member3", baseline)
    port = one(rows, "selected_port")
    typed(port, "parent", "clade", "source_root", "witness_carrier", "leaves", "outside_rows", "raw_recipes")
    require((port["parent"], port["clade"], port["source_root"], port["leaves"]) == (1, 0, 2, 8)
            and port["outside_rows"] >= 1 and port["raw_recipes"] == 30
            and port.get("trial_admission") is True and port.get("source_constructed") is False
            and port.get("score_read") is False, "selected actual proper port, structural eligibility only", port)
    matched = [r for r in records(rows, "port_match")
               if (r.get("parent"), r.get("clade"), r.get("carrier")) ==
               (port["parent"], port["clade"], port["witness_carrier"])]
    require(len(matched) == 1, "selected Source port joins its W displayed-clade match", port, matched)
    typed(matched[0], "parent", "clade", "carrier", "work", "error")
    require(matched[0].get("matched") is True and matched[0]["error"] == 0,
            "actual displayed proper eight-leaf port", port, matched[0])
    p = one(rows, "admission_policy")
    typed(p, "max_admissions", "max_exploratory", "max_rounds", "raw_count", "selection_work", "selection_soft_ns",
          "refresh_work", "arm_work", "arm_soft_ns", "max_preparation_attempts", "copy_max_rows",
          "function_storage_limit_bytes", "publication_work_reserve", "novelty_work_reserve")
    require(p.get("mode") == mode and p["max_admissions"] == bank and p["max_exploratory"] == 2
            and 1 <= p["max_rounds"] <= 8 and p["raw_count"] == 30 and p["arm_work"] == work
            and 0 < p["selection_work"] <= 1200000000 and p["refresh_work"] <= 400000000
            and 0 < p["selection_soft_ns"] <= 10000000000 and 0 < p["arm_soft_ns"] <= 30000000000
            and 0 < p["max_preparation_attempts"] <= 2336 and 0 < p["copy_max_rows"] <= 1000000
            and 0 < p["function_storage_limit_bytes"] <= 128 << 20
            and p["publication_work_reserve"] <= 200000000 and p["novelty_work_reserve"] <= 200000000
            and p.get("trials_construct_source") is False and p.get("inter_macro_synergy_claim") is False,
            "same finite non-refilled demand budgets", p)
    generation = one(rows, "generation_policy")
    typed(generation, "root_cap", "seed_beam", "donor_family_cap", "donor_pair_cap", "description_attempt_cap",
          "catalogue_call_cap", "total_preparation_attempt_cap")
    require(generation.get("generation") == "directed" and generation.get("control_arm") == FIXED
            and generation.get("directed_arm") == DIRECTED and generation.get("global_seed_claim") is False
            and generation["root_cap"] == 32 and generation["seed_beam"] == 4
            and generation["donor_family_cap"] == generation["donor_pair_cap"] == 256
            and generation["description_attempt_cap"] <= 2320 and generation["catalogue_call_cap"] <= 16
            and generation["total_preparation_attempt_cap"] <= 2336, "captured directed policy", generation)
    reuse = one(rows, "reuse_policy")
    require(reuse.get("producer") == "four" and reuse.get("min_leaves") == reuse.get("max_leaves") == 8
            and reuse.get("accepted_bank_cap") == bank and reuse.get("catalogue_prefix") == 1
            and reuse.get("minimum_outside_rows") == 1 and reuse.get("minimum_changed_attachments") == 0,
            "structural eligibility independent of fixed macro qualification", reuse)
    raw = records(rows, "frozen_raw_recipe")
    require(len(raw) == 30, "complete ORIGINAL two-root/four-form stream", raw)
    by_raw = {}
    for ordinal, r in enumerate(raw):
        typed(r, "raw_recipe", *BASE_FIELDS)
        require(r["raw_recipe"] == ordinal and r.get("producer") == "four"
                and (r["parent"], r["clade"]) == (1, 0) and r["root"] in (2, 6)
                and r["variant"] == 0 and r["topology"] < 15, "original full tuple", r)
        by_raw[ordinal] = r
    require({(r["root"], r["topology"]) for r in raw} == {(root, form) for root in (2, 6) for form in range(15)},
            "all30 original forms, no future-closure claim")
    budgets = records(rows, "budget")
    require(len(budgets) == 21 and {r.get("role") for r in budgets} == ROLES, "21 global owners once", budgets)
    for r in budgets:
        typed(r, "limit_bytes", "current_bytes", "peak_bytes", "copy_bytes")
        require(r["current_bytes"] == 0 and 0 < r["limit_bytes"] < MAX and r["peak_bytes"] <= r["limit_bytes"],
                "all owned roles retired", r)
        if r["role"] not in EXTRA:
            typed(r, "scratch_peak_bytes")
        else:
            require("scratch_peak_bytes" not in r, "no invented extra-role scratch metric", r)
    retired = one(rows, "retirement")
    require(retired.get("execute_succeeded") is True and retired.get("all_owned_roles_retired") is True,
            "successful final ownership retirement", retired)
    return p, by_raw, generation


def phases(rows, raw, directed, nominal, max_rounds):
    descriptions, functions, values = (records(rows, k) for k in ("trial_description", "trial_function", "trial_value"))
    indexes = []
    for family in (descriptions, functions, values):
        index = {}
        for r in family:
            typed(r, "round", "raw_recipe", "work", "ns")
            key = (r.get("stage"), r["round"], r["raw_recipe"])
            require(r["round"] < max_rounds, "observed phase round within captured cap", r)
            require(key[0] in ("scan", "refresh", "seed") and key not in index, "unique explicit phase/round/raw", r)
            require(directed or key[0] != "seed", "seed stage confined to donor arm", r)
            if not directed:
                require(r["raw_recipe"] in raw, "frozen fixed raw join", r)
            index[key] = r
        indexes.append(index)
    di, fi, vi = indexes
    for key, r in di.items():
        typed(r, "copy_bytes", "error")
        bools(r, "complete")
        require(r.get("decision") in ("changed", "represented", "unsupported", "unavailable")
                and r.get("source_constructed") is False, "Source-free description", r)
    for key, r in fi.items():
        typed(r, "rows", "patterns", "copy_bytes", "bank_copy_bytes")
        bools(r, "complete", "unknown")
        require(r.get("source_constructed") is False and key in di, "Source-free complete function has description", r)
        if r["complete"]:
            require(not r["unknown"] and r["rows"] >= 1 and r["patterns"] == 2, "full two-pattern correlated function", r)
        if nominal:
            require(r["complete"] and not r["unknown"], "nominal trial function complete", r)
    for key, r in vi.items():
        typed(r, "exact_value", "attained_upper", "queries", "lower_bound", "winning_regional_row", "winning_outside_row")
        bools(r, "complete", "exact", "attained_upper_available", "unknown")
        require(key in fi, "H price uses the same complete function lease", r)
        if r["complete"] and r["exact"] and not r["unknown"]:
            require(fi[key]["complete"] and not fi[key]["unknown"] and r["queries"] > 0
                    and r["exact_value"] != MAX and r["winning_regional_row"] != MAX
                    and r["winning_outside_row"] != MAX, "complete exact H witness", r)
            if not directed:
                require(r["exact_value"] == 3, "all ORIGINAL frozen four functions have whole3", r)
        else:
            require(r["unknown"] and not r["exact"] and r["exact_value"] == MAX and r["lower_bound"] == 0,
                    "unknown never becomes a numerical selection value", r)
    if nominal:
        for key, r in di.items():
            if r["complete"] and (r["decision"] == "changed" or key[0] == "seed"):
                require(key in fi and key in vi and fi[key]["complete"] and vi[key]["complete"]
                        and vi[key]["exact"] and not vi[key]["unknown"], "complete changed/seed prefix fully priced", r)
        if not directed:
            first = [r for k, r in di.items() if k[:2] == ("scan", 0)]
            require(len(first) == 30 and {r["raw_recipe"] for r in first} == set(raw), "all30 ORIGINAL fixed descriptions", first)
    return di, fi, vi


def directed_checks(rows, di, fi, vi, nominal, groups, region, max_rounds):
    catalogues, seeds, chosen, requests, candidates = (records(rows, k) for k in
        ("directed_catalogue", "directed_seed_value", "directed_seed_choice", "directed_request", "directed_candidate"))
    cats, seed_index, request_index, candidate_index = {}, {}, {}, {}
    for family in (catalogues, seeds, chosen, requests, candidates):
        for r in family:
            typed(r, "round")
            require(r["round"] < max_rounds, "observed generation round within captured cap", r)
    for r in catalogues:
        typed(r, "round", "preparation_generation", "preparation_revision", "seeds", "roots", "visited_nodes", "visited_groups",
              "families", "duplicate_hits", "pairs", "compatible_pairs", "requests", "work", "copy_bytes", "set_node_visits", "set_ns", "ns", "error")
        bools(r, "complete", "unknown", "family_truncated", "request_truncated")
        key = (r.get("stage"), r["round"])
        require(key[0] in ("roots", "donors") and key not in cats and r.get("source_constructed") is False,
                "unique Source-free catalogue call", r)
        require((key[0] != "roots" or r["roots"] <= 32) and r["families"] <= 256 and r["requests"] <= 256, "finite catalogue caps", r)
        require(not r["complete"] or not r["unknown"], "complete truncated prefix differs from unavailable", r)
        if nominal:
            require(r["complete"] and not r["unknown"] and not r["family_truncated"] and not r["request_truncated"],
                    "tiny nominal catalogue completely available", r)
        cats[key] = r
    for r in seeds:
        typed(r, "round", "raw_recipe", "root", "current_before", "exact_value", *BASE_FIELDS, *DONOR_FIELDS)
        bools(r, "complete", "exact", "unknown", "represented", "existing_root_invariant_ok")
        key = (r["round"], r["raw_recipe"])
        require(key not in seed_index and r.get("producer") == "donor_join" and r["parent"] == 1 and r["clade"] == 0,
                "full-R represented self-trial identity", r)
        require(("seed",) + key in fi and ("seed",) + key in vi, "seed price joins independent phase namespace", r)
        value = vi[("seed",) + key]
        if r["complete"] and r["exact"]:
            require(not r["unknown"] and r["represented"] and r["existing_root_invariant_ok"]
                    and r["exact_value"] == value["exact_value"] >= r["current_before"],
                    "attached FULL-R represented H never invents a seed strict gain", r)
        else:
            require(r["unknown"] and r["exact_value"] == MAX, "unavailable seed has no price", r)
        if groups:
            parts = [(r["donor0_parent"], r["donor0_clade"]), (r["donor1_parent"], r["donor1_clade"])]
            require(all(p[0] == r["root"] and p in groups for p in parts), "self-trial uses actual attached root's complete groups", r)
            left, right = (groups[p] for p in parts)
            require(left and right and not left & right and left | right == region, "self-trial covers FULL R including siblings", r)
        seed_index[key] = r
    seed_choices = {}
    for r in chosen:
        typed(r, "round", "ordinal", "root", "exact_value", "identity_anchor")
        bools(r, "seed_prefix_complete", "global_seed_claim")
        require(not r["global_seed_claim"], "finite seed beam not global optimum", r)
        seed_choices.setdefault(r["round"], []).append(r)
    rounds = sorted({r["round"] for r in seeds})
    for rnd in rounds:
        observed = [r for (rd, _), r in seed_index.items() if rd == rnd]
        require([r["raw_recipe"] for r in observed] == list(range(len(observed)))
                and [r["root"] for r in observed] == sorted({r["root"] for r in observed}), "ascending actual attached seed IDs", observed)
        complete = sorted((r["exact_value"], r["root"]) for r in observed if r["complete"] and r["exact"] and not r["unknown"])
        beam = seed_choices.get(rnd, [])
        require([r["ordinal"] for r in beam] == list(range(len(beam))) and len(beam) <= 4
                and [(r["exact_value"], r["root"]) for r in beam] == complete[:4], "best4 complete FULL-R seeds by Q/actualID", beam, complete)
        if beam:
            require(all(r["identity_anchor"] == beam[0]["root"] for r in beam), "one genuine best-seed identity anchor", beam)
        if nominal:
            require(beam and all(r["seed_prefix_complete"] for r in beam) and ("roots", rnd) in cats
                    and cats[("roots", rnd)]["roots"] == len(observed), "complete roots prefix actually priced", observed, beam)
        if rnd == 0 and nominal:
            require([(r["root"], r["exact_value"]) for r in observed] == [(2, 3), (6, 3)], "literal two full-R Source seeds", observed)
    for r in requests:
        typed(r, "round", "raw_recipe", *BASE_FIELDS, *DONOR_FIELDS)
        key = (r["round"], r["raw_recipe"])
        beam = seed_choices.get(r["round"], [])
        require(key not in request_index and beam and r.get("producer") == "donor_join"
                and r["parent"] == 1 and r["clade"] == 0 and r["root"] == beam[0]["root"], "regenerated pair uses best-seed actual anchor", r)
        parts = [(r["donor0_parent"], r["donor0_clade"]), (r["donor1_parent"], r["donor1_clade"])]
        if groups:
            require(all(k in groups for k in parts), "actual CURRENT group provenance survives final family", r)
            left, right = (groups[k] for k in parts)
            require(0 < left < region and 0 < right < region and not left & right and left | right == region,
                    "complete proper donor families are an exact disjoint R cover", r, left, right, region)
        request_index[key] = r
    for rnd in sorted({r["round"] for r in requests}):
        listed = [r for (rd, _), r in request_index.items() if rd == rnd]
        require([r["raw_recipe"] for r in listed] == list(range(len(listed))) and len(listed) <= 256,
                "finite round-relative pair ordinals", listed)
        if nominal:
            require(("donors", rnd) in cats and cats[("donors", rnd)]["requests"] == len(listed), "catalogue output count exact", listed)
    for r in candidates:
        typed(r, "round", "raw_recipe", "current_before", "exact_value")
        bools(r, "complete", "exact", "unknown", "strict_eligible", "used_key_skip")
        key = (r["round"], r["raw_recipe"])
        require(key in request_index and key not in candidate_index and type(r.get("completion_margin")) is str
                and r.get("decision") in ("used", "changed", "represented", "unsupported", "unavailable"), "round-qualified directed candidate", r)
        if r["complete"] and r["exact"]:
            require(not r["unknown"] and r["completion_margin"] == str(r["current_before"] - 1 - r["exact_value"])
                    and r["strict_eligible"] is (r["exact_value"] < r["current_before"])
                    and ("scan",) + key in vi and vi[("scan",) + key]["exact_value"] == r["exact_value"],
                    "exact signed completion margin from full function H", r)
        else:
            require(not r["exact"] and r["exact_value"] == MAX and r["completion_margin"] == "" and not r["strict_eligible"],
                    "unpriced skip/unknown is not an exact candidate", r)
            require(r["unknown"] or r["decision"] in ("used", "represented", "unsupported"), "explicit known skip versus unavailable", r)
        phase = ("scan",) + key
        if phase in di:
            require(di[phase]["decision"] == r["decision"], "candidate classification joins actual description", r, di[phase])
        if nominal and r["decision"] == "changed":
            require(phase in di and di[phase]["complete"] and phase in fi and phase in vi
                    and fi[phase]["complete"] and vi[phase]["complete"] and vi[phase]["exact"], "every changed generated pair completely priced", r)
        candidate_index[key] = r
    if nominal:
        require(set(candidate_index) == set(request_index), "every finite generated request classified", request_index, candidate_index)
    return request_index, candidate_index, seed_index


def arm_checks(name, rows, policy, generation, raw, final, nominal, groups, member_values=None):
    directed = name == DIRECTED
    require(one(rows, "arm_begin").get("baseline") == 3, "same initial full Source member", name)
    summary = one(rows, "arm_summary")
    typed(summary, "initial_value", "retained_value", "adoptions", "strict_adoptions", "exploratory_adoptions", "descriptions",
          "complete_trials", "unknown_trials", "prepared_build_calls", "cold_build_calls", "prepared_clone_outputs", "cold_clone_outputs",
          "selection_work", "selection_ns", "refresh_work", "arm_work", "ns")
    bools(summary, "complete", "capped", "deadline", "retained_root_exact", "staged_chart_matches_retained", "publication_verified")
    require(type(summary.get("stop")) is str and summary["initial_value"] == 3 and summary["retained_value"] == final
            and summary["adoptions"] <= policy["max_admissions"]
            and summary["strict_adoptions"] + summary["exploratory_adoptions"] == summary["adoptions"]
            and summary["exploratory_adoptions"] <= 2 and summary["arm_work"] <= policy["arm_work"]
            and summary["selection_work"] <= min(policy["selection_work"], policy["arm_work"])
            and summary["refresh_work"] <= policy["refresh_work"], "finite cumulative demand ledger/retained best", summary)
    if nominal:
        require(summary["complete"] and not summary["capped"] and not summary["deadline"]
                and summary["retained_root_exact"] and summary["staged_chart_matches_retained"] and summary["publication_verified"],
                "tiny bounded admission policy completed with verified publication", summary)
    di, fi, vi = phases(rows, raw, directed, nominal, policy["max_rounds"])
    require(summary["descriptions"] == len(di)
            and summary["complete_trials"] == sum(r["complete"] and not r["unknown"] for r in fi.values())
            and summary["unknown_trials"] == sum(r["unknown"] for r in fi.values()), "actual description/trial counters", summary)
    region = groups.get((1, 0)) if groups else None
    catalogue_calls = len(records(rows, "directed_catalogue"))
    preparation_operations = len(di) + summary["prepared_build_calls"] + catalogue_calls
    require(len(di) <= generation["description_attempt_cap"] and catalogue_calls <= generation["catalogue_call_cap"]
            and preparation_operations <= min(generation["total_preparation_attempt_cap"], policy["max_preparation_attempts"]),
            "all observed preparation operations share captured caps; cold Native excluded", summary, len(di), catalogue_calls)
    request_index, candidate_index, seed_index = directed_checks(rows, di, fi, vi, nominal, groups, region, policy["max_rounds"]) if directed else ({}, {}, {})
    choices, previews, comparisons, commits = (records(rows, k) for k in
        ("admission_choice", "preview_actual_comparison", "admission_comparison", "admission_commit"))
    patches = [r for r in rows if r["kind"] == "patch" and r.get("phase") in ("prepared", "cold")]
    for r in choices:
        typed(r, "round")
        require(r["round"] < policy["max_rounds"], "every choice round within captured cap", r)
    for r in records(rows, "profile_comparison"):
        typed(r, "proposal")
    for r in records(rows, "patch_comparison"):
        typed(r, "proposal", "direction")
    require(len(commits) == summary["adoptions"] and [r.get("proposal") for r in commits] == list(range(len(commits))),
            "ordered actual committed proposal range", commits)
    for phase in ("prepared", "cold"):
        actual = [r for r in patches if r["phase"] == phase]
        require(summary[phase + "_build_calls"] == len(actual) and summary[phase + "_clone_outputs"] <= len(actual),
                "build calls and finalized clones are distinct actual observations", phase, summary, actual)
        if nominal:
            require(summary[phase + "_clone_outputs"] == len(actual) == len(commits), "nominal one finalized Source per invoked build", actual)
    for r in patches:
        typed(r, "recipe", "port_index", "work", "charged_work", "ns", "copy_bytes", "root")
        bools(r, "complete", "changed", "single_port", "prefix_preserved", "observations_preserved", "canonical_keys_unique")
        require(r["port_index"] == MAX and r["recipe"] in {c.get("proposal") for c in choices}, "build binds selected proposal, not raw ID", r)
        if nominal:
            require(all(r[k] for k in ("complete", "changed", "single_port", "prefix_preserved", "observations_preserved", "canonical_keys_unique")),
                    "actual selected build preserves full Source prefixes/observations", r)
    if nominal:
        require(len(choices) == len(previews) == len(comparisons) == len(commits), "each nominal choice fully checked before adoption")
        for event in (choices, previews, comparisons):
            require([r.get("proposal") for r in event] == list(range(len(commits))), "exact ordered proposal joins", event)
    position = {id(r): i for i, r in enumerate(rows)}
    current, strict_count, exploratory_count = 3, 0, 0
    used = set()
    roots = {2, 6}
    roots_at_round, current_at_round = {}, {}
    for i, commit in enumerate(commits):
        choice, preview, comparison = choices[i], previews[i], comparisons[i]
        typed(choice, "round", "proposal", "raw_recipe", "current_before", "ranked_exact_value")
        typed(preview, "proposal", "raw_recipe", "rows", "patterns", "work", "ns")
        typed(comparison, "proposal", "raw_recipe", "current_before", "joined_exact", "predicted_union", "repaired_root", "work", "ns")
        typed(commit, "proposal", "raw_recipe", "current_best", "nodes", "edges")
        rnd, recipe = choice["round"], choice["raw_recipe"]
        require(rnd < policy["max_rounds"] and choice["raw_recipe"] == preview["raw_recipe"] == comparison["raw_recipe"] == commit["raw_recipe"],
                "selected phases join by arm/round/raw through proposal", choice, preview, comparison, commit)
        roots_at_round[rnd] = set(roots)
        current_at_round[rnd] = current
        request = request_index[(rnd, recipe)] if directed else raw[recipe]
        key_fields = BASE_FIELDS + DONOR_FIELDS if directed else BASE_FIELDS
        identity = tuple(request[k] for k in key_fields)
        require(identity not in used, "accepted request key never refilled/replayed", request)
        used.add(identity)
        refresh = vi.get(("refresh", rnd, recipe))
        require(refresh and refresh["complete"] and refresh["exact"] and not refresh["unknown"], "fresh CURRENT exact selected H", choice)
        q = refresh["exact_value"]
        complete = []
        if directed:
            for (rd, raw_id), candidate in candidate_index.items():
                if rd == rnd and candidate["complete"] and candidate["exact"] and not candidate["unknown"] and candidate["decision"] == "changed" and not candidate["used_key_skip"]:
                    complete.append((candidate["exact_value"], raw_id))
        else:
            complete = [(vi[k]["exact_value"], k[2]) for k, desc in di.items()
                        if k[:2] == ("scan", rnd) and desc["complete"] and desc["decision"] == "changed"
                        and k in vi and vi[k]["complete"] and vi[k]["exact"] and not vi[k]["unknown"]]
        require(complete and (q, recipe) == min(complete), "CURRENT complete Q/raw ordinal deterministic ranking", choice, complete)
        strict = q < current
        require(choice["current_before"] == current == comparison["current_before"] and choice["ranked_exact_value"] == q
                and comparison["joined_exact"] == q and choice.get("strict") is strict and choice.get("exploratory") is (not strict)
                and commit.get("strict") is strict and commit.get("exploratory") is (not strict), "ranked demand and actual outcome flags", choice, commit)
        require(choice.get("refresh_required") is True and choice.get("ranking_complete_prefix") is True
                and choice.get("global_ranking_claim") is False, "only complete bounded prefix ranked", choice)
        build = [r for r in patches if r["recipe"] == i]
        require(len(build) == 2 and {r["phase"] for r in build} == {"prepared", "cold"}
                and position[id(refresh)] < min(position[id(r)] for r in build)
                and position[id(choice)] < min(position[id(r)] for r in build)
                and max(position[id(r)] for r in build) < position[id(preview)] < position[id(comparison)] < position[id(commit)],
                "choice -> fresh price -> real builds -> complete equality -> exact root -> Source commit", choice, build)
        require(all(preview.get(k) is True for k in ("complete", "equal", "h_verified_by_full_function_equality"))
                and preview.get("actual_h_requeried") is False and preview["rows"] > 0 and preview["patterns"] == 2,
                "H authority transfers only through complete actual-function equality", preview)
        result = min(current, q)
        require(comparison.get("repair_exact") is True and comparison.get("equal") is True
                and comparison.get("source_adopted") is False and type(comparison.get("private_chart_adopted")) is bool
                and comparison["predicted_union"] == comparison["repaired_root"] == result
                and commit.get("source_adopted") is True and commit["current_best"] == result,
                "exact private H/root price checked before Source commit", comparison, commit)
        actual_root = next(r["root"] for r in build if r["phase"] == "prepared")
        if member_values is not None:
            require(member_values.get(actual_root) == q, "independent raw-column H for the actual published root", actual_root, q, member_values)
        roots.add(actual_root)
        current = result
        strict_count += strict
        exploratory_count += not strict
    require(current == final and strict_count == summary["strict_adoptions"] and exploratory_count == summary["exploratory_adoptions"],
            "actual exact retained prefix/counters", summary)
    if nominal:
        actual_profiles = records(rows, "profile_comparison")
        actual_patches = records(rows, "patch_comparison")
        require([r.get("proposal") for r in actual_profiles] == list(range(len(commits)))
                and all(r.get("complete") is True and r.get("equal") is True for r in actual_profiles),
                "every actual prepared/cold complete function equal", actual_profiles)
        require(len(actual_patches) == 2 * len(commits), "two actual full-Source comparison directions", actual_patches)
        for i in range(len(commits)):
            pair = [r for r in actual_patches if r.get("proposal") == i]
            require(len(pair) == 2 and {r.get("direction") for r in pair} == {0, 1}
                    and all(all(r.get(k) is True for k in ("complete", "observations_preserved", "productions_preserved")) for r in pair),
                    "complete bidirectional Source/old-language parity", pair)
        if directed:
            for rnd in sorted({rd for rd, _ in seed_index}):
                observed = {r["root"] for (rd, _), r in seed_index.items() if rd == rnd}
                require(observed == roots_at_round.get(rnd, roots), "exact attached CURRENT roots, no future or partial seeds", rnd, observed)
                for (rd, _), seed in seed_index.items():
                    if rd == rnd:
                        require(seed["current_before"] == current_at_round.get(rnd, current)
                                and member_values.get(seed["root"]) == seed["exact_value"], "seed CURRENT scope and independent full-R raw price", seed)
            for (rnd, _), candidate in candidate_index.items():
                require(candidate["current_before"] == current_at_round.get(rnd, current), "candidate CURRENT scope is fresh", candidate)
            require(summary["strict_adoptions"] == 1 and final == 2, "actual donor strict gain independently reloaded", summary)
        else:
            require(summary["strict_adoptions"] == 0 and summary["exploratory_adoptions"] == 2 and final == 3,
                    "ORIGINAL fixed stream has no strict gain; only bounded neutral additions", summary)
    snapshot = one(rows, "arm_profile_bank_final")
    bools(snapshot, "available", "initialized", "pending", "trial", "complete", "trial_complete")
    require(not snapshot["pending"] and not snapshot["trial"], "no final active numeric lease", snapshot)
    typed(snapshot, "stop", "error", "work", "copy_bytes", "states", "active_states", "products", "choices", "attempts", "adoptions", "discards",
          "imported_nodes", "imported_rows", "reused_nodes", "composed_nodes", "composition_rows", "cached_families", "family_hits",
          "family_profile_rows", "pending_rows", "trial_rows", "trial_attempts", "trial_discards", "trial_work", "trial_states", "trial_products",
          "trial_choices", "trial_composed_nodes", "owner_current_bytes", "owner_peak_bytes")
    if nominal:
        require(snapshot["available"] and snapshot["initialized"] and snapshot["adoptions"] == summary["adoptions"]
                and snapshot["trial_attempts"] >= len(fi) and snapshot["trial_work"] <= snapshot["work"]
                and snapshot["trial_states"] <= snapshot["states"] and snapshot["trial_products"] <= snapshot["products"]
                and snapshot["trial_choices"] <= snapshot["choices"], "one cumulative live profile-bank lifetime", snapshot)
    return summary


def check_owned(args, directory, prefix, arm, score, stem):
    family, context = (Path(str(prefix) + "." + arm + "." + kind + ".pb") for kind in ("family", "context"))
    require(family.is_file() and context.is_file(), "actual separately owned family/best TREE", family, context)
    run([str(args.exporter.resolve()), "--check", str(directory / "fixture" / "SOURCE.pb"), str(family), str(context), str(score)], stem, directory, args.timeout_seconds)
    output = read_report(directory / (stem + ".stdout"))
    checked = one(output, "owned_check")
    require(all(checked.get(k) is True for k in ("complete", "observations_preserved", "old_span_preserved", "context_source_member"))
            and checked.get("source_optimum") == checked.get("context_optimum") == checked.get("assigned_total") == score
            and checked.get("actual_ua") == 0 and checked.get("leaves") == 9 and checked.get("sites") == 2
            and checked.get("new_parse") is (score == 2), "independent finite all-Source/raw TREE/UA/original-observation oracle", checked)
    members = {}
    for r in records(output, "family_member"):
        typed(r, "root", "exact_value")
        require(r["root"] not in members, "one independent value per actual final root", r)
        members[r["root"]] = r["exact_value"]
    require(len(members) == checked.get("source_parses"), "all Source parses independently priced", members, checked)
    return group_map(output), members


def invoke(args, directory, fixture, stem, mode="demand", bank=8, work=6400000000):
    report, prefix = directory / (stem + ".jsonl"), directory / stem
    run([str(args.caller.resolve()), str(fixture / "SOURCE.pb"), str(fixture / "WITNESS.pb"), str(report),
         "--producer", "four", "--generation", "directed", "--admission", mode, "--expected-score", "3",
         "--min-leaves", "8", "--max-leaves", "8", "--geometry-limit", "1", "--replay-port", "1:0",
         "--bank", str(bank), "--pair-work", str(work), "--scan-seconds", "30", "--output-prefix", str(prefix)],
        stem, directory, args.timeout_seconds)
    return read_report(report), prefix


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--caller", required=True, type=Path)
    parser.add_argument("--exporter", required=True, type=Path)
    parser.add_argument("--timeout-seconds", type=int, default=60)
    args = parser.parse_args()
    require(1 <= args.timeout_seconds <= 180, "finite subprocess timeout")
    directory = Path(tempfile.mkdtemp(prefix="grammar-native-donor-smoke-"))
    try:
        fixture = directory / "fixture"
        run([str(args.exporter.resolve()), str(fixture)], "export", directory, args.timeout_seconds)
        exported_rows = read_report(directory / "export.stdout")
        exported = one(exported_rows, "fixture_export")
        require(exported.get("complete") is True and exported.get("source_parses") == 2
                and exported.get("source_optimum") == exported.get("witness_score") == 3
                and exported.get("witness_ua") == 0 and exported.get("donor_optimum") == 2, "independent literal exported input", exported)
        original_groups = group_map(exported_rows)
        rows, prefix = invoke(args, directory, fixture, "paired", mode="paired")
        common, arms = split(rows, (FIXED, DIRECTED))
        policy, raw, generation = common_checks(common, "paired", 8, 6400000000)
        summaries = {}
        for arm, score in ((FIXED, 3), (DIRECTED, 2)):
            groups, members = check_owned(args, directory, prefix, arm, score, arm + "-owned")
            require(all(groups.get(k) == v for k, v in original_groups.items()), "full original group leaf identities retained", groups)
            summaries[arm] = arm_checks(arm, arms[arm], policy, generation, raw, score, True, groups, members)
        comparison = one(common, "generation_summary")
        typed(comparison, "fixed_four_demand_clone_outputs", "directed_donors_clone_outputs", "saved_clone_outputs")
        fixed = sum(summaries[FIXED][p + "_clone_outputs"] for p in ("prepared", "cold"))
        directed = sum(summaries[DIRECTED][p + "_clone_outputs"] for p in ("prepared", "cold"))
        require(comparison["fixed_four_demand_clone_outputs"] == fixed and comparison["directed_donors_clone_outputs"] == directed
                and comparison["saved_clone_outputs"] == max(0, fixed - directed)
                and comparison.get("directed_uses_fewer_clones") is (directed < fixed), "observed clones, no compulsory saving", comparison)
        rows, prefix = invoke(args, directory, fixture, "bank1", bank=1)
        common, arms = split(rows, (DIRECTED,))
        policy, raw, generation = common_checks(common, "demand", 1, 6400000000)
        groups, members = check_owned(args, directory, prefix, DIRECTED, 2, "bank1-owned")
        summary = arm_checks(DIRECTED, arms[DIRECTED], policy, generation, raw, 2, True, groups, members)
        require(summary["adoptions"] == summary["strict_adoptions"] == 1 and summary["exploratory_adoptions"] == 0,
                "one-admission cap retained without exploration refill", summary)
        rows, prefix = invoke(args, directory, fixture, "low-work", work=1)
        common, arms = split(rows, (DIRECTED,))
        policy, raw, generation = common_checks(common, "demand", 8, 1)
        summary = arm_checks(DIRECTED, arms[DIRECTED], policy, generation, raw, 3, False, {})
        require(not summary["complete"] and summary["capped"] and summary["adoptions"] == 0 and summary["arm_work"] <= 1
                and summary["prepared_build_calls"] == summary["cold_build_calls"] == 0
                and summary["prepared_clone_outputs"] == summary["cold_clone_outputs"] == 0,
                "honest low-WORK retained baseline/no Source construction or hidden refill", summary)
        if summary["publication_verified"]:
            check_owned(args, directory, prefix, DIRECTED, 3, "low-work-owned")
    except Exception:
        print(f"donor caller smoke failure artifacts retained: {directory}", flush=True)
        raise
    shutil.rmtree(directory)
    print("donor caller smoke passed: original fixed3/direct2, full-R seed H, exact owned span, finite cap1/WORK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
