#!/usr/bin/env python3
"""Check cumulative release and its retry ledger on exhaustive small cases."""

import argparse
from collections import Counter
from copy import deepcopy
from hashlib import sha256
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

from check_refinement import Fixture, binary_trees, displayed, require, site_cost


def fixtures():
    yield Fixture("joint-release", b"AA", (b"CA", b"AA", b"CA", b"AA", b"AC", b"AC"),
                  frozenset((0x3, 0xC, 0x30))), (0x3, 0xC, 0x30)
    yield Fixture("earlier-release-remains-free", b"AAA", (b"CCA", b"CCA", b"AAC", b"AAA", b"AAC"),
                  frozenset((0x3, 0xC))), (0x3, 0xC)


def complete_scores(fixture):
    observations = fixture.observations
    return {displayed(tree): sum(site_cost(tree, observed, reference) for observed, reference in observations)
            for tree in binary_trees(fixture.full)}


def admitted(scores, required, forbidden=()):
    return {clades: total for clades, total in scores.items()
            if required <= clades and not clades.intersection(forbidden)}


def branch_domains(fixture, order, scores, counts):
    kept = set(fixture.forced)
    scope = admitted(scores, kept)
    opened_minima = [min(scope.values())]
    uncovered = []
    for newest in order:
        kept.remove(newest)
        opened = admitted(scores, kept)
        branch = admitted(scores, kept, {newest})
        require(scope.keys().isdisjoint(branch) and opened.keys() == scope.keys() | branch.keys(),
                "last-mask omission does not partition the new topology domain", newest)
        uncovered.append((frozenset(kept), branch))
        opened_minima.append(min(opened.values()))
        scope = opened
        counts["exhaustive_disjoint_release_steps"] += 1
    require(scope == scores, "fully released scaffold omitted a topology")
    if fixture.label == "joint-release":
        require(opened_minima == [3, 3, 2, 2], "joint-release control lost its gain", opened_minima)
        for mask in order:
            alone = admitted(scores, fixture.forced - {mask})
            require(min(alone.values()) == 3, "single release unexpectedly matches the joint gain", mask)
        counts["gains_need_combined_releases"] += 1
    else:
        correct = uncovered[-1][1]
        overrestricted = admitted(scores, set(), set(order))
        require(opened_minima == [4, 4, 3] and min(correct.values()) == 3 and min(overrestricted.values()) == 5,
                "optional prior release failed to expose a different minimum", opened_minima)
        require(all(order[0] in tree for tree, score in correct.items() if score == 3),
                "best witness does not require the earlier optional split")
        counts["earlier_release_stays_optional"] += 1
    return uncovered


def input_basis(fixture, scores):
    sequences = b"\x00".join((fixture.reference, *fixture.terminals))
    observations = sha256(sequences).hexdigest()
    return SimpleNamespace(terminals=fixture.profiles, reference=fixture.ref_profile,
                           all_sites=fixture.all_sites, active_columns=fixture.width, full=fixture.full,
                           consensus_splits=fixture.forced, selected_splits=fixture.forced,
                           split_sites={site + 1: split for site in range(fixture.width)
                                        if (split := fixture.binary_site_split(site)) is not None},
                           source_total=min(admitted(scores, fixture.forced).values()),
                           source={"path": f"synthetic:{fixture.label}", "sha256": observations},
                           proposal_sha256=sha256(repr(sorted(fixture.forced)).encode()).hexdigest(),
                           receipt_sha256=observations, observations_sha256=observations,
                           reference_sha256=sha256(fixture.reference).hexdigest())


def assert_chart(report, branch, cutoff):
    minimum = min(branch.values(), default=None)
    if minimum is not None and minimum <= cutoff:
        require(report["status"] == "target_feasible" and report["exact_total"] == minimum,
                "released chart changed attainable minimum", cutoff, minimum, report)
    else:
        require(report["status"] == "target_excluded" and report["conditional_lower"] == cutoff + 1,
                "released chart failed to establish exclusion", cutoff, minimum, report)


def check_refinement_api(fixture, order, scores, branches, basis, refinement_domain, run_refinement, counts):
    for index, (retained, branch) in enumerate(branches):
        prefix = order[:index + 1]
        all_opened = admitted(scores, retained)
        for omit, expected in ((False, all_opened), (True, branch)):
            domain = refinement_domain(basis, release_masks=prefix, omit_release=omit)
            last = {prefix[-1]} if omit else set()
            require(set(domain.keep) == retained and set(domain.forbidden) == last
                    and domain.binary_refinements == len(expected),
                    "released scope differs from independent complete tree domain", prefix, omit)
            optimum = min(expected.values())
            for cutoff in (optimum - 1, optimum):
                report = run_refinement(basis, release_masks=prefix, omit_release=omit,
                                        cutoff=cutoff, prune="group", dominance=6)
                require(report["released_splits"] == [hex(mask) for mask in prefix]
                        and report["omitted_split"] == (hex(prefix[-1]) if omit else None),
                        "receipt loses the release order or last-only clause", report)
                assert_chart(report, expected, cutoff)
                counts["exact_cumulative_chart_queries"] += 1

    capped = run_refinement(basis, release_masks=order, omit_release=True,
                            cutoff=basis.source_total + 1, prune="none", join_cap=0)
    require(capped["status"] == "join_cap" and "conditional_lower" not in capped and "exact_total" not in capped,
            "incomplete release chart asserted an endpoint", capped)
    counts["incomplete_refinement_charts"] += 1
    expect_bad(lambda: refinement_domain(basis, release_masks=(order[0], order[0])), "duplicate release accepted")
    if fixture.label == "earlier-release-remains-free":
        expect_bad(lambda: refinement_domain(basis, release_masks=order, omit_release=True,
                                             split_site=1, branch="omitted"), "previous release was re-forbidden")
        counts["explicit_scope_refusals"] += 1


def expect_bad(action, diagnosis):
    try:
        action()
    except ValueError:
        return
    raise AssertionError(diagnosis)


def verify_ledger_independently(fixture, scores, entries, counts):
    """Reprice each exact chart scope and compose disjoint exhaustive deltas."""
    required = set(fixture.forced)
    released = []
    incumbent = min(admitted(scores, required).values())
    sealed = {}
    for entry in entries:
        old = entry["incumbent_before"]
        target = entry["target"]
        require(old == incumbent and target == incumbent - 1 and entry["prior_released"] == [hex(x) for x in released],
                "ledger lost its preceding exact score or release prefix", entry)
        newest = int(entry["release"], 16) if entry["release"] is not None else None
        local_required = required - {newest}
        local_forbidden = {newest} if newest is not None else set()
        branch = admitted(scores, local_required, local_forbidden)
        chart = entry["chart"]
        require(chart["cutoff"] == target and chart["omitted_split"] == entry["release"]
                and chart["binary_refinements"] == len(branch), "chart ledger disagrees with exhaustive scope", chart)
        if "forbidden_split_masks" in chart:
            require(chart["forbidden_split_masks"] == [hex(x) for x in local_forbidden],
                    "chart refroze an earlier released split", chart)
        if entry["action"] == "open":
            require(entry["incumbent_after"] == incumbent and chart["status"].endswith("cap")
                    and "exact_total" not in chart and "conditional_lower" not in chart,
                    "open attempt affected the proof", entry)
            counts["checked_interrupted_ledger_entries"] += 1
            continue
        assert_chart(chart, branch, target)
        require(sealed.keys().isdisjoint(branch), "release ledger counts an earlier case again", entry)
        sealed.update(branch)
        incumbent = min(sealed.values())
        require(incumbent <= old and entry["incumbent_after"] == incumbent,
                "ledger failed to preserve the minimum across completed cases", entry)
        if newest is not None:
            required.remove(newest)
            released.append(newest)
        require(sealed == admitted(scores, required), "completed ledger is not exhaustive in its new scaffold", entry)
        counts["checked_sealed_ledger_entries"] += 1
    return tuple(released), frozenset(required), incumbent


def check_resume(fixture, order, scores, basis, driver, run_refinement, counts):
    manifest = {"format": 1, "scaffold": "consensus", "initial_incumbent": basis.source_total,
                "initial_required": [hex(mask) for mask in sorted(fixture.forced)],
                "input": [], "engine": []}
    calls = []
    elapsed = [0.0]

    def clock():
        return elapsed[0]

    def runner(selected, **settings):
        current = settings["release_masks"]
        prior = any(releases == current for releases, _ in calls)
        calls.append((current, settings["join_cap"]))
        if current == order and not prior:
            # Interrupt the first attempt at the last release after earlier
            # exact cases have established the lower cutoff.
            partial = run_refinement(selected, **{**settings, "join_cap": 0, "prune": "none"})
            require(partial["status"] == "join_cap", "fixture failed to interrupt the last-release chart", partial)
            elapsed[0] += 1000.0
            return partial
        report = run_refinement(selected, **settings)
        if not current:
            # Numeric key order differs from lexical order after JSON reload.
            report["arities"] = {2: 1, 10: 1}
        return report

    with TemporaryDirectory(prefix="larch3-cumulative-release-check-") as temporary:
        directory = Path(temporary)
        arguments = [temporary, temporary, "--wall-seconds", "10", "--join-cap", "5000", "--max-join-cap", "10000"]
        for mask in order:
            arguments.extend(("--prefer-mask", hex(mask)))
        options = driver.parser().parse_args(arguments)
        stopped = driver.run(basis, directory, options, runner=runner, clock=clock, manifest=manifest)
        require(stopped["stop"] == "wall_cap" and not stopped["globally_optimal"] and stopped["global_optimum"] is None,
                "unfinished cumulative work asserted a global optimum", stopped)
        entries, _ = driver.read_ledger(directory, manifest)
        before = {path.name: path.read_bytes() for path in directory.glob("entry-*.json")}
        state = driver.state_from(manifest, entries)
        expected = verify_ledger_independently(fixture, scores, entries, Counter())
        require(expected == (order[:-1], frozenset((order[-1],)), 2) and
                (state.released, state.required, state.incumbent) == expected,
                "capped last release altered earlier sealed work", expected, state)
        require(entries[-1]["action"] == "open" and entries[-1]["target"] == 1,
                "open attempt did not retain the lowered target", entries[-1])

        finished = driver.run(basis, directory, options, runner=runner, clock=clock, manifest=manifest)
        completed, _ = driver.read_ledger(directory, manifest)
        require(completed[0]["chart"]["arities"] == {"2": 1, "10": 1},
                "the sealed integer-key histogram did not survive ledger replay")
        require(all((directory / basename).read_bytes() == data for basename, data in before.items()),
                "continuation amended an earlier ledger entry")
        require(len(completed) == len(entries) + 1 and completed[-1]["action"] == "exclude_release",
                "continuation did not seal the retried release", completed[-1])
        last_calls = [cap for releases, cap in calls if releases == order]
        require(len(last_calls) == 2 and last_calls[0] < last_calls[1], "failed cap was never raised", last_calls)
        final = verify_ledger_independently(fixture, scores, completed, counts)
        state = driver.state_from(manifest, completed)
        require(final == (order, frozenset(), 2) and (state.released, state.required, state.incumbent) == final
                and finished["globally_optimal"] and finished["global_optimum"] == 2,
                "resumed ledger does not cover the exact whole-topology optimum", final, state, finished)
        counts["adaptive_retry_resumed"] += 1
        require([entry["target"] for entry in completed] == [2, 2, 2, 1, 1],
                "exact incumbent improvement did not lower later cutoffs")
        counts["lower_target_kept_earlier_proof"] += 1

        forged = deepcopy(entries)
        forged[-1]["action"] = "exclude_release"
        expect_bad(lambda: driver.state_from(manifest, forged), "interrupted chart manufactured a release certificate")
        forged = deepcopy(completed)
        forged[-1]["chart"]["forbidden_split_masks"].insert(0, hex(order[0]))
        expect_bad(lambda: driver.state_from(manifest, forged), "ledger accepted an extra forbidden earlier release")

        first = directory / min(before)
        first_record = json.loads(first.read_bytes())
        first_record["chart"]["conditional_lower"] += 1
        first.write_text(json.dumps(first_record) + "\n")
        expect_bad(lambda: driver.read_ledger(directory, manifest), "modified earlier proof passed the hash chain")
        counts["invalid_ledger_refusals"] += 3


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--oracle-only", action="store_true", help="check the independent topology and score basis")
    args = parser.parse_args()
    counts = Counter()
    if not args.oracle_only:
        import cumulative_release
        from refinement_chart import refinement_domain, run_refinement
    for fixture, order in fixtures():
        scores = complete_scores(fixture)
        branches = branch_domains(fixture, order, scores, counts)
        counts["enumerated_binary_topologies"] += len(scores)
        if not args.oracle_only:
            basis = input_basis(fixture, scores)
            check_refinement_api(fixture, order, scores, branches, basis, refinement_domain, run_refinement, counts)
            if fixture.label == "joint-release":
                check_resume(fixture, order, scores, basis, cumulative_release, run_refinement, counts)
    for field, value in sorted(counts.items()):
        print(f"{field}={value}")


if __name__ == "__main__":
    main()
