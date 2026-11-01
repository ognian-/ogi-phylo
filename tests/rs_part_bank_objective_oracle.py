"""Independent BEFORE-only whole-objective certificate model.

All topology, RNG, full-pattern scoring and first-TOTAL decisions use held pure
HOST oracles.  Observation-owner and immutable-fold identity tags describe
ownership, not equality of observation bytes.  No native output is an input.
"""
import rs_part_bank_continuation_oracle as continuation

sampled, fixed = continuation.sampled, continuation.fixed
MAX64 = (1 << 64) - 1


def initial(carrier, domain, anchor, mode=1, owner="original-observation-owner"):
    state = continuation.initial(carrier, domain, anchor, mode)
    return dict(state, owner=owner, carrier_pin=owner + "/carrier-input",
                donor_owners=(), donor_pins=(), certificates=(), serial=0)


def restore(state, owner="fresh-restored-owner"):
    """Every inherited donor is cold even when all saved bytes are equal."""
    return dict(state, owner=owner, carrier_pin=owner + "/carrier",
                donor_owners=tuple(owner + f"/donor-observations-{i}" for i in range(len(state["donors"]))),
                donor_pins=tuple(owner + f"/donor-{i}" for i in range(len(state["donors"]))),
                certificates=(None,) * len(state["donors"]), serial=0)


def manual_add(state, donor, owner="manual-independent-observation-owner"):
    after, changed = continuation.add(state, donor)
    if changed:
        after.update(donor_owners=(*state["donor_owners"], owner),
                     donor_pins=(*state["donor_pins"], owner + "/fold"),
                     certificates=(*state["certificates"], None))
    return after, changed


def _certificate(tree, owner, pin, value):
    return dict(tree=tree, owner=owner, pin=pin, total=value[0], ua=value[1])


def objective_source(state, proposal):
    # Candidate0 is freshly whole-verified at each round's entry.  Other
    # candidates are immutable BEFORE slots, not the growing staged family.
    seed = fixed.score(state["carrier"], state["domain"])
    candidates = [(state["carrier"], state["owner"], state["carrier_pin"],
                   _certificate(state["carrier"], state["owner"], state["carrier_pin"], seed))]
    candidates.extend(zip(state["donors"], state["donor_owners"], state["donor_pins"], state["certificates"]))
    for ordinal, (tree, owner, pin, certificate) in enumerate(candidates):
        if certificate is None:
            continue
        assert certificate["pin"] == pin and certificate["tree"] == tree and certificate["owner"] == owner
        if owner == state["owner"] and tree == proposal:
            return ordinal, certificate
    return MAX64, None


def run(state, seed=None, draws=2):
    after, result, continued = continuation.run(state, seed=seed, draws=draws)
    # Freeze the same BEFORE candidate table for EVERY generated row.
    rows = []
    for proposal in result["trace"]:
        source, certificate = objective_source(state, proposal["tree"])
        reused = certificate is not None
        if reused:
            assert (certificate["total"], certificate["ua"]) == (proposal["total"], proposal["ua"])
            assert not proposal["retained"]  # whole already in retained language
        rows.append(dict(proposal, objective_reused=int(reused), objective_source=source))
    certificates, owners, pins = list(state["certificates"]), list(state["donor_owners"]), list(state["donor_pins"])
    serial = state["serial"] + 1
    for index, proposal in enumerate(rows):
        if proposal["retained"]:
            assert not proposal["objective_reused"]
            pin = state["owner"] + f"/round-{serial}-proposal-{index}"
            certificates.append(_certificate(proposal["tree"], state["owner"], pin, (proposal["total"], proposal["ua"])))
            owners.append(state["owner"])
            pins.append(pin)
    if result["adopted"]:
        certificates.append(_certificate(state["carrier"], state["owner"], state["carrier_pin"],
                                         fixed.score(state["carrier"], state["domain"])))
        owners.append(state["owner"])
        pins.append(state["carrier_pin"])
    after.update(certificates=tuple(certificates), donor_owners=tuple(owners), donor_pins=tuple(pins), serial=serial,
                 carrier_pin=state["owner"] + f"/adopted-carrier-{serial}" if result["adopted"] else state["carrier_pin"])
    assert len(certificates) == len(after["donors"])
    return after, dict(result, trace=tuple(rows),
                       proposals_objective_reused=sum(row["objective_reused"] for row in rows),
                       proposals_fresh_scored=sum(not row["objective_reused"] for row in rows)), continued


def best_fixture(mode=1):
    source, domain = sampled.three_loci(), sampled.data(18, 6)
    anchor = frozenset(map(sampled.name, range(6, 12)))
    best = fixed.round_model(source, (), sampled.INCREMENT, 2, domain, anchor=anchor)["carrier"]
    assert fixed.score(source, domain)[:2] == (4, 0) and fixed.score(best, domain)[:2] == (2, 0)
    # Independent tiny bounded seed selection, before any native response.
    # All legal moves from this best3+3 source are nongaining; no adoption
    # changes the frozen source while this hit/miss pair is selected.
    for seed in range(64):
        before = initial(best, domain, anchor, mode)
        first, first_report, _ = run(before, seed=seed)
        second, second_report, _ = run(first)
        if (not first_report["adopted"] and first_report["retained"] == 2 and
                second_report["proposals_objective_reused"] == 1 and second_report["proposals_fresh_scored"] == 1):
            return before, seed, first, first_report, second, second_report
    raise AssertionError("independent bounded model found no resident mixed hit/miss fixture")


def duplicate_fixture(mode=1):
    anchor_tree = sampled.triple(0), sampled.name(3)
    source = (anchor_tree, sampled.name(4)), sampled.name(5)
    domain, anchor = sampled.data(6, neutral=True), frozenset(map(sampled.name, range(4)))
    for seed in range(256):
        proposals = fixed.proposal_plan(source, anchor, seed, 2)[1]
        if len(proposals) == 2 and proposals[0]["tree"] == proposals[1]["tree"]:
            before = initial(source, domain, anchor, mode)
            first, first_report, _ = run(before, seed=seed)
            repeated, repeated_report, _ = run(first, seed=seed)
            assert first_report["proposals_fresh_scored"] == 2 and first_report["duplicates"] == 1
            assert repeated_report["proposals_objective_reused"] == 2
            return before, seed, first, first_report, repeated, repeated_report
    raise AssertionError("independent bounded model found no same-round whole duplicate")


def opposite_fixture(mode=1):
    source = sampled.three_loci()
    domain = (b"AA", sampled.IDENTITY,
              {sampled.name(i): bytes((1, 2 if i in (10, 11) else 1)) for i in range(18)})
    anchor = frozenset(map(sampled.name, range(6, 12)))
    before = initial(source, domain, anchor, mode)
    first, first_report, _ = run(before, seed=sampled.INCREMENT)
    second, second_report, _ = run(first, seed=sampled.INCREMENT)
    third, third_report, _ = run(second, seed=sampled.INCREMENT)
    assert tuple(value[:2] for value in first_report["values"]) == ((2, 0), (1, 0), (2, 0), (1, 0))
    assert first_report["selected"] == 1 and first_report["adopted"] == 1
    for state, report in ((first, second_report), (second, third_report)):
        proposal = report["trace"][0]
        part = fixed.find(proposal["tree"], anchor)[0]
        assert part == fixed.find(first["donors"][0], anchor)[0]
        assert proposal["tree"] != first["donors"][0]
        assert proposal["total"] == fixed.score(state["carrier"], domain)[0] == 1
        assert proposal["objective_source"] == MAX64 and not proposal["objective_reused"] and not proposal["retained"]
    return before, first, first_report, second, second_report, third, third_report
