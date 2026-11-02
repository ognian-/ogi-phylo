"""Independent whole-port prefix oracle; author never executes/imports it.

All bound vectors below are minima of COMPLETE independent whole Fitch values
conditioned on complete port choices. No producer bound/profile/message or
native reported metric supplies an expected value or traversal decision.
"""
from itertools import product

import rs_scaffold_oracle as literal
import rs_part_bank_round_oracle as whole

NONE = (1 << 64) - 1
WHOLE_FITCH_CALLS = 0
ENDPOINT_CROSSCHECKS = 0


def domain():
    return literal.REFERENCE, literal.IDENTITY, {
        name: bytes(values) for name, values in literal.observations().items()}


def coordinates(part, choice, coarse=False):
    if coarse:
        return dict(part=part, partition=0, left=choice // 2, right=choice % 2)
    return dict(part=part, partition=choice, left=0, right=0)


def full_values(swapped=False, coarse=False):
    global WHOLE_FITCH_CALLS, ENDPOINT_CROSSCHECKS
    observed = domain()
    _, patterns, weights = whole.columns(observed)
    assert len(patterns) == 2 and tuple(weights) == (2, 1) and sum(weights) == 3
    radix, count = (4, 2) if coarse else (2, 4)
    values = []
    for ordinal, choices in enumerate(product(range(radix), repeat=count)):
        expanded = tuple(bit for rank in choices for bit in (rank // 2, rank % 2)) if coarse else choices
        bits = sum((choice ^ int(swapped)) << p for p, choice in enumerate(expanded))
        tree = literal.display(bits)
        WHOLE_FITCH_CALLS += 1
        value = whole.score_fitch(tree, observed)
        ENDPOINT_CROSSCHECKS += 1
        assert value == whole.score(tree, observed)
        assert value[:2] == literal.EXPECTED[bits]
        assert len(value[2]) == len(value[3]) == len(weights)
        assert value[0] == sum(cost * weight for cost, weight in zip(value[2], weights))
        assert value[1] == sum(cost * weight for cost, weight in zip(value[3], weights))
        values.append(dict(ordinal=ordinal, choices=choices, bits=bits, tree=tree,
                           total=value[0], ua=value[1], class_total=value[2], class_ua=value[3]))
    assert len(values) == 16 and len({row["choices"] for row in values}) == 16
    return tuple(values), tuple(weights)


def conditioned(values, weights, prefix):
    completions = tuple(row for row in values if row["choices"][:len(prefix)] == prefix)
    assert completions
    vector = tuple(min(row["class_total"][c] for row in completions)
                   for c in range(len(weights)))
    return completions, vector, sum(cost * weight for cost, weight in zip(vector, weights))


def model(values, weights, extra, *, coarse=False, bounded=True):
    radix, ports = (4, 2) if coarse else (2, 4)
    initial = values[0]
    best = initial
    _, root_vector, root_lower = conditioned(values, weights, ())
    visited = {0}
    prefix_covered, root_covered = set(), set()
    events = []
    fixed = gains = witnesses = 0
    stop = "exhausted"

    def leaf(row):
        nonlocal best, fixed, gains, witnesses, stop
        fixed += 1
        assert row["ordinal"] not in visited and row["ordinal"] not in prefix_covered
        visited.add(row["ordinal"])
        if row["total"] < best["total"]:
            gains += 1
            if witnesses == extra:
                stop = "witness_limit"
                return False
            witnesses += 1
            best = row
            if best["total"] == root_lower:
                stop = "root_bound"
                root_covered.update(set(range(len(values))) - visited - prefix_covered)
                return False
        return True

    def visit(prefix, parent):
        nonlocal stop
        if len(prefix) == ports and not any(prefix):
            return True  # Mandatory identity is already visited, never rerun.
        completions, vector, lower = conditioned(values, weights, prefix)
        rank = len(events)
        event = dict(index=rank, parent=parent, depth=len(prefix),
                     **coordinates(len(prefix) - 1, prefix[-1], coarse),
                     choices=prefix, class_minimum=vector,
                     ordinals=tuple(row["ordinal"] for row in completions),
                     lower_bound=lower, upper_bound=best["total"],
                     ordinal=completions[0]["ordinal"], derivations=len(completions),
                     covered_derivations=0, completed=1, lower_bound_available=1,
                     ordinal_available=1, derivations_available=1, covered_count_available=1,
                     pruned=0, leaf=int(len(prefix) == ports))
        events.append(event)
        if event["leaf"]:
            assert len(completions) == 1
            return leaf(completions[0])
        if lower >= best["total"]:
            covered = set(event["ordinals"]) - visited
            assert covered.isdisjoint(prefix_covered) and covered.isdisjoint(root_covered)
            prefix_covered.update(covered)
            event.update(pruned=1, covered_derivations=len(covered))
            return True
        for choice in range(radix):
            if not visit(prefix + (choice,), rank):
                return False
        return True

    if root_lower == best["total"]:
        stop = "root_bound"
        root_covered.update(set(range(len(values))) - visited)
    elif bounded:
        for choice in range(radix):
            if not visit((choice,), NONE):
                break
    else:
        for row in values[1:]:
            if not leaf(row):
                break
    complete = stop != "witness_limit"
    assert visited.isdisjoint(prefix_covered) and visited.isdisjoint(root_covered)
    assert prefix_covered.isdisjoint(root_covered)
    coverage = visited | prefix_covered | root_covered
    if complete:
        assert coverage == set(range(len(values)))
        assert best["total"] == min(row["total"] for row in values)
        assert best["ordinal"] == min(row["ordinal"] for row in values if row["total"] == best["total"])
    return dict(initial=initial, best=best, values=values, weights=weights,
                coarse=coarse, bounded=bounded, ports=ports, radix=radix,
                root_vector=root_vector, initial_lower=root_lower,
                final_lower=best["total"] if complete else root_lower,
                complete=complete, stop=stop, fixed=fixed, gains=gains, witnesses=witnesses,
                visited=len(visited), visited_ordinals=tuple(sorted(visited)),
                prefix_pruned=len(prefix_covered), root_pruned=len(root_covered),
                prefix_covered_ordinals=tuple(sorted(prefix_covered)),
                root_covered_ordinals=tuple(sorted(root_covered)), coverage=len(coverage),
                bounds=sum(not row["leaf"] for row in events),
                pruned_prefixes=sum(row["pruned"] for row in events), events=tuple(events))


def verify():
    cases = {}
    for coarse in (False, True):
        for swapped in (False, True):
            values, weights = full_values(swapped, coarse)
            for extra in ((0,) if not swapped else (0, 1)):
                for bounded in (False, True):
                    cases[swapped, extra, coarse, bounded] = model(values, weights, extra, coarse=coarse, bounded=bounded)
    forward = cases[False, 0, False, True]
    assert (forward["best"]["total"], forward["best"]["ua"], forward["bounds"], forward["fixed"], forward["visited"], forward["prefix_pruned"]) == (13, 1, 2, 0, 1, 15)
    assert [(row["choices"], row["class_minimum"], row["lower_bound"], row["covered_derivations"]) for row in forward["events"]] == [((0,), (4, 5), 13, 7), ((1,), (5, 4), 14, 8)]
    gained = cases[True, 1, False, True]
    assert (gained["best"]["total"], gained["best"]["ua"], gained["best"]["ordinal"], gained["fixed"], gained["visited"], gained["prefix_pruned"], gained["bounds"], gained["witnesses"]) == (13, 1, 15, 2, 3, 13, 6, 1)
    stopped = cases[True, 0, False, True]
    assert not stopped["complete"] and stopped["stop"] == "witness_limit" and stopped["coverage"] == 16
    assert (stopped["best"]["total"], stopped["best"]["ua"], stopped["witnesses"], stopped["fixed"], stopped["visited"]) == (14, 2, 0, 2, 3)
    coarse = cases[True, 1, True, True]
    assert (coarse["bounds"], coarse["fixed"], coarse["visited"], coarse["prefix_pruned"], coarse["witnesses"], coarse["best"]["ordinal"]) == (4, 4, 5, 11, 1, 15)
    for key, result in cases.items():
        swapped, extra, coarse, bounded = key
        control = cases[swapped, extra, coarse, False]
        assert result["best"]["total"] == control["best"]["total"] and result["best"]["ua"] == control["best"]["ua"]
        assert result["best"]["ordinal"] == control["best"]["ordinal"] and result["complete"] == control["complete"]
        if bounded:
            assert result["fixed"] < control["fixed"] and result["pruned_prefixes"] > 0
        for event in result["events"]:
            assert len(event["class_minimum"]) == len(result["weights"]) == 2
            assert event["lower_bound"] == sum(v * w for v, w in zip(event["class_minimum"], result["weights"]))
            assert all(event["lower_bound"] <= result["values"][i]["total"] for i in event["ordinals"])
    return cases


if __name__ == "__main__":
    import json
    cases = verify()
    print(json.dumps(dict(case="scaffold-bnb-independent-whole-conditioned-oracle",
                          whole_domains=4, coherent_wholes_per_domain=16,
                          actual_whole_Fitch_calls=WHOLE_FITCH_CALLS,
                          actual_whole_endpoint_crosschecks=ENDPOINT_CROSSCHECKS,
                          model_cases=len(cases), complete_prefix_class_vectors=True), sort_keys=True))
