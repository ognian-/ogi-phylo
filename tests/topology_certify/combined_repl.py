#!/usr/bin/env python3
"""Check combined topology receipts against an independent tiny topology oracle."""

import argparse
from copy import deepcopy
from io import BytesIO
from pathlib import Path
import re
import runpy
import subprocess
import sys
import tempfile
from types import SimpleNamespace

from replay import ReplayLimit, Work, scaffold_floors
from replay_combined import (COMBINED_ROWS, ObservationBasis, ScopedPricing, incidence_rank,
                             verify_combined, verify_refinements, verify_weighted)
from repl import (MEMORY, WORK, binary_shapes, check_bracket, check_no_publication,
                  invoke, load_fixture, quote, receipt, require, score_tree, sparse_rows)


REFERENCE = b"AAA"
LEAVES = dict(zip("abcd", (b"CCC", b"CAA", b"ACA", b"AAC"), strict=True))


def oracle():
    return min(score_tree(shape, LEAVES, REFERENCE)[0] for shape in binary_shapes(tuple(LEAVES)))


def verify(header, records, expected, repetitions=1, attained=None):
    reference = REFERENCE * repetitions
    observed = sparse_rows(reference, {tip: genome * repetitions for tip, genome in LEAVES.items()})
    rows = {tag: [] for tag in COMBINED_ROWS}
    for tag, items in records.items():
        rows["topology_certify_" + tag] = items
    result = verify_combined(header, rows, observed, reference, Work(500_000),
                             ReplayLimit, [], scaffold_floors)
    require(result == (expected, attained, []), result)


def reject(header, records, expected=5, repetitions=1):
    try:
        verify(header, records, expected, repetitions)
    except (AssertionError, ValueError):
        return
    raise AssertionError("altered proof receipt replayed")


def weighted_connector_unit():
    # All three overlapping two-site projections have a unit-square graph.
    # The slate pays half for each of the first two. The third is unselected.
    rows = {tag: [] for tag in COMBINED_ROWS}
    for index, sites in enumerate(((1, 2), (2, 3), (1, 3))):
        rows["topology_certify_weight_row"].append(dict(ordinal=index, count=2, numerator=1,
            denominator=1, kind=0, left=0, right=0, witness=0))
        rows["topology_certify_weight_site"].extend(dict(row=index, ordinal=i, site=site,
            numerator=1, denominator=1) for i, site in enumerate(sites))
    rows["topology_certify_weight_selection"] = [dict(ordinal=i, row=i, numerator=1, denominator=2)
                                                 for i in range(2)]
    header = dict(weight_rows=3, weight_selection_rows=2, weighted_lower=4,
                  weighted_numerator=4, weighted_denominator=1)
    basis = ObservationBasis(sparse_rows(REFERENCE, LEAVES), REFERENCE, Work(500_000))
    weighted, _ = verify_weighted(header, rows, basis, None)
    pricing = ScopedPricing(basis, None, weighted, scaffold_floors)
    check = dict(weighted_row=0, lower=4, exact_graphs=1, next_graphs=0)
    must, ban = frozenset((9,)), frozenset()
    supported = pricing.verify_catalogue(check, must, ban)
    require(supported == {1, 2}, "connector must use the exact weighted coordinates")
    pricing.catalogue_floors.append((supported, must, ban, 4))
    require(pricing.price(must, ban, deep=False) == 5 and
            pricing.price(ban, ban) == 4, "scoped payment leaked across the cutoff")
    for bad, scope in ((dict(check, weighted_row=2), must), (dict(check, weighted_row=7), must),
                       (dict(check, block=0), must), (dict(check, exact_graphs=2), must),
                       (dict(check, lower=5), must), (dict(check, next_graphs=1), must), (check, ban)):
        try:
            pricing.verify_catalogue(bad, scope, ban)
        except AssertionError:
            continue
        raise AssertionError("altered weighted connector proof replayed")


def local_chart_unit():
    # The proper outer region has relaxed score six, while its required
    # child can still meet cutoff five with the coarser exterior.
    row = dict(ordinal=0, scope="reprice", attempt=0, target=5, complete=1, chart=1,
               local_exclusion=2, minimum=0, minimum_available=0, target_excluded=1,
               possible=0, possible_available=0, tested=0, feasible=0, maximum_arity=2)
    tagged = "topology_certify_refinement"
    header = dict(refinement_rows=1)
    scopes = {0: (5, {6, 14}, set(), (6, 14))}
    basis = ObservationBasis(sparse_rows(REFERENCE, LEAVES), REFERENCE, Work(500_000))
    require(verify_refinements(header, {tagged: [row]}, basis, scopes, []) == (6, None),
            "exact inside and exterior relaxation failed to exclude a mandatory region")
    for changed in (dict(row, local_exclusion=1), dict(row, local_exclusion=3),
                    dict(row, minimum=5, minimum_available=1)):
        try:
            verify_refinements(header, {tagged: [changed]}, basis, scopes, [])
        except AssertionError:
            continue
        raise AssertionError("altered local chart proof replayed")


def unit():
    exact = oracle()
    require(exact == 5, "unexpected combined proof fixture")
    # A cycle with a tail and one duplicate named label pair has five
    # distinct edges and vertices in one connected incidence component.
    left = SimpleNamespace(genomes=(1, 1, 2, 2, 2, 2))
    right = SimpleNamespace(genomes=(0, 1, 0, 1, 2, 1))
    require(incidence_rank(left, right, Work(100)) == 1, "incidence cycle lost across a union chain")
    header = dict(upper_available=1, upper_bound=7,
                  structural_rows=3, structural_rank_rows=3, structural_intrinsic=3,
                  structural_lower=5)
    blocks = [dict(ordinal=i, width=1, lower=1, distinct=2, components=1,
                   count_floor=1, metric_floor=1, network_exclusions=0) for i in range(3)]
    sites = [dict(block=i, ordinal=0, site=i+1) for i in range(3)]
    ranks = [dict(ordinal=i, left=a, right=b, rank=1)
             for i, (a, b) in enumerate(((0, 1), (0, 2), (1, 2)))]
    evidence = dict(structural_block=blocks, structural_site=sites, structural_rank=ranks)
    verify(header, evidence, exact)
    altered = deepcopy(evidence)
    altered["structural_rank"][0]["rank"] = 2
    reject(header, altered)
    altered = deepcopy(evidence)
    altered["structural_site"][0]["site"] = 2
    reject(header, altered)
    reject(dict(header, structural_lower=6), evidence)

    # A component can use a rank whose Source endpoints arrive in the
    # opposite order to its local members. A duplicate rank pays once.
    component_header = dict(header, structural_rank_rows=4, structural_lower=3,
                            weight_rows=1, weight_selection_rows=1, weight_component_rows=2,
                            weighted_lower=4, weighted_numerator=4, weighted_denominator=1)
    component = dict(evidence, structural_rank=ranks + [dict(ranks[1], ordinal=3)],
                     weight_row=[dict(ordinal=0, kind=6, count=2, left=0, right=2, witness=0,
                                      numerator=1, denominator=1)],
                     weight_site=[dict(row=0, ordinal=i, site=site, numerator=1, denominator=1)
                                  for i, site in enumerate((1, 3))],
                     weight_component=[dict(row=0, ordinal=i, block=slot) for i, slot in enumerate((2, 0))],
                     weight_selection=[dict(ordinal=0, row=0, numerator=1, denominator=1)])
    verify(component_header, component, 4)
    inflated = deepcopy(component)
    inflated["weight_row"][0]["numerator"] = 2
    reject(dict(component_header, weighted_lower=5, weighted_numerator=5), inflated, 5)

    # A fresh cutoff can independently combine all retained block-rank
    # constraints even when the intrinsic proof published only its base.
    scoped = dict(evidence, reprice=[dict(ordinal=0, target=4, lower=5, scope_lower=5,
                                         cases=0, cuts=0, required=0, forbidden=0, excluded=1)])
    scoped_header = dict(header, structural_lower=3, reprice_rows=1)
    verify(scoped_header, scoped, exact)
    inflated = deepcopy(scoped)
    inflated["reprice"][0].update(target=5, lower=6, scope_lower=6)
    reject(scoped_header, inflated)

    evidence["structural_rank"] = ranks[:1]
    evidence["structural_allocation"] = [dict(block=i, value=value) for i, value in enumerate((0, 1, 0))]
    evidence["structural_binding"] = [dict(block=i, ordinal=j, value=value)
                                      for i, options in enumerate(((0, 1), (0, 1), (0,)))
                                      for j, value in enumerate(options)]
    header.update(structural_rank_rows=1, structural_lower=4, structural_exact=1,
                  structural_allocation_rows=3, structural_allocation_available=1,
                  structural_allocation_score=4, structural_binding_rows=5,
                  structural_binding_complete=1, structural_relaxation_twice=2)
    verify(header, evidence, 4)
    altered = deepcopy(evidence)
    altered["structural_binding"][-1]["value"] = 1
    reject(header, altered, 4)

    # A branch that spends on a block fixed at zero surplus cannot
    # realize the same exact optimum. The other branch pays its own debit.
    scoped = dict(evidence,
                  reprice=[dict(ordinal=0, target=4, lower=5, scope_lower=4,
                                cases=1, cuts=1, required=0, forbidden=0, excluded=1)],
                  reprice_case=[dict(attempt=0, ordinal=0, site=3, cut=0, present_lower=5,
                                     omitted_lower=5, prior_required=0, prior_forbidden=0, admitted=3)],
                  reprice_cut=[dict(attempt=0, cut=0, word=0, mask=9)])
    verify(dict(header, reprice_rows=1), scoped, exact)

    # One verified projected group covers sites 2 and 3. Its fixed floor,
    # plus the residual singleton or scaffold price, gives both cutoff arms.
    header = dict(upper_available=1, upper_bound=7, weight_rows=1, weight_selection_rows=1,
                  weighted_lower=4, weighted_numerator=4, weighted_denominator=1, reprice_rows=1)
    evidence = dict(
        weight_row=[dict(ordinal=0, count=2, numerator=1, denominator=1, kind=0, left=0, right=0, witness=0)],
        weight_site=[dict(row=0, ordinal=i, site=i+2, numerator=1, denominator=1) for i in range(2)],
        weight_selection=[dict(ordinal=0, row=0, numerator=1, denominator=1)],
        reprice=[dict(ordinal=0, target=4, lower=5, cases=1, cuts=1,
                      required=0, forbidden=0, excluded=1)],
        reprice_case=[dict(attempt=0, ordinal=0, site=1, cut=0, present_lower=5,
                           omitted_lower=5, prior_required=0, prior_forbidden=0, admitted=3)],
        reprice_cut=[dict(attempt=0, cut=0, word=0, mask=3)])
    verify(header, evidence, exact)
    edited = deepcopy(evidence)
    edited["weight_selection"][0]["numerator"] = 2
    reject(header, edited)
    edited = deepcopy(evidence)
    edited["reprice_case"][0]["prior_required"] = 1
    reject(header, edited)
    edited = deepcopy(evidence)
    edited["reprice_case"][0]["omitted_lower"] = 6
    reject(header, edited)
    edited = deepcopy(evidence)
    edited["reprice_cut"][0]["mask"] ^= 8
    reject(header, edited)

    # Two independent triangle packings give an integral relaxation of 9.
    # At 9 each of the tight inequalities in the first triangle contributes
    # two times every incident excess to an odd total, which is impossible.
    pairs = ((1, 2), (1, 3), (2, 3), (4, 5), (4, 6), (5, 6))
    header = dict(upper_available=1, upper_bound=12, weight_rows=6, weight_selection_rows=6,
                  weighted_lower=10, weighted_numerator=9, weighted_denominator=1,
                  weight_bank_rows=6, weight_congruence_rows=3, weight_modulus=2, weight_excluded_score=9)
    evidence = dict(
        weight_row=[dict(ordinal=i, count=2, numerator=1, denominator=1, kind=0, left=0, right=0, witness=0)
                    for i in range(len(pairs))],
        weight_site=[dict(row=i, ordinal=j, site=site, numerator=1, denominator=1)
                     for i, pair in enumerate(pairs) for j, site in enumerate(pair)],
        weight_selection=[dict(ordinal=i, row=i, numerator=1, denominator=2) for i in range(len(pairs))],
        weight_bank=[dict(bank=0, ordinal=i, row=i, numerator=1, denominator=2) for i in range(len(pairs))],
        weight_congruence=[dict(ordinal=i, row=i, multiplier=1) for i in range(3)])
    verify(header, evidence, 2 * exact, repetitions=2)
    reject(dict(header, weight_modulus=3), evidence, expected=2 * exact, repetitions=2)

    # With no admitted splits this small refinement problem covers all
    # fifteen rooted binary topologies over the four biological names.
    header = dict(upper_available=1, upper_bound=7, reprice_rows=1, refinement_rows=1)
    evidence = dict(
        reprice=[dict(ordinal=0, target=4, lower=4, cases=0, cuts=0,
                      required=0, forbidden=0, excluded=0)],
        refinement=[dict(ordinal=0, scope="reprice", attempt=0, target=4, minimum=5,
                         complete=1, possible_available=1, minimum_available=1, target_excluded=1,
                         possible=15, tested=15, feasible=15, maximum_arity=4)])
    verify(header, evidence, exact)
    edited = deepcopy(evidence)
    edited["refinement"][0]["tested"] = 14
    reject(header, edited)

    # A chart can prove exclusion without counting topology refinements.
    chart = deepcopy(evidence)
    row = chart["refinement"][0]
    row.update(chart=1, possible_available=0, possible=0, tested=0, feasible=0,
               minimum_available=0, minimum=0)
    verify(header, chart, exact)
    edited = deepcopy(chart)
    edited["refinement"][0]["target_excluded"] = 0
    reject(header, edited)

    # A complete fresh chart also establishes existence at its root score.
    chart["reprice"][0].update(target=5, lower=5)
    row.update(target=5, minimum=5, minimum_available=1, target_excluded=0)
    attained = dict(header, incumbent="refinement", upper_bound=5)
    verify(attained, chart, 0, attained=exact)
    reject(dict(header, upper_bound=5), chart, 0)
    edited = deepcopy(chart)
    edited["refinement"][0]["minimum"] = 4
    reject(attained, edited, 0)
    edited = deepcopy(chart)
    edited["refinement"][0]["complete"] = 0
    reject(attained, edited, 0)
    weighted_connector_unit()
    local_chart_unit()


def cold(directory, path, source, expected, plan=None):
    checker = Path(__file__).with_name("replay.py")
    args = [sys.executable, "-B", checker, path, source]
    if plan:
        args += ["--plan", plan]
    result = subprocess.run(args, cwd=directory, text=True, capture_output=True, timeout=100)
    require(result.returncode == expected, (path, result.stdout, result.stderr))


def machine(executable, directory, source, plan, commands, expected):
    parser = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                                "machine_session_original/machine_session.py"))
    request = "\n".join(commands).encode("ascii") + b"\n"
    payload = f"request 1 {len(request)}\n".encode("ascii") + request
    result = subprocess.run([executable, "--workers", "1", "--machine-session"], input=payload,
                            capture_output=True, check=False, timeout=100)
    require(result.returncode == 0, (result.stderr, result.stdout))
    stream = BytesIO(result.stdout)
    require(parser["READY"].fullmatch(stream.readline()), "invalid machine-session start")
    frame = parser["response"](stream.readline, stream.read, 1)
    require(not stream.read(), "extra machine-session protocol bytes")
    body = parser["done"](frame, ok=True, committed=len(commands))
    header, rows = receipt(body.decode("ascii"))
    require(header["proof_version"] == 2 and header["lower_bound"] == expected, header)
    require(len(rows["topology_certify_structural_rank"]) == 3, "missing machine-session proof rows")
    proof = directory / "machine-combined.stdout"
    proof.write_bytes(body)
    cold(directory, proof, source, 0, plan)


def command(executable, directory, machine_session=False):
    # Repeat the patterns so the all-column connector stage cannot consume
    # the entire problem before reaching the combined receipt stages.
    width_multiplier = 4
    reference = REFERENCE * width_multiplier
    leaves = {tip: genome * width_multiplier for tip, genome in LEAVES.items()}
    source = load_fixture(directory / "combined.pb", reference, leaves, [tuple(leaves)])
    expected = oracle() * width_multiplier
    plan = directory / "combined.plan"
    plan.write_text("topology_certify_plan 2\ncount_block 1 1\ncount_block 1 2\ncount_block 1 3\n"
                    "rank 0 1 1\nrank 0 2 1\nrank 1 2 1\n", encoding="ascii")
    declaration = f"load(S,{quote(source)});"
    commands = [declaration, "objects;", f"topology_certify(S,{WORK},{MEMORY},{quote(plan)});", "objects;"]
    result = invoke(executable, directory, "combined", commands, 0)
    header, rows = receipt(result.stdout)
    check_bracket(header, WORK, MEMORY)
    check_no_publication(result.stdout)
    require(header["proof_version"] == 2 and header["lower_bound"] == expected, header)
    require(0 < header["first_floor_ns"] <= header["elapsed_ns"] and
            0 < header["intake_peak_bytes"] <= header["peak_bytes"], header)
    stages = rows["topology_certify_stage"]
    require(stages[-1]["lower"] == expected and any(item["phase"] == header["lower_phase"] for item in stages),
            stages)
    for stage in stages:
        require(stage["elapsed_ns"] <= header["elapsed_ns"] and stage["peak_bytes"] <= header["peak_bytes"], stage)
    require(len(rows["topology_certify_structural_rank"]) == 3, "missing independent incidence evidence")
    sealed = directory / "combined.stdout"
    cold(directory, sealed, source, 0, plan)
    tampering = (("structural_rank", "rank", 1, 2), ("weight_site", "numerator", 1, 9),
                 ("reprice_case", "prior_required", 0, 10))
    for row, field, before, after in tampering:
        invalid = directory / f"combined-corrupt-{row}.stdout"
        body, changes = re.subn(rf"(^topology_certify_{row} S .*?\b{field}=){before}\b",
                                rf"\g<1>{after}", result.stdout, count=1, flags=re.MULTILINE)
        require(changes == 1, f"test failed to alter {row}")
        invalid.write_text(body)
        cold(directory, invalid, source, 2, plan)
    for label, directive in (("pick", "weight_pick 0 0 1 1"), ("dual", "weight_dual 1 1 1"),
                             ("parity", "weight_parity 2 0 1")):
        invalid = directory / f"combined-orphan-{label}.plan"
        invalid.write_text(f"topology_certify_plan 2\n{directive}\n", encoding="ascii")
        refused = invoke(executable, directory, f"orphan-{label}",
                         [declaration, f"topology_certify(S,{WORK},{MEMORY},{quote(invalid)});"], 1)
        require("weighted topology proof needs terms and their selected slate" in refused.stderr,
                refused.stderr)
    if machine_session:
        machine(executable, directory, source, plan, commands, expected)


def chart_command(executable, directory):
    # Reference-only padding keeps the optimum and increases refinement
    # count beyond the enumerator. Repetition exceeds the connector width.
    repetitions = 12
    reference = REFERENCE * repetitions
    leaves = {tip: row * repetitions for tip, row in LEAVES.items()}
    leaves.update(dict.fromkeys("efgh", reference))
    source = load_fixture(directory / "attained-chart.pb", reference, leaves, [tuple(leaves)])
    work, byte_limit = 100_000_000, 128 << 20
    commands = [f"load(S,{quote(source)});", "objects;", f"topology_certify(S,{work},{byte_limit});", "objects;"]
    result = invoke(executable, directory, "attained-chart", commands, 0)
    header, rows = receipt(result.stdout)
    check_bracket(header, work, byte_limit)
    check_no_publication(result.stdout)
    expected = oracle() * repetitions
    require(header["incumbent"] == "refinement" and header["lower_bound"] == header["upper_bound"] == expected and
            header["source_total"] > expected and not header["ua_available"], header)
    (row,) = rows["topology_certify_refinement"]
    require(row["chart"] and row["complete"] and row["minimum"] == expected and row["tested"] == 0, row)
    cold(directory, directory / "attained-chart.stdout", source, 0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path, nargs="?")
    parser.add_argument("--machine-session", action="store_true", help="exercise the enabled machine-session backend")
    args = parser.parse_args()
    unit()
    if args.executable:
        with tempfile.TemporaryDirectory(prefix="larch3-topology-combined-") as name:
            command(args.executable.resolve(), Path(name), args.machine_session)
            chart_command(args.executable.resolve(), Path(name))
    print("combined topology receipt and tampering checks passed")
