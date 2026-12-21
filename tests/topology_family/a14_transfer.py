"""Rebuild native d10 transfer proofs, minimal clauses and exact disjoint counts."""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations
from pathlib import Path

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
from strassen_transfer import BOXES, FIELDS, Model, encode
from wide import price_rows


POLICIES = ("input", "prefix", "singles", "pairs", "triples")


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def price(audit, keys, need, ban, row):
    model = Model(audit, keys, need, ban)
    p = model.pricing
    compare(row, dict(active_rows=str(len(model.rows)), base=str(model.base),
                      direct_n=str(model.direct), direct_d=str(p.den)), "new price context")
    num, den = int(row["numerator"]), int(row["denominator"])
    if row["kind"] in ("primal", "direct"):
        check(model.verify(row["kind"], row["certificate"]) == (num, den), "wrong receipt value")
        return row["kind"] == "direct"
    check(row["kind"] in ("dual", "open"), "unrecognized transfer claim")
    weights = "" if row["certificate"] == "-" else row["certificate"]
    check(all(w.split("=")[0] in model.rows for w in weights.split(",") if w), "foreign donor row")
    test = dict(base=model.base, direct_n=model.direct, direct_d=p.den, packed_n=num,
                packed_d=den, packing=weights)
    strict = p.decision(test, model.perfect, model.positive)
    check(strict == (row["kind"] == "dual") == (num > den * 628), "wrong price decision")
    return strict


def local_count(panel, need, ban, clauses, pieces):
    parts = list(survivors(panel.n, need, ban, clauses))
    expected = {(frozenset(a), frozenset(b)): (m, panel.profile(a, b).max_cells) for a, b, m in parts}
    check(len(parts) == len(expected), "duplicate surviving family")
    if pieces is not None:
        for i, row in enumerate(pieces, 1):
            a, b = constraints(row, panel.n)
            check(int(row["piece"]) == i and expected[frozenset(a), frozenset(b)]
                  == (int(row["mass"]), int(row["max_cells"])), "wrong piece or profile")
            del expected[frozenset(a), frozenset(b)]
        check(not expected, "missing disjoint piece")
        return len(parts), sum(x[2] for x in parts), max((int(row["max_cells"]) for row in pieces), default=0)
    return len(parts), sum(x[2] for x in parts), max((v[1] for v in expected.values()), default=0)


def audit_run(root, name, request, context, panel, observed, seed_pin, prior, keys, pilot, extra=None):
    folder = root / name
    report = data(folder / "transfer.json")
    compare(report, dict(schema="larch3.transfer.v1", ceiling=628, conditional=True, automatic=name != "replay",
                         premise_sha256=seed_pin, source_sha256=context.plan["source_sha256"],
                         request_sha256=digest(request), bank=len(keys), boxes=len(observed),
                         best_sha256=digest(prior / "best.tsv"),
                         absence_best_sha256=digest(prior / "absence-best.tsv"),
                         priority=data(prior / "disjoint.json")["priority"]), "transfer")
    offered = {encode([q]): q for q in menu(context.original, panel)}
    priority = [offered[token] for token in report["priority"].split(",")]
    selected = sorted(observed) if name in ("all", "targeted") else BOXES
    if extra:
        check(request.read_text().splitlines() ==
              ["box\tpriority"] + [f"{i}\t" + (encode(extra) if i == 33 else "-") for i in selected],
              "wrong transfer override")
        check(report["overrides"] == 1, "wrong local override count")
    elif name != "replay":
        check(list(map(int, request.read_text().splitlines()[1:])) == list(selected), "wrong transfer input")
    frozen = records(request, FIELDS) if name == "replay" else None
    prices = records(folder / "transfer-prices.tsv")
    cuts = records(folder / "transfer-clauses.tsv")
    parts = defaultdict(list)
    for row in records(folder / "transfer-pieces.tsv"):
        parts[int(row["box"])].append(row)
    ledger = records(folder / "transfer-counts.tsv")
    totals = defaultdict(Counter)
    hits, decisions, count_rows = Counter(), {}, []
    strict = tests = 0
    for i in [*selected, *(j for j in observed if j not in selected)]:
        need, ban = constraints(observed[i], panel.n)
        initial = int(observed[i]["mass"])
        local = extra if i == 33 and extra else priority
        available = [q for q in local if 0 < count(panel.n, need | {q.mask}, ban) < initial] if i in selected else []
        check(count(panel.n, need, ban) == initial, "incoming ledger")
        clauses, prefixes = set(), set()
        work = Counter()
        requests = Counter()
        if i in selected:
            for width in range(4):
                for questions in combinations(available, width):
                    group = frozenset(q.mask for q in questions)
                    redundant = any(c <= group for c in clauses)
                    if redundant and not (width == 2 and list(questions) == available[:2]):
                        continue
                    tests += 1
                    row = next(prices)
                    if frozen is not None:
                        compare(row, next(frozen), "archived receipt")
                    compare(row, dict(box=str(i), absent=encode(questions), proof=str(tests),
                                      redundant=str(int(redundant))), "price order")
                    reject = price(context, keys, need, ban | group, row)
                    check(reject == bool(int(row["strict"])), "strict price flag")
                    decisions[i, row["absent"]] = reject
                    strict += reject
                    modes = list(POLICIES[1 + max(width, 1):])
                    if not prefixes and width <= 2 and list(questions) == available[:width]:
                        modes.append("prefix")
                        if reject:
                            prefixes.add(group)
                    for mode in modes:
                        requests[mode] += 1
                        work[mode] += int(row["work"])
                    if reject and not redundant:
                        check(width, "unexpected empty clause")
                        clause = next(cuts)
                        compare(clause, dict(box=str(i), proof=str(tests), width=str(width),
                                             questions=row["absent"]), "wrong clause")
                        check(masks(clause["masks"], panel.n) == group, "wrong named clades")
                        hits[width] += 1
                        clauses.add(group)
        by_policy = [set(), prefixes, *({c for c in clauses if len(c) <= k} for k in (1, 2, 3))]
        for mode, current in zip(POLICIES, by_policy, strict=True):
            part, mass, cells = local_count(panel, need, ban, current, parts.pop(i, []) if mode == "triples" else None)
            row = next(ledger)
            compare(row, dict(box=str(i), policy=mode, mass=str(mass), pieces=str(part),
                              max_cells=str(cells), probes=str(requests[mode]), pricing_work=str(work[mode])),
                    "wrong policy accounting")
            if i in BOXES:
                original = pilot[str(i)]
                if mode != "input":
                    check(f"{mass / initial:.12g}" == original[f"{mode}_fraction"], "changed pilot fraction")
                if mode == "triples":
                    compare(row, dict(pieces=original["pieces"], mass=original["retained_count"],
                                      max_cells=original["max_cells"]), "changed pilot endpoint")
            count_rows.append([name, i, mode, requests[mode], work[mode], row["count_work"], part,
                               f"{mass / initial:.12g}", cells])
            t = totals[mode]
            t.update(pieces=part, mass=mass, probes=requests[mode], pricing_work=work[mode],
                     count_work=int(row["count_work"]))
            t["max_cells"] = max(t["max_cells"], cells)
        if i in selected and len(selected) > 10:
            print(name, i, tests, flush=True)
    check(not parts and next(cuts, None) is None and next(prices, None) is None, "extra branches")
    if frozen is not None:
        check(next(frozen, None) is None, "short replay")
    compare(report, dict(tests=tests, strict=strict, singles=hits[1], pairs=hits[2], triples=hits[3],
                         pieces=totals["triples"]["pieces"], residual=str(totals["triples"]["mass"]),
                         max_cells=str(totals["triples"]["max_cells"]), selected=len(selected),
                         pricing_work=totals["triples"]["pricing_work"]), "transfer summary")
    metrics = [data(root / "metrics" / f"{name}.{step}.json") for step in ("produce", "verify")]
    check(all(x["complete"] for x in metrics), "incomplete transfer run")
    summary = []
    for mode in POLICIES:
        t = totals[mode]
        row = next(ledger)
        compare(row, dict(box="panel", policy=mode, **{k: str(v) for k, v in t.items()}), "wrong panel")
        if name in ("menu", "replay") and mode == "triples":
            check(row["mass"] == pilot["panel"]["retained_count"], "wrong panel count")
        summary.append([name, mode, t["probes"], t["pricing_work"], t["count_work"], t["pieces"],
                        f'{t["mass"]/totals["input"]["mass"]:.12g}', t["max_cells"], t["mass"],
                        report["bank_work"], report["menu_work"], report["transfer_work"],
                        metrics[0]["work"], metrics[1]["work"]])
    check(next(ledger, None) is None, "extra policy rows")
    return summary, count_rows, decisions


def extension(context, keys, panel, observed, frozen, destination):
    """Keep the original live priorities then append 17 attractive direct omissions."""
    roots = {int(r["box"]): int(r["mass"]) for r in records(frozen / "transfer-counts.tsv")
             if r["policy"] == "triples" and r["box"] != "panel"}
    check(max(roots, key=roots.get) == 33 and roots[33] == int(observed[33]["mass"]),
          "changed receiving context")
    need, ban = constraints(observed[33], panel.n)
    ranked = []
    offered = {encode([q]): q for q in menu(context.original, panel)}
    for token, q in offered.items():
        yes = count(panel.n, need | {q.mask}, ban)
        if not 0 < yes < roots[33]:
            continue
        model = Model(context, keys, need, ban | {q.mask})
        ranked.append((model.direct, model.base, -yes, q.binary, token))
    available = {r[-1] for r in ranked}
    old = [t for t in data(frozen / "transfer.json")["priority"].split(",") if t in available]
    check(old == ["362/4"] and len(ranked) == 146, "different live questions")
    rows = sorted(ranked, reverse=True)
    selected = (old + [r[-1] for r in rows if r[-1] not in old])[:18]
    table(destination / "d10-transfer-order.tsv", "question direct_n direct_d base yes_fraction binary index",
          [[token, direct, context.pricing.den, base, f"{-neg / roots[33]:.12g}", int(binary),
            selected.index(token) + 1 if token in selected else "-"] for direct, base, neg, binary, token in rows])
    return [offered[t] for t in selected]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--data", type=Path, default=PUBLICATION.parent.parent / "ogi-phylo-results")
    parser.add_argument("--targeted", action="store_true", help="audit the subsequent box 33 retargeting")
    args = parser.parse_args()
    prior = args.data / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
    extra = ("schedule.tsv", "local.tsv", "passes.tsv", "conditional.tsv", "inside.tsv")
    pins = PUBLICATION / "benchmark-a13-b13.sha256"
    pin = checked_digest(prior, PINS + extra, pins, "broad/target-d10")
    checked_digest(prior, ("absence-best.tsv",), pins, "broad/target-d10")
    roots = terminals(prior)
    original = args.data / "larch3-A7-B7.0SleUZVm/run/target-d10"
    context = Audit(args.data / "larch3-r21.e5SIe8JE", original, prior, "d10")
    context.original = original
    panel = Panel(context.columns)
    keys = sorted({term.split("=")[0] for name in ("best.tsv", "absence-best.tsv")
                   for raw in price_rows(prior / name) for term in raw[-1].split(",") if term})
    pilot = {r["box"]: r for r in records(PUBLICATION / "strassen/d10-counts.tsv")}
    check(len(keys) == 715 and len(roots) == 134, "foreign broad inputs")
    baseline = None
    summary, by_box = [], []
    args.out.mkdir(parents=True, exist_ok=True)
    extra = extension(context, keys, panel, roots, args.run / "all", args.out) if args.targeted else None
    for name in (("targeted",) if extra else ("replay", "menu", "all")):
        request = PUBLICATION / ("strassen/d10-transfer.tsv" if name == "replay" else
                                 f"A14-B14/d10-transfer-{name}.tsv")
        rows, boxes, decisions = audit_run(args.run, name, request, context, panel, roots, pin, prior,
                                           keys, pilot, extra)
        if baseline is None:
            baseline = decisions
        check(all(decisions[k] == v for k, v in baseline.items()), "native and frozen prices disagree")
        print(name, len(decisions), "verified", flush=True)
        summary.extend(rows)
        if name != "replay":
            by_box.extend(boxes)
    prefix = "d10-transfer-revised" if extra else "d10-transfer"
    table(args.out / f"{prefix}.tsv",
          "run policy probes pricing_work count_work pieces fraction max_cells mass bank_work menu_work "
          "transfer_work produce_work verify_work", summary)
    table(args.out / f"{prefix}-boxes.tsv",
          "run box policy probes pricing_work count_work pieces fraction max_cells", by_box)


if __name__ == "__main__":
    main()
