"""Issue d10 subdomain requests and independently reconstruct the A16-to-A17 cover."""

import argparse
from collections import Counter
from pathlib import Path

from a14_transfer import digest, price
from a16_transfer import PRIMARY, FOLLOW, SUPPLIED, NESTED
from best import Audit
from boxes import constraints
from campaign import data, table
from grammar import PUBLICATION
from optimal import check
from pair_residual import count
from profiles import compare
from projections import Panel, records
from questions import menu
from resumed import PINS, checked_digest, terminals
from strassen_transfer import encode
from wide import price_rows


FIELDS = "box piece required forbidden mass max_cells"
REQUEST = FIELDS + " ranking policy"
SIZE = "pieces mass max_cells".split()
ROUNDS = [("mass", "chart"), ("mass2", "chart2"), ("mass3", "chart3")]
LIMITS = [32, 64, 64]


def stats(rows):
    return len(rows), sum(int(v["mass"]) for v in rows), max((int(v["max_cells"]) for v in rows), default=0)


def baseline(archives):
    """Replace the original A15 boxes exactly once at each documented revision."""
    sources = {}
    for location, phase, groups in (
        ("larch3-A15-B15.PsYgo0iE/transfer/final", "A15-B15", ("focus", "held", "next", "carry", "deep", "expand", "extra")),
        ("larch3-A16-B16.MlbTX4vQ/transfer", "A16-B16",
         [x + "-meet" for x in PRIMARY | FOLLOW | SUPPLIED | NESTED if x != "cold"]),
    ):
        for group in groups:
            folder, pub = archives / location / group, PUBLICATION / phase
            checked_digest(folder, ("transfer-counts.tsv", "transfer-pieces.tsv", "transfer.json"),
                           pub / "d10-transfer.sha256", group)
            request = pub / f"d10-transfer-{group}.tsv"
            check(digest(request) == data(folder / "transfer.json")["request_sha256"], "changed request")
            for r in records(request):
                sources[int(r["box"])] = folder
    pieces = {}
    for folder in dict.fromkeys(sources.values()):
        for r in records(folder / "transfer-pieces.tsv", FIELDS.split()):
            key = int(r["box"]), int(r["piece"])
            if sources[key[0]] == folder:
                check(key not in pieces, "duplicate source piece")
                pieces[key] = r
    rows = list(records(PUBLICATION / "A16-B16/d10-transfer-frontier.tsv"))
    check(len(sources) == 134 and {int(r["box"]) for r in rows} == set(sources), "A16 box coverage")
    for r in rows:
        local = [v for (i, _), v in pieces.items() if i == int(r["box"])]
        check(stats(local) == tuple(int(r[k]) for k in SIZE), "A16 box mismatch")
    check(len(pieces) == 1684, "A16 piece coverage")
    return pieces


def select(items, name, stalled):
    chart = name.startswith("chart")
    ranking = "chart" if chart else "mass"
    key = "max_cells" if chart else "mass"
    stage = next(i for i, arms in enumerate(ROUNDS) if name in arms)
    queue = sorted((i for i, r in items.items() if (ranking, i, r["required"], r["forbidden"]) not in stalled),
                   key=lambda i: (-int(items[i][key]), *i))
    return {i: dict(items[i], ranking=ranking, policy="jump") for i in queue[:LIMITS[stage]]}


def extract(root, name, selected):
    """Child identifiers restart per parent. The queue supplies their exact boundaries."""
    folder = root / name
    for step in ("produce", "verify"):
        check(data(root / "metrics" / f"{name}.{step}.json")["complete"], "unfinished queue")
    request = root / "input" / f"{name}.tsv"
    check(list(records(request, REQUEST.split())) == list(selected.values()), "changed queue")
    check(digest(request) == data(folder / "transfer.json")["request_sha256"], "request digest")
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


def merge(items, results, stalled):
    """Each parent keeps one proof. Give fresh descendants deterministic per-box addresses."""
    new, chosen, start = {}, {}, Counter()
    for i, j in items:
        start[i] = max(start[i], j)
    for key in sorted(items):
        parent = items[key]
        options = [(int(parent["mass"]), int(parent["max_cells"]), 1, "-")]
        for name, result in results.items():
            if key not in result:
                continue
            row, _ = result[key]
            if int(row["max_cells"]) <= int(parent["max_cells"]):
                options.append((int(row["mass"]), int(row["max_cells"]), int(row["pieces"]), name))
            stalled.add((row["ranking"], key, parent["required"], parent["forbidden"]))
        arm = min(options)[-1]
        chosen[key] = arm
        if arm == "-":
            new[key] = parent
        else:
            for child in results[arm][key][1]:
                i = key[0]
                start[i] += 1
                new[i, start[i]] = dict(child, piece=str(start[i]))
    return new, chosen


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
    pool = [q for q in menu(original, panel) if q.binary]
    requests = list(records(request, REQUEST.split()))
    selected = {(int(r["box"]), int(r["piece"])): r for r in requests}
    check(len(requests) == len(selected) > 0, "queue addresses")
    outcome = extract(root, name, selected)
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

        def probe(question, kind, a, b):
            row = next(joint)
            compare(row, dict(box=str(box), piece=str(piece), question=question, answer=kind), "queue probe")
            check(constraints(row, panel.n) == (a, b), "wrong signed proposition")
            closed = price(context, keys, a, b, row)
            local.update(joint_tests=1, joint_strict=closed, joint_work=int(row["work"]),
                         omission_tests=kind in ("rare", "jump"))
            return closed

        ranked = []
        for q in pool:
            yes = count(panel.n, need | {q.mask}, ban)
            if 0 < yes < parent:
                chart = panel.profile(need | {q.mask}, ban).max_cells if entry["ranking"] == "chart" else 0
                ranked.append(((chart, yes), q))
        order = [q for _, q in sorted(ranked, key=lambda x: x[0])[:32]][::-1]
        members = {q.mask for q in order}
        if not members or not probe("-", "rare", need, ban | members):
            expected = [(need, ban)]
        else:
            local.update(rare_hits=1)
            if entry["policy"] == "jump":
                low, high = 0, len(order)
                while low + 1 < high:
                    mid = (low + high) // 2
                    suffix = {q.mask for q in order[mid:]}
                    if probe(encode([order[mid]]), "jump", need, ban | suffix):
                        members = suffix
                        low = mid
                    else:
                        high = mid
                deletion = order[low + 1:]
            else:
                check(entry["policy"] == "linear", "queue deletion policy")
                deletion = order[:-1]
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


def advance(root, archives, target=None):
    items = baseline(archives)
    stalled = set()
    for stage, arms in enumerate(ROUNDS, 1):
        selections = {name: select(items, name, stalled) for name in arms}
        if stage == target:
            for name, selected in selections.items():
                table(root / "input" / f"{name}.tsv", REQUEST, (r.values() for r in selected.values()))
            break
        runs = {name: extract(root, name, selected) for name, selected in selections.items()}
        items, _ = merge(items, runs, stalled)
        print(f"round {stage} retained {len(items)} disjoint pieces")


def publish(root, archives, dest):
    """Report separate queue reach and the merged, disjoint global upper count."""
    initial = baseline(archives)
    old = stats(initial.values())[1]
    work, detail, summary, comparisons = [], [], [], []
    dest.mkdir(parents=True, exist_ok=True)

    def record(stage, arm, current, previous, chosen):
        n, m, c = stats(current.values())
        summary.append([stage, arm, chosen, n, f"{m / stats(previous.values())[1]:.12g}",
                        f"{m / old:.12g}", c, m])

    def charge(name, runs):
        a, b = [data(root / "metrics" / f"{name}.{step}.json") for step in ("produce", "verify")]
        r = data(root / name / "transfer.json")
        check(a["operation"] == "plan-topologies" and b["operation"] == "verify-plan", "wrong command")
        work.append([name, len(runs), len({i for i, _ in runs}),
                     *(r[k] for k in ("rare_hits", "omission_tests", "joint_tests", "joint_strict",
                                      "menu_work", "joint_work", "transfer_work")),
                     a["work"], b["work"], a["peak_bytes"], b["peak_bytes"]])

    stalled = set()
    current = initial
    record(0, "A16", current, current, 0)
    for stage, arms in enumerate(ROUNDS, 1):
        selections = {name: select(current, name, stalled) for name in arms}
        runs = {name: extract(root, name, selected) for name, selected in selections.items()}
        for name, run in runs.items():
            alone, chosen = merge(current, {name: run}, set())
            record(stage, name, alone, current, sum(v != "-" for v in chosen.values()))
            charge(name, run)
        new, chosen = merge(current, runs, stalled)
        record(stage, "merged", new, current, sum(v != "-" for v in chosen.values()))
        left, right = (runs[name] for name in arms)
        for key in sorted(left.keys() & right.keys()):
            a, b = left[key][0], right[key][0]
            comparisons.append([stage, *key, chosen[key], a["probes"], b["probes"], a["work"], b["work"],
                                a["max_cells"], b["max_cells"], a["mass"], b["mass"]])
        for name, run in runs.items():
            for j, (key, (r, children)) in enumerate(run.items(), 1):
                old_row = current[key]
                share = int(r["mass"]) / int(old_row["mass"])
                detail.append([stage, name, j, *key, chosen[key], r["probes"], r["work"], len(children),
                               f"{share:.12g}", old_row["max_cells"], r["max_cells"], old_row["mass"], r["mass"]])
        current = new

    total = stats(current.values())[1]
    boxes = []
    for r in records(PUBLICATION / "A16-B16/d10-transfer-frontier.tsv"):
        i = int(r["box"])
        n, m, c = stats([x for (box, _), x in current.items() if box == i])
        check(m <= int(r["mass"]) and c <= int(r["max_cells"]), "weaker box")
        boxes.append([i, n, f"{m / total:.12g}", r["max_cells"], c, r["mass"], m])
    check(len(boxes) == 134 and sum(b[-1] for b in boxes) == total, "exterior coverage")
    boxes.sort(key=lambda r: (-r[-1], r[0]))
    table(dest / "d10-transfer.tsv", "round arm replaced pieces fraction_of_input fraction_of_A16 max_cells mass", summary)
    table(dest / "d10-transfer-work.tsv", "arm parents boxes full_strict omissions probes strict menu_work pricing_work "
          "transfer_work produce_work verify_work produce_peak verify_peak", work)
    table(dest / "d10-transfer-queues.tsv", "round arm rank box piece choice probes work children retained "
          "parent_chart max_cells parent_mass mass", detail)
    table(dest / "d10-transfer-pairs.tsv", "round box piece choice mass_probes chart_probes mass_work chart_work "
          "mass_cells chart_cells mass_count chart_count", comparisons)
    table(dest / "d10-transfer-frontier.tsv", "box pieces share A16_cells max_cells A16_mass mass", boxes)
    table(root / "survivors.tsv", FIELDS, (current[key].values() for key in sorted(current)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=PUBLICATION.parent.parent / "ogi-phylo-results")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--issue", type=int, choices=range(1, len(ROUNDS) + 1),
                        help="derive a round's requests from its checked predecessor")
    action.add_argument("--audit", nargs="+", help="reconstruct the indicated native queue receipts")
    action.add_argument("--tables", type=Path, help="assemble previously verified queues and write comparison tables")
    args = parser.parse_args()
    if args.tables:
        publish(args.run, args.data, args.tables)
        return
    if args.audit:
        for name in args.audit:
            audit(args.run, name, args.data)
        return
    advance(args.run, args.data, args.issue)


if __name__ == "__main__":
    main()
