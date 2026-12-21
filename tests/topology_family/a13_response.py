#!/usr/bin/env python3
"""Replay the A13 d6 local grammar, parent witnesses, exterior coupling and cardinality bounds.

Run python3 -B tests/topology_family/a13_response.py R21_ARCHIVE A12_RUN A13_RUN OUT_DIR [--tamper].
The A12 predecessor must match the published digests. Verify all profiles
independently by a named-subset dynamic program and each contributing
production against the original observations. Exact multiplicities are
required because a proposed family may account for only some optimal ties.
"""

import argparse
from itertools import groupby, product
from pathlib import Path

from a6_report import ratio
from a13_response_junction import Fitch, JUNCTION, couple, recount
from boxes import constraints
from campaign import table
from conditional_local import CONDITIONAL, DNA, INSIDE, TIES, audit
from independent import dataset
from joint import read
from optimal import check
from pair_residual import natural
from parent_profiles import exterior
from projections import records
from resumed import terminals
from target import number


PARENTS = "source profile score trees status dominator gap max_advantage parent_edits".split()
RESPONSE = "source node mask score trees profile left right".split()
OPTIMAL = ("box source candidates exterior inside possible profile_upper cut cut_trees "
           "contexts joint_all joint_kept upper").split()


def equal(row, keys, values):
    check(row is not None, f"missing {keys[0]} row")
    for key, expected in zip(keys, values, strict=True):
        check(row[key] == str(expected), f"wrong {key}: {row[key]} vs {expected}")


def grammar(source, rows, fitch, region, need, ban, entries):
    """Replay disjoint production sums over binary trees, erasing child order.

    Each named binary tree defines a single joint Fitch profile. Requiring
    unique (tip mask, profile) states and unique unordered child pairs
    prevents the same tree from entering a sum twice. Compatibility with
    a required clade forces its presence in a fully binary resolution.
    """
    tips = [tip for tip in sorted(fitch.leaves) if tip & region]
    full = (1 << len(tips)) - 1

    def project(values):
        return {sum(1 << i for i, t in enumerate(tips) if m & t) for m in values if m & region == m}

    required, banned = project(need), project(ban)
    nodes, unique, referenced, roots = {}, set(), set(), set()
    links = 0
    for ordinal, (node, group) in enumerate(groupby(rows, key=lambda x: number(x["node"])), 1):
        check(node == ordinal, "nonconsecutive grammar IDs")
        descriptor = None
        seen = set()
        total = 0
        for line in group:
            check(line["source"] == str(source), "wrong grammar source")
            left, right = number(line["left"]), number(line["right"])
            pair = min(left, right), max(left, right)
            check(pair not in seen, "duplicate unordered production")
            seen.add(pair)
            links += 1
            if left == right == 0:
                mask = int(line["mask"], 16)
                check(mask.bit_count() == 1 and mask <= full, "invalid named leaf")
                state, cost, ways = fitch.leaves[tips[mask.bit_length() - 1]], 0, 1
            else:
                check(left in nodes and right in nodes, "missing or forward child")
                referenced.update(pair)
                a, x, p, m = nodes[left]
                b, y, q, k = nodes[right]
                check(not a & b, "repeated named leaf")
                state, changes = fitch.join(x, y)
                mask, cost, ways = a | b, p + q + changes, m * k
            total += ways
            check(line["mask"] == f"{mask:x}" and number(line["score"]) == cost,
                  "child masks or Fitch scores disagree")
            label = (mask, state, cost, natural(line["trees"]), number(line["profile"]))
            check(descriptor is None or descriptor == label, "inconsistent grammar node")
            descriptor = label
        mask, state, cost, ways, profile = descriptor
        check(total == ways and (mask, state) not in unique, "wrong multiplicity or aliased state")
        check(mask not in banned and all(mask & clade in (0, mask, clade) for clade in required),
              "production violates an inside constraint")
        nodes[node] = mask, state, cost, ways
        unique.add((mask, state))
        if mask == full:
            check(entries.get(profile) == (cost, ways, state) and profile not in roots, "foreign grammar root")
            roots.add(profile)
        else:
            check(not profile, "profile label below root")
    check(roots == entries.keys() and len(nodes) == len(referenced) + len(roots),
          "incomplete root family or unreachable production")
    return len(nodes), links


def parents(source, lines, fitch, entries):
    winners = set()
    sites = fitch.ones.bit_length() // 4 + 1
    for i, (cost, count, profile) in entries.items():
        row = next(lines, None)
        equal(row, PARENTS[:4], [source, i, cost, count])
        status = row["status"]
        if status == "attained":
            parent = [mask & -mask for mask in (int(c, 16) for c in f"{profile:0{sites}x}")]
            equal(row, PARENTS[5:8], ["-"] * 3)
            previous = 0
            if row["parent_edits"] != "-":
                for edit in row["parent_edits"].split(","):
                    site, bit = map(number, edit.split("/"))
                    check(previous < site <= sites and bit in DNA and bit != parent[site - 1],
                          "invalid concrete parent edit")
                    parent[site - 1] = bit
                    previous = site
            packed = int("".join(format(b, "x") for b in parent), 16)
            check(not fitch.empty(profile & packed) and
                  all(cost <= other + fitch.empty(rival & packed).bit_count()
                      for other, _, rival in entries.values()), "witness does not attain a tie")
            winners.add(i)
        elif status == "dominated":
            competitor = number(row["dominator"])
            check(competitor in entries, "missing local rival")
            other, _, rival = entries[competitor]
            advantage = sites - fitch.empty(profile & ~rival).bit_count()
            equal(row, PARENTS[6:], [cost - other, advantage, "-"])
            check(cost - other > advantage, "a tie could survive strict dominance")
        else:
            equal(row, PARENTS[4:], ["covered", "-", "-", "-", "-"])
            # Check every concrete matching parent on varying coordinates.
            # At omitted sites all rivals pay the same mismatch. Replacing
            # any nonmatching base by a match cannot worsen relative cost.
            rivals = [(cost - p, q) for p, _, q in entries.values() if p < cost]
            choices = []
            for shift in range(0, sites * 4, 4):
                mask = (profile >> shift) & 15
                if any((q >> shift) & 15 != mask for _, q in rivals):
                    choices.append([(bit << shift) for bit in DNA if mask & bit])
            for bases in product(*choices):
                parent = sum(bases)
                check(any(len(choices) - (q & parent).bit_count() < gap for gap, q in rivals),
                      "covered profile can win for a parent")
    check(winners, "no local response survived")
    return winners


def rejected(function, *args, error=None):
    try:
        function(*args)
    except AssertionError as exc:
        if error is not None and str(exc) != error:
            raise
        return
    raise AssertionError(f"{function.__name__} accepted a corrupted artifact")


def duplicate(rows):
    """Keep the original grammar complete, inserting one child-order reversal."""
    added = False
    for row in rows:
        yield row
        if not added and row["left"] != "0":
            yield dict(row, left=row["right"], right=row["left"])
            added = True


def grammar_proofs(current, columns, roots, fitch, tamper):
    entries = {}
    for p in records(current / "inside.tsv", INSIDE):
        items = entries.setdefault(number(p["source"]), {})
        i = number(p["profile"])
        check(i == len(items) + 1 and len(p["states"]) == len(columns), "invalid inside profile")
        items[i] = number(p["score"]), natural(p["trees"]), int(p["states"], 16)
    proofs = records(current / "parents.tsv", PARENTS)
    groups = groupby(records(current / "response.tsv", RESPONSE), key=lambda x: number(x["source"]))
    charts = {number(row["box"]): row for row in records(current / "conditional.tsv", CONDITIONAL)}
    check(entries.keys() == {number(x["source"]) for x in charts.values()}, "unexpected cache labels")
    result, output = {}, []
    for (source, items), (owner, group) in zip(entries.items(), groups, strict=True):
        check(owner == source, "orphan response source")
        root = int(charts[source]["mask"], 16)
        need, ban = constraints(roots[source], len(fitch.leaves) - 1)
        nodes, links = grammar(source, group, fitch, root, need, ban, items)
        winners = parents(source, proofs, fitch, items)
        result[source] = items, winners
        output.append([source, f"{root:x}", nodes, links, len(items), len(winners),
                       sum(x[1] for x in items.values()), sum(items[i][1] for i in winners)])
        if tamper and source == next(iter(entries)):
            witness = list(records(current / "parents.tsv", PARENTS))
            first = next(p for p in witness if p["status"] == "attained")
            first["parent_edits"] = "1/3"
            rejected(parents, source, iter(witness), fitch, items)
            witness = list(records(current / "parents.tsv", PARENTS))
            bad = next(p for p in witness if p["source"] == str(source) and p["status"] == "dominated")
            bad["gap"] = "0"
            rejected(parents, source, iter(witness), fitch, items)
            _, rows = next(groupby(records(current / "response.tsv", RESPONSE), key=lambda x: x["source"]))
            rejected(grammar, source, duplicate(rows), fitch, root, need, ban, items,
                     error="duplicate unordered production")
    check(next(proofs, None) is None, "extra witness")
    return result, charts, output


def bound_proofs(current, roots, fitch, columns, entries, charts, tamper, *, weighted_by_box=None):
    report = read(current / "disjoint.json")
    plan = read(current / "RESULT.json")
    check(report["responses"] is True and not report["conditional"] and
          plan["certificate"]["lower"] == plan["upper"] == report["ceiling"],
          "optimum-specific exclusion requires a certified minimum")
    live = terminals(current)
    by_parent = {number(row["seed"]): row for row in live.values()}
    check(len(live) == len(by_parent) and by_parent.keys() == roots.keys(),
          "expected unsplit d6 boxes")
    for box, row in by_parent.items():
        equal(row, ["mass", "required", "forbidden"],
              [roots[box][x] for x in ("mass", "required", "forbidden")])
    n = len(fitch.leaves) - 1
    junction = records(current / "junction.tsv", JUNCTION)
    optimal = records(current / "optimal.tsv", OPTIMAL)
    diagnostics, totals, shared = [], [], {}
    total = sum(int(r["mass"]) for r in roots.values())
    profile_upper = upper = untouched = total
    tested = False
    for box, chart in charts.items():
        region, source = int(chart["mask"], 16), number(chart["source"])
        items, winners = entries[source]
        need, ban = constraints(roots[box], n)
        mass = int(roots[box]["mass"])
        outside = exterior(n, region, roots[box])
        inside = recount(region, need, ban)
        possible = sum(items[i][1] for i in winners)
        check(mass == outside * inside and 0 < possible <= inside, "wrong local count factor")
        local_bound = outside * possible
        prefix = [box, source, mass, outside, inside, possible, local_bound]
        # All original four d6 controls get an additional enumeration of
        # whole named trees, with no pruning and a different rooting.
        cut, classes, survivors, rows, weighted = couple(
            columns, need, ban, region, items, winners, fitch,
            exhaustive=len(charts) == 4, shared=shared)
        if weighted_by_box is not None:
            weighted_by_box[box] = weighted
        for row in rows:
            expected = [box, source, *row]
            actual = next(junction, None)
            equal(actual, JUNCTION, expected)
            if tamper and not tested:
                rejected(equal, dict(actual, lower_hits="0"), JUNCTION, expected)
                rejected(equal, dict(actual, undominated="-"), JUNCTION, expected)
        cut_trees = recount(cut, need, ban)
        contexts = rows[0][3]
        retained = sum(r[2] * r[-1] for r in rows)
        check(retained == sum(weighted.values()) and 0 < retained <= possible * contexts,
              "invalid surviving exterior count")
        check(outside == cut_trees * contexts, "wrong exterior count factor")
        bound = retained * cut_trees
        expected = [*prefix, f"{cut:x}", cut_trees, contexts, inside * contexts, retained, bound]
        actual = next(optimal, None)
        equal(actual, OPTIMAL, expected)
        if tamper and not tested:
            rejected(equal, dict(actual, cut_trees="0"), OPTIMAL, expected)
            rejected(equal, dict(actual, upper="0"), OPTIMAL, expected)
            tested = True
        relaxed, lower = number(chart["lower"]), min(r[5] for r in rows)
        check(relaxed <= lower, "coupling weakened the relaxation")
        diagnostics.append([box, source, f"{cut:x}", contexts, classes, survivors, relaxed, lower,
                            sum(r[6] for r in rows if r[5] == lower), sum(r[-1] > 0 for r in rows),
                            retained, bound])
        totals.append([box, mass, local_bound, bound, ratio(bound, mass)])
        profile_upper -= mass - local_bound
        upper -= mass - bound
        untouched -= mass
    check(next(junction, None) is None and next(optimal, None) is None, "extra coupled evidence")
    equal(report, ["residual", "profile_upper", "optimal_upper"], [total, profile_upper, upper])
    totals.extend([["other", untouched, untouched, untouched, "1" if untouched else "-"],
                   ["total", total, profile_upper, upper, ratio(upper, total)]])
    return totals, diagnostics


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "prior", "current", "out"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--tamper", action="store_true", help="also test rejected corruptions in memory")
    args = parser.parse_args()
    prior, current = args.prior / "plan-d6", args.current / "plan-d6"
    witness = args.archive / "candidate/panels/validation/cold/d6/solution/witness.pb"
    names, columns, *_ = dataset(witness, prior)
    check(read(current / "RESULT.json")["mask_order"] == names, "foreign leaf order")
    fitch = Fitch(columns)
    roots = terminals(prior)
    conditional = list(audit(args.archive, prior, current, "d6", a13=True))
    entries, charts, grammar_rows = grammar_proofs(current, columns, roots, fitch, args.tamper)
    totals, diagnostics = bound_proofs(current, roots, fitch, columns, entries, charts, args.tamper)
    args.out.mkdir(parents=True, exist_ok=True)
    table(args.out / "conditional-audit.tsv", " ".join(["case", *CONDITIONAL[:-1], *TIES]), conditional)
    table(args.out / "grammar.tsv", "source mask nodes productions profiles attained trees possible", grammar_rows)
    table(args.out / "optimization.tsv", "box candidates profile_upper optimal_upper retained", totals)
    table(args.out / "junction-audit.tsv",
          "box source cut contexts classes survivors relaxed lower lower_hits profiles joint_kept upper",
          diagnostics)
    print(f"Verified {len(conditional)} d6 conditional grammar uses, {len(entries)} independent "
          f"chart{'s' if len(entries) != 1 else ''}, "
          f"{totals[-1][-1]} of candidates remain as a count upper bound")


if __name__ == "__main__":
    main()
