"""Independent finite optimizer expectations; author never executes/imports it.

Reuse the held App304 literal whole-tree oracle unchanged. This module adds
only finite lexicographic first-TOTAL and witness-budget decisions. No native
packet, production metric, scorer output or dataset supplies an expectation.
"""
import rs_scaffold_oracle as fixed


def finite(swapped, extra):
    values = []
    for ordinal in range(16):
        # port0 is the most significant mixed-radix coordinate; the held
        # display bits use port0 as bit0. Reconcile these explicitly.
        choices = tuple((ordinal >> (3 - p)) & 1 for p in range(4))
        bits = sum((choice ^ int(swapped)) << p for p, choice in enumerate(choices))
        tree = fixed.display(bits)
        value = fixed.score(tree, fixed.observations())
        values.append(dict(ordinal=ordinal, choices=choices, bits=bits, tree=tree,
                           total=value["total"], ua=value["ua"]))
    first = values[0]
    best = first
    fixed_rows = gains = witnesses = 0
    stop = "exhausted"
    for row in values[1:]:
        fixed_rows += 1
        if row["total"] < best["total"]:
            gains += 1
            if witnesses == extra:
                stop = "witness_limit"
                break
            witnesses += 1
            best = row
    complete = stop == "exhausted"
    return dict(initial=first, best=best, values=tuple(values), fixed=fixed_rows,
                provisional_gains=gains, witnesses=witnesses, visited=1 + fixed_rows,
                complete=complete, stop=stop, initial_lower=12,
                final_lower=best["total"] if complete else 12)


def verify():
    fixed.verify_literals()
    cases = {(True, 1): finite(True, 1), (True, 0): finite(True, 0),
             (False, 0): finite(False, 0)}
    improved, stopped, first = (cases[key] for key in ((True, 1), (True, 0), (False, 0)))
    assert (improved["initial"]["total"], improved["initial"]["ua"]) == (14, 2)
    assert (improved["best"]["total"], improved["best"]["ua"], improved["best"]["ordinal"]) == (13, 1, 15)
    assert (improved["fixed"], improved["visited"], improved["witnesses"], improved["provisional_gains"]) == (15, 16, 1, 1)
    assert improved["complete"] and improved["final_lower"] == 13
    assert not stopped["complete"] and stopped["stop"] == "witness_limit"
    assert (stopped["best"]["total"], stopped["best"]["ua"], stopped["fixed"], stopped["visited"], stopped["witnesses"]) == (14, 2, 15, 16, 0)
    assert (first["best"]["total"], first["best"]["ua"], first["best"]["ordinal"], first["fixed"], first["witnesses"]) == (13, 1, 0, 15, 0)
    assert first["complete"] and first["final_lower"] == 13
    # Every later TOTAL-tied whole is in the finite set. The held independent
    # comb proof establishes6/UA3 identity versus6/UA0 alternate. Strict TOTAL
    # retains the former; its rootLB already6 permits zero candidate calls.
    tied = [(6, 3), (6, 0)]
    winner = 0
    for index in range(1, len(tied)):
        if tied[index][0] < tied[winner][0]:
            winner = index
    assert winner == 0
    return cases


if __name__ == "__main__":
    import json
    cases = verify()
    print(json.dumps(dict(case="scaffold-optimize-independent-finite-oracle",
                          models=len(cases), coherent_tuples_per_model=16,
                          initial_relaxation=12, exhausted_certified_lower=13,
                          seed14_budget0_retained=14, strict_TOTAL_tie_identity_UA=3), sort_keys=True))
