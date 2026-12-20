#!/usr/bin/env python3
"""Intersect the R21 optimal witnesses and every named refinement with A8.

python3 -B tests/topology_family/extension_witnesses.py R21_ARCHIVE A7_RUN A8_RUN OUT_DIR

For each unconditional panel, verify the displayed tree's site costs and
pin the A7 certificate lower bound. Copying internal states onto new edges
makes every binary resolution feasible at that same ceiling. Test this
whole set against the family ledger and both answers of every question.

For d7 and d8 also solve each priced region independently without a score
cutoff, including rejected A7 seeds and all unchosen question sides.
witness-controls.tsv gives the minimum and number of named trees attaining
it, even above the global optimum. Its gap is the exact excess over the
ceiling. See questions.py and wide.py for menu coverage and proof replay.
The d10 target is conditional and its incumbent is outside that ceiling.
"""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from math import prod
from pathlib import Path

from campaign import table
from grammar import PUBLICATION
from independent import hierarchy
from intersections import residual
from joint import read
from optimal import check
from pairs import PRICE_FIELDS, crosses
from profiles import compare, masks, prior_family, winner_count
from projections import ADAPTIVE, load, records
from questions import FAMILIES, QUESTIONS
from signals import measurements
from target import number


CASES = ("d2", "d5", "d6", "d7", "d8")


def optimum(panel, need, ban):
    """Count all optimal named trees, without a ceiling or state assignment ties.

    Keep a nibble per active column, one bit per possible attachment state.
    At identical response sets only cheaper partial trees can improve a
    continuation. Every unordered binary split is visited just once.
    """
    profile = panel.profile(need, ban)
    check(profile.arity <= 5, "unexpected wide control")
    sites = [panel.columns[i - 1] for i in profile.active]
    stride = sum(1 << (4 * j) for j in range(len(sites)))
    high, low = stride * 8, stride * 7

    def missing(z):
        return high & ~(z | ((z & low) + low))

    def literal(i):
        return sum(col[i] << (4 * j) for j, col in enumerate(sites))

    roots = {1 << i: {literal(i + 1): (0, 1)} for i in range(panel.n)}
    for mask, children in profile.parts.items():
        full = (1 << len(children)) - 1
        table = {1 << i: roots[c] for i, c in enumerate(children)}
        for subset in range(1, full + 1):
            if subset in table:
                continue
            results = table[subset] = {}
            if subset in profile.excluded[mask]:
                continue
            # One distinguished child fixes the orientation of each split.
            pivot = subset & -subset
            right = subset ^ pivot
            while right:
                left = subset ^ right
                for a, (x, p) in table[left].items():
                    for b, (y, q) in table[right].items():
                        common = a & b
                        misses = missing(common)
                        state = common | ((a | b) & ((misses >> 3) * 15))
                        cost = x + y + misses.bit_count()
                        old, count = results.get(state, (cost, 0))
                        if cost <= old:
                            results[state] = cost, p * q + (count if cost == old else 0)
                right = (right - 1) & (subset ^ pivot)
        roots[mask] = table[full]
    ref = literal(0)
    totals = Counter()
    for states, (score, count) in roots[panel.full].items():
        totals[profile.constant + score + missing(states & ref).bit_count()] += count
    check(totals, "empty control")
    return min(totals), totals[min(totals)]


def witness(archive, prior, case):
    pins = {}
    for line in (PUBLICATION / "benchmark-a7-b7.sha256").read_text().splitlines():
        digest, name = line.split()
        pins[name] = digest
    for name in ("RESULT.json", "hierarchy.tsv", "adaptive.tsv"):
        digest = sha256((prior / name).read_bytes()).hexdigest()
        check(pins[f"{prior.name}/{name}"] == digest, f"foreign A7 {name}")
    plan, panel = load(archive, prior, prior, case)
    folder = archive / "candidate/panels/validation/cold" / case / "solution"
    path = folder / "witness.pb"
    ranks = {k.encode(): i for i, k in enumerate(plan["mask_order"])}
    identity = plan["reference_sha256"], plan["observations_sha256"]
    score, ua, shown, costs = measurements(path, ranks, identity, panel.columns)
    proof = (folder / "certificate/proof.txt").read_bytes()
    compare(plan["certificate"], dict(lower=score, proof_sha256=sha256(proof).hexdigest()), "certificate")
    check(score == plan["upper"] == sum(costs) and "conditional_upper" not in plan, "foreign ceiling")
    key = {m for m in shown if m.bit_count() > 1}
    parts = hierarchy(panel.n, sorted(key))
    check(shown == key | panel.tips.keys(), "missing tip")
    required = {int(line.split()[1], 16) for line in (prior / "hierarchy.tsv").read_text().splitlines()}
    check(required <= key, "missing compulsory clade")
    # At a k-way junction insert each successive named unit on any
    # edge, including the edge above the current root.
    total = prod(prod(range(3, 2 * len(children) - 1, 2)) for children in parts.values())
    check(residual(panel.n, key, set()) == total, "witness refinement count")
    return plan, panel, key, parts, total, ua


def intersection(n, key, need, ban):
    """Count refinements compatible with every displayed nontrivial clade."""
    if key & ban or any(crosses(m, x) for m in need - key for x in key):
        return 0
    return residual(n, key | need, ban)


def audit(archive, prior, folder, case, output):
    plan, panel, key, parts, total, ua = witness(archive, prior, case)
    ceiling = plan["upper"]
    prior_optima = prior_family(case, plan)
    if prior_optima:
        check(winner_count(prior_optima, key - {panel.full}, set()) == total,
              "prior optima omit witness resolutions")
    partitioned = prior_optima is not None
    exact = case in ("d7", "d8")
    seeds = {row["node"]: row for row in records(prior / "adaptive.tsv", ADAPTIVE)
             if row["status"] == "open" or (partitioned and row["status"] == "rejected")}
    digest = sha256((prior / "RESULT.json").read_bytes() + (prior / "adaptive.tsv").read_bytes())
    report = read(folder / "extension.json")
    compare(report, dict(schema="larch3.extension.v1", source_sha256=plan["source_sha256"],
                         premise_sha256=digest.hexdigest(), conditional=False, ceiling=ceiling,
                         roots=len(seeds), partitioned=partitioned), "extension")
    rows = list(records(folder / "families.tsv", FAMILIES))
    trials = defaultdict(list)
    for row in records(folder / "questions.tsv", QUESTIONS):
        check(row["seed"] in seeds, "unknown question seed")
        trials[row["seed"]].append(row)
    proofs = list(records(folder / "wide.tsv", PRICE_FIELDS))
    compare(report, dict(nodes=len(rows), proofs=len(proofs), candidates=sum(map(len, trials.values()))),
            "extension ledgers")
    visited = set()
    named = []
    retained = {}
    controlled = 0

    def domain(row):
        return tuple(masks(row[k], panel.n) for k in ("required", "forbidden"))

    def test(need, ban, proof, flag, mass, side, query=None):
        nonlocal controlled
        index = number(proof)
        check(1 <= index <= len(proofs) and index not in visited, "missing or repeated proof")
        visited.add(index)
        check(flag in ("0", "1"), "invalid rejection")
        compare(proofs[index - 1], dict(rejected=flag, target=str(ceiling)), "wide proof")
        count = intersection(panel.n, key, need, ban)
        check(0 <= count <= int(mass), "impossible witness intersection")
        displayed = need <= key and not ban & key
        check(not displayed or count, "displayed tree has no compatible resolution")
        check(not count or flag == "0", f"{case} proof {proof} excludes a witness resolution")
        result = None
        if exact:
            result = optimum(panel, need, ban)
            cost, winners = result
            check(ceiling <= cost and 0 < winners <= int(mass), "impossible exact optimum")
            check(flag == "0" or cost > ceiling, "rejected side attains ceiling")
            check(winner_count(prior_optima, need, ban) == (winners if cost == ceiling else 0),
                  "independent score or count disagrees with prior optimal DAG")
            site, states = (query["site"], query["states"]) if query else ("-", "-")
            output["controls"].append([case, seed, source["status"], proof, site, states, side, flag,
                                       ceiling, cost, cost - ceiling, winners])
            controlled += 1
        return count, displayed, result

    cursor = 0
    root_mass = 0
    for seed, source in seeds.items():
        root = rows[cursor]
        cursor += 1
        compare(root, dict(node=str(cursor), seed=seed, parent="0", branch="root", mass=source["mass"]), "seed")
        need, ban = domain(source)
        check(domain(root) == (need, ban), "changed seed constraints")
        size, direct, best = test(need, ban, root["proof"], root["rejected"], root["mass"], "root")
        root_mass += size
        selected = []
        seen = set()
        for q in trials[seed]:
            site, states = number(q["site"]), number(q["states"])
            check(1 <= site <= len(panel.columns), "invalid question site")
            col = panel.columns[site - 1]
            check(states and not states & col[0] and states & sum(set(col)) == states, "invalid state union")
            mask = sum(1 << i for i, base in enumerate(col[1:]) if base & states)
            check(1 < mask.bit_count() < panel.n and mask not in seen, "invalid question mask")
            seen.add(mask)
            compare(q, dict(mask=f"{mask:x}", binary=str(int(len(set(col)) == 2))), "question")
            answers = []
            for side, a, b in (("yes", need | {mask}, ban), ("no", need, ban | {mask})):
                answers.append(test(a, b, q[side + "_proof"], q[side + "_rejected"],
                                    q[side + "_mass"], side, q))
            (yes, shown_yes, y), (no, shown_no, z) = answers
            check(yes + no == size and shown_yes + shown_no == direct, "question lost a witness")
            if exact:
                check(min(y[0], z[0]) == best[0] and sum(k for s, k in (y, z) if s == best[0]) == best[1],
                      "question changed the uncapped optimum or count")
            if size:
                answer = "yes" if shown_yes else "no" if shown_no else "-"
                output["questions"].append([case, seed, site, states, q["mask"], answer, yes, no,
                                             q["yes_rejected"], q["no_rejected"], q["priced"]])
            if q["priced"] == "1":
                selected.append((mask, q, answers))

        check(len(selected) == int(bool(trials[seed])), "missing or duplicate winning question")
        terminals = []
        if root["rejected"] == "0" and selected:
            check(root["status"] == "split", "missing split")
            mask, q, answers = selected[0]
            for i, (side, a, b) in enumerate((("yes", need | {mask}, ban), ("no", need, ban | {mask}))):
                child = rows[cursor]
                cursor += 1
                compare(child, dict(node=str(cursor), parent=root["node"], seed=seed, branch=side,
                                    proof=q[side + "_proof"], rejected=q[side + "_rejected"],
                                    mass=q[side + "_mass"]), "split")
                check(domain(child) == (a, b), "child differs from tested question")
                terminals.append((child, *answers[i]))
        else:
            terminals.append((root, size, direct, best))
        for row, count, displayed, result in terminals:
            check(row["status"] == ("rejected" if row["rejected"] == "1" else "open"), "terminal status")
            if count:
                retained[row["node"]] = count
            if displayed:
                named.append(row)
            if partitioned:
                winners = winner_count(prior_optima, *domain(row))
                compare(row, dict(trees=str(winners), score=str(ceiling) if winners else "-"), "cutoff")
                check(winners >= count and (not winners or row["rejected"] == "0"), "lost known winners")

    check(cursor == len(rows) and len(visited) == len(proofs), "unaccounted family or proof")
    check(len(named) == 1 and root_mass == sum(retained.values()) == total, "incomplete witness coverage")
    terminal, = named
    seed = terminal["seed"]
    before, _ = domain(seeds[seed])
    after, _ = domain(terminal)
    for m in sorted(key - {panel.full}):
        output["clades"].append([case, f"{m:x}", m.bit_count(), len(parts[m]), int(m in before), int(m in after)])
    nodes = ",".join(f"{i}={v}" for i, v in retained.items())
    output["witnesses"].append([case, ceiling, ua, panel.n, len(parts) - 1,
                                sum(len(c) > 2 for c in parts.values()), total, seed, terminal["node"],
                                terminal["branch"], nodes])
    print(f"{case} score={ceiling} seed={seed} node={terminal['node']} "
          f"refinements={total} exact_controls={controlled}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--case", choices=CASES)
    args = parser.parse_args()
    output = defaultdict(list)
    for case in [args.case] if args.case else CASES:
        name = f"plan-{case}"
        audit(args.archive, args.prior / name, args.current / name, case, output)
    args.output.mkdir(parents=True, exist_ok=True)
    table(args.output / "witnesses.tsv",
          "case score ua leaves proper_clades polytomies refinements seed node branch terminal_counts",
          output["witnesses"])
    table(args.output / "witness-clades.tsv", "case mask tips children required_a7 required_a8",
          output["clades"])
    table(args.output / "witness-questions.tsv",
          "case seed site states mask displayed yes_refinements no_refinements yes_rejected no_rejected priced",
          output["questions"])
    table(args.output / "witness-controls.tsv",
          "case seed prior proof site states branch rejected ceiling minimum gap minimizers", output["controls"])


if __name__ == "__main__":
    main()
