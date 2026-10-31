"""Full literal whole-tree bounds for a conditioned pair, never native rows.

Authors do not execute this oracle. The qualified test process compares each
local prefix against all original sites and coherent full-tree alternatives.
"""
import rs_part_bank_pair_oracle as literal


def prediction(declared, observations):
    full = literal.prediction(declared, observations)
    reference, masks = observations
    site_values = tuple(tuple(literal.score(tree, reference[site:site + 1],
                                           tuple(row[site:site + 1] for row in masks))[0]
                              for site in range(len(reference))) for tree in declared["trees"])
    da, db = declared["a"]["derivations"], declared["b"]["derivations"]
    locals = []
    for a in range(da):
        upper, selected = full["values"][a * db][0], 0
        counts = dict(scored=1, covered=0, bounds=0, pruned=0, left=0, right=0, gains=0)
        for p, row in enumerate(declared["b"]["rows"]):
            if p == 0 and row["left_options"] == row["right_options"] == 1:
                continue
            for left in range(row["left_options"]):
                choices = tuple(row["derivation_offset"] + left * row["right_options"] + right
                                for right in range(row["right_options"]))
                # Independent full-site relaxation: choose the best coherent
                # RIGHT completion separately at each original site. This is
                # admissible and matches complete four-state attachment bounds.
                bound = sum(min(site_values[a * db + b][site] for b in choices)
                            for site in range(len(reference)))
                counts["bounds"] += 1; counts["left"] += 1
                if bound >= upper:
                    counts["pruned"] += 1
                    counts["covered"] += sum(b != 0 for b in choices)
                    continue
                for b in choices:
                    if b == 0:
                        continue
                    counts["scored"] += 1; counts["right"] += 1
                    total = full["values"][a * db + b][0]
                    if total < upper:
                        upper, selected = total, b
                        counts["gains"] += 1
        if counts["scored"] + counts["covered"] != db:
            raise AssertionError("complete local domain required")
        locals.append(dict(a=a, selected_b=selected, total=upper, counts=counts))
    sums = {key: sum(row["counts"][key] for row in locals) for key in locals[0]["counts"]}
    best, gains = full["values"][0][0], 0
    for row in locals:
        if row["total"] < best:
            best = row["total"]; gains += 1
    if sums["scored"] + sums["covered"] != declared["derivations"]:
        raise AssertionError("complete combined domain required")
    return dict(full, locals=locals, counts=sums, global_gains=gains,
                working_restorations=da, temporary_restorations=da + sums["gains"])
