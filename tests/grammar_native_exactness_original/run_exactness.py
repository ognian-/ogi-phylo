#!/usr/bin/env python3
"""Bounded grammar exactness experiment; ordinary Native chart is a separate lane."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import signal
import subprocess
import tempfile
import traceback

import model
from model import (BYPASS, CONTEXTS, Grammar, LEAVES, PANELS, Panel, REGION,
                   REGIONAL, grammar, native_case, native_graph, replace, single_hole)
import oracle
from oracle import assignment_site, grammar_total, sankoff_site, whole_total
from profiles import (compact_outside, compact_query, context_contributions,
                      profile, query, relaxed_lower_bound)

SCHEMA = "larch3-grammar-native-exactness-original-v1"
DECLARATION = {
    "panels": [{"name": n, "columns": list(c)} for n, c in PANELS],
    "column_order": ["reference", *LEAVES],
    "named_leaves": 6, "regional_productions": 4, "outside_topologies": 4,
    "nonempty_region_subsets": 15, "nonempty_context_subsets": 15,
    "bypass_options": 2, "states_per_panel": 450, "additions_per_panel": 840,
    "all_panels_states": 3600, "all_panels_additions": 6720,
    "bridge_caps": {"cases": 20000, "nodes": 32, "edges": 64, "columns": 16},
    "whole_assignment_internal_cap": 8,
    "scope": "finite declared grammar only; no production solver or scalability claim",
}


def check(condition, *detail):
    if not condition:
        raise AssertionError(detail)


def fixed_grammar(tree, names):
    return Grammar((("$S", tuple(names)),), (("$S", (tree,)),)).validate()


def controls():
    """Fixed positive graphs, plus explicit refusals and counterexamples."""
    cases, facts = [], {}
    def add(label, g, p, expected=None):
        score = grammar_total(g, p)
        if expected is not None:
            check(score == expected, label, score, expected)
        cases.append((label, g, p, score))
        return score

    names = ("a", "b", "c", "d")
    p = Panel("hard_polytomy", names, ("AAACC",))
    add("hard_four_way", fixed_grammar(names, names), p, 2)
    add("resolved_four_way", fixed_grammar((("a", "b"), ("c", "d")), names), p, 1)
    facts["hard_polytomy"] = {"native_star": 2, "binary_resolution": 1}

    # One real two-site topology choice, with immutable named sequences.
    names = ("v", "a", "b", "c", "d")
    t0, t1 = ((("c", "d"), "a"), "b"), ((("a", "b"), "c"), "d")
    p = Panel("coherent_topology", names, ("GAAACC", "GACCAA"))
    g = Grammar((("$O", names[1:]), ("$S", names)),
                (("$O", (t0, t1)), ("$S", (("v", "$O"),)))).validate()
    score = add("coherent_topology", g, p, 5)
    illegal = sum(min(sankoff_site(t, p.names, col) for t in g.parses()) for col in p.columns)
    check(illegal == 4 and illegal < score, "coherent site counterexample", illegal, score)
    facts["coherence"] = {"coherent": score, "illegal_independent_site_topologies": illegal}

    # Genuine different four-leaf regional trees with equal B=1 and A/C roots.
    # There are two physical ports, with disjoint observation names and types.
    n0, n1 = tuple("r0_" + c for c in "abcd"), tuple("r1_" + c for c in "abcd")
    allnames = n0 + n1 + ("fixedC",)
    def variants(n):
        a, b, c, d = n
        return ((c, d), a, b), ((a, b), c, d)
    v0, v1 = variants(n0), variants(n1)
    p = Panel("neutral_two_port", allnames, ("GAACCAACCC",))
    scores = []
    for mask in range(4):
        g = Grammar((("$R0", n0), ("$R1", n1), ("$S", allnames)),
                    (("$R0", v0 if mask & 1 else v0[:1]),
                     ("$R1", v1 if mask & 2 else v1[:1]),
                     ("$S", (("$R0", "$R1", "fixedC"),)))).validate()
        scores.append(add("neutral_two_port_" + str(mask), g, p, 3 if mask == 3 else 4))
    facts["neutral_complementarity"] = {"baseline": scores[0], "single_additions": scores[1:3],
                                        "joint_addition": scores[3], "physical_ports": 2}

    # Equal sampled outside response does not license deletion of a production.
    p = Panel("sampled_equivalence_holdout", LEAVES, ("CAACAAC",))
    star, heldout = CONTEXTS[3], CONTEXTS[2]
    pair = (REGIONAL[0], REGIONAL[1])
    sampled = [query(profile(t, p), (star,), p) for t in pair]
    held = [query(profile(t, p), (heldout,), p) for t in pair]
    check(sampled[0] == sampled[1] and held[0] != held[1], "holdout equivalence", sampled, held)
    for i, t in enumerate(pair):
        add("equivalence_training_" + str(i), fixed_grammar(replace(star, "$R", t), LEAVES), p, sampled[i])
        add("equivalence_holdout_" + str(i), fixed_grammar(replace(heldout, "$R", t), LEAVES), p, held[i])
    facts["provisional_equivalence"] = {"training_topology": repr(star), "heldout_topology": repr(heldout),
                                        "training_scores": sampled, "heldout_scores": held,
                                        "used_for_pruning": False}

    # Equal complete current outputs need not define an operator congruence when
    # a descendant grammar grows. Present X has root G; its addition permits A.
    xn = ("g0", "g1", "a0", "a1")
    names = xn + ("sideA", "sideC", "outsideC")
    xg, xa = (("a0", "a1"), "g0", "g1"), (("g0", "g1"), "a0", "a1")
    e1, e2 = ("$X", "sideA", "sideC"), (("$X", "sideA"), "sideC")
    p = Panel("future_operator", names, ("CGGAAACC",))
    now = [profile(replace(e, "$X", xg), p) for e in (e1, e2)]
    later = [profile(replace(e, "$X", xa), p) for e in (e1, e2)]
    check(now[0] == now[1] and later[0] != later[1], "future operator profile split", now, later)
    growth_scores = []
    for grown in (False, True):
        row = []
        for i, e in enumerate((e1, e2)):
            g = Grammar((("$X", xn), ("$S", names)),
                        (("$X", (xg, xa) if grown else (xg,)),
                         ("$S", ((e, "outsideC"),)))).validate()
            row.append(add(f"operator_{int(grown)}_{i}", g, p))
        growth_scores.append(row)
    check(growth_scores == [[3, 3], [3, 2]], "future operator totals", growth_scores)
    facts["future_operator"] = {"before": growth_scores[0], "after": growth_scores[1],
                                 "before_profiles_equal": True, "after_profiles_differ": True}

    refusals = []
    def refuse(label, action):
        try:
            action()
        except ValueError:
            refusals.append(label)
        else:
            raise AssertionError(("missing explicit refusal", label))
    refuse("multiple_holes", lambda: single_hole(("$R", "$R", "x")))
    refuse("two_typed_ports", lambda: single_hole(("$R0", "$R1", "fixedC"), n0, allnames, "$R0"))
    refuse("no_hole", lambda: single_hole(BYPASS))
    refuse("root_has_no_unit_cut", lambda: single_hole("$R"))
    refuse("overlapping_footprint", lambda: single_hole(("$R", "a0", "y", "z")))
    refuse("wrong_outside_footprint", lambda: single_hole(("$R", "x", "y")))
    refuse("duplicate_named_observation", lambda: fixed_grammar(("a", "a"), ("a",)))
    refuse("wrong_production_type", lambda: fixed_grammar(("a", "b"), ("a", "c")))
    refuse("untyped_port", lambda: fixed_grammar(("$Q", "b"), ("a", "b")))
    p = Panel("wrong_profile_type", LEAVES, ("AAAAAAA",))
    refuse("wrong_profile_type", lambda: query(profile(("a0", "x"), p), (CONTEXTS[0],), p))
    refuse("cycle", lambda: Grammar((("$S", ("a",)),), (("$S", ("$S",)),)).validate())
    facts["explicit_refusals"] = refusals
    return cases, facts


def universe():
    """Every state and every missing regional-production addition, not a sample."""
    cases, panel_reports = [], []
    global_counts = Counter()
    width_hist = Counter()
    max_nodes = max_edges = 0
    for pname, columns in PANELS:
        panel = Panel(pname, LEAVES, columns)
        profiles = tuple(profile(t, panel) for t in REGIONAL)
        query_table, compact_query_table = {}, {}
        counts = Counter()
        response_tables = set()
        for c in CONTEXTS:
            single_hole(c)
            response_tables.add(tuple(context_contributions(p, c, panel) for p in profiles))
        for c_mask in range(1, 16):
            contexts = tuple(c for i, c in enumerate(CONTEXTS) if c_mask & (1 << i))
            for i, p in enumerate(profiles):
                exact = query(p, contexts, panel)
                compact = compact_query(p, contexts, panel)
                direct = min(whole_total(replace(c, "$R", REGIONAL[i]), panel) for c in contexts)
                check(compact == exact == direct, "compact/full-D/whole-tree outside prediction",
                      pname, c_mask, i, compact, exact, direct)
                counts["compact_query_checks"] += 1
                lower = relaxed_lower_bound(p, contexts, panel)
                upper = query(p, contexts[:1], panel)
                check(lower <= exact <= upper, "partial outside bounds", pname, c_mask, i, lower, exact, upper)
                counts["outside_queries"] += 1
                counts["partial_bound_checks"] += 1
                counts["strict_relaxation_lower"] += lower < exact
                counts["strict_sampled_upper"] += exact < upper
                # Once all coherent contexts are evaluated, both exact bounds
                # are this minimum. The per-site relaxation may remain strict.
                check(min(query(p, (c,), panel) for c in contexts) == exact, "full enumeration collapse")
                query_table[i, c_mask] = exact
                compact_query_table[i, c_mask] = compact
        for r_mask in range(1, 16):
            for c_mask in range(1, 16):
                for bypass in (False, True):
                    g = grammar(r_mask, c_mask, bypass)
                    trees = g.parses()
                    value = min(whole_total(t, panel) for t in trees)
                    candidate_min = min(query_table[i, c_mask] for i in range(4) if r_mask & (1 << i))
                    bypass_score = whole_total(BYPASS, panel) if bypass else None
                    predicted = min(candidate_min, bypass_score) if bypass else candidate_min
                    check(value == predicted, "whole grammar query", pname, r_mask, c_mask, bypass, value, predicted)
                    counts["states"] += 1
                    counts["bypass_strictly_best"] += bool(bypass and bypass_score < candidate_min)
                    counts["bypass_tied_best"] += bool(bypass and bypass_score == candidate_min)
                    illegal = sum(min(sankoff_site(t, panel.names, col) for t in trees) for col in panel.columns)
                    counts["states_with_site_coherence_gap"] += illegal < value
                    nodes, edges = native_graph(g)
                    max_nodes, max_edges = max(max_nodes, len(nodes)), max(max_edges, len(edges))
                    width_hist[c_mask.bit_count()] += 1
                    label = f"{pname}/R{r_mask}/C{c_mask}/bypass{int(bypass)}"
                    cases.append((label, g, panel, value))
                    for added in range(4):
                        if r_mask & (1 << added):
                            continue
                        new = grammar(r_mask | (1 << added), c_mask, bypass)
                        newtrees = new.parses()
                        additions = {replace(c, "$R", REGIONAL[added]) for i, c in enumerate(CONTEXTS)
                                     if c_mask & (1 << i)}
                        check(trees <= newtrees and newtrees == trees | additions,
                              "addition must preserve all old parses and add exactly its typed substitutions", label, added)
                        rescored = min(whole_total(t, panel) for t in newtrees)
                        delta = min(0, query_table[added, c_mask] - value)
                        compact_delta = min(0, compact_query_table[added, c_mask] - value)
                        check(compact_delta == delta == rescored - value,
                              "compact/full-D/full-rescoring single-production delta", label, added,
                              compact_delta, delta, rescored - value)
                        counts["compact_delta_checks"] += 1
                        counts["additions"] += 1
                        counts["strict_improvements"] += delta < 0
                        counts["neutral_additions"] += delta == 0
        same_inside_classes = sum(a[1:4] == b[1:4] and a != b
                                  for j, (a, _) in enumerate(panel.patterns)
                                  for b, _ in panel.patterns[j + 1:])
        counts["same_inside_different_full_pattern_pairs"] = same_inside_classes
        check(counts["states"] == 450 and counts["additions"] == 840, "finite case count", pname, counts)
        panel_reports.append({"panel": pname, "raw_columns": len(columns),
                              "full_observation_patterns": len(panel.patterns),
                              "distinct_inside_profiles": len(set(profiles)),
                              "distinct_outside_response_tables_on_four_probes": len(response_tables),
                              "distinct_compact_outside_profiles": len({compact_outside(c, panel, REGION) for c in CONTEXTS}),
                              "actual_outside_topology_width": 4, **dict(counts)})
        global_counts.update(counts)
    check(global_counts["states"] == 3600 and global_counts["additions"] == 6720, "all universe counts")
    check(global_counts["compact_query_checks"] == 480 and global_counts["compact_delta_checks"] == 6720,
          "complete compact identity comparison counts", global_counts)
    for covered in ("strict_improvements", "neutral_additions", "bypass_strictly_best", "bypass_tied_best"):
        check(global_counts[covered] > 0, "required positive coverage", covered)
    check(global_counts["same_inside_different_full_pattern_pairs"] > 0, "outside pattern classes missing")
    check(global_counts["strict_sampled_upper"] > 0, "partial outside UB must be nonvacuous")
    check(global_counts["strict_relaxation_lower"] > 0, "outside relaxation LB must be nonvacuous")
    return cases, {"counts": dict(global_counts), "panels": panel_reports,
                   "actual_context_width_histogram": dict(sorted(width_hist.items())),
                   "actual_context_keys": [repr(c) for c in CONTEXTS],
                   "maximum_serialized_nodes": max_nodes, "maximum_serialized_edges": max_edges}


def native_run(probe, cases, evidence):
    input_path = evidence / "native-input.txt"
    with input_path.open("w", encoding="ascii") as stream:
        stream.write(f"LARCH3_GRAMMAR_EXACTNESS_V1\nCASES {len(cases)}\n")
        for i, (_, g, panel, _) in enumerate(cases):
            stream.write(native_case(i, g, panel))
        stream.write("DONE\n")
    check(input_path.stat().st_size <= 64 * 1024 * 1024, "input cap")
    command = [str(Path(probe).resolve()), str(input_path)]
    with (evidence / "native-stdout.jsonl").open("w") as out, (evidence / "native-stderr.txt").open("w") as err:
        result = subprocess.run(command, stdout=out, stderr=err, timeout=480, check=False)
    diagnostics = (evidence / "native-stderr.txt").read_text(errors="replace")
    check(not native_sanitizer_diagnostics(diagnostics), "Native positive batch sanitizer diagnostic", str(evidence))
    check(result.returncode == 0, "Native nonzero exit", result.returncode, str(evidence))
    rows = [json.loads(line) for line in (evidence / "native-stdout.jsonl").read_text().splitlines()]
    check(len(rows) == len(cases) + 1, "Native output row count", len(rows), len(cases))
    pattern_hist = Counter()
    with (evidence / "case-index.jsonl").open("w") as index:
        for i, ((label, g, panel, expected), row) in enumerate(zip(cases, rows[:-1])):
            check(type(row.get("case")) is int and row["case"] == i, "Native case ordinal", i, row)
            check(type(row.get("score")) is int and row["score"] == expected,
                  "Native score", i, label, row, expected)
            for flag in ("complete", "optimal", "source_unchanged", "scratch_retired", "owners_retired"):
                check(row.get(flag) is True, "Native completion/ownership/source", i, flag, row)
            check(type(row.get("patterns")) is int and 0 <= row["patterns"] <= len(panel.columns),
                  "Native pattern count domain", i, row)
            pattern_hist[row["patterns"]] += 1
            nodes, edges = native_graph(g)
            index.write(json.dumps({"case": i, "label": label, "expected": expected,
                                    "nodes": len(nodes), "edges": len(edges),
                                    "raw_columns": len(panel.columns),
                                    "full_observation_patterns": len(panel.patterns),
                                    "native_patterns": row["patterns"]}, sort_keys=True) + "\n")
    check(rows[-1].get("complete") is True and type(rows[-1].get("cases")) is int
          and rows[-1]["cases"] == len(cases), "Native final completion", rows[-1])
    return {"cases": len(cases), "input_bytes": input_path.stat().st_size,
            "native_pattern_count_histogram": dict(sorted(pattern_hist.items()))}


def native_sanitizer_diagnostics(diagnostics):
    """Standard ASan/LSan/UBSan findings, including recoverable runtime errors."""
    lowered = diagnostics.casefold()
    findings = ("addresssanitizer", "leaksanitizer", "undefinedbehaviorsanitizer",
                "runtime error:", "asan:", "lsan:", "ubsan:")
    return any(marker in lowered for marker in findings)


def qualified_native_refusal(returncode, diagnostics):
    """Accept deliberate input errors, never a crash or sanitizer finding."""
    if native_sanitizer_diagnostics(diagnostics):
        return False
    # Only these two older fixture semantic predicates are deliberate refusals.
    # Allocation, string, observation and other NC_CHECK aborts remain failures.
    semantic_line = (r"native_dag_chart:\d+: (?:finalize_graph|validate_semantics)"
                     r"\(g,options\(memory\),err\) stage=.+")
    semantic_abort = (returncode == -signal.SIGABRT and
                      any(re.fullmatch(semantic_line, line) for line in diagnostics.splitlines()))
    return returncode in (1, 2) or semantic_abort


def native_refusals(probe, first_case, evidence):
    _, g, panel, _ = first_case
    valid = "LARCH3_GRAMMAR_EXACTNESS_V1\nCASES 1\n" + native_case(0, g, panel) + "DONE\n"
    mutants = {
        "bad_version": valid.replace("EXACTNESS_V1", "EXACTNESS_V9"),
        "trailing_tokens": valid + "EXTRA\n",
        "invalid_DNA": valid.replace("REF A\n", "REF N\n"),
        "node_cap": valid.replace("CASE 0 6 5 1", "CASE 0 33 5 1"),
        "column_cap": valid.replace("CASE 0 6 5 1", "CASE 0 6 5 17"),
        "duplicate_named_leaf": valid.replace("NODE 3 L b A", "NODE 3 L a A"),
        "group_footprint_mismatch": valid.replace("EDGE 1 3 1", "EDGE 1 3 0"),
        "cycle": valid.replace("EDGE 0 1 0", "EDGE 1 1 0"),
    }
    for name, text in mutants.items():
        check(text != valid, "ineffective Native refusal mutant", name)
        path = evidence / ("refuse-" + name + ".txt")
        path.write_text(text)
        with path.with_suffix(".stdout").open("w") as out, path.with_suffix(".stderr").open("w") as err:
            result = subprocess.run([str(Path(probe).resolve()), str(path)], stdout=out, stderr=err,
                                    timeout=30, check=False)
        diagnostics = path.with_suffix(".stderr").read_text(errors="replace")
        check(qualified_native_refusal(result.returncode, diagnostics),
              "Native refusal had unexpected exit/signal or sanitizer diagnostic", name,
              result.returncode, str(path.with_suffix(".stderr")))
        for line in path.with_suffix(".stdout").read_text().splitlines():
            try:
                row = json.loads(line)
            except json.JSONDecodeError:
                continue
            check(not (row.get("complete") is True and "cases" in row), "Native refusal emitted final success", name)
    return list(mutants)


def self_check():
    """Author self-check only: controls, serialization caps, one query/addition."""
    cases, facts = controls()
    sizes = [tuple(map(len, native_graph(grammar(r, c, b))))
             for r in range(1, 16) for c in range(1, 16) for b in (False, True)]
    check(max(n for n, _ in sizes) == 28 and max(e for _, e in sizes) == 63, "graph caps", sizes[-1])
    p = Panel(PANELS[3][0], LEAVES, PANELS[3][1])
    before, after = grammar(1, 15, True), grammar(3, 15, True)
    a, b = grammar_total(before, p), grammar_total(after, p)
    inside = profile(REGIONAL[1], p)
    conditional = query(inside, CONTEXTS, p)
    compact = compact_query(inside, CONTEXTS, p)
    direct = min(whole_total(replace(c, "$R", REGIONAL[1]), p) for c in CONTEXTS)
    check(compact == conditional == direct, "self-check compact/full-D/whole-tree")
    prediction = min(0, compact - a)
    check(b - a == prediction, "self-check compact addition")
    semantic = "native_dag_chart:77: validate_semantics(g,options(memory),err) stage=setup\n"
    accepted = ((1, "invalid input"), (2, "invalid input"), (-signal.SIGABRT, semantic))
    rejected = ((0, ""), (3, ""), (-signal.SIGSEGV, ""), (-signal.SIGABRT, ""),
                (-signal.SIGABRT, "native_dag_chart:77: text==strings stage=setup\n"),
                (1, "ERROR: AddressSanitizer: heap-buffer-overflow"),
                (2, "ERROR: LeakSanitizer: detected memory leaks"),
                (-signal.SIGABRT, semantic + "SUMMARY: UndefinedBehaviorSanitizer: error"),
                (1, "file.cpp:5: runtime error: signed integer overflow"))
    check(all(qualified_native_refusal(code, text) for code, text in accepted), "refusal guard acceptance")
    check(not any(qualified_native_refusal(code, text) for code, text in rejected), "refusal guard rejection")
    check(native_sanitizer_diagnostics("f.cpp:5: RuNtImE ErRoR: overflow"), "recoverable diagnostic scan")
    check(not native_sanitizer_diagnostics(""), "clean positive stderr scan")
    return {"mode": "pure-host-author-self-check", "control_graphs": len(cases),
            "native_qualification_checks": len(accepted) + len(rejected) + 2,
            "serializer_states_checked": len(sizes), "controls": facts,
            "whole_assignment_evaluations": oracle.ASSIGNMENTS}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native-probe")
    parser.add_argument("--evidence-dir", type=Path, help="parent directory; each invocation creates a new unique child")
    parser.add_argument("--report", type=Path, help="also write final machine-readable summary to this exact path")
    parser.add_argument("--self-check", action="store_true", help="pure host author checks; no full official universe/Native")
    parser.add_argument("--declare", action="store_true", help="print fixed bounded universe without executing tests")
    args = parser.parse_args()
    if args.declare:
        print(json.dumps(DECLARATION, sort_keys=True, indent=2))
        return 0
    if args.self_check:
        print(json.dumps(self_check(), sort_keys=True))
        return 0
    if not args.native_probe:
        parser.error("--native-probe is required for the official exactness experiment")
    if args.evidence_dir:
        args.evidence_dir.mkdir(parents=True, exist_ok=True)
    evidence = Path(tempfile.mkdtemp(prefix="grammar-exactness-", dir=args.evidence_dir))
    summary = {"schema": SCHEMA, "status": "running", "declaration": DECLARATION,
               "evidence_dir": str(evidence), "source_sha256": {}}
    here = Path(__file__).resolve().parent
    for name in ("model.py", "oracle.py", "profiles.py", "run_exactness.py", "README.md", "registration.cmake"):
        summary["source_sha256"][name] = hashlib.sha256((here / name).read_bytes()).hexdigest()
    code = 0
    try:
        control_cases, facts = controls()
        cases, host = universe()
        allcases = cases + control_cases
        summary.update({"host": host, "controls": facts, "control_graphs": len(control_cases),
                        "whole_tree_site_cases": assignment_site.cache_info().currsize,
                        "whole_assignment_evaluations": oracle.ASSIGNMENTS,
                        "whole_total_tree_panel_cases": whole_total.cache_info().currsize})
        summary["native"] = native_run(args.native_probe, allcases, evidence)
        summary["native"]["explicit_refusals"] = native_refusals(args.native_probe, control_cases[0], evidence)
        summary["status"] = "passed"
    except Exception:
        summary["status"] = "failed"
        summary["failure"] = traceback.format_exc()
        code = 1
    encoded = json.dumps(summary, sort_keys=True, indent=2) + "\n"
    (evidence / "summary.json").write_text(encoded)
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(encoded)
    print(encoded, end="")
    return code

if __name__ == "__main__":
    raise SystemExit(main())
