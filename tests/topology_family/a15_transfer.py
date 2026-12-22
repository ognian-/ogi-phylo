"""Rebuild the adaptive d10 request, every integer row and the signed refinement."""

import argparse
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
from fractions import Fraction
from itertools import combinations, groupby
from pathlib import Path

from a14_transfer import POLICIES, digest, local_count, price
from best import Audit
from boxes import constraints
from campaign import data, table
from grammar import PUBLICATION
from optimal import check
from pair_residual import count, survivors
from profiles import compare, masks
from projections import Panel, records
from questions import menu
from resumed import PINS, checked_digest, terminals
from strassen_transfer import encode
from wide import price_rows

TAGS = (*POLICIES, "joint")
PUB = PUBLICATION / "A15-B15"
SETS = {"focus": [22, 38, 12], "held": [3, 11, 136, 137, 138], "next": [13, 16, 32, 35, 72, 132, 196]}


MORE = {"deep": [72, 16, 35, 196, 33], "expand": [177, 155, 141, 148, 197], "extra": [134, 61, 77, 78]}


def offer(screen, box, pool, limit, selected, initial, panel, context, keys, need, ban, stats, validate=price):
    if not limit:
        return selected
    ranks = []
    for q in pool:
        if q in selected:
            continue
        yes = count(panel.n, need | {q.mask}, ban)
        if not 0 < yes < initial:
            continue
        cells = panel.profile(need | {q.mask}, ban).max_cells
        row = next(screen)
        compare(row, dict(box=str(box), site=str(q.site), states=str(q.states),
                          yes_mass=str(yes), yes_cells=str(cells)), "screen")
        validate(context, keys, need, ban | {q.mask}, row)
        score = max(Fraction(int(row[n]), int(row[d])) for n, d in
                    (("numerator", "denominator"), ("direct_n", "direct_d")))
        ranks.append(((-score, cells, yes), q))
        stats.update(screen_tests=1, screen_price=int(row["work"]))
    chosen = [q for _, q in sorted(ranks, key=lambda x: x[0])[:min(limit, 32 - len(selected))]]
    return selected + chosen


def closure(joint, parts, panel, context, keys, box, grow, selected, bundle, initial, clauses, stats,
            validate=price, partition=None, refine=None):
    def probe(q, value, a, b):
        row = next(joint)
        compare(row, dict(box=str(box), piece=str(piece), question=q, answer=value), "joint test")
        check(constraints(row, panel.n) == (a, b), "wrong joint conditions")
        reject = validate(context, keys, a, b, row)
        stats.update(joint_tests=1, joint_strict=reject, joint_work=int(row["work"]))
        if reject:
            stats.update({"closed" if q == "-" else "loss_" + value: 1})
        return reject

    def first_match(need, ban, mass):
        proposed = [(q, count(panel.n, need | {q.mask}, ban)) for q in selected + bundle]
        order = [q for q, yes in sorted(proposed, key=lambda x: -x[1]) if 0 < yes < mass]
        if not order:
            yield need, ban
            return
        if partition:
            yield from partition(panel, box, piece, need, ban, mass, order, probe, stats)
            return
        stats.update(attempts=1)
        if not probe("-", "bundle", need, ban | {q.mask for q in order}):
            yield need, ban
            return
        remaining = {q.mask for q in order}
        for q in order:
            if len(remaining) == 1:
                break
            if probe(encode([q]), "bundle", need, ban | (remaining - {q.mask})):
                remaining.remove(q.mask)
        stats.update(bundles=1, wide=len(remaining) >= 4, arity=len(remaining))
        stats["widest"] = max(stats["widest"], len(remaining))
        for q in order:
            if q.mask not in remaining:
                continue
            if count(panel.n, need | {q.mask}, ban) and not probe(encode([q]), "first", need | {q.mask}, ban):
                yield need | {q.mask}, ban
            ban = ban | {q.mask}

    def refine_parts(initial):
        for a, b in initial:
            yield from refine(panel, box, a, b, probe, stats)

    pieces = mass = largest = 0
    for piece, (need, ban, incoming) in enumerate(survivors(panel.n, *initial, clauses), 1):
        closed = probe("-", "-", need, ban)
        for q in selected if grow else ():
            if closed:
                break
            yes = count(panel.n, need | {q.mask}, ban)
            if not 0 < yes < incoming:
                continue
            no_loss = probe(encode([q]), "0", need, ban | {q.mask})
            yes_loss = probe(encode([q]), "1", need | {q.mask}, ban)
            if no_loss and yes_loss:
                closed = True
                stats.update(both=1)
            elif no_loss:
                need, incoming = need | {q.mask}, yes
            elif yes_loss:
                ban, incoming = ban | {q.mask}, incoming - yes
        if closed:
            continue
        check(count(panel.n, need, ban) == incoming, "incorrect residual mass")
        candidates = first_match(need, ban, incoming) if bundle else [(need, ban)]
        if refine:
            candidates = refine_parts(candidates)
        for need, ban in candidates:
            incoming = count(panel.n, need, ban)
            row = parts[pieces]
            cells = panel.profile(need, ban).max_cells
            pieces += 1
            check(constraints(row, panel.n) == (need, ban), "incorrect residual masks")
            compare(row, dict(box=str(box), piece=str(pieces), mass=str(incoming),
                              max_cells=str(cells)), "joint residual")
            mass += incoming
            largest = max(largest, cells)
    check(pieces == len(parts), "extra survivors")
    return pieces, mass, largest


def audit(args, experiment=None):
    """Reuse the receiving-context checks when only the bundle experiment changes."""
    name, src, archives = args
    folder = src / name
    request = experiment.request if experiment else PUB / f"d10-transfer-{name}.tsv"
    validate = experiment.validate if experiment else price
    report = data(folder / "transfer.json")
    prior = archives / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
    files = ("schedule.tsv", "local.tsv", "passes.tsv", "conditional.tsv", "inside.tsv")
    pins = PUBLICATION / "benchmark-a13-b13.sha256"
    pin = checked_digest(prior, PINS + files, pins, "broad/target-d10")
    checked_digest(prior, ("absence-best.tsv",), pins, "broad/target-d10")
    roots = terminals(prior)
    original = archives / "larch3-A7-B7.0SleUZVm/run/target-d10"
    context = Audit(archives / "larch3-r21.e5SIe8JE", original, prior, "d10")
    panel = Panel(context.columns)
    keys = sorted({term.split("=")[0] for item in ("best.tsv", "absence-best.tsv")
                   for raw in price_rows(prior / item) for term in raw[-1].split(",") if term})
    schema = experiment.schema if experiment else "larch3.transfer.v2"
    compare(report, dict(schema=schema, ceiling=628, conditional=True, automatic=True,
                         premise_sha256=pin, source_sha256=context.plan["source_sha256"],
                         request_sha256=digest(request), bank=len(keys), boxes=len(roots),
                         best_sha256=digest(prior / "best.tsv"),
                         absence_best_sha256=digest(prior / "absence-best.tsv"),
                         priority=data(prior / "disjoint.json")["priority"]), "transfer")
    pool = menu(original, panel)
    offers = {encode([q]): q for q in pool}
    selected = {int(r["box"]): r for r in records(request)}
    previous = {int(r["box"]): r["priority"] for r in records(PUBLICATION / "A14-B14/d10-transfer-targeted.tsv")}
    ids = SETS.get(name, [i for i in sorted(roots) if not any(i in v for v in SETS.values())])
    check(list(selected) == (experiment.boxes if experiment else MORE.get(name, ids)), "shard ownership")
    prices, cuts, ledger, joint, screen = (records(folder / f"transfer-{item}.tsv")
                                         for item in ("prices", "clauses", "counts", "joint", "screen"))
    parts = defaultdict(list)
    for row in records(folder / "transfer-pieces.tsv"):
        parts[int(row["box"])].append(row)
    totals, summary, checks = defaultdict(Counter), {}, Counter()
    for i in [*selected, *(j for j in roots if j not in selected)]:
        need, ban = constraints(roots[i], panel.n)
        initial = int(roots[i]["mass"])
        check(count(panel.n, need, ban) == initial, "incoming ledger")
        clauses, prefixes = set(), set()
        work, probes, stats = Counter(), Counter(), Counter()
        if i in selected:
            supplied = bool(experiment and "reserve" in selected[i])
            grow = 0 if supplied else int(selected[i]["grow"])
            bundle = int(selected[i].get("bundle", 0))
            check((supplied and previous[i] == "-") or selected[i].get("priority") == previous[i],
                  "changed priority list")
            if experiment:
                experiment.check_rule(i, selected[i])
            else:
                check(grow == (0 if name == "carry" or i == 33 else 8) and bundle == (12 if name in MORE else 0),
                      "changed selection rule")
            text = report["priority"] if previous[i] == "-" else previous[i]
            offered = [offers[t] for t in text.split(",")]
            old = [q for q in offered if 0 < count(panel.n, need | {q.mask}, ban) < initial]
            offered = offer(screen, i, pool, grow + bundle, old, initial, panel, context, keys,
                            need, ban, stats, validate)
            choices, reserve = offered[:len(old) + grow], offered[len(old) + grow:]
            if supplied:
                frozen = [offers[t] for t in selected[i]["reserve"].split(",")]
                check(len(set(frozen)) == len(frozen) and set(frozen).isdisjoint(choices), "duplicate reserve")
                reserve = [q for q in frozen if 0 < count(panel.n, need | {q.mask}, ban) < initial]
            stats.update(added=len(choices) - len(old))
            for width in range(4):
                for questions in combinations(choices, width):
                    group = frozenset(q.mask for q in questions)
                    redundant = any(c <= group for c in clauses)
                    if redundant and not (width == 2 and list(questions) == choices[:2]):
                        continue
                    row = next(prices)
                    proof = checks["tests"] + stats["tests"] + 1
                    compare(row, dict(box=str(i), absent=encode(questions), proof=str(proof),
                                      redundant=str(int(redundant))), "price order")
                    reject = validate(context, keys, need, ban | group, row)
                    check(reject == bool(int(row["strict"])), "strict price flag")
                    stats.update(tests=1, strict=reject)
                    modes = list(POLICIES[1 + max(width, 1):])
                    if not prefixes and width <= 2 and list(questions) == choices[:width]:
                        modes.append("prefix")
                        if reject:
                            prefixes.add(group)
                    for mode in modes:
                        probes[mode] += 1
                        work[mode] += int(row["work"])
                    if reject and not redundant:
                        check(width, "unexpected empty clause")
                        row = next(cuts)
                        compare(row, dict(box=str(i), proof=str(proof), width=str(width),
                                          questions=encode(questions)), "wrong clause")
                        check(masks(row["masks"], panel.n) == group, "wrong named clades")
                        stats.update({POLICIES[width + 1]: 1})
                        clauses.add(group)
            summary[i] = dict(prior=encode(old), added=encode(choices[len(old):]), reserve=encode(reserve))
        else:
            incoming = (1, initial, panel.profile(need, ban).max_cells)
        policy = [set(), prefixes, *({c for c in clauses if len(c) <= k} for k in (1, 2, 3)), None]
        for mode, current in zip(TAGS, policy, strict=True):
            if i in selected and mode == "joint":
                sizes = closure(joint, parts.pop(i, []), panel, context, keys, i, grow, choices, reserve,
                                (need, ban), clauses, stats, validate, experiment.partition if experiment else None,
                                experiment.refine if experiment and experiment.nested else None)
                work[mode] = work["triples"] + stats["joint_work"]
                probes[mode] = probes["triples"] + stats["joint_tests"]
            elif i not in selected:
                sizes = incoming
                if mode == "joint":
                    check(local_count(panel, need, ban, [], parts.pop(i, [])) == sizes, "untouched box")
            else:
                sizes = local_count(panel, need, ban, current, None)
            n, m, c = sizes
            row = next(ledger)
            compare(row, dict(box=str(i), policy=mode, mass=str(m), pieces=str(n), max_cells=str(c),
                              probes=str(probes[mode]), pricing_work=str(work[mode])), "policy accounting")
            if i in selected:
                summary[i][mode] = sizes
            t = totals[mode]
            t.update(pieces=n, mass=m, probes=probes[mode], pricing_work=work[mode], count_work=int(row["count_work"]))
            t["max_cells"] = max(t["max_cells"], c)
        if i in selected:
            summary[i]["stats"] = stats
            checks.update(stats)
            print(name, i, checks["tests"], checks["screen_tests"], checks["joint_tests"], flush=True)
    for mode in TAGS:
        compare(next(ledger), dict(box="panel", policy=mode, **{k: str(v) for k, v in totals[mode].items()}),
                "panel total")
    check(not parts and all(next(stream, None) is None for stream in (cuts, prices, ledger, joint, screen)),
          "extra branches")
    t = totals["joint"]
    keys = "tests strict singles pairs triples joint_tests joint_strict joint_work screen_tests added".split()
    compare(report, dict(pieces=t["pieces"], residual=str(t["mass"]), max_cells=str(t["max_cells"]),
                         pricing_work=t["pricing_work"], selected=len(selected), **{k: checks[k] for k in keys}),
            "transfer summary")
    check(report["screen_work"] >= checks["screen_price"], "unmetered screening")
    print(name, "verified", flush=True)
    return name, summary


def ancestors(root, boxes):
    """Trace every selected box back to its original A7 node and leaf."""
    mapping = {i: [i] for i in boxes}
    for n, folder, version in ((13, "broad/", "Qmik1IPg"), (12, "fixed/", "Uy3AkJvm"),
                               (11, "early/", "l6c0Ga7D"), (10, "", "feAaM59Z")):
        label = folder + "target-d10"
        panel = root / f"larch3-A{n}-B{n}.{version}/run" / label
        checked_digest(panel, ("boxes.tsv",), PUBLICATION / f"benchmark-a{n}-b{n}.sha256", label)
        seeds = {int(r["id"]): int(r["seed"]) for r in records(panel / "boxes.tsv")}
        for path in mapping.values():
            path.append(seeds[path[-1]])
    prior = root / "larch3-A7-B7.0SleUZVm/run/target-d10"
    checked_digest(prior, ("adaptive.tsv",), PUBLICATION / "benchmark-a7-b7.sha256", "target-d10")
    leaves = {int(r["node"]): int(r["leaf"]) for r in records(prior / "adaptive.tsv") if r["status"] == "open"}
    for path in mapping.values():
        path.append(leaves[path[-1]])
    check(sorted(i for i, p in mapping.items() if p[-2] in (2, 9, 176)) == SETS["held"],
          "incomplete held branch")
    check(sorted(i for i, p in mapping.items() if p[-1] in (2, 9)) == [3, 11], "incomplete held leaf")
    return mapping


def bundle_table(src, dest, results):
    rows = []
    for name in MORE:
        trials = records(src / name / "transfer-joint.tsv")
        for (box, piece), tests in groupby(trials, key=lambda x: (int(x["box"]), int(x["piece"]))):
            charges = list(tests)
            prices = [x for x in charges if x["answer"] == "bundle"]
            hits = [x for x in prices if x["kind"] in ("dual", "direct")]
            if not hits:
                continue
            branches = [x for x in charges if x["answer"] == "first"]
            last = hits[-1]
            rows.append([name, box, piece, len(prices), len(branches), ",".join(x["question"] for x in branches),
                         last["kind"], last["numerator"], last["denominator"],
                         sum(x["kind"] != "open" for x in branches)])
    check(sum(r[4] for r in rows) == sum(x["stats"]["arity"] for n in MORE for x in results[n].values()),
          "empty first-present branch in this panel")
    table(dest / "d10-transfer-bundles.tsv", "group box piece tests width questions kind numerator denominator "
          "closed_children", rows)


def publish(src, dest, archives, results):
    dest.mkdir(parents=True, exist_ok=True)
    prior = archives / "larch3-A14-B14.nva7PCJK/replay/transfer/targeted"
    checked_digest(prior, ("transfer-counts.tsv",), PUBLICATION / "benchmark-a14-b14.sha256",
                   "transfer/targeted")
    old = {int(r["box"]): (int(r["pieces"]), int(r["mass"]), int(r["max_cells"]))
           for r in records(prior / "transfer-counts.tsv") if r["policy"] == "triples" and r["box"] != "panel"}
    paths = ancestors(archives, old)
    check(len(old) == 134, "foreign A14 comparison")
    by_box, work, summary, prices = [], [], [], []
    total = sum(v[1] for v in old.values())

    def row(label, stage, rows, base):
        mass = sum(r[1] for r in rows)
        return [label, stage, len(rows), sum(r[0] for r in rows), f"{mass / base:.12g}",
                f"{mass / total:.12g}", max(r[2] for r in rows), mass]

    primary = {}
    for name in ("focus", "held", "next", "carry"):
        for i, x in results[name].items():
            check(i not in primary, "duplicate primary box")
            primary[i] = x
    check(primary.keys() == old.keys(), "missing primary box")
    for name, run in results.items():
        report = data(src / name / "transfer.json")
        a, b = [data(src / "metrics" / f"{name}.{step}.json") for step in ("produce", "verify")]
        check(a["complete"] and b["complete"], "incomplete replay")
        work.append([name, len(run), report["screen_tests"], report["screen_work"], report["tests"],
                     report["joint_tests"], report["pricing_work"], report["joint_work"],
                     report["transfer_work"], a["work"], b["work"], a["peak_bytes"], b["peak_bytes"]])
        base = sum(old[i][1] for i in run)
        summary.append(row(name, "A14", [old[i] for i in run], base))
        for mode in TAGS:
            summary.append(row(name, mode, [x[mode] for x in run.values()], base))
        for i, x in run.items():
            n, m, c = x["joint"]
            by_box.append([name, *paths[i], x["prior"], x["added"], x["reserve"], n, f"{m / old[i][1]:.12g}",
                           f"{m / total:.12g}", old[i][2], c])
            stats = x["stats"].copy()
            # Both the whole-piece probe and the first bundle probe
            # have "-" in the question column. Report their hits apart.
            stats["closed"] -= stats["bundles"]
            prices.append([name, i, *(int(stats[k]) for k in ("screen_tests", "tests", "strict", "singles",
                           "pairs", "triples", "joint_tests", "joint_strict", "closed", "loss_0", "loss_1",
                           "both", "attempts", "bundles", "wide", "widest", "loss_first"))])
    for name, ids in (("primary", sorted(old)), ("held_leaves", (3, 11)), ("held_branch", (136, 137, 138))):
        base = sum(old[i][1] for i in ids)
        summary.append(row(name, "A14", [old[i] for i in ids], base))
        for mode in TAGS:
            summary.append(row(name, mode, [primary[i][mode] for i in ids], base))
    if "deep" in results:
        bundle_table(src, dest, results)
        revised = primary.copy()
        changed = {}
        for name in MORE:
            check(not changed.keys() & results[name].keys(), "overlapping follow-up")
            changed.update(results[name])
        for i, x in changed.items():
            check(x["joint"][1] <= primary[i]["joint"][1], "weaker follow-up")
        revised.update(changed)
        summary.append(row("revised", "joint", [x["joint"] for x in revised.values()], total))
    table(dest / "d10-transfer.tsv", "group stage boxes pieces fraction_of_group_A14 fraction_of_A14 max_cells mass",
          summary)
    table(dest / "d10-transfer-work.tsv", "group boxes screen_tests screen_work absence_tests joint_tests "
          "pricing_work joint_work transfer_work produce_work verify_work produce_peak verify_peak", work)
    table(dest / "d10-transfer-boxes.tsv", "group box a12 a11 a10 a7 leaf prior added reserve pieces "
          "fraction_of_box_A14 fraction_of_A14 old_max_cells max_cells", by_box)
    table(dest / "d10-transfer-proofs.tsv", "group box screen_tests absence_tests strict single pair triple "
          "joint_tests joint_strict closed loss_0 loss_1 both attempts bundles wide widest first_loss", prices)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--data", type=Path, default=PUBLICATION.parent.parent / "ogi-phylo-results")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--bundles", action="store_true")
    args = parser.parse_args()
    names = [*SETS, "carry", *(MORE if args.bundles else ())]
    with ProcessPoolExecutor(max_workers=args.jobs) as executor:
        results = dict(executor.map(audit, [(n, args.run, args.data) for n in names]))
    publish(args.run, args.out, args.data, results)


if __name__ == "__main__":
    main()
