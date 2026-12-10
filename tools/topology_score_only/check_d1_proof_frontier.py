#!/usr/bin/env python3
"""Independent small controls for score-only proof frontiers."""

import argparse
from collections import Counter
import json
from itertools import combinations, product
from random import Random
from types import SimpleNamespace

from check_near_cutoff_proof import (hamming, make_block, matrix, observed_components, packed,
                                    score_table, scoped_minimum)
from check_refinement import ALPHABET, Fixture, displayed, require, site_cost


def minimum_connector_count(observed, alphabet, admit=None):
    """Enumerate possible unseen subsets directly on a small Hamming graph."""
    width = len(observed[0])
    vertices = tuple(bytes(chars) for chars in product(alphabet, repeat=width))
    tips = set(observed)
    candidates = [row for row in vertices if row not in tips and (admit is None or admit(row))]
    neighbors = {row: {other for other in vertices if hamming(row, other) == 1} for row in vertices}
    for size in range(len(candidates) + 1):
        for chosen in combinations(candidates, size):
            reached = {observed[0]}
            pending = [observed[0]]
            allowed = tips | set(chosen)
            for row in pending:
                new = (neighbors[row] & allowed) - reached
                reached.update(new)
                pending.extend(new)
            if reached == allowed:
                return size
    return None


def radius_membership(observed, cutoff):
    groups = observed_components(observed)

    def supports(row):
        closest = sorted(min(hamming(row, tip) for tip in group) for group in groups)
        return closest[0] + closest[1] <= cutoff + 1

    return supports


def connector_cases():
    # The binary case needs three unseen vertices even though each terminal
    # pair differs by only two or three columns.
    yield (b"AAAA", b"CCAA", b"CACA", b"ACCC"), b"AC"
    yield (b"AA", b"CC", b"GG", b"TT"), b"ACGT"
    yield (b"AAA", b"CCC"), b"AC"
    yield (b"AAA", b"ACC", b"CAC", b"CCA"), b"AC"
    cube = tuple(bytes(chars) for chars in product(b"AC", repeat=4))
    rng = Random(541770)
    tested = set()
    for _ in range(50):
        observed = tuple(sorted(rng.sample(cube, rng.randint(4, 8))))
        groups = len(observed_components(observed))
        if observed not in tested and 2 <= groups <= 6:
            tested.add(observed)
            yield observed, b"AC"
        if len(tested) == 12:
            break


def connector_oracle(counts):
    from exact_connectors import (ConnectorTrial, axes_for, cutoff_catalog, exact_connector_bound,
                                  observed_components as packed_components)
    from forced_block_bounds import Work

    for observed, alphabet in connector_cases():
        expected = minimum_connector_count(observed, alphabet)
        require(expected is not None, "small Hamming cube must connect")
        basis = packed(observed)
        work = Work(50_000)
        axes = axes_for(basis, len(observed[0]), work)
        groups, _ = packed_components(basis, axes, work)
        allowed = tuple(product(*(tuple(set(column)) for column in zip(*observed, strict=True))))
        for cutoff in range(expected + 1):
            admit = radius_membership(observed, cutoff)
            restricted = minimum_connector_count(observed, alphabet, admit)
            require((restricted is not None and restricted <= cutoff) == (expected <= cutoff),
                    "two-component radius removed an admissible connector set", observed, cutoff, restricted, expected)
            actual_rows = set(cutoff_catalog(basis, groups, axes, 1_000, ConnectorTrial(cutoff), work))
            oracle_rows = packed([row for row in allowed if admit(row)]) - basis
            require(actual_rows == oracle_rows, "connector radius catalog differs from exhaustive packed words",
                    observed, cutoff, actual_rows, oracle_rows)
            counts["checked_radius_cutoffs"] += 1
        floor = len(observed) - 1
        expected_score = floor + expected
        result = exact_connector_bound(packed(observed), len(observed[0]), floor, Work(500_000),
                                       cutoff_steps=8, max_unseen=6)
        require(result.lower == expected_score and result.exact,
                "exact connector differs from exhaustive unseen subsets", observed, result, expected_score)
        for trial in result.trials:
            if trial.complete:
                require(trial.excluded == (trial.budget < expected),
                        "closed connector cutoff gives wrong result", observed, trial, expected)
                counts["closed_connector_cutoffs"] += 1
        counts["exhaustive_connector_graphs"] += 1
        if alphabet == b"ACGT":
            counts["quaternary_connector_graphs"] += 1

    observed, alphabet = next(connector_cases())
    expected = minimum_connector_count(observed, alphabet)
    require(expected == 3, "positive radius cap fixture changed", observed, expected)
    floor = len(observed) - 1
    for limit, work in ((1, 500_000), (12_000, 30)):
        capped = exact_connector_bound(packed(observed), len(observed[0]), floor, Work(work),
                                       cutoff_steps=8, vertex_limit=limit)
        require(not capped.exact and capped.lower < floor + expected and capped.lower >= floor,
                "open connector cutoff marked exact", limit, work, capped)
        sealed = max((trial.budget + 1 for trial in capped.trials if trial.complete and trial.excluded), default=0)
        require(capped.lower == floor + sealed, "capped connector used a partial negative trial", capped, sealed)
        counts["capped_connector_retains_sealed_floor"] += 1


def expect_bad(action, expected):
    try:
        action()
    except ValueError as error:
        require(expected in str(error), "proof refused for another reason", error)
        return
    raise AssertionError(("unsafe proof replay accepted", expected))


def frontier_oracle(counts):
    from split_frontier import propagate, record, replay

    fixture = matrix("cutoff-only-implications", 4, (0x05,))
    scores = score_table(fixture)
    optimum = min(scores.values())
    a, b = 0x03, 0x0C
    target = optimum - 1
    require(optimum == 1 and scoped_minimum(scores, (a, b), ()) == 2,
            "scope-bound counterexample changed", optimum)

    def exact(required, forbidden):
        minimum = scoped_minimum(scores, required, forbidden)
        return max(scores.values()) + 1 if minimum is None else minimum

    def retained(required, forbidden):
        # Both omissions exclude zero. Presence may still tie the cutoff
        # in a weak individual check. Their joint true floor is two.
        return exact(required, forbidden) if forbidden or len(required) > 1 else target

    conditional = propagate(retained, target, (), (), (a, b), rounds=1, checks=2)
    require(conditional["excludes_target"] and conditional["lower"] == optimum
            and conditional["conditional_lower"] == 2 and conditional["final"]["required"] == [hex(a), hex(b)],
            "cutoff-only deductions leaked a larger unrestricted floor", conditional)
    counts["cutoff_conditional_floor_is_not_global"] += 1

    def branched(required, forbidden):
        return exact(required, forbidden) if required or forbidden else target

    both = propagate(branched, target, (), (), (a,), rounds=2, checks=1)
    require(both["excludes_target"] and both["final"] == {"required": [hex(a)], "forbidden": [hex(a)]}
            and both["lower"] == target + 1, "two completed alternatives did not exclude the target", both)
    counts["both_side_cutoff_certificates"] += 1

    def unresolved(required, forbidden):
        return exact(required, forbidden) if required else target

    one = propagate(unresolved, target, (), (), (a,), rounds=2, checks=1)
    require(not one["excludes_target"] and one["status"] == "check_cap" and one["lower"] == target
            and one["final"] == {"required": [], "forbidden": [hex(a)]},
            "one completed alternative sealed an unresolved sibling", one)
    counts["open_sibling_retains_only_implication"] += 1
    for rounds, checks in ((0, 2), (2, 0)):
        stalled = propagate(branched, target, (), (), (a,), rounds=rounds, checks=checks)
        require(not stalled["excludes_target"] and not stalled["rounds"] and stalled["checks"] == 0,
                "unvisited branch budget sealed a target", stalled)
        counts["unvisited_branches_leave_target_open"] += 1

    original = SimpleNamespace(pins={"source": {"sha256": "1" * 64}, "receipt": {"sha256": "2" * 64}},
                               observations_sha256="3" * 64, reference_sha256="4" * 64,
                               upper=max(scores.values()),
                               blocks=(SimpleNamespace(index=0, coordinates=(1,), lower=1, bridges=frozenset((0x05,))),))
    receipt = json.loads(json.dumps(record(original, branched, target, (), (), (a,), rounds=2, checks=1)))
    require(replay(original, branched, target, (), (), receipt) == both, "recorded cutoff proof did not replay")
    expect_bad(lambda: replay(original, branched, target + 1, (), (), receipt), "another target")
    expect_bad(lambda: replay(original, branched, target, (b,), (), receipt), "initial scope")
    changed = ({"observations_sha256": "5" * 64}, {"reference_sha256": "6" * 64},
               {"pins": {"source": {"sha256": "7" * 64}, "receipt": {"sha256": "2" * 64}}},
               {"blocks": (SimpleNamespace(index=0, coordinates=(2,), lower=1, bridges=frozenset((0x05,))),)})
    for update in changed:
        rebuilt = SimpleNamespace(**{**vars(original), **update})
        expect_bad(lambda: replay(rebuilt, branched, target, (), (), receipt), "another proof basis")
    altered = json.loads(json.dumps(receipt))
    altered["result"]["rounds"][0]["branches"][0]["omitted"] += 1
    expect_bad(lambda: replay(original, branched, target, (), (), altered), "differs from the saved proof")
    counts["cross_target_data_partition_and_tamper_refusals"] += 3 + len(changed)


def satisfies(clauses, surplus):
    return all(any(surplus[index] >= minimum for index, minimum in clause.terms) for clause in clauses)


def brute_surplus(floors, clauses):
    maxima = [0] * len(floors)
    for clause in clauses:
        for index, value in clause.terms:
            maxima[index] = max(maxima[index], value)
    return min(sum(extra) for extra in product(*(range(maximum + 1) for maximum in maxima))
               if satisfies(clauses, extra))


def surplus_oracle(counts):
    from block_surplus import (ThresholdConstraint, bridge_clauses, minimum_surplus,
                               sum_constraints, threshold_clauses)
    from near_cutoff import Block, NearCutoff

    rng = Random(107633)
    cases = [((3, 5, 6), (((0, 2), (1, 1)), ((0, 2), (2, 2)))),
             ((2, 1, 7), (((0, 1), (1, 3)), ((0, 3), (2, 1)))),
             ((2, 4), (((0, 0), (1, 5)),)),
             ((2, 4), (((0, 2), (0, 1)),))]
    for _ in range(40):
        width = rng.randrange(2, 6)
        floors = tuple(rng.randrange(5) for _ in range(width))
        clauses = tuple(tuple((rng.randrange(width), rng.randrange(5)) for _ in range(rng.randrange(1, 4)))
                        for _ in range(rng.randrange(1, 7)))
        cases.append((floors, clauses))
    for floors, terms in cases:
        clauses = [ThresholdConstraint(clause) for clause in terms]
        expected = brute_surplus(floors, clauses)
        complete = minimum_surplus(floors, clauses, work_limit=50_000)
        require(complete["complete"] and complete["extra"] == expected and complete["lower"] == sum(floors) + expected,
                "surplus minimum differs from brute-force integer assignments", floors, terms, expected, complete)
        for cap in (0, 1):
            partial = minimum_surplus(floors, clauses, work_limit=cap)
            require(sum(floors) <= partial["lower"] <= complete["lower"]
                    and (not partial["complete"] or partial["lower"] == complete["lower"]),
                    "capped threshold allocator overclaimed", floors, terms, cap, partial, complete)
            if not partial["complete"]:
                counts["capped_surplus_keeps_valid_floor"] += 1
        counts["exhaustive_integer_surplus_cases"] += 1

    for debit in range(6):
        clauses = sum_constraints((0, 1, 2), debit)
        for extra in product(range(5), repeat=3):
            require(satisfies(clauses, extra) == (sum(extra) >= debit), "linked debit expansion differs", debit, extra)
            counts["linked_sum_constraint_assignments"] += 1

    fixture = matrix("residual-surplus", 6, (0x03, 0x05, 0x18, 0x28))
    scores = score_table(fixture)
    observed = fixture.observations
    blocks = [make_block(fixture, (index,), index, Block) for index in range(fixture.width)]
    proposals = (0x03, 0x05, 0x09, 0x18, 0x28)
    basis = NearCutoff(blocks, {}, fixture.full + 1, proposals, max(scores.values()), {}, 4)
    signatures = set()
    for required, forbidden, floors in (((), (), (1, 1, 1, 1)), ((0x03,), (), (1, 2, 1, 1)),
                                        ((), (0x05,), (1, 2, 1, 1))):
        unit = bridge_clauses(basis, floors)
        require(len(unit) == (2 if floors[1] == 1 else 1), "already paid bridge was charged again", floors, unit)
        derived, _ = threshold_clauses(basis, floors, required, forbidden, proposals)
        signatures.update(provenance[0] for _, provenance in derived)
        clauses = [*unit, *(constraint for constraint, _ in derived)]
        for tree in scores:
            clades = displayed(tree)
            if not set(required) <= clades or set(forbidden) & clades:
                continue
            measured = tuple(site_cost(tree, leaves, reference) for leaves, reference in observed)
            extra = tuple(value - base for value, base in zip(measured, floors, strict=True))
            require(min(extra) >= 0 and satisfies(clauses, extra),
                    "derived split surplus excludes a true topology", required, forbidden, measured, floors, clauses)
            counts["topologies_checked_against_derived_surplus"] += 1
        check = minimum_surplus(floors, clauses)
        actual = scoped_minimum(scores, required, forbidden)
        require(check["complete"] and check["lower"] == actual == 6,
                "derived thresholds mismeasure the residual conflict optimum", required, forbidden, check, actual)
        counts["derived_surplus_scope_controls"] += 1
    require(signatures == {"crossing", "opposite"}, "both kinds of threshold evidence need testing", signatures)
    signature_oracle(counts)
    ternary_oracle(counts)


def signature_oracle(counts):
    from block_surplus import bridge_signature, low_cost_signatures
    from forced_block_bounds import Work
    from near_cutoff import Block

    fixture = Fixture("duplicate-reference-genotype", b"AAA", (b"CAA", b"CAA", b"ACA", b"ACA", b"AAC", b"AAC"))
    scores = score_table(fixture)
    reference = fixture.full + 1
    block = make_block(fixture, tuple(range(fixture.width)), 0, Block)
    observed = (fixture.reference, *sorted(set(fixture.terminals)))
    contacts = {word for chars in product(ALPHABET, repeat=fixture.width) if (word := bytes(chars)) not in observed
                and min(hamming(word, tip) for tip in observed) == 1}
    optimum = min(scores.values())
    require(optimum == 3, "duplicate fixed-reference projection changed", optimum)
    for increment in (0, 1):
        proof = low_cost_signatures(block.projected, fixture.width, reference, optimum, increment=increment)
        require(proof["status"] == "complete", "signature control was incomplete", proof)
        if not increment:
            require(proof["signatures"] == ((0x03, 0x0C, 0x30),), "connected floor did not force its three bridges", proof)
        else:
            require(proof["signatures"] == ((),) and proof["graph_cases"] > 1 + len(contacts),
                    "floor+1 fixture did not require a duplicated occurrence before an empty signature", proof, len(contacts))
        for tree, score in scores.items():
            if score <= optimum + increment:
                require(any(set(signature) <= displayed(tree) for signature in proof["signatures"]),
                        "signature family lost a true low-cost tree", increment, tree, score, proof)
                counts["connected_signature_topologies"] += 1
    capped = low_cost_signatures(block.projected, fixture.width, reference, optimum, increment=1, work_limit=1)
    require(capped["status"] == "work_cap" and capped["signatures"] is None,
            "unfinished signature family was published", capped)
    counts["unsealed_signature_cap_controls"] += 1

    # This particular bridge splits the two A occurrences, one of which
    # carries the fixed reference. Names can attach to either copy.
    graph, groups = (0b010, 0b101, 0b010), (0x10 | 0x03, 0x0C, 0)
    observed_binary = matrix("reference-copy-names", 4, (0x0C,))
    scores = score_table(observed_binary)
    shape = (((0, 2), 3), 1)
    require(scores[shape] == 2 and 0x0C not in displayed(shape)
            and bridge_signature(graph, groups, 0x10, Work(100)) == frozenset((0x0C,))
            and bridge_signature(graph, groups, 0x10, Work(100), duplicate=0b101) == frozenset(),
            "rejecting duplicate labels would exclude a true fixed-reference topology")
    counts["duplicate_reference_bridge_suppression"] += 1

    for observed, alphabet in connector_cases():
        unseen = minimum_connector_count(observed, alphabet)
        if unseen not in (1, 2):
            continue
        fixture = Fixture("disconnected-projected-floor", observed[0], observed[1:])
        block = make_block(fixture, tuple(range(fixture.width)), 0, Block)
        scores = score_table(fixture)
        optimum = min(scores.values())
        require(optimum == len(observed) - 1 + unseen, "binary shape and Steiner minima differ", observed, optimum)
        result = low_cost_signatures(block.projected, fixture.width, fixture.full + 1, optimum)
        require(result["status"] == "complete" and result["signatures"], "exact disconnected floor lacked signatures", result)
        for tree, score in scores.items():
            if score == optimum:
                require(any(set(signature) <= displayed(tree) for signature in result["signatures"]),
                        "disconnected exact floor signature lost an optimum", observed, tree, result)
                counts["disconnected_signature_topologies"] += 1
        counts["disconnected_signature_projection_controls"] += 1
        counts[f"seen_signature_{unseen}_unseen"] += 1
        if counts["seen_signature_1_unseen"] >= 2 and counts["seen_signature_2_unseen"] >= 2:
            break
    require(counts["seen_signature_1_unseen"] and counts["seen_signature_2_unseen"],
            "one- and two-connector signature controls both required")


def ternary_oracle(counts):
    from block_surplus import ternary_cut_clauses
    from near_cutoff import Block, NearCutoff

    arms = (0x0F, 0x13, 0x1C)
    fixture = matrix("three-child-nested-refinements", 6, arms, (0x03, 0x0C, 0x1F))
    scores = score_table(fixture)
    blocks = [make_block(fixture, (site,), site, Block) for site in range(fixture.width)]
    basis = NearCutoff(blocks, {}, fixture.full + 1, arms, max(scores.values()), {}, 3)
    floors = (1, 1, 1)
    required = fixture.forced
    for size in range(len(arms) + 1):
        for banned in combinations(arms, size):
            actual = {tree: score for tree, score in scores.items() if required <= displayed(tree)
                      and set(banned).isdisjoint(displayed(tree))}
            clauses, report = ternary_cut_clauses(basis, floors, required, banned)
            case, = report["checked"]
            expected = set(arms) - set(banned)
            measured = {int(mask, 16) for mask in case["alternatives"]}
            require(report["topology_basis"] == "binary" and measured == expected
                    and bool(actual) == bool(expected) and bool(case.get("impossible_binary_connector")) == (not expected),
                    "ternary connector's legal arms differ from exhaustive domain", banned, report)
            require((not clauses) == (not expected), "positive ternary control did not emit obligations", banned, report)
            for tree, total in actual.items():
                require(len(displayed(tree).intersection(expected)) == 1 and total == 5,
                        "tree does not resolve exactly one allowed ternary arm", tree, banned, total)
                extra = tuple(site_cost(tree, observed, reference) - base
                              for (observed, reference), base in zip(fixture.observations, floors, strict=True))
                require(satisfies([clause for clause, _ in clauses], extra), "false ternary charge", tree, banned, extra, clauses)
                counts["topologies_checked_against_ternary_clauses"] += 1
            counts["ternary_required_forbidden_scopes"] += 1
    for hard_limit in ({"cell_limit": 0}, {"clause_limit": 0}):
        clauses, report = ternary_cut_clauses(basis, floors, required, (), **hard_limit)
        require(not clauses and not any(row.get("impossible_binary_connector") for row in report["checked"]),
                "capped ternary search reported a usable contradiction", hard_limit, report)
    counts["capped_ternary_no_proof_controls"] += 2


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--connector", action="store_true", help="run the independent connector graph oracle")
    parser.add_argument("--frontier", action="store_true", help="verify the split frontier's closure and receipt")
    parser.add_argument("--surplus", action="store_true", help="verify numeric surplus clause arithmetic")
    args = parser.parse_args()
    counts = Counter()
    all_checks = not (args.connector or args.frontier or args.surplus)
    if args.connector or all_checks:
        connector_oracle(counts)
    if args.frontier or all_checks:
        frontier_oracle(counts)
    if args.surplus or all_checks:
        surplus_oracle(counts)
    for field, value in sorted(counts.items()):
        print(f"{field}={value}")


if __name__ == "__main__":
    main()
