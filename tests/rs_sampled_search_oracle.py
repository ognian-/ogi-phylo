"""Independent current-carrier multi-locus RS model over literal named trees.

Every selected locus starts an EMPTY local family. Only the completely scored
owned whole witness and raw RNG state feed the next current-locus selection.
No native response, retained cache or biological score chooses fixture seeds.
"""
import rs_sampled_round_oracle as sampled

fixed = sampled.fixed
MAX64 = (1 << 64) - 1
IDENTITY = b"sampled-search-independent-original-reference"
REFERENCE = b"AAAAAAAG"


def tree():
    return sampled.three_loci()


def data(neutral=False):
    masks = {}
    for leaf in range(18):
        values = []
        for site in range(6):
            start = (site // 2) * 6 + (3 if site % 2 else 0)
            values.append(2 if leaf in (start, start + 2) else 1)
        values.extend((values[0], 15))
        masks[sampled.name(leaf)] = bytes((15,) * 8) if neutral else bytes(values)
    return REFERENCE, IDENTITY, masks


def step(carrier, domain, seed, draws, minimum, maximum):
    rows, root = fixed.records(carrier)
    selection = sampled.select(carrier, seed, minimum, maximum)
    result = dict(before=carrier, source_records=rows, source_root=root,
                  selection=selection, round=None, after=carrier,
                  initial_rng_state=seed, final_rng_state=selection["final_rng_state"],
                  rng_draws=selection["rng_draws"])
    if selection["selected"] is None:
        return result
    anchor = selection["selected"]["members"]
    # This tuple is deliberately empty at EVERY locus, including repeated
    # loci. Previous local donors/certificates/context never survive here.
    local = fixed.round_model(carrier, (), selection["final_rng_state"], draws, domain, anchor=anchor)
    marker = "<independent-current-search-anchor>"
    assert marker not in domain[2]
    outside = fixed.replace(carrier, anchor, marker)
    for proposal in local["trace"]:
        assert fixed.replace(proposal["tree"], anchor, marker) == outside
        children = fixed.find(proposal["tree"], anchor)
        assert tuple(map(fixed.members, children)) == selection["selected"]["children"]
    result.update(round=local, after=local["carrier"], final_rng_state=local["final_rng_state"],
                  rng_draws=selection["rng_draws"] + local["rng_draws"], outside=outside)
    return result


def model(source, domain, seed, rounds, draws=2, minimum=6, maximum=6):
    if not (0 <= seed <= MAX64 and 1 <= rounds <= 8 and 1 <= draws <= 64 and 0 < minimum <= maximum):
        raise ValueError("invalid bounded sampled search arguments")
    current, committed, steps, completed, improvements, raw_count = source, seed, [], 0, 0, 0
    initial_value = fixed.score(source, domain)
    checkpoint_value = initial_value
    outcome, stop = "retained_incomplete", "round_limit"
    for _ in range(rounds):
        attempt = step(current, domain, committed, draws, minimum, maximum)
        steps.append(attempt)
        if attempt["round"] is None:
            assert attempt["selection"]["rng_draws"] == 0
            outcome, stop = "no_eligible", "no_eligible"
            break
        local = attempt["round"]
        current, committed = attempt["after"], attempt["final_rng_state"]
        completed += 1
        improvements += local["adopted"]
        raw_count += attempt["rng_draws"]
        checkpoint_value = fixed.score(current, domain)
        assert checkpoint_value[:2] == (local["total"], local["ua"])
    return dict(source=source, domain=domain, initial_rng_state=seed,
                current=current, steps=tuple(steps), seed_value=initial_value, checkpoint_value=checkpoint_value,
                rounds_requested=rounds, draws_requested=draws, minimum=minimum, maximum=maximum,
                rounds_attempted=len(steps), rounds_completed=completed, improvements=improvements,
                committed_rng_state=committed, attempted_rng_state=steps[-1]["final_rng_state"],
                rng_draws_completed=raw_count, rng_draws_attempted=raw_count,
                local_banks_retired=completed, checkpoint_is_initial=int(completed == 0), outcome=outcome, stop=stop)


def distinct_fixture():
    source, domain = tree(), data()
    assert fixed.score(source, domain)[:2] == (14, 0)
    assert fixed.columns(domain)[2] == (2, 1, 1, 1, 1, 1, 1)
    for seed in range(512):
        result = model(source, domain, seed, 2)
        first, second = result["steps"]
        left, right = first["selection"]["selected"], second["selection"]["selected"]
        if first["round"]["adopted"] and left["members"] != right["members"]:
            old_outside = fixed.replace(source, right["members"], "<independent-current-search-anchor>")
            if old_outside != second["outside"]:
                assert first["after"] == second["before"]
                assert fixed.records(first["after"])[0] == second["source_records"]
                assert first["source_records"] != second["source_records"]
                return seed, result
    raise AssertionError("independent bounded seed model found no strict-first different-current-locus fixture")


def repeated_neutral_fixture():
    source, domain = tree(), data(neutral=True)
    for seed in range(512):
        result = model(source, domain, seed, 2)
        first, second = result["steps"]
        if first["selection"]["selected"]["members"] == second["selection"]["selected"]["members"]:
            assert result["improvements"] == 0 and result["current"] == source
            assert result["checkpoint_value"][:2] == (0, 0)
            assert all(attempt["round"]["selected"] == 0 for attempt in result["steps"])
            return seed, result
    raise AssertionError("independent bounded seed model found no permitted repeated-locus fixture")
