"""Issue d10 subdomain requests and independently reconstruct the A17-to-A18 cover."""

import argparse
from collections import Counter
from fractions import Fraction
from itertools import product
from pathlib import Path

from a14_transfer import digest, price
from a17_transfer import FIELDS, REQUEST, SIZE, extract, merge, stats
from best import Audit
from boxes import constraints
from campaign import data, table
from grammar import PUBLICATION
from optimal import check
from pair_residual import count
from pairs import crosses
from profiles import compare
from projections import Panel, records
from questions import menu
from resumed import PINS, checked_digest, terminals
from strassen_transfer import encode
from wide import price_rows


PROJECT = REQUEST.replace("policy", "projection")
MATCHED = ("rank", "price", "blend")


def assignments(pattern):
    """Enumerate all directed parent choices, including the reference root."""
    derived = [m >> 1 for m in pattern if not m & 1]
    result = []
    for parents in product(range(len(derived) + 1), repeat=len(derived)):
        masks = [0] * len(derived)
        valid = True
        for v, m in enumerate(derived, 1):
            seen = set()
            while v:
                if v in seen:
                    valid = False
                    break
                seen.add(v)
                masks[v - 1] |= m
                v = parents[v - 1]
        if valid:
            result.append(frozenset(masks))
    check(len(result) == len(pattern) ** (len(pattern) - 2), "missing state arborescence")
    return result


def forced(trees, need, ban):
    def impossible(mask):
        return mask in ban or any(crosses(mask, x) for x in need)

    blocked = {mask for options in trees.values() for clades in options for mask in clades}
    blocked = {mask for mask in blocked if impossible(mask)}
    return {i for i, options in trees.items() if all(not blocked.isdisjoint(group) for group in options)}


def request_rows(request, projected):
    for row in records(request, (PROJECT if projected else REQUEST).split()):
        if projected:
            row["policy"] = row.pop("projection")
        yield row


def checked_queue(root, name, selected, projected):
    if not projected:
        return extract(root, name, selected)
    folder = root / name
    for step in ("produce", "verify"):
        check(data(root / "metrics" / f"{name}.{step}.json")["complete"], "unfinished queue")
    request = root / "input" / f"{name}.tsv"
    check(list(request_rows(request, True)) == list(selected.values()), "changed projection queue")
    report = data(folder / "transfer.json")
    check(digest(request) == report["request_sha256"] and report["projection"] is True, "projection digest")
    rows = records(folder / "transfer-queue.tsv")
    parts = records(folder / "transfer-pieces.tsv", FIELDS.split())
    outcome = {}
    for key, entry in selected.items():
        row = next(rows)
        compare(row, {k: entry[k] for k in ("box", "piece", "ranking", "policy")}, "wrong queue address")
        children = [next(parts) for _ in range(int(row["pieces"]))]
        check(stats(children) == tuple(int(row[k]) for k in SIZE), "wrong piece totals")
        check(int(row["mass"]) <= int(entry["mass"]), "weaker mass")
        for j, child in enumerate(children, 1):
            compare(child, dict(box=entry["box"], piece=str(j)), "child address")
        outcome[key] = row, children
    check(next(rows, None) is None and next(parts, None) is None, "foreign queue results")
    return outcome


def audit(root, name, archives):
    """Derive the local support menu, every signed proposition and its exact integer check."""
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
    folder = root / name
    report = data(folder / "transfer.json")
    request = root / "input" / f"{name}.tsv"
    compare(report, dict(schema="larch3.transfer.v4", scope="queue", ceiling=628, conditional=True, automatic=True,
                         premise_sha256=pin, source_sha256=context.plan["source_sha256"],
                         request_sha256=digest(request), bank=len(keys), boxes=len(roots),
                         best_sha256=digest(prior / "best.tsv"),
                         absence_best_sha256=digest(prior / "absence-best.tsv"),
                         priority=data(prior / "disjoint.json")["priority"]), "transfer")
    projected = report.get("projection", False)
    pool = [q for q in menu(original, panel) if q.binary or projected]
    requests = list(request_rows(request, projected))
    if projected:
        proof = records(folder / "transfer-projection.tsv")
        available = context.pricing.active - context.perfect - context.positive
        trees = {i: assignments(context.pricing.patterns[i]) for i in available
                 if len(context.pricing.patterns[i]) > 2}
    selected = {(int(r["box"]), int(r["piece"])): r for r in requests}
    check(len(requests) == len(selected) > 0, "queue addresses")
    outcome = checked_queue(root, name, selected, projected)
    joint = records(folder / "transfer-joint.tsv")
    for item in ("clauses", "prices", "screen"):
        check(not list(records(folder / f"transfer-{item}.tsv")), "foreign queue claims")
    totals = Counter()
    final = []
    for key, entry in selected.items():
        box, piece = key
        need, ban = constraints(entry, panel.n)
        a, b = constraints(roots[box], panel.n)
        check(a <= need and b <= ban, "foreign queue piece")
        parent = count(panel.n, need, ban)
        check(0 < parent == int(entry["mass"]) and panel.profile(need, ban).max_cells == int(entry["max_cells"]),
              "wrong prior count or chart")
        summary, children = outcome[key]
        local = Counter()

        singletons = []

        def probe(question, kind, a, b):
            row = next(joint)
            compare(row, dict(box=str(box), piece=str(piece), question=question, answer=kind), "queue probe")
            check(constraints(row, panel.n) == (a, b), "wrong signed proposition")
            prior_positive = context.positive
            if projected:
                impossible = set() if entry["policy"] == "bare" else forced(trees, a, b)
                ordinal = totals["joint_tests"] + local["joint_tests"] + 1
                memo = next(proof)
                compare(memo, dict(proof=str(ordinal), box=str(box), piece=str(piece)), "projection link")
                got = [] if memo["positive"] == "-" else list(map(int, memo["positive"].split(",")))
                check(set(got) == impossible and len(got) == len(impossible), "projected commitment")
                context.positive = prior_positive | impossible
            closed = price(context, keys, a, b, row)
            context.positive = prior_positive
            if kind == "singleton":
                singletons.append(max(Fraction(int(row[n]), int(row[d])) for n, d in
                                      (("numerator", "denominator"), ("direct_n", "direct_d"))))
            local.update(joint_tests=1, joint_strict=closed, joint_work=int(row["work"]),
                         omission_tests=kind in ("rare", "jump", "block"))
            return closed

        ranked = []
        for q in pool:
            yes = count(panel.n, need | {q.mask}, ban)
            if 0 < yes < parent:
                chart = panel.profile(need | {q.mask}, ban).max_cells if entry["ranking"] == "chart" else 0
                ranked.append(((chart, yes), q))
        limit = len(ranked) if projected else 32
        order = [q for _, q in sorted(ranked, key=lambda x: x[0])[:limit]][::-1]
        members = {q.mask for q in order}
        if not members or not probe("-", "rare", need, ban | members):
            expected = [(need, ban)]
        else:
            local.update(rare_hits=1)
            if entry["policy"] in ("jump", "blocks", "bare"):
                low, high = 0, len(order)
                while low + 1 < high:
                    mid = (low + high) // 2
                    suffix = {q.mask for q in order[mid:]}
                    if probe(encode([order[mid - int(projected)]]), "jump", need, ban | suffix):
                        members = suffix
                        low = mid
                    else:
                        high = mid
                deletion = order[low + 1:]
                if entry["policy"] == "blocks":
                    def omit(group):
                        if not group:
                            return
                        masks = {q.mask for q in group}
                        if probe(encode([group[0]]), "block", need, ban | (members - masks)):
                            members.difference_update(masks)
                        elif len(group) > 1:
                            divide = len(group) // 2
                            omit(group[:divide])
                            omit(group[divide:])

                    omit(deletion)
                    deletion = []
            elif entry["policy"] == "linear":
                deletion = order[:-1]
            else:
                check(entry["policy"] in MATCHED, "queue deletion policy")
                for q in order:
                    probe(encode([q]), "singleton", need, ban | {q.mask})
                index = range(len(order))
                ranks = {j: i for i, j in enumerate(sorted(index, key=singletons.__getitem__))}
                scores = {"rank": index, "price": ranks, "blend": [j + ranks[j] for j in index]}
                deletion = [order[j] for j in sorted(index, key=scores[entry["policy"]].__getitem__)][:-1]
            for q in deletion:
                if probe(encode([q]), "rare", need, ban | (members - {q.mask})):
                    members.remove(q.mask)
            expected = []
            for q in order:
                if q.mask in members:
                    positive = need | {q.mask}
                    if count(panel.n, positive, ban) and not probe(encode([q]), "rare_first", positive, ban):
                        expected.append((positive, ban))
                    ban = ban | {q.mask}
        check(len(children) == len(expected), "wrong partition size")
        for (a, b), child in zip(expected, children):
            check(constraints(child, panel.n) == (a, b), "wrong surviving piece")
            compare(child, dict(mass=str(count(panel.n, a, b)), max_cells=str(panel.profile(a, b).max_cells)),
                    "wrong output count or chart")
        compare(summary, dict(probes=str(local["joint_tests"]), pricing_work=str(local["joint_work"])), "probe work")
        totals.update(local)
        final.extend(children)
    check(next(joint, None) is None, "foreign joint prices")
    check(not projected or next(proof, None) is None, "extra projected commitments")
    ledger = list(records(folder / "transfer-counts.tsv"))
    check(len(ledger) == 2, "wrong ledger")
    for row, tag, members in zip(ledger, ("input", "joint"), (requests, final)):
        compare(row, dict(box="panel", policy=tag, **dict(zip(SIZE, map(str, stats(members))))), "queue ledger")
    pieces, mass, cells = stats(final)
    compare(report, dict(selected=len(selected), refined=len(selected), rare_hits=totals["rare_hits"],
                         joint_tests=totals["joint_tests"], joint_strict=totals["joint_strict"],
                         joint_work=totals["joint_work"], pricing_work=totals["joint_work"],
                         omission_tests=totals["omission_tests"], pieces=pieces,
                         residual=str(mass), max_cells=str(cells)), "queue report")
    print(f"{name} verified {totals['joint_tests']} prices on {len(selected)} subdomains", flush=True)


BINARY = (*MATCHED, "jump")
PILOTS = ("project", "linear", "peak", "bare", "blocks")
WAVE = ("volume", "charts")
ARMS = (*BINARY, *PILOTS, *WAVE)


def baseline(archives):
    """The pinned A17 survivor ledger is a premise, including all untouched boxes."""
    prior = archives / "larch3-A17-B17.qrfvZtIE/transfer"
    pins = PUBLICATION / "A17-B17/d10-transfer.sha256"
    files = ("survivors.tsv", "tables/d10-transfer-frontier.tsv")
    expected = {p: d for d, p in (line.split() for line in pins.read_text().splitlines())}
    check(all(digest(prior / f) == expected[f] for f in files), "unpinned A17 ledger")
    source = list(records(prior / files[0], FIELDS.split()))
    items = {(int(r["box"]), int(r["piece"])): r for r in source}
    boxes = list(records(prior / files[1]))
    check(len(items) == len(source) == 2147 and len(boxes) == 134, "A17 coverage")
    for row in boxes:
        i = int(row["box"])
        check(stats([r for (j, _), r in items.items() if j == i]) ==
              tuple(int(row[x]) for x in SIZE), "A17 parent coverage")
    check(stats(source)[1] == sum(int(r["mass"]) for r in boxes), "foreign box")
    return items, boxes


def requests(items):
    def by(keys, field):
        return sorted(keys, key=lambda i: (-int(items[i][field]), *i))

    mass = by(items, "mass")
    check(mass[:3] == [(32, 7), (196, 18), (196, 13)], "stalled targets")
    charts = by(mass[76:], "max_cells")[:32]
    cohorts = {**dict.fromkeys(BINARY, mass[:12]), **dict.fromkeys(PILOTS, mass[:3]),
               "volume": mass[12:76], "charts": charts}
    for name in ARMS:
        policy = "jump" if name in ("project", "peak") else "blocks" if name in WAVE else name
        ranking = "chart" if name in ("charts", "peak") else "mass"
        yield name, {key: dict(items[key], ranking=ranking, policy=policy) for key in cohorts[name]}


def issue(root, archives):
    items, _ = baseline(archives)
    for name, selected in requests(items):
        table(root / "input" / f"{name}.tsv", REQUEST if name in BINARY else PROJECT,
              (row.values() for row in selected.values()))


def publish(root, archives, dest):
    """Reconstruct every replacement, charging all queue overhead before the first parent."""
    initial, old_boxes = baseline(archives)
    base = stats(initial.values())[1]
    work, detail, summary, limits, outcomes = [], [], [], [], {}
    dest.mkdir(parents=True, exist_ok=True)

    def report(group, name, runs):
        panel, chosen = merge(initial, runs, set())
        parents = {key for run in runs.values() for key in run}
        before = sum(int(initial[key]["mass"]) for key in parents)
        n, m, c = stats(panel.values())
        after = before - (base - m)
        check(0 <= after <= before, "invalid replacement")
        summary.append([group, name, len(parents), sum(v != "-" for v in chosen.values()), n,
                        f"{after / before:.12g}" if before else "-", f"{m / base:.12g}", c, m])
        return panel, chosen

    report("panel", "A17", {})
    matched = []
    for name, selected in requests(initial):
        run = outcomes[name] = checked_queue(root, name, selected, name not in BINARY)
        a, b = [data(root / "metrics" / f"{name}.{step}.json") for step in ("produce", "verify")]
        proof = data(root / name / "transfer.json")
        check(a["operation"] == "plan-topologies" and b["operation"] == "verify-plan", "wrong command")
        calls = Counter()
        singleton = []
        first, charges = {}, {}
        projections = (records(root / name / "transfer-projection.tsv") if name not in BINARY else None)
        for row in records(root / name / "transfer-joint.tsv"):
            tag = row["answer"]
            if tag == "singleton":
                singleton.append(row)
            calls[tag] += 1
            key = int(row["box"]), int(row["piece"])
            extras = next(projections)["positive"] if projections else "-"
            if key not in first:
                check(row["question"] == "-" and tag == "rare", "wrong initial probe")
                first[key] = row
                charges[key] = 0 if extras == "-" else len(extras.split(","))
        if name in MATCHED:
            matched.append((singleton, proof["omission_tests"]))
        check(sum(calls.values()) == proof["joint_tests"], "unaccounted price")
        work.append([name, len(run), len({i for i, _ in run}), proof["rare_hits"], calls["singleton"],
                     proof["omission_tests"], calls["rare_first"], proof["joint_tests"], proof["joint_strict"],
                     proof["menu_work"], proof["joint_work"], proof["transfer_work"], a["work"], b["work"],
                     a["peak_bytes"], b["peak_bytes"]])
        cohort = "binary" if name in BINARY else "pilot" if name in PILOTS else "extension"
        report(cohort, name, {name: run})
        for i, (key, (r, children)) in enumerate(run.items(), 1):
            parent = initial[key]
            p = first[key]
            detail.append([name, i, *key, r["ranking"], r["policy"], charges[key], p["kind"],
                           p["numerator"], p["denominator"], r["probes"], r["work"], len(children),
                           f'{int(r["mass"]) / int(parent["mass"]):.12g}', parent["max_cells"],
                           r["max_cells"], parent["mass"], r["mass"]])
        if name not in WAVE:
            # At every checkpoint keep only the completed, disjoint prefix.
            # Charge the full command overhead even for a short prefix.
            fixed = a["work"] - sum(int(r["work"]) for r, _ in run.values())
            check(fixed > 0, "missing setup charge")
            for cap in range(4_000_000_000, 9_000_000_001, 500_000_000):
                cost = fixed
                accepted = {}
                for key, entry in run.items():
                    delta = int(entry[0]["work"])
                    if cost + delta > cap:
                        break
                    accepted[key] = entry
                    cost += delta
                panel, _ = merge(initial, {name: accepted}, set())
                n, m, c = stats(panel.values())
                check(cost <= cap, "insufficient setup budget")
                limits.append([cohort, name, cap, cost, len(accepted), n, f"{m / base:.12g}", c, m])
    check(matched[0] == matched[1] == matched[2], "unmatched singleton observations or deletion budget")
    report("panel", "binary", {n: outcomes[n] for n in BINARY})
    report("panel", "stalls", {n: outcomes[n] for n in (*BINARY, *PILOTS)})
    for phase in WAVE:
        current, chosen = report("panel", "plus_" + phase, {n: outcomes[n] for n in ARMS[:ARMS.index(phase) + 1]})
    total = stats(current.values())[1]
    boxes = []
    for r in old_boxes:
        i = int(r["box"])
        n, m, c = stats([x for (box, _), x in current.items() if box == i])
        check(m <= int(r["mass"]) and c <= int(r["max_cells"]), "weaker box")
        boxes.append([i, n, f"{m / total:.12g}", r["max_cells"], c, r["mass"], m])
    check(sum(b[-1] for b in boxes) == total, "exterior coverage")
    boxes.sort(key=lambda r: (-r[-1], r[0]))
    table(dest / "d10-transfer.tsv", "group arm parents replaced pieces fraction_of_input fraction_of_A17 "
          "max_cells mass", summary)
    table(dest / "d10-transfer-work.tsv", "arm parents boxes full_strict singletons omissions first_present "
          "probes strict menu_work pricing_work transfer_work produce_work verify_work produce_peak verify_peak", work)
    table(dest / "d10-transfer-queues.tsv", "arm rank box piece ranking policy extra_positive kind numerator "
          "denominator probes work children retained parent_chart max_cells parent_mass mass choice",
          ((*row, chosen[row[2], row[3]]) for row in detail))
    table(dest / "d10-transfer-budgets.tsv", "group arm cap work completed pieces fraction_of_A17 max_cells mass", limits)
    table(dest / "d10-transfer-frontier.tsv", "box pieces share A17_cells max_cells A17_mass mass", boxes)
    table(root / "survivors.tsv", FIELDS, (current[key].values() for key in sorted(current)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=PUBLICATION.parent.parent / "ogi-phylo-results")
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--issue", action="store_true", help="derive all requests from pinned A17 survivors")
    action.add_argument("--audit", nargs="+", choices=ARMS, help="check the indicated native queue receipts")
    action.add_argument("--tables", type=Path, help="combine verified queues and write comparison tables")
    args = parser.parse_args()
    if args.issue:
        issue(args.run, args.data)
    elif args.audit:
        for name in args.audit:
            audit(args.run, name, args.data)
    else:
        publish(args.run, args.data, args.tables)


if __name__ == "__main__":
    main()
