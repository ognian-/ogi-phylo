"""Finite public endpoint controls. New producer implementations stay unread."""
import json
import pathlib
import subprocess
import sys
import tempfile

MAX = (1 << 64) - 1
LOG_ROOT = None
CALL_COUNT = 0
REQUEST = ("parent", "clade", "root", "nested_edge", "second_nested_edge",
           "topology", "variant", "donor0_parent", "donor0_clade",
           "donor1_parent", "donor1_clade", "donor2_parent", "donor2_clade")


def check(test, message):
    if not test:
        raise AssertionError(message)


def uint(row, key):
    value = row.get(key)
    check(type(value) is int and 0 <= value <= MAX, (key, row))
    return value


def flag(row, key):
    check(type(row.get(key)) is bool, (key, row))
    return row[key]


def unique(pairs):
    result = {}
    for key, value in pairs:
        check(key not in result, ("duplicate JSON key", key))
        result[key] = value
    return result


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
    selected = of(rows, kind)
    check(len(selected) == 1, (kind, selected))
    return selected[0]


def run(argv, expected=0):
    global CALL_COUNT
    command = [str(value) for value in argv]
    done = subprocess.run(command, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          timeout=180)
    CALL_COUNT += 1
    if LOG_ROOT is not None:
        stem = LOG_ROOT / f"call-{CALL_COUNT:04d}"
        stem.with_suffix(".json").write_text(json.dumps(
            {"argv": command, "returncode": done.returncode}) + "\n")
        stem.with_suffix(".stdout").write_text(done.stdout)
        stem.with_suffix(".stderr").write_text(done.stderr)
    check(not any(marker in done.stderr for marker in
                  ("AddressSanitizer", "UndefinedBehaviorSanitizer", "LeakSanitizer", "runtime error:")),
          (argv, done.stderr))
    allowed = (expected,) if type(expected) is int else tuple(expected)
    check(done.returncode in allowed,
          (argv, done.returncode, done.stdout, done.stderr))
    return done


def exact_bounds(row, value_key):
    if flag(row, "value_exact"):
        check(uint(row, "lower") == uint(row, "upper") == uint(row, value_key), row)


def oracle(exporter, *args):
    rows = decode(run([exporter, *args]).stdout)
    check(len(rows) == 1, rows)
    return rows[0]


def inspect_report(rows, mode, columns, work_limit=20_000_000_000,
                   start_factor=4, target_factor=3, recipe_policy="controls",
                   expected_values=None, expected_ua=None):
    policy = one(rows, "endpoint_policy")
    check(policy.get("mode") == mode and flag(policy, "target_guided")
          and not flag(policy, "canonical_union")
          and not flag(policy, "global_search_claim"), policy)
    check(uint(policy, "reserved_bytes") < 16 * (1 << 30), policy)
    check(uint(policy, "work_limit") == work_limit, policy)
    if recipe_policy != "controls":
        check(policy.get("recipes") == recipe_policy, policy)
        check(1 <= uint(policy, "production_nodes") <= 128
              and 1 <= uint(policy, "production_edges") <= 1024, policy)
        flag(policy, "attribution")
    summary = one(rows, "endpoint_summary")
    check(not flag(summary, "search_exhausted")
          and uint(summary, "work") <= work_limit, summary)
    exact_bounds(summary, "final_value")
    for kind in ("replay_step", "subset"):
        for row in of(rows, kind):
            exact_bounds(row, "value")
    for row in of(rows, "reference_union"):
        exact_bounds(row, "score")
    retirement = one(rows, "retirement")
    check(flag(retirement, "execute_succeeded")
          and flag(retirement, "all_owned_roles_retired"), retirement)
    budgets = of(rows, "budget")
    check(budgets and len({row.get("role") for row in budgets}) == len(budgets), budgets)
    for row in budgets:
        check(uint(row, "current_bytes") == 0
              and uint(row, "peak_bytes") <= uint(row, "limit_bytes"), row)
    for row in of(rows, "endpoint_check"):
        if flag(row, "complete"):
            check(flag(row, "whole_verified")
                  and flag(row, "original_observations_verified"), row)
            expected = ((start_factor if row.get("endpoint") == "start" else target_factor) * columns
                        if expected_values is None else expected_values[row.get("endpoint")])
            check(uint(row, "score") == expected
                  and uint(row, "actual_ua") == (columns if expected_ua is None else expected_ua), row)
    for row in of(rows, "candidate"):
        producers = {"three", "four", "join", "fragment"}
        if recipe_policy == "production":
            producers = {"production"}
        elif recipe_policy == "both":
            producers.add("production")
        check(row.get("producer") in producers
              and row.get("source_constructed") is False, row)
        if row.get("producer") == "production":
            check(uint(row, "productions") + uint(row, "reused_subtrees")
                  <= uint(policy, "production_nodes")
                  and uint(row, "required_edges") <= uint(policy, "production_edges"), row)
            check(row.get("decision") in {"changed", "represented"}, row)
            for key in ("epoch", "cut", "raw", "work"):
                uint(row, key)
            flag(row, "complete")
            flag(row, "root_target_member")
        else:
            for key in REQUEST:
                uint(row, key)
    for row in of(rows, "coverage"):
        statuses = {"root_interface", "nonbinary", "missing_donor",
                    "canonical", "represented", "unavailable", "untested"}
        if recipe_policy in {"production", "both"}:
            statuses.update({"production_cap", "production_unsupported"})
        check(row.get("status") in statuses
              and type(row.get("reason")) is str, row)
    if mode == "structure":
        check(not flag(summary, "value_exact"), summary)
        check(not of(rows, "regional_query"), "structure supplied numerical H")
        check(all(not flag(row, "available") for row in of(rows, "interaction")), rows)
    return summary


def saved(rows, suffix):
    matches = [pathlib.Path(row["path"]) for row in of(rows, "saved")
               if type(row.get("path")) is str and row["path"].endswith(suffix)]
    check(len(matches) == 1 and matches[0].is_file(), (suffix, matches))
    return matches[0]


def replay_math(rows, exporter, source, start, target, columns):
    summary = one(rows, "endpoint_summary")
    check(flag(summary, "complete") and flag(summary, "value_exact")
          and flag(summary, "source_start_member") and flag(summary, "target_member")
          and uint(summary, "initial_value") == 4 * columns
          and uint(summary, "final_value") == 3 * columns, summary)
    checks = of(rows, "endpoint_check")
    check({row.get("endpoint") for row in checks if row.get("complete")} == {"start", "target"}, checks)
    diff = one(rows, "topology_diff")
    check(flag(diff, "complete") and flag(diff, "hard_polytomies_present")
          and flag(diff, "root_partition_equal")
          and uint(diff, "missing_target_partitions") > 0
          and uint(diff, "eligible_cuts") > 0, diff)
    for row in of(rows, "cut"):
        check(flag(row, "proper") and uint(row, "leaves") == 4, row)
    family, context = saved(rows, ".family.pb"), saved(rows, ".context.pb")
    for phase, member in (("source_start", True), ("source_target", False),
                          ("main_target", True), ("reference_target", True)):
        check(any(row.get("phase") == phase and row.get("complete") is True
                  and row.get("member") is member
                  and row.get("genotypes_ignored") is True
                  for row in of(rows, "membership")), (phase, of(rows, "membership")))
    owned = oracle(exporter, "owned", source, family, context, target, columns)
    check(uint(owned, "source_value") == 3 * columns
          and uint(owned, "context_value") == 3 * columns
          and uint(owned, "actual_ua") == columns, owned)
    recipes = sorted(of(rows, "recipe"), key=lambda row: uint(row, "macro"))
    check(0 < len(recipes) <= 4 and [uint(row, "macro") for row in recipes] == list(range(len(recipes))), recipes)
    steps = [row for row in of(rows, "replay_step") if uint(row, "branch") == 0]
    check(len(steps) == len(recipes), steps)
    bounds, n, e, previous = [], 17, 16, 4 * columns
    for recipe, step in zip(recipes, steps):
        macro = uint(recipe, "macro")
        for key in REQUEST:
            uint(recipe, key)
        check(uint(recipe, "dependencies") < (1 << macro), recipe)
        check(all(flag(recipe, key) for key in ("changed", "prefix_preserved", "observations_preserved", "single_port", "canonical_keys_unique")), recipe)
        check(uint(step, "macro") == macro and flag(step, "complete")
              and flag(step, "value_exact") and flag(step, "old_parses_preserved")
              and flag(step, "old_payload_preserved")
              and uint(step, "current_before") == previous, step)
        if flag(step, "prediction_available"):
            check(flag(step, "prediction_equal"), step)
        n += uint(step, "added_nodes")
        e += uint(step, "added_edges")
        bounds.append(f"{n}:{e}")
        previous = uint(step, "value")
    check(previous == 3 * columns, steps)
    for index, step in enumerate(steps):
        actual = oracle(exporter, "score", family, columns,
                        (1 << (index + 1)) - 1, len(recipes), *bounds)
        check(uint(actual, "value") == uint(step, "value"), (step, actual))
    # The final independently enumerated prefix is the full-mask edit subset.
    full_set_value = uint(actual, "value")
    for query in of(rows, "regional_query"):
        if flag(query, "exact"):
            check(flag(query, "complete") and flag(query, "profile_equal")
                  and uint(query, "lower") == uint(query, "upper"), query)
            matches = [step for step in of(rows, "replay_step")
                       if uint(step, "branch") == uint(query, "branch")
                       and uint(step, "macro") == uint(query, "macro")]
            for step in matches:
                if step.get("complete") and step.get("prediction_available"):
                    check(uint(step, "value") == min(uint(step, "current_before"),
                                                      uint(query, "upper")), (query, step))
    values = {}
    subset_rows = of(rows, "subset")
    masks = [uint(row, "mask") for row in subset_rows]
    policy = one(rows, "endpoint_policy")
    declared = min(1 << min(uint(policy, "subset_bits"), len(recipes)),
                   uint(policy, "max_subsets"))
    check(len(set(masks)) == len(masks) and masks == sorted(masks)
          and all(mask < declared for mask in masks), masks)
    if not flag(summary, "capped"):
        check(masks == list(range(declared)), ("missing declared subset", masks, declared))
    for row in subset_rows:
        mask = uint(row, "mask")
        check(mask < (1 << len(recipes)), row)
        closed = all(not(mask & (1 << i)) or uint(recipe, "dependencies") & ~mask == 0
                     for i, recipe in enumerate(recipes))
        check(flag(row, "closed") == closed, row)
        if not closed:
            check(not flag(row, "feasible"), row)
        if all(flag(row, key) for key in ("closed", "feasible", "complete", "value_exact", "fixed_meaning")):
            actual = oracle(exporter, "score", family, columns, mask, len(recipes), *bounds)
            check(uint(actual, "value") == uint(row, "value"), (row, actual))
            values[mask] = uint(actual, "value")
    check(0 in values and values[0] == 4 * columns, values)
    nonzero_interactions = 0
    for row in of(rows, "interaction"):
        if not flag(row, "available"):
            continue
        first, second, base = uint(row, "first"), uint(row, "second"), uint(row, "prerequisites")
        check(first < second < len(recipes) and not (base & ((1 << first) | (1 << second))), row)
        masks = (base, base | (1 << first), base | (1 << second), base | (1 << first) | (1 << second))
        check(all(mask in values for mask in masks), (row, values))
        interaction = values[masks[1]] + values[masks[2]] - values[masks[3]] - values[masks[0]]
        low = uint(row, "lower_magnitude") * (-1 if flag(row, "lower_negative") else 1)
        high = uint(row, "upper_magnitude") * (-1 if flag(row, "upper_negative") else 1)
        check(low <= interaction <= high, (row, interaction))
        if flag(row, "exact"):
            check(low == high == interaction, (row, interaction))
            nonzero_interactions += interaction != 0
    check(nonzero_interactions > 0, "finite independent edits need a nonvacuous exact interaction")
    for row in of(rows, "order"):
        if all(flag(row, key) for key in ("feasible", "complete", "value_exact")):
            check(3 * columns <= uint(row, "value") <= 4 * columns, row)
            if flag(row, "fixed_meaning") and uint(row, "recipes") == len(recipes):
                check(uint(row, "value") == full_set_value, (row, full_set_value))
    reference = one(rows, "reference_union")
    check(flag(reference, "complete") and flag(reference, "source_preserved")
          and flag(reference, "target_member") and flag(reference, "value_exact"), reference)
    reference_value = oracle(exporter, "reference", start, target,
                             saved(rows, ".reference.pb"), columns)
    check(uint(reference_value, "value") == uint(reference, "score"), (reference, reference_value))
    check(all(flag(reference_value, key) for key in
              ("start_member", "target_member", "observations_preserved")), reference_value)


def production_fixture(exporter, root, name, case):
    directory = root / (name + "-input")
    check(not directory.exists(), directory)
    literal = oracle(exporter, "production-export", directory, case)
    check(literal.get("kind") == "production_fixture" and literal.get("case") == case, literal)
    check(uint(literal, "columns") > 0 and uint(literal, "source_nodes") > 0
          and uint(literal, "source_edges") > 0 and uint(literal, "source_parses") > 0
          and uint(literal, "target_parses") > 0
          and 0 < uint(literal, "expected_ua") <= uint(literal, "columns"), literal)
    check(not flag(literal, "target_initial_member"), literal)
    for endpoint, value_key, parses_key in (("SOURCE", "source_value", "source_parses"),
                                            ("TARGET", "target_value", "target_parses"),
                                            ("START", "source_value", None)):
        actual = oracle(exporter, "production-value", case, directory / (endpoint + ".pb"))
        check(uint(actual, "value") == uint(literal, value_key)
              and uint(actual, "parses") == (1 if parses_key is None else uint(literal, parses_key)),
              (endpoint, literal, actual))
    return directory, literal


def attribution_checks(rows, requested, empty=False, numerical=True):
    policy, attribution = one(rows, "endpoint_policy"), one(rows, "attribution")
    check(flag(policy, "attribution") is requested
          and flag(attribution, "requested") is requested, (policy, attribution))
    for key in ("requested_subsets", "requested_orders", "executed_subsets",
                "executed_orders", "executed_pair_checks", "derived_subsets",
                "derived_orders", "skipped_subsets", "skipped_orders"):
        uint(attribution, key)
    if not requested:
        check(attribution.get("reason") == "disabled"
              and all(uint(attribution, key) == 0 for key in
                      ("executed_subsets", "executed_orders", "executed_pair_checks",
                       "derived_subsets", "derived_orders")), attribution)
        check(not any(of(rows, kind) for kind in ("subset", "order", "interaction")), rows)
    elif empty:
        check(attribution.get("reason") == "empty_inventory"
              and all(uint(attribution, key) == 0 for key in
                      ("executed_subsets", "executed_orders", "executed_pair_checks")), attribution)
        summary = one(rows, "endpoint_summary")
        check(uint(summary, "subsets") == uint(summary, "orders") == 0
              and flag(summary, "value_exact") is numerical, summary)
        subset = one(rows, "subset")
        check(uint(subset, "mask") == 0, subset)
        if not numerical:
            check(not flag(subset, "bounds_available") and not flag(subset, "gain_available"), subset)
        check(uint(attribution, "derived_subsets") == 1
              and uint(attribution, "requested_subsets") == 1
              and uint(attribution, "derived_orders") == uint(attribution, "requested_orders")
              == len(of(rows, "order")) == 2, attribution)
        check(not of(rows, "interaction"), "empty inventory manufactured an interaction")
        for row in [subset, *of(rows, "order")]:
            check(flag(row, "derived") and uint(row, "work") == 0
                  and row.get("reason") == "empty_inventory_completed_main_baseline"
                  and flag(row, "value_exact") is numerical, row)
            if numerical:
                check(flag(row, "complete") and uint(row, "value") == uint(summary, "final_value"), row)
                if row["kind"] == "subset":
                    exact_bounds(row, "value")
        check(flag(attribution, "baseline_complete") is numerical, attribution)
    else:
        summary = one(rows, "endpoint_summary")
        check(attribution.get("reason") == "bounded_inventory"
              and flag(attribution, "baseline_complete")
              and uint(attribution, "derived_subsets") == uint(attribution, "derived_orders") == 0
              and uint(attribution, "requested_subsets") == len(of(rows, "subset"))
              and uint(attribution, "requested_orders") == len(of(rows, "order"))
              and uint(attribution, "executed_subsets") == uint(summary, "subsets")
              and uint(attribution, "executed_orders") == uint(summary, "orders"), attribution)


def production_dependency_checks(rows, literal, recipes, steps):
    """Derive prerequisites from public concrete references, including edge ownership."""
    # The public executable exposes fresh branches of one immutable SOURCE, not
    # an external capture API. Missing cross-macro witness edges are the stale
    # meaning exercised here; arbitrary externally changed captures are outside
    # this caller's observable interface.
    initial_nodes = uint(literal, "source_nodes")
    by_macro = {uint(recipe, "macro"): recipe for recipe in recipes}
    ranges = {uint(step, "macro"): (uint(step, "old_edges"), uint(step, "output_edges"))
              for step in steps}
    required, old_endpoint_edges = {}, []

    def reference(row, prefix, macro):
        base = uint(row, prefix + "base" if prefix else "base_node")
        creator = uint(row, prefix + "creator")
        connector = uint(row, prefix + "connector")
        if base != MAX:
            check(base < initial_nodes and creator == connector == MAX, row)
            return 0
        check(creator < macro and creator in by_macro and connector != MAX, row)
        check(connector < uint(by_macro[creator], "productions"), row)
        return 1 << creator

    for recipe, step in zip(recipes, steps):
        macro = uint(recipe, "macro")
        local = sorted([row for row in of(rows, "recipe_production")
                        if uint(row, "macro") == macro], key=lambda row: uint(row, "row"))
        check([uint(row, "row") for row in local] == list(range(uint(recipe, "productions"))),
              (recipe, local))
        check(len({uint(row, "node") for row in local}) == len(local), local)
        dependencies, edge_count = 0, 1  # the sole port attachment is also required
        for production in local:
            index, arity = uint(production, "row"), uint(production, "arity")
            check(arity > 0 and uint(production, "node") < uint(step, "output_nodes")
                  and uint(production, "anchor") < uint(step, "old_nodes"), production)
            uint(production, "target_node")
            flag(production, "reused")
            children = sorted([row for row in of(rows, "recipe_production_child")
                               if uint(row, "macro") == macro and uint(row, "row") == index],
                              key=lambda row: uint(row, "ordinal"))
            check(len(children) == arity
                  and [uint(row, "ordinal") for row in children] == list(range(arity))
                  and [uint(row, "clade") for row in children] == list(range(arity)),
                  (production, children))
            edge_count += arity
            for child in children:
                child_local = uint(child, "child_local")
                if child_local != MAX:
                    check(child_local < index
                          and all(uint(child, "child_" + key) == MAX
                                  for key in ("base", "creator", "connector")), child)
                else:
                    dependencies |= reference(child, "child_", macro)
        check(edge_count == uint(recipe, "required_edges"), (recipe, edge_count))
        nodes = [row for row in of(rows, "recipe_node") if uint(row, "macro") == macro]
        check({row.get("field") for row in nodes}
              == ({"parent", "root"} if local else {"parent", "root", "attachment_root"})
              and len(nodes) == (2 if local else 3), nodes)
        for node in nodes:
            check(node.get("field") in {"parent", "root", "attachment_root"}, node)
            dependencies |= reference(node, "", macro)
        witnesses = [row for row in of(rows, "recipe_witness") if uint(row, "macro") == macro]
        check(witnesses and sorted(uint(row, "ordinal") for row in witnesses)
              == list(range(len(witnesses))), (recipe, witnesses))
        for witness in witnesses:
            captured = uint(witness, "captured_edge")
            check(captured < uint(step, "old_edges"), witness)
            dependencies |= reference(witness, "parent_", macro)
            dependencies |= reference(witness, "child_", macro)
            uint(witness, "clade")
            owners = [creator for creator, (first, end) in ranges.items()
                      if creator < macro and first <= captured < end]
            check(len(owners) <= 1, (witness, owners))
            if owners:
                dependencies |= 1 << owners[0]
                if uint(witness, "parent_base") != MAX and uint(witness, "child_base") != MAX:
                    old_endpoint_edges.append((macro, owners[0], witness))
        declared = uint(recipe, "dependencies")
        check(declared < (1 << macro) and dependencies & ~declared == 0,
              (recipe, "independently required", dependencies))
        required[macro] = dependencies
    check(len(of(rows, "recipe_production")) == sum(uint(row, "productions") for row in recipes), rows)
    check(len(of(rows, "recipe_production_child"))
          == sum(uint(row, "arity") for row in of(rows, "recipe_production")), rows)
    return required, old_endpoint_edges


def production_anchors(rows, exporter, case, family, literal):
    productions = sorted(of(rows, "recipe_production"),
                         key=lambda row: (uint(row, "macro"), uint(row, "row")))
    nodes = {(uint(row, "macro"), uint(row, "row")): uint(row, "node") for row in productions}
    check(len(nodes) == len(productions), productions)
    steps = [row for row in of(rows, "replay_step")
             if uint(row, "branch") == 0 and flag(row, "complete")]
    recipes = sorted(of(rows, "recipe"), key=lambda row: uint(row, "macro"))
    if steps:
        expected_nodes, expected_edges = uint(steps[-1], "output_nodes"), uint(steps[-1], "output_edges")
    elif recipes:
        expected_nodes, expected_edges = uint(recipes[0], "old_nodes"), uint(recipes[0], "old_edges")
    else:
        expected_nodes, expected_edges = uint(literal, "source_nodes"), uint(literal, "source_edges")
    tokens = []
    for row in productions:
        if flag(row, "reused"):
            continue
        macro, index, arity = uint(row, "macro"), uint(row, "row"), uint(row, "arity")
        children = sorted([child for child in of(rows, "recipe_production_child")
                           if uint(child, "macro") == macro and uint(child, "row") == index],
                          key=lambda child: uint(child, "ordinal"))
        check([uint(child, "ordinal") for child in children] == list(range(arity))
              and [uint(child, "clade") for child in children] == list(range(arity)), (row, children))
        resolved = []
        for child in children:
            local, base = uint(child, "child_local"), uint(child, "child_base")
            creator, connector = uint(child, "child_creator"), uint(child, "child_connector")
            if local != MAX:
                check(local < index and base == creator == connector == MAX, child)
                key = (macro, local)
            elif base != MAX:
                check(creator == connector == MAX, child)
                resolved.append(base)
                continue
            else:
                check(creator < macro and connector != MAX, child)
                key = (creator, connector)
            check(key in nodes, (child, key))
            resolved.append(nodes[key])
        # Public main-FAMILY identity: Current runtime IDs are persisted wire
        # IDs. The independent reader resolves those IDs through its own map.
        tokens.append(":".join(str(value) for value in
                               [uint(row, "node"), uint(row, "anchor"), arity, *resolved]))
    literal_edges = uint(literal, "source_edges") + len(recipes) + sum(
        uint(row, "arity") for row in productions if not flag(row, "reused"))
    check(expected_edges == literal_edges, ("exact atomic closure edge inventory", expected_edges, literal_edges))
    actual = oracle(exporter, "production-anchors", case, family,
                    expected_nodes, expected_edges, len(tokens), *tokens)
    check(actual.get("kind") == "production_anchor_oracle"
          and uint(actual, "anchored_nodes") == len(tokens)
          and uint(actual, "nodes") == expected_nodes and uint(actual, "edges") == expected_edges
          and all(flag(actual, key) for key in
                  ("genomes_preserved", "metadata_preserved", "all_appended_nodes",
                   "literal_children_preserved")), actual)


def production_report_math(rows, exporter, case, directory, literal, attribution=True,
                           recipe_policy="production", full_target=True, allow_capped=False):
    columns = uint(literal, "columns")
    summary = inspect_report(rows, "replay", columns, recipe_policy=recipe_policy,
                             expected_ua=uint(literal, "expected_ua"),
                             expected_values={"start": uint(literal, "source_value"),
                                              "target": uint(literal, "target_value")})
    check((flag(summary, "complete") or not full_target) and flag(summary, "value_exact")
          and (not flag(summary, "capped") or allow_capped) and flag(summary, "source_start_member")
          and flag(summary, "target_member") is full_target
          and uint(summary, "initial_value") == uint(literal, "source_value"), summary)
    recipes = sorted(of(rows, "recipe"), key=lambda row: uint(row, "macro"))
    check(0 < len(recipes) <= 4 and uint(summary, "recipes") == len(recipes)
          and [uint(row, "macro") for row in recipes] == list(range(len(recipes))), recipes)
    steps = [row for row in of(rows, "replay_step") if uint(row, "branch") == 0]
    check(len(steps) == len(recipes), (recipes, steps))
    n, e, previous = uint(literal, "source_nodes"), uint(literal, "source_edges"), uint(literal, "source_value")
    bounds = []
    for recipe, step in zip(recipes, steps):
        check(recipe.get("producer") == step.get("producer") == "production", (recipe, step))
        check(all(flag(recipe, key) for key in
                  ("changed", "prefix_preserved", "observations_preserved", "single_port", "canonical_keys_unique")), recipe)
        check(uint(recipe, "macro") == uint(step, "macro")
              and uint(recipe, "dependencies") == uint(step, "dependencies")
              and all(flag(step, key) for key in
                      ("complete", "value_exact", "old_parses_preserved", "old_payload_preserved"))
              and not flag(step, "prediction_available")
              and uint(step, "current_before") == previous, step)
        check(uint(recipe, "old_nodes") == uint(step, "old_nodes") == n
              and uint(recipe, "old_edges") == uint(step, "old_edges") == e
              and uint(recipe, "added_nodes") == uint(step, "added_nodes")
              and uint(recipe, "added_edges") == uint(step, "added_edges"), (recipe, step))
        n += uint(step, "added_nodes")
        e += uint(step, "added_edges")
        check(uint(step, "output_nodes") == n and uint(step, "output_edges") == e
              and uint(step, "added_edges") > 0, step)
        bounds.append(f"{n}:{e}")
        previous = uint(step, "value")
    required, old_endpoint_edges = production_dependency_checks(rows, literal, recipes, steps)
    family, context = saved(rows, ".family.pb"), saved(rows, ".context.pb")
    production_anchors(rows, exporter, case, family, literal)
    owned = oracle(exporter, "production-owned", case, directory / "SOURCE.pb", family,
                   context, directory / "TARGET.pb")
    check(owned.get("kind") == "production_owned_oracle"
          and uint(owned, "value") == uint(owned, "context_value") == previous == uint(summary, "final_value")
          and uint(owned, "actual_ua") == uint(literal, "expected_ua")
          and all(flag(owned, key) for key in
                  ("old_span_preserved", "context_member"))
          and flag(owned, "target_member") is full_target, owned)
    check(previous <= min(uint(literal, "source_value"), uint(literal, "target_value")), (literal, owned))
    for phase, member in (("source_start", True), ("source_target", False), ("main_target", full_target)):
        matches = [row for row in of(rows, "membership") if row.get("phase") == phase]
        check(len(matches) == 1 and flag(matches[0], "complete")
              and flag(matches[0], "member") is member
              and flag(matches[0], "genotypes_ignored"), (phase, matches))
    for step in of(rows, "replay_step"):
        check(not flag(step, "prediction_available"), step)
    # A binary regional prediction cannot stand in for the actual full-family score.
    check(not any(row.get("exact") is True for row in of(rows, "regional_query")), rows)
    values = {}
    full_mask = (1 << len(recipes)) - 1
    for index, step in enumerate(steps):
        actual = oracle(exporter, "production-subset", case, directory / "SOURCE.pb", family,
                        (1 << (index + 1)) - 1, len(recipes), *bounds)
        check(actual.get("kind") == "production_subset_oracle"
              and uint(actual, "mask") == (1 << (index + 1)) - 1
              and uint(actual, "value") == uint(step, "value") and uint(actual, "parses") > 0,
              (step, actual))
    full_value = uint(actual, "value")
    if attribution:
        subset_rows = of(rows, "subset")
        policy = one(rows, "endpoint_policy")
        declared = min(1 << min(uint(policy, "subset_bits"), len(recipes)), uint(policy, "max_subsets"))
        check([uint(row, "mask") for row in subset_rows] == list(range(declared)), subset_rows)
        for row in subset_rows:
            mask = uint(row, "mask")
            closed = all(not(mask & (1 << i)) or uint(recipe, "dependencies") & ~mask == 0
                         for i, recipe in enumerate(recipes))
            independently_closed = all(not(mask & (1 << i)) or dependencies & ~mask == 0
                                       for i, dependencies in required.items())
            check(flag(row, "closed") is closed and (not closed or independently_closed), row)
            if not closed:
                check(not flag(row, "feasible") and not flag(row, "value_exact"), row)
                continue
            if not flag(row, "feasible"):
                check(not flag(row, "value_exact") and not flag(row, "fixed_meaning"), row)
                continue
            if not flag(row, "complete"):
                check(not flag(row, "value_exact"), row)
                continue
            check(flag(row, "value_exact") and flag(row, "fixed_meaning"), row)
            actual = oracle(exporter, "production-subset", case, directory / "SOURCE.pb", family,
                            mask, len(recipes), *bounds)
            check(uint(actual, "mask") == mask and uint(actual, "value") == uint(row, "value")
                  and uint(actual, "parses") > 0, (row, actual))
            values[mask] = uint(actual, "value")
        check(values.get(0) == uint(literal, "source_value") and values.get(full_mask) == full_value, values)
        for row in of(rows, "interaction"):
            if not flag(row, "available"):
                continue
            first, second, base = uint(row, "first"), uint(row, "second"), uint(row, "prerequisites")
            check(first < second < len(recipes) and not(base & ((1 << first) | (1 << second))), row)
            masks = (base, base | (1 << first), base | (1 << second), base | (1 << first) | (1 << second))
            check(all(mask in values for mask in masks), (row, values))
            interaction = values[masks[1]] + values[masks[2]] - values[masks[3]] - values[masks[0]]
            low = uint(row, "lower_magnitude") * (-1 if flag(row, "lower_negative") else 1)
            high = uint(row, "upper_magnitude") * (-1 if flag(row, "upper_negative") else 1)
            check(low <= interaction <= high and (not flag(row, "exact") or low == high == interaction), row)
        for row in of(rows, "order"):
            ordinal = uint(row, "ordinal")
            check(ordinal in (0, 1), row)
            ordered_steps = [step for step in of(rows, "replay_step")
                             if uint(step, "branch") == 1000 + ordinal and flag(step, "complete")]
            pending, done, expected = set(range(len(recipes))), 0, []
            while pending:
                ready = [macro for macro in pending
                         if uint(recipes[macro], "dependencies") & ~done == 0]
                check(ready, ("cyclic order prerequisites", recipes))
                macro = (min if ordinal == 0 else max)(ready)
                expected.append(macro)
                pending.remove(macro)
                done |= 1 << macro
            actual_sequence = [uint(step, "macro") for step in ordered_steps]
            check(actual_sequence == expected[:len(actual_sequence)], (row, actual_sequence, expected))
            if not flag(row, "feasible"):
                check(not flag(row, "value_exact") and not flag(row, "fixed_meaning"), row)
            elif all(flag(row, key) for key in ("complete", "value_exact", "fixed_meaning")):
                check(uint(row, "value") == full_value and actual_sequence == expected, (row, full_value))
    attribution_checks(rows, attribution)
    return recipes, old_endpoint_edges


def production_controls(caller, exporter, root, invoke):
    # These fixtures are literal test-author graphs, never captured producer output.
    defaults = ["--recipes", "production", "--min-leaves", "4", "--max-leaves", "14",
                "--max-cuts", "4", "--production-nodes", "32", "--production-edges", "256",
                "--reference", "off", "--attribution", "on", "--orders", "2"]

    def panel(name, case, extra=(), mode="replay"):
        directory, literal = production_fixture(exporter, root, name, case)
        options = defaults + ["--mode", mode] + list(extra)
        rows = invoke(name, directory, extra=options)
        return rows, directory, literal

    for case, leaves in (("star", "6"), ("chain", "5"), ("unary", "6"), ("coherent", "4"),
                         ("edge-dependency", None)):
        extra = [] if leaves is None else ["--min-leaves", leaves, "--max-leaves", leaves]
        if case == "edge-dependency":
            extra = ["--min-leaves", "4", "--max-leaves", "9"]
        rows, directory, literal = panel("production-" + case, case, extra)
        recipes, old_endpoint_edges = production_report_math(rows, exporter, case, directory, literal)
        productions = of(rows, "recipe_production")
        if case == "star":
            check(len(recipes) == 1 and [uint(row, "arity") for row in productions] == [3, 3, 2], rows)
            check(uint(one(rows, "endpoint_summary"), "final_value") < uint(literal, "source_value"), rows)
        elif case == "chain":
            check(any(uint(recipe, "productions") >= 3 for recipe in recipes)
                  and len(productions) > len(recipes)
                  and any(uint(row, "child_local") != MAX for row in of(rows, "recipe_production_child")), rows)
        elif case == "unary":
            check(any(uint(row, "arity") == 1 for row in productions), rows)
        elif case == "coherent":
            check(uint(literal, "source_parses") > 1
                  and any(uint(row, "reused_subtrees") >= 2 for row in of(rows, "candidate")), rows)
        elif case == "edge-dependency":
            check(old_endpoint_edges, "no appended-edge prerequisite with two initial-base endpoints was exercised")
            for macro, creator, witness in old_endpoint_edges:
                singleton = [row for row in of(rows, "subset") if uint(row, "mask") == (1 << macro)]
                check(len(singleton) == 1 and not flag(singleton[0], "closed")
                      and not flag(singleton[0], "feasible") and not flag(singleton[0], "value_exact"),
                      (creator, witness, singleton))
            # Reverse is a dependency-respecting priority, not an instruction to
            # execute the dependent singleton. Both completed order branches
            # must therefore retain the creator before this old-node witness.
            check({uint(row, "ordinal") for row in of(rows, "order")} == {0, 1}, rows)
            for order in of(rows, "order"):
                sequence = [uint(step, "macro") for step in of(rows, "replay_step")
                            if uint(step, "branch") == 1000 + uint(order, "ordinal")
                            and flag(step, "complete")]
                for macro, creator, witness in old_endpoint_edges:
                    if macro in sequence:
                        check(creator in sequence and sequence.index(creator) < sequence.index(macro),
                              (order, witness, sequence))

    rows, directory, literal = panel("production-attribution-off", "star",
                                     ["--min-leaves", "6", "--max-leaves", "6", "--attribution", "off"])
    production_report_math(rows, exporter, "star", directory, literal, attribution=False)

    rows, directory, literal = panel("production-both-policy", "star",
                                     ["--min-leaves", "6", "--max-leaves", "6", "--recipes", "both"])
    production_report_math(rows, exporter, "star", directory, literal, recipe_policy="both")

    # Each published macro must be complete. The inner unary can complete before
    # a repeated-key outer closure refuses; other refusals below retain Source.
    for name, case, extra in (("double-unary", "double-unary", []),
                               ("coherent-node-cap", "coherent", ["--production-nodes", "2"]),
                               ("star-node-cap", "star", ["--production-nodes", "1"]),
                               ("star-edge-cap", "star", ["--production-edges", "1"]),
                               ("star-work-cap", "star", ["--work", "1"]),
                               ("chain-candidate-cap", "chain", ["--max-candidates", "1"])):
        rows, directory, literal = panel("production-" + name, case, extra)
        work = 1 if name == "star-work-cap" else 20_000_000_000
        summary = inspect_report(rows, "replay", uint(literal, "columns"), work,
                                 recipe_policy="production",
                                 expected_ua=uint(literal, "expected_ua"),
                                 expected_values={"start": uint(literal, "source_value"),
                                                  "target": uint(literal, "target_value")})
        check(not flag(summary, "search_exhausted"), summary)
        if name == "chain-candidate-cap":
            # A finite candidate prefix can happen to finish this small target.
            check(uint(summary, "recipes") <= 1, summary)
            if flag(summary, "value_exact"):
                family = saved(rows, ".family.pb")
                production_anchors(rows, exporter, case, family, literal)
                actual = oracle(exporter, "production-value", case, family)
                check(uint(actual, "value") == uint(summary, "final_value"), (summary, actual))
            continue
        if name == "double-unary":
            declines = [row for row in of(rows, "coverage") if row.get("status") == "production_unsupported"]
            check(declines and any(any(word in row["reason"].lower() for word in ("collision", "canonical", "same-key"))
                                  for row in declines), declines)
            recipes, _ = production_report_math(rows, exporter, case, directory, literal, full_target=False)
            productions = of(rows, "recipe_production")
            steps = [row for row in of(rows, "replay_step") if uint(row, "branch") == 0]
            check(len(recipes) == len(productions) == len(steps) == 1
                  and uint(recipes[0], "productions") == 1
                  and uint(productions[0], "arity") == 1 and not flag(productions[0], "reused")
                  and uint(steps[0], "added_nodes") == 1 and uint(steps[0], "added_edges") == 2
                  and uint(steps[0], "value") == uint(literal, "source_value"), rows)
            # The owned oracle checks the exact old+single-unary two-key
            # language and the absent double-unary target, not only this count.
            actual = oracle(exporter, "production-value", case, saved(rows, ".family.pb"))
            check(uint(actual, "parses") == 2
                  and uint(actual, "value") == uint(literal, "source_value"), actual)
            continue
        check(not flag(summary, "target_member") and uint(summary, "recipes") == 0
              and not any(of(rows, kind) for kind in
                          ("recipe", "recipe_node", "recipe_witness", "recipe_production",
                           "recipe_production_child", "replay_step")), rows)
        if name != "star-work-cap":
            check(any(row.get("status") == "production_cap" for row in of(rows, "coverage")), rows)
        if flag(summary, "value_exact"):
            check(uint(summary, "final_value") == uint(literal, "source_value"), summary)
        if name == "star-work-cap":
            check(flag(summary, "capped") and not flag(summary, "complete"), summary)
        # A saved family, if publication was reached, must remain exactly the
        # old grammar; an unavailable baseline need not publish a context.
        families = [pathlib.Path(row["path"]) for row in of(rows, "saved")
                    if row.get("path", "").endswith(".family.pb")]
        check(len(families) <= 1, families)
        if families:
            actual = oracle(exporter, "production-value", case, families[0])
            check(uint(actual, "value") == uint(literal, "source_value")
                  and uint(actual, "parses") == uint(literal, "source_parses"), (literal, actual))
            contexts = [pathlib.Path(row["path"]) for row in of(rows, "saved")
                        if row.get("path", "").endswith(".context.pb")]
            check(len(contexts) <= 1, contexts)
            if contexts:
                owned = oracle(exporter, "production-owned", case, directory / "SOURCE.pb",
                               families[0], contexts[0], directory / "TARGET.pb")
                check(uint(owned, "value") == uint(owned, "context_value") == uint(literal, "source_value")
                      and uint(owned, "actual_ua") == uint(literal, "expected_ua")
                      and flag(owned, "old_span_preserved") and flag(owned, "context_member")
                      and not flag(owned, "target_member"), owned)

    # Empty inventory derives zero-work records only from a completed baseline.
    for mode in ("replay", "structure"):
        name = "production-identity-" + mode
        directory, literal = production_fixture(exporter, root, name, "star")
        rows = invoke(name, directory, target="START", extra=defaults + ["--mode", mode])
        summary = inspect_report(rows, mode, uint(literal, "columns"), recipe_policy="production",
                                 expected_ua=uint(literal, "expected_ua"),
                                 expected_values={"start": uint(literal, "source_value"),
                                                  "target": uint(literal, "source_value")})
        check(uint(summary, "recipes") == 0 and flag(summary, "target_member"), summary)
        attribution_checks(rows, True, empty=True, numerical=mode == "replay")

    for option, value in (("--recipes", "unknown"), ("--attribution", "unknown"),
                          ("--production-nodes", "0"), ("--production-nodes", "129"),
                          ("--production-edges", "0"), ("--production-edges", "1025")):
        report = root / ("production-invalid-" + option[2:] + "-" + value + ".jsonl")
        run([caller, directory / "START.pb", directory / "TARGET.pb", report,
             "--source", directory / "SOURCE.pb", option, value], expected=2)
        check(not report.exists(), report)


def goal_owned_checks(owned, language):
    keys, parses = {"initial": (3, 3), "lower": (4, 4),
                    "goal": (6, 6), "ready": (4, 5)}[language]
    check(owned.get("language") == language and uint(owned, "unique_keys") == keys
          and uint(owned, "parses") == parses
          and flag(owned, "goal_member") is (language == "goal"), owned)


def goal_prefix_math(rows, exporter, directory, literal, languages, max_recipes, publication=False):
    """Check zero-row attachment prefixes without prescribing a cap's phase."""
    summary = inspect_report(rows, "replay", uint(literal, "columns"), recipe_policy="production",
                             expected_ua=uint(literal, "expected_ua"),
                             expected_values={"start": uint(literal, "source_value"),
                                              "target": uint(literal, "target_value")})
    check(not flag(summary, "target_member"), summary)
    recipes = sorted(of(rows, "recipe"), key=lambda row: uint(row, "macro"))
    steps = [row for row in of(rows, "replay_step") if uint(row, "branch") == 0]
    check(len(recipes) == len(steps) == uint(summary, "recipes") <= max_recipes
          and [uint(row, "macro") for row in recipes] == list(range(len(recipes))), recipes)
    n, e, value = uint(literal, "source_nodes"), uint(literal, "source_edges"), uint(literal, "source_value")
    if flag(summary, "value_exact"):
        check(uint(summary, "initial_value") == uint(summary, "final_value") == value, summary)
    bounds = []
    for recipe, step in zip(recipes, steps):
        check(recipe.get("producer") == step.get("producer") == "production"
              and uint(recipe, "macro") == uint(step, "macro")
              and uint(recipe, "dependencies") == uint(step, "dependencies")
              and all(flag(recipe, key) for key in
                      ("changed", "prefix_preserved", "observations_preserved", "single_port", "canonical_keys_unique"))
              and all(flag(step, key) for key in
                      ("complete", "value_exact", "old_parses_preserved", "old_payload_preserved"))
              and not flag(step, "prediction_available")
              and uint(step, "current_before") == uint(step, "value") == value, (recipe, step))
        check(uint(recipe, "old_nodes") == uint(step, "old_nodes") == uint(step, "output_nodes") == n
              and uint(recipe, "old_edges") == uint(step, "old_edges") == e
              and uint(recipe, "productions") == uint(recipe, "added_nodes") == uint(step, "added_nodes") == 0
              and uint(recipe, "added_edges") == uint(step, "added_edges") == 1, (recipe, step))
        e += 1
        check(uint(step, "output_edges") == e, step)
        bounds.append(f"{n}:{e}")
    production_dependency_checks(rows, literal, recipes, steps)
    check(not of(rows, "regional_query")
          and all(not flag(row, "prediction_available") for row in of(rows, "replay_step")), rows)
    families = [pathlib.Path(row["path"]) for row in of(rows, "saved")
                if row.get("path", "").endswith(".family.pb")]
    contexts = [pathlib.Path(row["path"]) for row in of(rows, "saved")
                if row.get("path", "").endswith(".context.pb")]
    check(len(families) <= 1 and len(contexts) <= 1 and (not contexts or families), (families, contexts))
    if publication or recipes:
        check(families and contexts, "executed prefix requires independently checked publication")
    if families:
        family = families[0]
        production_anchors(rows, exporter, "goal-distracted", family, literal)
        actual = oracle(exporter, "production-value", "goal-distracted", family)
        check(uint(actual, "value") == value, actual)
        if flag(summary, "value_exact"):
            check(uint(summary, "final_value") == value, summary)
        if contexts:
            owned = oracle(exporter, "production-owned", "goal-distracted", directory / "SOURCE.pb",
                           family, contexts[0], directory / "TARGET.pb")
            check(owned.get("language") in languages
                  and uint(owned, "value") == uint(owned, "context_value") == value
                  and uint(owned, "actual_ua") == uint(literal, "expected_ua")
                  and flag(owned, "old_span_preserved") and flag(owned, "context_member")
                  and not flag(owned, "target_member"), owned)
            goal_owned_checks(owned, owned["language"])
        for index, step in enumerate(steps):
            actual = oracle(exporter, "production-subset", "goal-distracted", directory / "SOURCE.pb",
                            family, (1 << (index + 1)) - 1, len(recipes), *bounds)
            check(uint(actual, "value") == uint(step, "value"), (actual, step))
        for row in of(rows, "subset"):
            mask = uint(row, "mask")
            check(mask < (1 << len(recipes)), row)
            closed = all(not(mask & (1 << index)) or uint(recipe, "dependencies") & ~mask == 0
                         for index, recipe in enumerate(recipes))
            check(flag(row, "closed") is closed, row)
            if not closed or not flag(row, "feasible"):
                check(not flag(row, "value_exact"), row)
            elif all(flag(row, key) for key in ("complete", "value_exact", "fixed_meaning")):
                actual = oracle(exporter, "production-subset", "goal-distracted", directory / "SOURCE.pb",
                                family, mask, len(recipes), *bounds)
                check(uint(actual, "value") == uint(row, "value") == value, (row, actual))
    for row in of(rows, "interaction"):
        if flag(row, "available"):
            low = uint(row, "lower_magnitude") * (-1 if flag(row, "lower_negative") else 1)
            high = uint(row, "upper_magnitude") * (-1 if flag(row, "upper_negative") else 1)
            check(low <= 0 <= high and (not flag(row, "exact") or low == high == 0), row)
    for row in of(rows, "order"):
        if all(flag(row, key) for key in ("feasible", "complete", "value_exact", "fixed_meaning")):
            check(uint(row, "value") == value, row)
        elif not flag(row, "feasible"):
            check(not flag(row, "value_exact"), row)
    return recipes, steps


def goal_report(rows, max_cuts, max_candidates, member):
    status, summary = one(rows, "goal_status"), one(rows, "endpoint_summary")
    check(status.get("status") in {"represented", "partial", "blocked", "capped", "unsupported",
                                  "no_goal", "no_pending_goal"}
          and flag(status, "regional_member") is member and not flag(status, "whole_target_member")
          and uint(status, "cuts") == uint(summary, "cuts") <= max_cuts, status)
    records, probes = of(rows, "goal_obligation"), of(rows, "goal_probe")
    check(uint(status, "records") == len(records) and uint(status, "probes") == len(probes)
          and uint(status, "selection_used") == len(records) + len(probes) <= max_candidates, status)
    by_id = {uint(row, "record"): row for row in records}
    check(len(by_id) == len(records), records)
    for row in records:
        check(row.get("role") in {"goal", "carrier", "prerequisite"}
              and uint(row, "selection_used") <= uint(status, "selection_used"), row)
        for key in ("parent", "clade", "anchor", "target", "target_wire_id", "blocker", "blocker_target", "epoch"):
            uint(row, key)
        parent = uint(row, "parent_record")
        check((row["role"] == "prerequisite" and parent in by_id and parent != row["record"])
              or (row["role"] != "prerequisite" and parent == MAX), row)
    for row in probes:
        check(uint(row, "record") in by_id
              and row.get("status") in {"constructible", "represented", "blocker", "unsupported", "cap"}
              and uint(row, "selection_used") <= uint(status, "selection_used"), row)
        for key in ("blocker", "blocker_target", "epoch", "work"):
            uint(row, key)
        if row["status"] == "blocker":
            check(row["blocker"] != MAX and row["blocker_target"] != MAX, row)
        else:
            check(row["blocker"] == row["blocker_target"] == MAX, row)
    initial = uint(one(rows, "topology_diff"), "selected_cuts")
    indices = set(range(initial))
    for row in of(rows, "goal_cut"):
        check(uint(row, "record") in by_id, row)
        record = by_id[row["record"]]
        check(row.get("role") == record.get("role")
              and all(uint(row, key) == uint(record, key) for key in ("parent", "clade", "anchor", "target"))
              and uint(row, "index") < uint(row, "inventory") <= max_cuts
              and uint(row, "selection_used") <= uint(status, "selection_used"), row)
        uint(row, "epoch")
        indices.add(uint(row, "index"))
    check(indices == set(range(uint(status, "cuts"))), (indices, status))
    flag(status, "attempted")
    flag(status, "truncated")
    if not member and flag(status, "truncated"):
        check(summary.get("stop") == "goal_cap" and flag(summary, "capped")
              and not flag(summary, "complete"), (status, summary))
    if member:
        check(status.get("status") == "represented" and flag(status, "attempted"), status)
    else:
        check(status.get("status") in {"partial", "blocked", "capped", "unsupported"}, status)
    return status, by_id


def goal_controls(caller, exporter, root, invoke):
    defaults = ["--recipes", "production", "--min-leaves", "3", "--max-leaves", "9",
                "--max-cuts", "2", "--max-macros", "2", "--subset-bits", "2", "--max-subsets", "4",
                "--production-nodes", "32", "--production-edges", "256", "--max-candidates", "256",
                "--reference", "off", "--attribution", "on", "--orders", "2"]

    def panel(name, extra=(), selection="goal", expected=0):
        directory, literal = production_fixture(exporter, root, name, "goal-distracted")
        check(uint(literal, "source_nodes") == 28 and uint(literal, "source_edges") == 41
              and uint(literal, "columns") == uint(literal, "expected_ua") == 3, literal)
        focus = oracle(exporter, "production-focus", "goal-distracted", directory / "TARGET.pb")
        check(focus.get("kind") == "goal_focus_oracle" and type(focus.get("names")) is list
              and len(focus["names"]) == len(set(focus["names"])) == 9
              and all(type(name) is str and name for name in focus["names"])
              and focus["names"] == sorted(focus["names"])
              and uint(focus, "target_id") != uint(focus, "inner_id"), focus)
        options = defaults + ([] if selection is None else ["--selection", selection])
        options += list(extra(directory, focus) if callable(extra) else extra)
        inputs = {path: path.read_bytes() for path in
                  (directory / "SOURCE.pb", directory / "START.pb", directory / "TARGET.pb")}
        rows = invoke(name, directory, extra=options, expected=expected)
        check(all(path.read_bytes() == before for path, before in inputs.items()), "focus/selection changed an input")
        pairs = list(zip(options[::2], options[1::2]))
        ids = [value for option, value in pairs if option == "--focus-target-id"]
        if expected == 0 or of(rows, "endpoint_policy"):
            policy = one(rows, "endpoint_policy")
            check(policy.get("selection") == ("ready" if selection is None else selection)
                  and flag(policy, "focus_basis") is any(option == "--focus-basis" for option, _ in pairs)
                  and uint(policy, "focus_names") == sum(option == "--focus-name" for option, _ in pairs)
                  and uint(policy, "focus_target_id") == (int(ids[-1]) if ids else MAX), policy)
        return rows, directory, literal, focus

    ready = []
    for name, selection in (("goal-ready-default", None), ("goal-ready-explicit", "ready")):
        rows, directory, literal, _ = panel(name, selection=selection)
        check(one(rows, "endpoint_policy").get("selection") == "ready", rows)
        recipes, steps = goal_prefix_math(rows, exporter, directory, literal, {"ready"}, 2, publication=True)
        check(len(recipes) == len(steps) == 2, recipes)
        kinds = {"recipe", "recipe_node", "recipe_witness", "recipe_production", "recipe_production_child"}
        ready.append([{key: value for key, value in row.items() if key != "work"}
                      for row in rows if row["kind"] in kinds])
    check(ready[0] == ready[1], "omitted selection changed released ready edit identities")

    def exact_focus(directory, focus):
        return ["--focus-basis", directory / "TARGET.pb", "--focus-target-id", str(focus["target_id"]),
                *(value for name in focus["names"] for value in ("--focus-name", name))]

    for name, extra, focused in (("goal-two-cut", (), False), ("goal-focus-exact", exact_focus, True)):
        rows, directory, literal, focus = panel(name, extra)
        check(one(rows, "endpoint_policy").get("selection") == "goal", rows)
        recipes, dependencies = production_report_math(rows, exporter, "goal-distracted", directory, literal,
                                                       full_target=False, allow_capped=True)
        steps = [row for row in of(rows, "replay_step") if uint(row, "branch") == 0]
        check(len(recipes) == len(steps) == 2 and uint(recipes[0], "productions") == 0
              and uint(recipes[0], "added_nodes") == 0 and uint(recipes[0], "added_edges") == 1
              and uint(recipes[1], "productions") == uint(recipes[1], "added_nodes") == 1
              and uint(recipes[1], "added_edges") == 2
              and [uint(row, "arity") for row in of(rows, "recipe_production")] == [1]
              and any(macro == 1 and creator == 0 for macro, creator, _ in dependencies), rows)
        singleton = [row for row in of(rows, "subset") if uint(row, "mask") == 2]
        check(len(singleton) == 1 and not flag(singleton[0], "closed")
              and not flag(singleton[0], "feasible") and not flag(singleton[0], "value_exact"), singleton)
        status, records = goal_report(rows, 2, 256, True)
        seed = one(rows, "goal_seed")
        check(flag(seed, "focused") is focused and flag(seed, "continued")
              and 0 < uint(seed, "carriers_retained") <= uint(seed, "carrier_candidates")
              and uint(seed, "carriers_retained") <= 2
              and uint(seed, "target_wire_id") == uint(seed, "placement_wire_id") == uint(focus, "target_id")
              and uint(status, "target") == uint(seed, "target")
              and uint(status, "placement_target") == uint(seed, "placement_target"), seed)
        flag(seed, "truncated")
        check(any(row.get("role") == "prerequisite" and any(
                  probe.get("status") == "blocker" and uint(probe, "record") == uint(row, "parent_record")
                  and uint(probe, "blocker") == uint(row, "parent") for probe in of(rows, "goal_probe"))
                  for row in records.values()), "no actual-blocker child obligation exercised")
        parent = [row for row in of(rows, "recipe_node") if uint(row, "macro") == 1 and row.get("field") == "parent"]
        anchor = [row for row in of(rows, "recipe_node") if uint(row, "macro") == 1 and row.get("field") == "root"]
        cut_id = uint(recipes[1], "cut")
        selected = ([row for row in of(rows, "cut") if uint(row, "ordinal") == cut_id]
                    + [row for row in of(rows, "goal_cut") if uint(row, "index") == cut_id])
        check(len(parent) == len(anchor) == 1 and uint(parent[0], "base_node") == uint(seed, "parent")
              and uint(anchor[0], "base_node") == uint(seed, "anchor")
              and selected and all(uint(row, "parent") == uint(seed, "parent")
                                   and uint(row, "clade") == uint(seed, "clade") for row in selected),
              (seed, parent, anchor, selected))
        owned = oracle(exporter, "production-owned", "goal-distracted", directory / "SOURCE.pb",
                       saved(rows, ".family.pb"), saved(rows, ".context.pb"), directory / "TARGET.pb")
        goal_owned_checks(owned, "goal")
        if focused:
            binding = one(rows, "focus_binding")
            check(binding.get("status") == "bound" and flag(binding, "complete")
                  and uint(binding, "target_wire_id") == uint(focus, "target_id")
                  and uint(binding, "names") == 9
                  and uint(binding, "target_bytes") == uint(binding, "basis_bytes")
                  == (directory / "TARGET.pb").stat().st_size
                  and uint(binding, "comparison_work") >= uint(binding, "target_bytes"), binding)

    for name, extra, cuts, candidates in (("goal-cut-cap", ["--max-cuts", "1"], 1, 256),
                                           ("goal-macro-cap", ["--max-macros", "1"], 2, 256),
                                           ("goal-record-cap", ["--max-candidates", "1"], 2, 1)):
        rows, directory, literal, _ = panel(name, extra)
        goal_report(rows, cuts, candidates, False)
        goal_prefix_math(rows, exporter, directory, literal, {"initial", "lower"}, 1)

    def rejected_focus(kind):
        def options(directory, focus):
            basis = directory / ("TARGET_FOREIGN.pb" if kind == "foreign" else "TARGET.pb")
            target = directory / "TARGET.pb"
            if kind == "foreign":
                check(basis.read_bytes() != target.read_bytes()
                      and basis.stat().st_size == target.stat().st_size,
                      "foreign basis is not a same-size byte mismatch")
                before = oracle(exporter, "production-value", "goal-distracted", target)
                after = oracle(exporter, "production-value", "goal-distracted", basis)
                check(uint(before, "value") == uint(after, "value")
                      and uint(before, "parses") == uint(after, "parses"), (before, after))
            names = focus["names"][:-1] if kind == "conflict" else focus["names"]
            return ["--focus-basis", basis,
                    *([] if kind == "ambiguous" else ["--focus-target-id", str(focus["target_id"])]),
                    *(value for name in names for value in ("--focus-name", name))]
        return options

    for kind, statuses in (("foreign", {"mismatch"}), ("ambiguous", {"ambiguous"}),
                           ("conflict", {"mismatch", "unresolved"})):
        rows, _, _, _ = panel("goal-focus-" + kind, rejected_focus(kind), expected=1)
        check(of(rows, "problem") and not flag(one(rows, "endpoint_summary"), "complete")
              and one(rows, "focus_binding").get("status") in statuses
              and not any(of(rows, row_kind) for row_kind in ("recipe", "replay_step")), rows)

    directory, _ = production_fixture(exporter, root, "goal-invalid", "goal-distracted")
    focus = oracle(exporter, "production-focus", "goal-distracted", directory / "TARGET.pb")
    malformed = (["--selection", "unknown"], ["--selection", "goal", "--recipes", "controls"],
                 ["--selection", "goal", "--recipes", "production", "--focus-basis", directory / "TARGET.pb",
                  "--focus-name", focus["names"][0], "--focus-name", focus["names"][0]])
    for index, extra in enumerate(malformed):
        report = root / f"goal-invalid-{index}.jsonl"
        run([caller, directory / "START.pb", directory / "TARGET.pb", report,
             "--source", directory / "SOURCE.pb", *extra], expected=2)
        check(not report.exists(), report)


def main():
    global LOG_ROOT
    check(len(sys.argv) == 3, "caller_smoke.py CALLER EXPORTER")
    caller, exporter = map(pathlib.Path, sys.argv[1:])
    root = pathlib.Path(tempfile.mkdtemp(prefix="grammar-endpoint-original-"))
    LOG_ROOT = root
    print(root, flush=True)
    common = ["--max-macros", "4", "--subset-bits", "4", "--max-subsets", "16",
              "--min-leaves", "4", "--max-leaves", "4", "--max-candidates", "256"]

    def invoke(name, directory, target="TARGET", extra=(), source=True,
               start="START", source_name="SOURCE", expected=0):
        report, prefix = root / (name + ".jsonl"), root / name
        options = dict(zip(common[::2], common[1::2]))
        check(len(extra) % 2 == 0, extra)
        focus_names = []
        for option, value in zip(extra[::2], extra[1::2]):
            if option == "--focus-name":
                focus_names += [option, value]
            else:
                options[option] = value
        argv = [caller, directory / (start + ".pb"), directory / (target + ".pb"), report,
                "--output-prefix", prefix,
                *(value for pair in options.items() for value in pair), *focus_names]
        if source:
            argv += ["--source", directory / (source_name + ".pb")]
        run(argv, expected=expected)
        return decode(report.read_text())

    for name, columns, aliases in (("ordinary", 1, 0), ("weighted", 3, 0), ("aliases", 1, 1)):
        directory = root / (name + "-input")
        exported = oracle(exporter, directory, columns, aliases)
        check(uint(exported, "start_value") == 4 * columns
              and uint(exported, "target_value") == 3 * columns, exported)
        target = "TARGET_REORDERED" if aliases else "TARGET"
        if aliases:
            rows = invoke(name, directory, target,
                          extra=["--mode", "structure", "--reference", "off"])
            summary = inspect_report(rows, "structure", columns)
            check(summary.get("stop") == "numeric_sdk_unsupported"
                  and flag(summary, "complete") and not flag(summary, "capped")
                  and flag(summary, "source_start_member")
                  and not flag(summary, "target_member")
                  and uint(summary, "recipes") == 0, summary)
            difference = one(rows, "topology_diff")
            check(flag(difference, "complete") and flag(difference, "root_partition_equal")
                  and flag(difference, "hard_polytomies_present")
                  and uint(difference, "common_clades") > 0
                  and uint(difference, "target_only_clades") > 0
                  and uint(difference, "missing_target_partitions") > 0, difference)
            for phase, member in (("source_start", True), ("source_target", False)):
                matches = [row for row in of(rows, "membership") if row.get("phase") == phase]
                check(len(matches) == 1, (phase, matches))
                row = matches[0]
                check(flag(row, "complete") and flag(row, "member") is member
                      and flag(row, "genotypes_ignored")
                      and uint(row, "source_nodes") == 17, row)
                if member:
                    check(uint(row, "selected_edges") == 16, row)
            numeric = invoke("alias-numeric-unsupported", directory, target)
            summary = inspect_report(numeric, "replay", columns)
            check(summary.get("stop") == "numeric_sdk_unsupported" and not flag(summary, "value_exact"), summary)
            check("sdk" in json.dumps(numeric).lower(), "numeric SDK refusal has no explicit reason")
            for comparison in (rows, numeric):
                check(not any(of(comparison, kind) for kind in
                              ("recipe", "replay_step", "regional_query")), comparison)
                check(not any(row.get("path", "").endswith(".context.pb")
                              for row in of(comparison, "saved")), "unsupported lowering invented a context")
            refused = invoke("incompatible-group", directory, "TARGET_BAD_GROUP",
                             extra=["--mode", "structure", "--reference", "off"])
            summary = one(refused, "endpoint_summary")
            check(summary.get("stop") == "unsupported" and not flag(summary, "target_member"), summary)
            check(flag(one(refused, "retirement"), "all_owned_roles_retired"), refused)
            check("group" in json.dumps(refused).lower(), "group refusal has no explicit reason")
            continue
        rows = invoke(name, directory, target,
                      ["--expected-start", str(4 * columns), "--expected-target", str(3 * columns)])
        inspect_report(rows, "replay", columns)
        replay_math(rows, exporter, directory / "SOURCE.pb", directory / "START.pb",
                    directory / (target + ".pb"), columns)
        if name == "ordinary":
            off = invoke("controls-attribution-off", directory,
                         extra=["--attribution", "off", "--reference", "on"])
            off_summary = inspect_report(off, "replay", columns)
            attribution_checks(off, False)
            check(one(off, "endpoint_policy").get("recipes") == "controls"
                  and flag(off_summary, "complete") and flag(off_summary, "value_exact")
                  and flag(off_summary, "target_member") and uint(off_summary, "final_value") == 3 * columns,
                  off_summary)
            off_owned = oracle(exporter, "owned", directory / "SOURCE.pb", saved(off, ".family.pb"),
                               saved(off, ".context.pb"), directory / "TARGET.pb", columns)
            check(uint(off_owned, "source_value") == uint(off_owned, "context_value") == 3 * columns
                  and uint(off_owned, "actual_ua") == columns, off_owned)
            off_reference = one(off, "reference_union")
            off_reference_value = oracle(exporter, "reference", directory / "START.pb", directory / "TARGET.pb",
                                         saved(off, ".reference.pb"), columns)
            check(all(flag(off_reference, key) for key in
                      ("complete", "source_preserved", "target_member", "value_exact"))
                  and uint(off_reference, "score") == uint(off_reference_value, "value"), off_reference)
            existing = root / "ordinary.jsonl"
            before = existing.read_bytes()
            run([caller, directory / "START.pb", directory / "TARGET.pb", existing],
                expected=(1, 2))
            check(existing.read_bytes() == before,
                  "existing report was overwritten or failed unsafely")
            identity = invoke("identity", directory, "START", source=False)
            summary = inspect_report(identity, "replay", columns, target_factor=4)
            check(flag(summary, "complete") and flag(summary, "target_member")
                  and flag(summary, "value_exact") and uint(summary, "recipes") == 0
                  and uint(summary, "final_value") == 4, summary)
            root_only = invoke("root-only", directory, "TARGET_ROOT_ONLY",
                               extra=["--mode", "structure", "--reference", "off"])
            summary = inspect_report(root_only, "structure", columns, target_factor=4)
            check(uint(summary, "recipes") == 0 and not flag(summary, "target_member")
                  and any(row.get("status") == "root_interface" for row in of(root_only, "coverage")), root_only)
            nonbinary = invoke("nonbinary", directory, start="START_NONBINARY",
                               source_name="SOURCE_NONBINARY", extra=["--mode", "structure", "--reference", "off"])
            inspect_report(nonbinary, "structure", columns, start_factor=5)
            check(any(row.get("status") == "nonbinary" for row in of(nonbinary, "coverage")), nonbinary)
            structure = invoke("structure", directory, extra=["--mode", "structure", "--reference", "off"])
            inspect_report(structure, "structure", columns)
            check(not of(structure, "reference_union"), structure)
            capped = invoke("work-cap", directory, extra=["--work", "1"])
            summary = inspect_report(capped, "replay", columns, 1)
            check(flag(summary, "capped") and not flag(summary, "complete"), summary)
            limited = invoke("candidate-prefix", directory,
                             extra=["--max-macros", "1", "--max-candidates", "1",
                                    "--max-subsets", "2", "--subset-bits", "1", "--orders", "1"])
            inspect_report(limited, "replay", columns)
            for option, value in (("--work", "0"), ("--call-work", str(MAX)),
                                  ("--seconds", "nan"), ("--seconds", "0"),
                                  ("--max-cuts", "5"), ("--max-macros", "17"),
                                  ("--subset-bits", "7"), ("--orders", "3"),
                                  ("--work", str(MAX + 1)), ("--mode", "unknown")):
                invalid = root / ("invalid-" + option[2:] + "-" + value + ".jsonl")
                run([caller, directory / "START.pb", directory / "TARGET.pb", invalid,
                     option, value], expected=2)
                check(not invalid.exists(), invalid)
            run([caller, directory / "START.pb", directory / "TARGET_BAD_REFERENCE.pb",
                 root / "bad-ref.jsonl"], expected=(1, 2))
    production_controls(caller, exporter, root, invoke)
    goal_controls(caller, exporter, root, invoke)
    print("endpoint_original: PASS (finite raw-column, literal-production, fixed-subset, membership and boundary controls)")


if __name__ == "__main__":
    main()
