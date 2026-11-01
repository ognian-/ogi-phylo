"""Independent stage policy layered over held whole-objective mathematics.

No new scoring/matching algorithm is introduced.  A certified BEFORE exact
whole hit is already admitted; every other proposal follows ordinary family
admission, even when its freshly scored parts add no derivation.
"""
import rs_part_bank_objective_oracle as objective

continuation, sampled, fixed = objective.continuation, objective.sampled, objective.fixed


def run(state, seed=None, draws=2):
    after, report, continued = objective.run(state, seed=seed, draws=draws)
    staged = list(state["donors"])
    options, before_displays = fixed.family(state["carrier"], staged, state["anchor"])
    rows, domains = [], []
    for proposal in report["trace"]:
        _, old_displays = fixed.family(state["carrier"], staged, state["anchor"])
        skipped = bool(proposal["objective_reused"])
        if skipped:
            assert proposal["tree"] in before_displays and proposal["tree"] in old_displays
            assert not proposal["retained"]
        else:
            _, candidate = fixed.family(state["carrier"], (*staged, proposal["tree"]), state["anchor"])
            assert bool(proposal["retained"]) == (len(candidate) > len(old_displays))
            if proposal["retained"]:
                staged.append(proposal["tree"])
        _, new_displays = fixed.family(state["carrier"], staged, state["anchor"])
        if skipped:
            assert new_displays == old_displays
        domains.append((old_displays, new_displays))
        rows.append(dict(proposal, family_stage_skipped=int(skipped)))
    assert fixed.family(state["carrier"], staged, state["anchor"])[1] == report["displays"]
    return after, dict(report, trace=tuple(rows), before_displays=before_displays,
                       stage_domains=tuple(domains),
                       family_stages_skipped=sum(row["family_stage_skipped"] for row in rows)), continued


def direction_fixture(direction, mode=1):
    assert direction in ("grow_hit", "hit_right_growth")
    before = objective.best_fixture(mode)[0]
    wanted = (0, 1) if direction == "grow_hit" else (1, 0)
    for seed in range(256):
        first, first_report, _ = run(before, seed=seed)
        second, second_report, _ = run(first)
        flags = tuple(row["family_stage_skipped"] for row in second_report["trace"])
        if (tuple(map(len, first_report["options"])) == (2, 2) and flags == wanted and
                tuple(row["retained"] for row in second_report["trace"]) == tuple(1 - flag for flag in wanted)):
            expected_sizes = (3, 2) if direction == "grow_hit" else (2, 3)
            assert tuple(map(len, second_report["options"])) == expected_sizes
            if direction == "hit_right_growth":
                old, new = second_report["before_displays"], second_report["displays"]
                assert len(old) == 4 and len(new) == 6
                # Ordered option prefixes survive; flattened ordinals do not.
                assert new[:2] == old[:2] and new[3:5] == old[2:]
                assert new[2] not in old and new[5] not in old
                assert new.index(old[2]) == 3 and new.index(old[3]) == 4
            return before, seed, first, first_report, second, second_report
    raise AssertionError("independent bounded model found no declared stage-order fixture")


def all_hit_fixture(mode=1):
    before = objective.duplicate_fixture(mode)[0]
    for seed in range(256):
        first, first_report, _ = run(before, seed=seed)
        repeated, repeated_report, _ = run(first)
        if repeated_report["family_stages_skipped"] == 2:
            assert repeated_report["retained"] == 0 and repeated_report["duplicates"] == 2
            assert repeated_report["before_displays"] == repeated_report["displays"]
            assert repeated["lineage_rounds"] == first["lineage_rounds"] + 1
            return before, seed, first, first_report, repeated, repeated_report
    raise AssertionError("independent bounded model found no continued all-hit fixture")


def opposite_fixture(mode=1):
    before = objective.opposite_fixture(mode)[0]
    first, first_report, _ = run(before, seed=sampled.INCREMENT)
    second, second_report, _ = run(first, seed=sampled.INCREMENT)
    third, third_report, _ = run(second, seed=sampled.INCREMENT)
    assert not second_report["trace"][0]["family_stage_skipped"]
    assert not third_report["trace"][0]["family_stage_skipped"]
    assert not second_report["trace"][0]["retained"] and not third_report["trace"][0]["retained"]
    return before, first, first_report, second, second_report, third, third_report


def partitioned_family(carrier, donors, anchor):
    """Tiny ordered literal partitions, keyed by BOTH ordered child-name sets."""
    groups, keys = [], []
    original = fixed.find(carrier, anchor)
    for source in (carrier, *donors):
        children = fixed.find(source, anchor)
        assert children is not None and fixed.replace(source, anchor, original) == carrier
        key = tuple(fixed.members(child) for child in children)
        if key not in keys:
            keys.append(key)
            groups.append([[], []])
        options = groups[keys.index(key)]
        for side in range(2):
            if children[side] not in options[side]:
                options[side].append(children[side])
    displays, rows = [], []
    for key, options in zip(keys, groups):
        offset = len(displays)
        displays.extend(fixed.replace(carrier, anchor, (left, right))
                        for left in options[0] for right in options[1])
        rows.append((len(key[0]), len(key[1]), len(options[0]), len(options[1]), offset,
                     len(options[0]) * len(options[1])))
    return dict(options=groups[0], displays=tuple(displays), rows=tuple(rows))


def declaration(state):
    if not state.get("manual_partition"):
        return continuation.declaration(state)
    result = partitioned_family(state["carrier"], state["donors"], state["anchor"])
    values = tuple(fixed.score(tree, state["domain"]) for tree in result["displays"])
    return dict(result, values=values, selected=min(range(len(values)), key=lambda i: values[i][0]))


def offset_fixture():
    """One bounded P1 insertion around the held P0 hit→RIGHT-growth model.

    Matching/scoring/RNG still come from the held objective model. The manual
    P1 source is cold, never changes the literal best carrier, and adds one
    tied display, so only full family enumeration and source positions expand.
    """
    before, seed, first, first_report, projected, report = direction_fixture("hit_right_growth", 1)
    n = sampled.name
    alternate = ((n(6), n(8)), (n(7), ((n(10), n(11)), n(9))))
    manual = fixed.replace(first["carrier"], first["anchor"], alternate)
    full_before = dict(first, donors=(*first["donors"], manual),
                       normalizations=(*first["normalizations"], 1), certificates=(*first["certificates"], None),
                       donor_owners=(*first["donor_owners"], "manual-P1-owner"),
                       donor_pins=(*first["donor_pins"], "manual-P1-fold"), manual_partition=True)
    assert objective.objective_source(full_before, manual)[0] == objective.MAX64
    old = declaration(full_before)
    assert old["rows"] == ((3, 3, 2, 2, 0, 4), (2, 4, 1, 1, 4, 1))
    assert fixed.score(manual, before["domain"])[:2] == fixed.score(first["carrier"], before["domain"])[:2]
    staged, domains = list(full_before["donors"]), []
    for proposal in report["trace"]:
        source, certificate = objective.objective_source(full_before, proposal["tree"])
        assert source == proposal["objective_source"]
        assert int(certificate is not None) == proposal["objective_reused"]
        old_domain = partitioned_family(first["carrier"], staged, first["anchor"])["displays"]
        candidate = partitioned_family(first["carrier"], (*staged, proposal["tree"]), first["anchor"])["displays"]
        assert bool(proposal["retained"]) == (len(candidate) > len(old_domain))
        if proposal["retained"]:
            staged.append(proposal["tree"])
        new_domain = partitioned_family(first["carrier"], staged, first["anchor"])["displays"]
        if proposal["family_stage_skipped"]:
            assert new_domain == old_domain
        domains.append((old_domain, new_domain))
    assert len(staged) == len(full_before["donors"]) + 1 and not report["adopted"]
    after = dict(projected, donors=tuple(staged), normalizations=(*full_before["normalizations"], 2),
                 certificates=(*full_before["certificates"], projected["certificates"][-1]),
                 donor_owners=(*full_before["donor_owners"], projected["donor_owners"][-1]),
                 donor_pins=(*full_before["donor_pins"], projected["donor_pins"][-1]), manual_partition=True)
    new = declaration(after)
    assert new["rows"] == ((3, 3, 2, 3, 0, 6), (2, 4, 1, 1, 6, 1))
    assert new["selected"] == 0 and new["displays"][6] == old["displays"][4] == manual
    assert tuple(new["displays"].index(tree) for tree in old["displays"]) == (0, 1, 3, 4, 6)
    expanded = dict(report, carrier=after["carrier"], donors=after["donors"], options=new["options"],
                    displays=new["displays"], values=new["values"], selected=new["selected"],
                    total=new["values"][0][0], ua=new["values"][0][1], version=len(after["donors"]) + 1,
                    partition_rows=new["rows"], before_displays=old["displays"], stage_domains=tuple(domains))
    return before, seed, first, first_report, manual, full_before, after, expanded
