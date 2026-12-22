"""Rebuild both d10 deletion orders and the product of live first-presence partitions."""

import argparse
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
from itertools import product
from pathlib import Path

from a14_transfer import digest, price
from a15_transfer import ancestors, audit
from campaign import data, table
from grammar import PUBLICATION
from optimal import check
from pair_residual import count
from profiles import compare
from projections import records
from questions import menu
from resumed import checked_digest
from strassen_transfer import encode


PUB = PUBLICATION / "A16-B16"
PRIMARY = {"focus": [65, 164, 21], "chart": [57, 193, 12, 139], "held": [37, 38, 40]}
FOLLOW = {"mass": [76, 88, 196, 125, 203], "more": [13, 14, 182, 72],
          "cells": [96, 184, 26, 130, 82], "edge": [200, 61, 190, 205]}
SUPPLIED = {"broaden": [55, 10, 180, 51], "bridge": [53, 52, 93, 9], "rare": [54, 187, 68, 202, 62],
            "cold": [37, 38, 40]}
NESTED = {"nested": [196]}
ORDERS = ("down", "up", "meet")


def learned_reserve(root):
    """Use only the seven designated target boxes. Exclude all held descendants."""
    seen, uses = defaultdict(set), Counter()
    for cohort in ("focus", "chart"):
        branch = root / (cohort + "-meet")
        fixed = set(data(branch / "transfer.json")["priority"].split(","))
        for r in records(branch / "transfer-joint.tsv"):
            check(int(r["box"]) in PRIMARY[cohort], "foreign training box")
            q = r["question"]
            if r["answer"] in ("first", "other") and q not in fixed:
                seen[q].add(int(r["box"]))
                uses[q] += 1
    order = sorted(seen, key=lambda q: (-len(seen[q]), -uses[q], tuple(map(int, q.split("/")))))
    return [(q, len(seen[q]), uses[q]) for q in order]


class Trial:
    schema = "larch3.transfer.v3"

    def __init__(self, group, order, cache):
        self.group = group
        self.boxes = (PRIMARY | FOLLOW | SUPPLIED | NESTED)[group]
        self.nested = group in NESTED
        self.reverse = order == "up"
        self.combine = order == "meet"
        self.request = PUB / f"d10-transfer-{group}{'-meet' if self.combine else ''}.tsv"
        self.cache = cache
        self.bundles = {}
        self.cap = 24
        self.matched = self.fresh = 0

    def check_rule(self, box, row):
        if self.nested:
            compare(row, dict(refine="19"), "wrong prefix")
        if self.group in SUPPLIED:
            compare(row, dict(box=str(box), omissions=str(self.cap), combine="1", reserve=self.reserve),
                    "wrong supplied reserve")
            return
        compare(row, dict(box=str(box), grow="8", bundle="12", omissions=str(self.cap),
                          combine=str(int(self.combine))), "wrong test budget")

    def validate(self, context, keys, need, ban, row):
        # The three arms use exactly the same observations and original
        # row bank. Share a result only when both the full proposition and
        # the complete integer witness are identical in this audit process.
        key = (frozenset(need), frozenset(ban),
               *(row[k] for k in ("box", "active_rows", "kind", "numerator", "denominator",
                                  "base", "direct_n", "direct_d", "certificate")))
        if key in self.cache:
            self.matched += 1
        else:
            self.fresh += 1
            self.cache[key] = price(context, keys, need, ban, row)
        return self.cache[key]

    def refine(self, panel, box, need, ban, probe, stats):
        stats.update(provisional=1)
        if stats["provisional"] > 19:
            yield need, ban
            return
        stats.update(refined=1)
        mass = count(panel.n, need, ban)
        ranked = []
        for q in menu(self.original, panel):
            if q.binary:
                yes = count(panel.n, need | {q.mask}, ban)
                if 0 < yes < mass:
                    ranked.append((yes, q))
        order = [q for _, q in sorted(ranked, key=lambda x: x[0])[:32]][::-1]
        if not order:
            yield need, ban
            return
        members = {q.mask for q in order}
        stats.update(omissions=1)
        if not probe("-", "rare", need, ban | members):
            yield need, ban
            return
        stats.update(rare_hits=1)
        for q in order[:min(self.cap, len(order)) - 1]:
            stats.update(omissions=1)
            if probe(encode([q]), "rare", need, ban | (members - {q.mask})):
                members.remove(q.mask)
        for q in order:
            if q.mask in members:
                if count(panel.n, need | {q.mask}, ban) and not probe(encode([q]), "rare_first", need | {q.mask}, ban):
                    yield need | {q.mask}, ban
                ban = ban | {q.mask}

    def partition(self, panel, box, piece, need, ban, mass, order, probe, stats):
        def reduce(reverse, label):
            current = {q.mask for q in order}
            for q in (order[::-1] if reverse else order)[:limit - 1]:
                next_set = current - {q.mask}
                stats.update(omissions=1)
                if probe(encode([q]), label, need, ban | next_set):
                    current = next_set
            return [q for q in order if q.mask in current]

        def branches(questions, label):
            prefix = ban
            for q in questions:
                a = need | {q.mask}
                if count(panel.n, a, prefix):
                    stats.update(children=1)
                    if not probe(encode([q]), label, a, prefix):
                        yield q, a, prefix
                prefix = prefix | {q.mask}

        limit = min(self.cap, len(order))
        stats.update(omissions=1)
        full = probe("-", "bundle", need, ban | {q.mask for q in order})
        record = dict(menu=encode(order), full=full, mass=mass, limit=limit if full else 1,
                      claims=[], incoming=0, outgoing=0, pieces=0)
        self.bundles[box, piece] = record
        if not full:
            record.update(incoming=mass, outgoing=mass, pieces=1)
            yield need, ban
            return

        first = reduce(self.reverse, "bundle")
        other = reduce(not self.reverse, "opposite") if self.combine else first
        record["claims"] = [encode(first), encode(other)]
        one = branches(first, "first")
        if first == other:
            for _, a, b in one:
                live = count(panel.n, a, b)
                record["incoming"] += live
                record["outgoing"] += live
                record["pieces"] += 1
                yield a, b
        else:
            stats.update(different=1)
            # Materialize both lists before pricing their intersections.
            two = branches(other, "other")
            for (q, a, b), (_, x, y) in product(list(one), list(two)):
                positive, negative = a | x, b | y
                live = count(panel.n, positive, negative)
                if not live:
                    continue
                stats.update(products=1)
                record["incoming"] += live
                if probe(encode([q]), "meet", positive, negative):
                    stats.update(product_strict=1)
                else:
                    record["outgoing"] += live
                    record["pieces"] += 1
                    yield positive, negative
        check(record["incoming"] <= mass, "overlapping survivors")


def one(args):
    group, root, archives = args
    cache, results, logs = {}, {}, {}
    for order in ORDERS if group in PRIMARY else ("meet",):
        trial = Trial(group, order, cache)
        name = f"{group}-{order}"
        trial.original = archives / "larch3-A7-B7.0SleUZVm/run/target-d10"
        report = data(root / name / "transfer.json")
        if group in SUPPLIED:
            trial.reserve = ",".join(q for q, _, _ in learned_reserve(root)[:20])
            compare(report, dict(supplied=True, screen_work=0, screen_tests=0), "unexpected local screen")
        _, output = audit((name, root, archives), trial)
        totals = sum((x["stats"] for x in output.values()), Counter())
        compare(report, dict(reverse_delete=trial.reverse, combined=len(trial.boxes) if trial.combine else 0,
                             omission_tests=totals["omissions"], products=totals["products"],
                             product_strict=totals["product_strict"]), "joint accounting")
        if trial.nested:
            compare(report, dict(refined=totals["refined"], rare_hits=totals["rare_hits"]), "nested counts")
        results[order] = output
        logs[order] = trial.bundles
        print(name, "price witnesses", trial.fresh, "fresh", trial.matched, "matched", flush=True)
    if group not in PRIMARY:
        return group, (results, logs)
    check(logs["down"].keys() == logs["up"].keys() == logs["meet"].keys(), "changed incoming pieces")
    for address, down in logs["down"].items():
        up, paired = logs["up"][address], logs["meet"][address]
        for k in ("menu", "mass", "full", "limit"):
            check(down[k] == up[k] == paired[k], "unequal trial conditions")
        if down["full"]:
            check(paired["claims"] == [down["claims"][0], up["claims"][0]], "wrong joined disjunctions")
        check(paired["outgoing"] <= paired["incoming"] <= min(down["outgoing"], up["outgoing"]),
              "product exceeds its parents")
    for i in trial.boxes:
        down, up, paired = (results[arm][i] for arm in ORDERS)
        for k in ("input", "prefix", "singles", "pairs", "triples", "prior", "added", "reserve"):
            check(down[k] == up[k] == paired[k], "unequal menus or triple partition")
        check(down["stats"]["omissions"] == up["stats"]["omissions"], "unequal omission budgets")
        check(paired["joint"][1] <= min(down["joint"][1], up["joint"][1]), "product exceeds its parents")
    return group, (results, logs)


def baseline(archives):
    """Assemble exactly the published disjoint A15 cover before any replacement."""
    root = archives / "larch3-A15-B15.PsYgo0iE/transfer/final"
    pins = PUBLICATION / "A15-B15/d10-transfer.sha256"
    selected = {}
    revisions = set()
    for name in ("focus", "held", "next", "carry", "deep", "expand", "extra"):
        panel = root / name
        checked_digest(panel, ("transfer-counts.tsv", "transfer-pieces.tsv", "transfer.json"), pins, name)
        request = PUBLICATION / f"A15-B15/d10-transfer-{name}.tsv"
        check(digest(request) == data(panel / "transfer.json")["request_sha256"], "changed A15 request")
        prior = {int(row["box"]): row for row in records(panel / "transfer-counts.tsv")
                 if row["policy"] == "joint" and row["box"] != "panel"}
        for row in records(request):
            i = int(row["box"])
            item = prior[i]
            sizes = tuple(int(item[k]) for k in ("pieces", "mass", "max_cells"))
            if name in ("deep", "expand", "extra"):
                check(i in selected and i not in revisions and sizes[1] <= selected[i][1], "A15 replacement")
                revisions.add(i)
            else:
                check(i not in selected, "duplicate A15 box")
            selected[i] = sizes
    expected = next(row for row in records(PUBLICATION / "A15-B15/d10-transfer.tsv") if row["group"] == "revised")
    check(len(selected) == 134 and len(revisions) == 14 and
          totals(selected) == tuple(int(expected[k]) for k in ("pieces", "mass", "max_cells")), "A15 totals")
    return selected


def totals(rows):
    return sum(x[0] for x in rows.values()), sum(x[1] for x in rows.values()), max(x[2] for x in rows.values())


def publish(src, dest, archives, results):
    dest.mkdir(parents=True, exist_ok=True)
    old = baseline(archives)
    paths = ancestors(archives, old)
    check(sorted(i for i, p in paths.items() if p[-1] in (34, 35)) == PRIMARY["held"], "held cover")
    baseline_mass = totals(old)[1]
    work, local, bundles, summary = [], [], [], []

    def emit(target, policy, sizes):
        pieces, mass, cells = totals(sizes)
        base = sum(old[i][1] for i in sizes)
        summary.append([target, policy, len(sizes), pieces, f"{mass / base:.12g}",
                        f"{mass / baseline_mass:.12g}", cells, mass])

    emit("panel", "A15", old)
    for group, (runs, logs) in results.items():
        for arm, selected in runs.items():
            name = f"{group}-{arm}"
            report = data(src / name / "transfer.json")
            a, b = [data(src / "metrics" / f"{name}.{step}.json") for step in ("produce", "verify")]
            check(a["complete"] and b["complete"], "incomplete native run")
            work.append([group, arm, len(selected), *(report[k] for k in (
                "screen_tests", "screen_work", "tests", "joint_tests", "omission_tests", "products",
                "product_strict", "joint_work", "transfer_work")), a["work"], b["work"],
                a["peak_bytes"], b["peak_bytes"]])
            emit(group, arm, {i: x["joint"] for i, x in selected.items()})
            for i, x in selected.items():
                n, m, c = x["joint"]
                local.append([group, arm, *paths[i], x["added"], x["reserve"], x["stats"]["omissions"],
                              x["stats"]["products"], x["stats"]["product_strict"], old[i][0], n,
                              f"{m / old[i][1]:.12g}", old[i][2], c, m])
        for (box, piece), rec in logs["meet"].items():
            claims = rec["claims"] or ["-", "-"]
            compare_arms = [logs[k][box, piece]["outgoing"] if k in logs else "-" for k in ("down", "up")]
            bundles.append([group, box, piece, rec["limit"], int(rec["full"]), *claims, rec["mass"],
                            *compare_arms, rec["incoming"], rec["outgoing"], rec["pieces"]])

    # The first ten boxes use a fixed comparison. Later stages select more
    # boxes based on the observed leads. Each new row replaces its whole
    # A13 ancestor. Never add two counts for the same receiving domain.
    fixed = {i for ids in PRIMARY.values() for i in ids}
    for arm in ORDERS:
        selected = {i: row["joint"] for cohort in PRIMARY for i, row in results[cohort][0][arm].items()}
        check(set(selected) == fixed and len(fixed) == 10, "primary ownership")
        emit("fixed", arm, selected)
        emit("panel", arm, old | selected)
    panel = old | selected
    owners = dict.fromkeys(old, "A15")
    owners.update(dict.fromkeys(fixed, "primary"))
    for stage, groups in (("expanded", FOLLOW), ("supplied", SUPPLIED), ("nested", NESTED)):
        for cohort in groups:
            if cohort == "cold":
                continue
            for i, row in results[cohort][0]["meet"].items():
                check(owners[i] == ("expanded" if stage == "nested" else "A15"), "overlapping expansion")
                current = row["joint"]
                check(current[1] <= panel[i][1], "weaker replacement")
                panel[i], owners[i] = current, stage
        emit("panel", stage, panel)
    mass = totals(panel)[1]
    frontier = [[i, owners[i], panel[i][0], f"{panel[i][1] / mass:.12g}", panel[i][2], panel[i][1]]
                for i in sorted(panel, key=lambda x: (-panel[x][1], x))]
    table(dest / "d10-transfer.tsv", "group policy boxes pieces fraction_of_group_A15 fraction_of_A15 "
          "max_cells mass", summary)
    table(dest / "d10-transfer-work.tsv", "group policy boxes screen_tests screen_work absence_tests joint_tests "
          "omissions products product_strict joint_work transfer_work produce_work verify_work "
          "produce_peak verify_peak", work)
    table(dest / "d10-transfer-boxes.tsv", "group policy box a12 a11 a10 a7 leaf added reserve omissions products "
          "product_strict old_pieces pieces fraction_of_box_A15 old_cells max_cells mass", local)
    table(dest / "d10-transfer-bundles.tsv", "group box piece probes_per_order strict down up input_mass "
          "down_mass up_mass intersect_mass priced_mass pieces", bundles)
    table(dest / "d10-transfer-votes.tsv", "question boxes uses", learned_reserve(src))
    table(dest / "d10-transfer-frontier.tsv", "box phase pieces share max_cells mass", frontier)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--data", type=Path, default=PUBLICATION.parent.parent / "ogi-phylo-results")
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()
    groups = [*PRIMARY, *FOLLOW, *SUPPLIED, *NESTED]
    with ProcessPoolExecutor(max_workers=args.jobs) as executor:
        results = dict(executor.map(one, [(g, args.run, args.data) for g in groups]))
    publish(args.run, args.out, args.data, results)


if __name__ == "__main__":
    main()
