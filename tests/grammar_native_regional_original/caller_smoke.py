"""Finite target-hidden producer controls; production bodies remain unread."""
import json
import pathlib
import subprocess
import sys
import tempfile

MAX = (1 << 64) - 1
ROOT = pathlib.Path(tempfile.mkdtemp(prefix="grammar-regional-original-"))
CALLS = 0


def check(value, message):
    if not value:
        raise AssertionError(message)


def uint(row, key):
    value = row.get(key)
    check(type(value) is int and 0 <= value <= MAX, (key, row))
    return value


def flag(row, key):
    check(type(row.get(key)) is bool, (key, row))
    return row[key]


def unique(pairs):
    out = {}
    for key, value in pairs:
        check(key not in out, ("duplicate JSON key", key))
        out[key] = value
    return out


def decode(text):
    rows = []
    for line in text.splitlines():
        row = json.loads(line, object_pairs_hook=unique,
                         parse_constant=lambda value: check(False, value))
        check(type(row) is dict and type(row.get("kind")) is str, row)
        rows.append(row)
    return rows


def of(rows, kind):
    return [row for row in rows if row["kind"] == kind]


def one(rows, kind):
    found = of(rows, kind)
    check(len(found) == 1, (kind, found))
    return found[0]


def run(argv, expected=0):
    global CALLS
    command = [str(x) for x in argv]
    done = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, timeout=180)
    CALLS += 1
    stem = ROOT / f"call-{CALLS:04d}"
    stem.with_suffix(".json").write_text(json.dumps(
        {"argv": command, "returncode": done.returncode}) + "\n")
    stem.with_suffix(".stdout").write_text(done.stdout)
    stem.with_suffix(".stderr").write_text(done.stderr)
    check(not any(x in done.stderr + done.stdout for x in
                  ("AddressSanitizer", "UndefinedBehaviorSanitizer",
                   "LeakSanitizer", "runtime error:")),
          (command, done.stderr, done.stdout))
    allowed = (expected,) if type(expected) is int else tuple(expected)
    check(done.returncode in allowed,
          (command, done.returncode, done.stdout, done.stderr, str(ROOT)))
    return done


def oracle(exporter, *args):
    rows = decode(run([exporter, *args]).stdout)
    check(len(rows) == 1, rows)
    return rows[0]


DEFAULTS = {
    "--work": 2_000_000_000, "--seconds": 30,
    "--call-work": 50_000_000, "--search-work": 50_000_000,
    "--trials": 100_000, "--accepts": 1000,
    "--engine": "full", "--starts": 1, "--rounds": 16,
    "--min-leaves": 4, "--max-leaves": 4, "--regions": 1,
    "--outcomes": 1, "--macros": 2,
    "--production-nodes": 32, "--production-edges": 64,
}


def invoke(caller, name, source, witness, overrides=None, prefix=None,
           carriers=(), expected=0):
    report = ROOT / f"{name}.jsonl"
    opts = dict(DEFAULTS)
    opts.update(overrides or {})
    argv = [caller, source, witness, report]
    for key, value in opts.items():
        argv.extend([key, value])
    for wire in carriers:
        argv.extend(["--carrier", wire])
    if prefix is not None:
        argv.extend(["--output-prefix", prefix])
    run(argv, expected)
    check(report.is_file(), ("missing report", name))
    return decode(report.read_text())


ROLE_MIB = {
    "source": 512, "input_witness": 512, "working_witness": 512,
    "chart": 2048, "candidate0": 512, "candidate1": 512, "query": 512,
    "metadata": 128, "witness_preparation": 128, "boundaries": 512,
    "boundary_scratch": 128, "search": 512, "search_scratch": 256,
    "topology_capture": 32, "response_copy": 128, "local_literal": 256,
    "literal_preparation": 256, "literal_plan": 128, "witness_map": 128,
    "raw": 512, "publication": 512, "verification": 256, "writer": 16,
    "native_retention": 32, "native_response_owner": 32,
    "native_response_scratch": 16,
}


def retirement(rows):
    budgets = of(rows, "budget")
    check(len(budgets) == 26 and {r.get("role") for r in budgets} == set(ROLE_MIB), budgets)
    for row in budgets:
        check(type(row.get("role")) is str and uint(row, "current_bytes") == 0
              and uint(row, "peak_bytes") <= uint(row, "limit_bytes") ==
              ROLE_MIB[row["role"]] * (1 << 20), row)
        copied = uint(row, "copy_bytes")
        check(flag(row, "copy_counter_saturated") is (copied == MAX), row)
        expected_scope = ("native_retention_lifetimes" if row["role"] == "native_retention"
                          else "native_response_capture_lifetimes" if
                          row["role"].startswith("native_response_") else "consumer_lifetime")
        check(row.get("scope") == expected_scope, row)
        copy_scope = ("combined_response_owner_and_scratch_reported_once" if
                      row["role"] == "native_response_owner" else
                      "included_in_native_response_owner" if
                      row["role"] == "native_response_scratch" else "provider_reported")
        check(row.get("copy_scope") == copy_scope, row)
        if row["role"] == "native_response_scratch":
            check(copied == 0, row)
    retired = one(rows, "retirement")
    flag(retired, "execute_succeeded")
    check(flag(retired, "all_owned_roles_retired"), retired)
    return retired


UINT_FIELDS = {
    "regional_policy": "work_limit soft_ns call_work search_work trials_limit accepts_limit engine starts rounds sampled_targets seed min_leaves max_leaves regions_limit outcomes_limit macros_limit production_nodes production_edges reserved_bytes",
    "regional_baseline": "input_total input_ua working_total working_ua value lower upper",
    "regional_selection": "eligible selected omitted min_leaves max_leaves work ns",
    "regional_region": "region carrier carrier_wire leaves parent clade anchor selected_edge parent_input_wire anchor_input_wire generation",
    "regional_search": "region seed starts requested_starts started_starts distinct_starts completed_starts duplicate_starts unstarted_starts trials accepted nni_accepted spr_accepted work primary_q offered copied stop",
    "regional_search_start": "region start start_kind initial_q final_q rounds trials accepted nni_accepted spr_accepted stop",
    "regional_quota": "region envelope search_limit retention_limit response_limit copy_limit topology_copy_reserve search_actual retention_actual response_actual copy_actual",
    "regional_outcome": "region outcome origin restart step generator_seed q_fixed_w current_value copy_bytes copy_work weighted_inside response_classes original_columns response_dump_count",
    "regional_response": "region outcome original_class representative_site weight reference mask",
    "regional_literal": "region outcome parent clade anchor planned_nodes productions reused_subtrees required_edges witness_edges work copy_bytes refusal old_nodes old_edges output_nodes output_edges added_nodes added_edges",
    "regional_repair": "region outcome before_value value lower upper q_fixed_w work map_work repair_work reused_nodes affected_nodes",
    "regional_phase": "region outcome ns work copy_bytes",
    "regional_publication": "value actual_ua work ns",
    "regional_summary": "macros regions_selected regions_attempted regions_completed regions_censored initial_value final_value working_value lower upper work trials accepted ns",
}
BOOL_FIELDS = {
    "regional_policy": "target_input strict_only complete_closure_trial search_exhausted explicit_regions output_requested",
    "regional_baseline": "witness_checked observations_verified source_member map_ready root_complete value_exact source_dense_node_ids",
    "regional_selection": "truncated explicit_regions",
    "regional_region": "source_path_member map_ready boundary_ready",
    "regional_search": "attempted local_ready search_complete complete_neighborhood sampled_no_gain capped sink_succeeded",
    "regional_search_start": "started duplicate completed complete_neighborhood sampled_no_gain",
    "regional_quota": "admitted complete",
    "regional_outcome": "local_endpoint_complete copied response_available response_complete response_dump_complete upper_available literal_included complete_closure_trial",
    "regional_literal": "attempted plan_complete build_complete changed literal_included capped prefix_preserved observations_preserved single_port canonical_keys_unique",
    "regional_repair": "attempted complete value_exact upper_available adopted inequality_verified",
    "regional_phase": "top_level complete",
    "regional_publication": "requested source_saved context_saved published whole_verified observations_verified source_member value_exact source_dense_node_ids same_id_payload_claimed",
    "regional_summary": "value_exact source_member schedule_complete complete capped published whole_verified search_exhausted",
}


def schema(rows):
    for row in rows:
        for key in UINT_FIELDS.get(row["kind"], "").split():
            uint(row, key)
        for key in BOOL_FIELDS.get(row["kind"], "").split():
            flag(row, key)
        if row["kind"] == "regional_phase":
            check(type(row.get("phase")) is str and
                  type(row.get("parent_phase")) is str, row)


def inspect(rows, fixture, work=2_000_000_000, output=False, preselection_cap=False,
            producer="region_solver"):
    schema(rows)
    policy = one(rows, "regional_policy")
    check(policy.get("producer") == producer
          and policy.get("working_witness_origin") == "input_witness"
          and not flag(policy, "target_input") and flag(policy, "strict_only")
          and not flag(policy, "complete_closure_trial")
          and not flag(policy, "search_exhausted")
          and flag(policy, "output_requested") is output
          and uint(policy, "reserved_bytes") == sum(ROLE_MIB.values()) * (1 << 20)
          and uint(policy, "reserved_bytes") < 16 * (1 << 30)
          and uint(policy, "work_limit") == work, policy)
    for key in ("work_limit", "soft_ns", "call_work", "search_work", "trials_limit", "accepts_limit"):
        check(0 < uint(policy, key) < MAX, policy)
    for key, low, high in (("engine", 0, 2), ("starts", 0, 8), ("rounds", 0, 1_000_000),
                           ("sampled_targets", 1, 2048), ("min_leaves", 2, 2048),
                           ("max_leaves", 2, 2048), ("regions_limit", 1, 8),
                           ("outcomes_limit", 1, 16), ("macros_limit", 1, 16),
                           ("production_nodes", 1, 128), ("production_edges", 1, 1024)):
        check(low <= uint(policy, key) <= high, policy)
    check(uint(policy, "min_leaves") <= uint(policy, "max_leaves"), policy)
    base = one(rows, "regional_baseline")
    summary = one(rows, "regional_summary")
    if preselection_cap:
        # The frozen exactly-one-selection rule is for completed reports.
        # This explicit WORK1 control stops before selection and has no inventory.
        check(work == 1 and not output and not of(rows, "regional_selection"), rows)
        selection = None
        check(summary.get("stop") == "budget_cap" and flag(summary, "capped")
              and not any(flag(summary, key) for key in
                          ("complete", "schedule_complete", "value_exact", "source_member",
                           "published", "whole_verified")), summary)
        check(all(uint(summary, key) == 0 for key in
                  ("macros", "regions_selected", "regions_attempted", "regions_completed",
                   "regions_censored", "trials", "accepted")), summary)
        check(all(uint(summary, key) == MAX for key in
                  ("initial_value", "final_value", "working_value"))
              and uint(summary, "lower") == 0 and uint(summary, "upper") == MAX, summary)
        check(not any(flag(base, key) for key in
                      ("witness_checked", "observations_verified", "source_member", "map_ready",
                       "root_complete", "value_exact"))
              and all(uint(base, key) == MAX for key in
                      ("input_total", "input_ua", "working_total", "working_ua", "value"))
              and uint(base, "lower") == 0 and uint(base, "upper") == MAX, base)
        check(not any(of(rows, kind) for kind in
                      ("regional_region", "regional_search", "regional_search_start",
                       "regional_quota", "regional_outcome", "regional_response",
                       "regional_literal", "regional_repair", "regional_publication")), rows)
    else:
        selection = one(rows, "regional_selection")
    check(not flag(summary, "search_exhausted") and uint(summary, "work") <= work,
          summary)
    if flag(base, "value_exact"):
        check(uint(base, "lower") == uint(base, "upper") ==
              uint(base, "value") == uint(fixture, "source_value"), base)
    if flag(summary, "value_exact"):
        check(uint(summary, "lower") == uint(summary, "upper") ==
              uint(summary, "final_value"), summary)
    check(uint(summary, "trials") <= uint(policy, "trials_limit")
          and uint(summary, "accepted") <= uint(policy, "accepts_limit"), summary)
    searches = of(rows, "regional_search")
    check(sum(uint(r, "trials") for r in searches) == uint(summary, "trials")
          and sum(uint(r, "accepted") for r in searches) == uint(summary, "accepted"), rows)
    check(uint(summary, "regions_attempted") == sum(flag(r, "attempted") for r in searches)
          and uint(summary, "regions_completed") == sum(flag(r, "attempted") and
              flag(r, "search_complete") for r in searches)
          and uint(summary, "regions_censored") == sum(flag(r, "attempted") and
              not flag(r, "search_complete") for r in searches), summary)
    for search in searches:
        check(uint(search, "work") <= uint(policy, "search_work"), search)
        check(not (flag(search, "complete_neighborhood") and
                   flag(search, "sampled_no_gain")), search)
        if flag(search, "complete_neighborhood"):
            check(flag(search, "search_complete"), search)
        starts = [r for r in of(rows, "regional_search_start")
                  if uint(r, "region") == uint(search, "region")]
        requested = uint(search, "requested_starts")
        check(uint(search, "starts") == requested and len(starts) == requested
              and {uint(r, "start") for r in starts} == set(range(requested)), starts)
        check(uint(search, "distinct_starts") <= requested, search)
        check(uint(search, "started_starts") == sum(flag(r, "started") for r in starts)
              and uint(search, "completed_starts") == sum(flag(r, "completed") for r in starts)
              and uint(search, "duplicate_starts") == sum(flag(r, "duplicate") for r in starts)
              and uint(search, "unstarted_starts") == sum(not flag(r, "started") for r in starts), search)
        check(sum(uint(r, "trials") for r in starts) == uint(search, "trials")
              and sum(uint(r, "accepted") for r in starts) == uint(search, "accepted"), search)
        if producer == "multifurcation_exchange":
            check(sum(uint(r, "exchange_accepted") for r in starts)
                  == uint(search, "exchange_accepted") == uint(search, "accepted")
                  and uint(search, "nni_accepted") == uint(search, "spr_accepted") == 0,
                  search)
        relevant = [r for r in starts if not flag(r, "duplicate")]
        full = bool(relevant) and all(flag(r, "started") and flag(r, "completed")
                                     and flag(r, "complete_neighborhood") for r in relevant)
        sampled = bool(relevant) and all(flag(r, "started") and flag(r, "completed")
                                        and flag(r, "sampled_no_gain") for r in relevant)
        check(flag(search, "complete_neighborhood") is full
              and flag(search, "sampled_no_gain") is sampled, search)
    for quota in of(rows, "regional_quota"):
        envelope = uint(quota, "envelope")
        check(envelope <= uint(policy, "search_work"), quota)
        limits = [uint(quota, key + "_limit") for key in ("search", "retention", "response", "copy")]
        actual = [uint(quota, key + "_actual") for key in ("search", "retention", "response", "copy")]
        check(sum(limits) == envelope and all(a <= b for a, b in zip(actual, limits)), quota)
        check(limits[1] == min(10_000_000, envelope // 16)
              and limits[2] == min(100_000_000, envelope // 8)
              and limits[3] == min(100_000_000, envelope // 8), quota)
        if flag(quota, "admitted"):
            check(all(limits) and uint(quota, "topology_copy_reserve") <= limits[3], quota)
            matches = [r for r in searches if uint(r, "region") == uint(quota, "region")]
            check(len(matches) == 1 and uint(matches[0], "work") == actual[0], quota)
        else:
            check(not any(actual), quota)
    check(sum(sum(uint(r, key + "_actual") for key in ("search", "retention", "response", "copy"))
              for r in of(rows, "regional_quota")) <= uint(summary, "work"), rows)
    regions = {uint(r, "region"): r for r in of(rows, "regional_region")}
    check(len(regions) == len(of(rows, "regional_region")), regions)
    outcomes = of(rows, "regional_outcome")
    check(len({(uint(r, "region"), uint(r, "outcome")) for r in outcomes}) == len(outcomes), outcomes)
    literal_rows = of(rows, "regional_literal")
    literals = {(uint(r, "region"), uint(r, "outcome")): r for r in literal_rows}
    check(len(literals) == len(literal_rows), literal_rows)
    repairs = of(rows, "regional_repair")
    check(len({(uint(r, "region"), uint(r, "outcome")) for r in repairs}) == len(repairs), repairs)
    for outcome in outcomes:
        check(not flag(outcome, "complete_closure_trial"), outcome)
        check(outcome.get("decision") in {"unselected", "deferred_nonstrict",
              "plan_refused", "build_refused", "repair_incomplete", "adopted",
              "represented", "budget_cap"}, outcome)
        key = (uint(outcome, "region"), uint(outcome, "outcome"))
        if flag(outcome, "upper_available"):
            literal = literals.get(key)
            region = regions[key[0]]
            check(flag(outcome, "local_endpoint_complete") and flag(outcome, "copied")
                  and uint(outcome, "q_fixed_w") < MAX
                  and flag(outcome, "literal_included") and literal is not None
                  and flag(literal, "build_complete") and flag(literal, "literal_included")
                  and flag(region, "source_path_member") and flag(region, "map_ready"), outcome)
        if outcome["decision"] == "deferred_nonstrict":
            check(uint(outcome, "q_fixed_w") >= uint(outcome, "current_value")
                  and not flag(outcome, "upper_available"), outcome)
        if outcome["decision"] == "adopted":
            check(uint(outcome, "q_fixed_w") < uint(outcome, "current_value")
                  and flag(outcome, "upper_available"), outcome)
        response = [r for r in of(rows, "regional_response")
                    if (uint(r, "region"), uint(r, "outcome")) == key]
        check(len(response) == uint(outcome, "response_dump_count"), outcome)
        if flag(outcome, "response_available") and flag(outcome, "response_complete"):
            two = fixture.get("case") == "two-region"
            classes = 3 if two else 2
            check(uint(outcome, "original_columns") == 3
                  and uint(outcome, "response_classes") == classes, outcome)
            if flag(outcome, "response_dump_complete"):
                check(len(response) == classes and
                      {uint(r, "original_class") for r in response} == set(range(classes)), response)
                check(sum(uint(r, "weight") for r in response) == 3, response)
                if two:
                    check({uint(r, "representative_site") for r in response} == {1, 2, 3}, response)
                    first = uint(regions[key[0]], "carrier_wire") == uint(fixture, "carrier_wire")
                for cell in response:
                    site = uint(cell, "representative_site")
                    check(1 <= site <= 3 and uint(cell, "reference") == 2
                          and uint(cell, "weight") > 0, cell)
                    invariant = site == 3 or (two and first and site == 2)
                    if invariant:
                        check(uint(cell, "weight") == 1 and uint(cell, "mask") == 4, cell)
                    else:
                        check(uint(cell, "weight") == (1 if two else 2)
                              and uint(cell, "mask") in {1, 2, 3}, cell)
                if two:
                    expected_inside = {1, 2} if first else {2, 4}
                    exterior = 9 if first else 7
                else:
                    expected_inside, exterior = {2, 4}, 4
                check(uint(outcome, "weighted_inside") in expected_inside
                      and uint(outcome, "q_fixed_w") ==
                      uint(outcome, "weighted_inside") + exterior, outcome)
        else:
            check(not flag(outcome, "response_dump_complete"), outcome)
    for repair in of(rows, "regional_repair"):
        if flag(repair, "adopted"):
            matches = [r for r in outcomes if uint(r, "region") == uint(repair, "region")
                       and uint(r, "outcome") == uint(repair, "outcome")]
            check(len(matches) == 1 and matches[0]["decision"] == "adopted"
                  and flag(matches[0], "local_endpoint_complete") and flag(matches[0], "copied")
                  and flag(matches[0], "upper_available")
                  and uint(matches[0], "q_fixed_w") == uint(repair, "q_fixed_w"), repair)
            check(flag(repair, "complete") and flag(repair, "value_exact")
                  and flag(repair, "upper_available") and flag(repair, "inequality_verified")
                  and uint(repair, "lower") == uint(repair, "upper") == uint(repair, "value")
                  and uint(repair, "value") <= min(uint(repair, "before_value"),
                                                  uint(repair, "q_fixed_w")), repair)
    phases = of(rows, "regional_phase")
    check(phases and sum(uint(r, "work") for r in phases if flag(r, "top_level"))
          <= uint(summary, "work"), phases)
    retired = retirement(rows)
    if not output:
        check(not flag(summary, "published") and not flag(summary, "whole_verified"), summary)
    return policy, base, selection, summary


def positive(caller, exporter, source, witness, fixture, name, output, overrides=None):
    prefix = ROOT / name if output else None
    input_bytes = [pathlib.Path(p).read_bytes() for p in (source, witness)]
    rows = invoke(caller, name, source, witness, overrides, prefix=prefix)
    check([pathlib.Path(p).read_bytes() for p in (source, witness)] == input_bytes,
          "producer changed immutable inputs")
    exchange = fixture.get("case") == "multifurcation"
    producer = "multifurcation_exchange" if exchange else "region_solver"
    policy, base, selection, summary = inspect(rows, fixture, output=output, producer=producer)
    check(flag(one(rows, "retirement"), "execute_succeeded"), rows)
    check(uint(policy, "engine") == 1 and uint(policy, "starts") == 1, policy)
    if overrides and "--seed" in overrides:
        check(uint(policy, "seed") == overrides["--seed"], policy)
    check(all(flag(base, key) for key in ("witness_checked", "observations_verified",
          "source_member", "map_ready", "root_complete", "value_exact")), base)
    check(uint(base, "input_total") == uint(base, "working_total") == 8
          and uint(base, "value") == 8, base)
    check(uint(selection, "eligible") == uint(selection, "selected") == 1
          and not flag(selection, "truncated"), selection)
    regions = of(rows, "regional_region")
    check(len(regions) == 1 and uint(regions[0], "leaves") == 4
          and flag(regions[0], "source_path_member")
          and flag(regions[0], "map_ready") and flag(regions[0], "boundary_ready"), regions)
    region = regions[0]
    oracle(exporter, "port", source, witness, uint(region, "parent_input_wire"),
           uint(region, "anchor_input_wire"), uint(region, "clade"), uint(region, "carrier_wire"))
    search = one(rows, "regional_search")
    check(flag(search, "search_complete") and flag(search, "complete_neighborhood")
          and not flag(search, "sampled_no_gain") and not flag(search, "capped")
          and uint(search, "primary_q") == 6 and uint(search, "accepted") > 0, search)
    if exchange:
        check(uint(search, "exchange_accepted") == 1 and uint(search, "trials") == 9, search)
    check(uint(summary, "initial_value") == 8 and uint(summary, "working_value") == 8
          and uint(summary, "final_value") == 6 and uint(summary, "macros") == 1
          and flag(summary, "value_exact") and flag(summary, "complete")
          and flag(summary, "schedule_complete") and not flag(summary, "capped"), summary)
    adopted = [r for r in of(rows, "regional_repair") if flag(r, "adopted")]
    check(len(adopted) == 1 and uint(adopted[0], "value") == 6, adopted)
    outcome = one(rows, "regional_outcome")
    check(outcome["decision"] == "adopted" and flag(outcome, "response_available")
          and flag(outcome, "response_complete") and uint(outcome, "weighted_inside") == 2, outcome)
    literal = one(rows, "regional_literal")
    check(flag(literal, "build_complete") and flag(literal, "changed")
          and flag(literal, "literal_included")
          and all(flag(literal, key) for key in ("prefix_preserved", "observations_preserved",
                                               "single_port", "canonical_keys_unique")), literal)
    if output:
        publication = one(rows, "regional_publication")
        check(publication["status"] == "published" and all(flag(publication, key) for key in
              ("requested", "source_saved", "context_saved", "published", "whole_verified",
               "observations_verified", "source_member", "value_exact")), publication)
        check(flag(publication, "same_id_payload_claimed") is flag(base, "source_dense_node_ids"), publication)
        check(flag(publication, "source_dense_node_ids") is flag(base, "source_dense_node_ids"), publication)
        family, context = pathlib.Path(str(prefix) + ".family.pb"), pathlib.Path(str(prefix) + ".context.pb")
        check(family.is_file() and context.is_file(), prefix)
        own = oracle(exporter, "owned", fixture["case"], source, family, context)
        check(uint(own, "value") == uint(own, "context_value") == 6
              and uint(own, "actual_ua") == uint(publication, "actual_ua")
              and uint(own, "unique_shapes") == 2
              and all(flag(own, key) for key in ("old_span_preserved",
                                                 "wire_payload_preserved", "context_member")), own)
    else:
        for publication in of(rows, "regional_publication"):
            check(not any(flag(publication, key) for key in
                          ("requested", "source_saved", "context_saved", "published", "whole_verified")),
                  publication)
    return rows


def main():
    check(len(sys.argv) == 3, "CALLER EXPORTER")
    caller, exporter = sys.argv[1:]
    inputs = {}
    for case in ("positive", "multifurcation", "current-better", "two-region",
                 "nonmember", "wrong-reference", "wrong-genome"):
        directory = ROOT / case
        fixture = oracle(exporter, "export", directory, case)
        inputs[case] = (directory / "SOURCE.pb", directory / "WITNESS.pb", fixture)
    source, witness, fixture = inputs["positive"]
    positive(caller, exporter, source, witness, fixture, "positive-owned", True)
    positive(caller, exporter, source, witness, fixture, "positive-no-output", False,
             {"--seed": MAX})
    ms, mw, mf = inputs["multifurcation"]
    positive(caller, exporter, ms, mw, mf, "multifurcation-owned", True,
             {"--producer": "multifurcation"})
    rows = invoke(caller, "binary-no-multifurcation", source, witness,
                  {"--producer": "multifurcation"}, carriers=[uint(fixture, "carrier_wire")])
    _, _, selection, summary = inspect(rows, fixture, producer="multifurcation_exchange")
    check(one(rows, "regional_excluded")["reason"] == "no_multifurcation_exchange"
          and uint(selection, "selected") == 0 and summary["stop"] == "unsupported_scope"
          and uint(summary, "macros") == 0 and not of(rows, "regional_search"), rows)

    bs, bw, bf = inputs["current-better"]
    prefix = ROOT / "better-owned"
    rows = invoke(caller, "better", bs, bw, prefix=prefix,
                  carriers=[uint(bf, "carrier_wire")])
    _, base, _, summary = inspect(rows, bf, output=True)
    check(flag(one(rows, "retirement"), "execute_succeeded"), rows)
    check(uint(base, "working_total") == 8 and uint(base, "value") == 6
          and uint(summary, "macros") == 0 and uint(summary, "final_value") == 6, summary)
    outcome = one(rows, "regional_outcome")
    check(uint(outcome, "q_fixed_w") == 6 and uint(outcome, "current_value") == 6
          and outcome["decision"] == "deferred_nonstrict"
          and not flag(outcome, "upper_available") and not flag(outcome, "literal_included"), outcome)
    check(not any(flag(r, "adopted") for r in of(rows, "regional_repair")), rows)
    region = one(rows, "regional_region")
    oracle(exporter, "port", bs, bw, uint(region, "parent_input_wire"),
           uint(region, "anchor_input_wire"), uint(region, "clade"), uint(region, "carrier_wire"))
    own = oracle(exporter, "owned", "current-better", bs,
                 str(prefix) + ".family.pb", str(prefix) + ".context.pb")
    check(uint(own, "value") == 6 and flag(own, "old_span_preserved"), own)

    # Two adoptions retain the SAME original W exterior. The second repaired
    # grammar is strictly better than its one concrete fixed-W upper bound.
    ts, tw, tf = inputs["two-region"]
    prefix = ROOT / "two-owned"
    rows = invoke(caller, "two-region", ts, tw,
                  {"--regions": 2, "--macros": 3}, prefix=prefix,
                  carriers=[uint(tf, "carrier_wire"), uint(tf, "second_carrier_wire")])
    _, base, selection, summary = inspect(rows, tf, output=True)
    check(flag(one(rows, "retirement"), "execute_succeeded")
          and uint(base, "working_total") == uint(base, "value") == 11
          and uint(selection, "selected") == 2 and uint(summary, "macros") == 2
          and uint(summary, "final_value") == 8 and uint(summary, "working_value") == 11
          and flag(summary, "complete") and not flag(summary, "capped"), summary)
    repairs = sorted(of(rows, "regional_repair"), key=lambda r: uint(r, "region"))
    check(len(repairs) == 2 and all(flag(r, "adopted") for r in repairs), repairs)
    check([(uint(r, "before_value"), uint(r, "q_fixed_w"), uint(r, "value")) for r in repairs]
          == [(11, 10, 10), (10, 9, 8)], repairs)
    check(uint(repairs[1], "value") < min(uint(repairs[1], "before_value"),
                                         uint(repairs[1], "q_fixed_w")), repairs)
    regions = sorted(of(rows, "regional_region"), key=lambda r: uint(r, "region"))
    check([uint(r, "carrier_wire") for r in regions] ==
          [uint(tf, "carrier_wire"), uint(tf, "second_carrier_wire")], regions)
    for region in regions:
        oracle(exporter, "port-two", ts, tw, uint(region, "parent_input_wire"),
               uint(region, "anchor_input_wire"), uint(region, "clade"), uint(region, "carrier_wire"))
    publication = one(rows, "regional_publication")
    check(flag(publication, "published") and flag(publication, "whole_verified")
          and uint(publication, "value") == 8, publication)
    own = oracle(exporter, "owned", "two-region", ts,
                 str(prefix) + ".family.pb", str(prefix) + ".context.pb")
    check(uint(own, "value") == 8 and uint(own, "unique_shapes") == 4
          and uint(own, "nodes") == 24 and uint(own, "edges") == 31
          and uint(own, "actual_ua") == uint(publication, "actual_ua"), own)

    # The declared default 40..150 band has no tiny eligible proper region.
    rows = invoke(caller, "empty-band", source, witness,
                  {"--min-leaves": 40, "--max-leaves": 150})
    _, _, selection, summary = inspect(rows, fixture)
    check(uint(selection, "eligible") == uint(selection, "selected") == 0
          and summary["stop"] == "no_region" and not of(rows, "regional_search"), rows)

    for option in ("--production-nodes", "--production-edges"):
        rows = invoke(caller, "cap-" + option[2:], source, witness, {option: 1})
        _, _, _, summary = inspect(rows, fixture)
        check(uint(summary, "macros") == 0 and uint(summary, "final_value") == 8
              and flag(summary, "value_exact") and flag(summary, "capped"), summary)
        literal = one(rows, "regional_literal")
        check(flag(literal, "capped") and not flag(literal, "build_complete")
              and not flag(literal, "literal_included") and uint(literal, "refusal") == 7,
              literal)

    rows = invoke(caller, "work-cap", source, witness, {"--work": 1})
    _, _, selection, summary = inspect(rows, fixture, work=1, preselection_cap=True)
    check(flag(summary, "capped") and not flag(summary, "complete")
          and uint(summary, "macros") == 0 and selection is None, summary)
    rows = invoke(caller, "search-cap", source, witness, {"--search-work": 1})
    _, _, _, summary = inspect(rows, fixture)
    check(flag(summary, "capped") and uint(summary, "macros") == 0
          and not of(rows, "regional_search"), summary)
    quota = one(rows, "regional_quota")
    check(not flag(quota, "admitted") and uint(quota, "envelope") == 1, quota)
    rows = invoke(caller, "trial-cap", source, witness, {"--trials": 1})
    _, _, _, summary = inspect(rows, fixture)
    check(uint(summary, "trials") <= 1 and flag(summary, "capped")
          and not flag(one(rows, "regional_search"), "complete_neighborhood"), summary)

    for case in ("nonmember", "wrong-reference", "wrong-genome"):
        bad_source, bad_witness, _ = inputs[case]
        rows = invoke(caller, "bad-" + case, bad_source, bad_witness, expected=1)
        check(not of(rows, "regional_search")
              and not any(r.get("published") is True for r in of(rows, "regional_publication")), rows)
        retirement(rows)
    rows = invoke(caller, "unresolved-carrier", source, witness,
                  carriers=[(1 << 63) - 1], expected=1)
    check(not of(rows, "regional_search"), rows)
    retirement(rows)
    rows = invoke(caller, "whole-carrier", source, witness,
                  carriers=[uint(fixture, "whole_wire")])
    _, _, _, summary = inspect(rows, fixture)
    check(summary["stop"] == "unsupported_scope" and uint(summary, "macros") == 0
          and not of(rows, "regional_search"), rows)

    malformed = [
        ["--target", "hidden.pb"], ["--expected-score", "6"],
        ["--work", "0"], ["--work", str(MAX)],
        ["--work", str(MAX + 1)], ["--work", "-1"],
        ["--starts", "9"], ["--engine", "unknown"],
        ["--producer", "unknown"], ["--producer", "multifurcation", "--starts", "2"],
        ["--producer", "multifurcation", "--engine", "inc"],
        ["--min-leaves", "5", "--max-leaves", "4"],
        ["--carrier", str(uint(fixture, "carrier_wire")),
         "--carrier", str(uint(fixture, "carrier_wire"))],
    ]
    for ordinal, extra in enumerate(malformed):
        report = ROOT / f"malformed-{ordinal}.jsonl"
        run([caller, source, witness, report, *extra], 2)
        check(not report.exists(), ("malformed CLI opened report", extra))

    # Exclusive publication must preserve a previous pair byte for byte.
    prefix = ROOT / "positive-owned"
    paths = [pathlib.Path(str(prefix) + suffix) for suffix in (".family.pb", ".context.pb")]
    previous = [path.read_bytes() for path in paths]
    rows = invoke(caller, "exclusive-output", source, witness, prefix=prefix, expected=1)
    check([path.read_bytes() for path in paths] == previous, "exclusive output was overwritten")
    check(not any(r.get("published") is True for r in of(rows, "regional_publication")), rows)
    retirement(rows)
    print(json.dumps({"kind": "regional_original_pass", "calls": CALLS,
                      "logs": str(ROOT)}))


if __name__ == "__main__":
    main()
