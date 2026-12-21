#!/usr/bin/env python3
"""Verify the d10 clause pilot on eight A13 broad descendants.

python3 -B tests/topology_family/strassen_transfer.py R21_ARCHIVE A7_RUN A13_RUN
Only --search NEW_DIR uses SciPy. Verification reconstructs the local LP
and checks integer witnesses for both outcomes. It requires the standard
library and the archived inputs. A feasible primal concerns this LP alone.
"""

import argparse
import csv
from collections import Counter
from functools import lru_cache
from hashlib import sha256
from itertools import combinations
from math import ceil
from pathlib import Path

from best import Audit
from boxes import constraints
from grammar import PUBLICATION
from independent import hierarchy
from joint import bridge, read
from optimal import check
from pair_residual import count, survivors
from pairs import crosses
from profiles import compare
from projections import Panel, records
from questions import menu
from resumed import PINS, checked_digest, terminals
from signals import measurements
from target import incompatible, number
from wide import price_rows


BOXES = (65, 202, 150, 146, 12, 30, 35, 42)
SCALE = 100_000_000
TARGET = 628
FIELDS = "box absent active_rows kind numerator denominator certificate".split()
SUMMARY = ("box eligible tests singles pairs triples prefix_fraction singles_fraction "
           "pairs_fraction triples_fraction pieces input_cells max_cells input_count retained_count").split()
LABELS = ("phase displayed copies distinct_files distinct_clade_sets prefix singles pairs triples "
          "displayed_pattern_fraction pattern_count").split()


class Model:
    """Rebuild the reduced rows from the new context, never copy an old price."""

    def __init__(self, audit, keys, need, ban):
        p = self.pricing = audit.pricing
        p.condition(audit.columns, hierarchy(audit.n, sorted(need | {audit.full})), ban)
        p.pooled, p.triangles = p.pool, True
        self.perfect = audit.perfect | {s for s, m in audit.candidates.items() if m in need}
        self.positive = audit.positive | {s for s, m in audit.candidates.items()
                                         if m in ban or any(crosses(m, x) for x in need)}
        zero = {s for t in p.fixed | self.perfect for s in p.groups[t]}
        floors = Counter()
        for s, sites in p.groups.items():
            lower = max(p.initial[s], int(s in self.positive),
                        max((p.single(s, t) for t in self.perfect), default=0))
            for site in sites:
                floors[site] = lower
        self.base = p.distinct + sum(floors.values())
        self.direct = p.num + sum(p.prices[s] * v for s, v in floors.items())
        for body, rhs, mass in p.selected:
            self.direct += mass * max(0, sum(floors[s] * c for s, c in body.items()) - rhs)

        @lru_cache(None)
        def projection(a, b):
            x, y = p.patterns[a], p.patterns[b]
            check(incompatible(x, y), "invalid pair")
            return max(bridge(x, y, p.patterns.get(q)) for q in self.perfect | {0})

        self.rows = {}
        self.copies = {}
        for key in keys:
            if "+" in key:
                sites = tuple(map(number, key.removeprefix("g").split("+")))
                if not zero.isdisjoint(sites):
                    continue
                if key.startswith("g"):
                    check(len(sites) == 3, "invalid triple")
                    if not all(projection(a, b) > floors[a] + floors[b] for a, b in combinations(sites, 2)):
                        continue
                    rhs = 2
                else:
                    a, b = sites
                    rhs = projection(a, b) - floors[a] - floors[b]
                body = dict.fromkeys(sites, 1)
            else:
                body, rhs, _ = p.selected[number(key)]
                body = {s: v for s, v in body.items() if v and s not in zero}
                rhs -= sum(floors[s] * c for s, c in body.items())
            if rhs <= 0:
                continue
            check(body and min(body.values()) > 0, "unexpected empty or signed constraint")
            grouped = Counter()
            for s, c in body.items():
                slot, copies = p.pool[s]
                self.copies[slot] = copies
                grouped[slot] += c
            self.rows[key] = (grouped, rhs)

    def propose(self):
        """Only this optional search path uses floating point optimization."""
        from scipy.optimize import linprog

        if self.direct > TARGET * self.pricing.den:
            return "direct", {}
        rows = list(self.rows.values())
        matrix = [[body[s] for body, _ in rows] for s in self.copies]
        result = linprog([-rhs for _, rhs in rows], A_ub=matrix,
                         b_ub=list(self.copies.values()), method="highs")
        check(result.success, "no LP proposal")
        used = Counter()
        masses = {}
        for (key, (body, _)), weight in zip(self.rows.items(), result.x, strict=True):
            mass = round(float(weight) * SCALE)
            for s, c in body.items():
                mass = min(mass, (SCALE * self.copies[s] - used[s]) // c)
            if mass > 0:
                masses[key] = mass
                for s, c in body.items():
                    used[s] += mass * c
        value = self.base * SCALE + sum(self.rows[k][1] * v for k, v in masses.items())
        if value > TARGET * SCALE:
            return "dual", masses
        # Round upwards and repair any small feasibility errors. A failed
        # repair or an excessive cost fails verification, leaving no result.
        x = {s: max(0, ceil(-float(v) * SCALE))
             for s, v in zip(self.copies, result.ineqlin.marginals, strict=True)}
        for body, rhs in rows:
            slack = sum(x[s] * c for s, c in body.items()) - rhs * SCALE
            if slack < 0:
                x[next(iter(body))] -= slack
        return "primal", {str(s): v for s, v in x.items() if v}

    def verify(self, kind, witness):
        """Accept only a strict packed lower bound or an LP point at most 628."""
        values = {}
        for item in witness.split(",") if witness != "-" else ():
            key, text = item.split("=")
            check(key not in values and number(text) > 0, "duplicate or invalid weight")
            values[key] = number(text)
        p = self.pricing
        row = dict(base=self.base, direct_n=self.direct, direct_d=p.den,
                   packed_d=SCALE, packed_n=self.base * SCALE, packing="")
        if kind == "direct":
            check(not values and self.direct > TARGET * p.den, "invalid direct price")
            bound = self.direct
        elif kind == "dual":
            check(values.keys() <= self.rows.keys(), "foreign packing row")
            bound = self.base * SCALE + sum(self.rows[k][1] * v for k, v in values.items())
            row.update(packed_n=bound, packing=witness)
            check(bound > TARGET * SCALE, "dual below cutoff")
        else:
            check(kind == "primal", "unknown witness")
            x = Counter({number(k): v for k, v in values.items()})
            check(x.keys() <= self.copies.keys(), "foreign coordinate")
            for body, rhs in self.rows.values():
                check(sum(x[s] * c for s, c in body.items()) >= rhs * SCALE, "infeasible LP point")
            bound = self.base * SCALE + sum(self.copies[s] * v for s, v in x.items())
            check(bound <= TARGET * SCALE, "LP point above cutoff")
        # Reuse the independent A13 arithmetic checker for the direct
        # calculation and every term, validity test and site capacity.
        check(p.decision(row, self.perfect, self.positive) == (kind != "primal"), "replay disagrees")
        return bound, p.den if kind == "direct" else SCALE


def encode(questions):
    return ",".join(f"{q.site}/{q.states}" for q in questions) or "-"


def labels(run, plan, columns, need, ban, available, stages):
    """Historical fixed-tree controls only. Never feed an outcome into a price."""
    identity = plan["reference_sha256"], plan["observations_sha256"]
    ranks = {name.encode(): i for i, name in enumerate(plan["mask_order"])}
    memo, groups = {}, {}
    for r in records(PUBLICATION / "A4-B4/optimize.tsv"):
        folder = run / "search" / r["case"] / r["seed"] / r["mode"] / "search"
        for phase, name, key in (("before", "source", "start"), ("after", "witness", "witness")):
            if r[phase] != "629":
                continue
            path = folder / f"{name}.pb"
            pin = sha256(path.read_bytes()).hexdigest()
            check(pin == r[f"{key}_sha256"], "foreign historical tree")
            if pin not in memo:
                memo[pin] = measurements(path, ranks, identity, columns)
            score, ua, present, _ = memo[pin]
            check(score == 629 and ua == number(r[phase + "_ua"]), "incorrect historical score")
            if need <= present and ban.isdisjoint(present):
                yes = encode(q for q in available if q.mask in present)
                passes = tuple(int(all(c & present for c in clauses)) for clauses in stages)
                groups.setdefault((phase, yes, passes), []).append((pin, frozenset(present)))
    mass = count(plan["leaves"], need, ban)
    for (phase, yes, passes), rows in sorted(groups.items()):
        masks = {q.mask for q in available}
        positive = masks & rows[0][1]
        size = count(plan["leaves"], need | positive, ban | (masks - positive))
        yield [phase, yes, len(rows), len({p for p, _ in rows}), len({s for _, s in rows}), *passes,
               f"{size / mass:.12g}", size]


def pilot(args):
    label = Path("broad/target-d10")
    folder = args.run / label
    files = PINS + ("absence.tsv", "absence-best.tsv")
    checked_digest(folder, files, PUBLICATION / "benchmark-a13-b13.sha256", label)
    roots = terminals(folder)
    original = args.a7 / "target-d10"
    prior = "RESULT.json hierarchy.tsv binary.tsv joint.tsv masses.tsv pairs.tsv closure.tsv "
    checked_digest(original, (prior + "prices.tsv partitions.tsv frontier.json").split(),
                   PUBLICATION / "benchmark-a7-b7.sha256", "target-d10")
    audit = Audit(args.archive, original, folder, "d10")
    report = read(folder / "disjoint.json")
    compare(report, dict(conditional=True, ceiling=TARGET, source_sha256=audit.plan["source_sha256"]),
            "broad premise")
    panel = Panel(audit.columns)
    menu_by_name = {encode([q]): q for q in menu(original, panel)}
    priority = [menu_by_name[token] for token in report["priority"].split(",")]
    keys = sorted({term.split("=")[0] for name in ("best.tsv", "absence-best.tsv")
                   for raw in price_rows(folder / name) for term in raw[-1].split(",") if term})
    check(len(keys) == 715 and len(roots) == 134, "unexpected broad panel")
    saved = None if args.search else records(args.receipts / "d10-transfer.tsv", FIELDS)
    proofs, summary, history = [], [], []
    totals = [0] * 5
    largest = 0
    for i in BOXES:
        need, ban = constraints(roots[i], audit.n)
        mass = int(roots[i]["mass"])
        available = [q for q in priority if 0 < count(audit.n, need | {q.mask}, ban) < mass]
        start = len(proofs)
        clauses = set()
        hits = Counter()
        sizes = []
        stages = []
        prefix = set()
        for width in range(4):
            for questions in combinations(available, width):
                group = frozenset(q.mask for q in questions)
                redundant = any(clause <= group for clause in clauses)
                forced_pair = width == 2 and list(questions) == available[:2]
                if redundant and not forced_pair:
                    continue
                model = Model(audit, keys, need, ban | group)
                if saved is None:
                    kind, values = model.propose()
                    witness = ",".join(f"{k}={v}" for k, v in values.items()) or "-"
                else:
                    r = next(saved, None)
                    check(r is not None, "missing receipt")
                    kind, witness = r["kind"], r["certificate"]
                numerator, denominator = model.verify(kind, witness)
                row = [i, encode(questions), len(model.rows), kind, numerator, denominator, witness]
                if saved is not None:
                    compare(r, dict(zip(FIELDS, map(str, row))), "receipt")
                proofs.append(row)
                if kind != "primal" and not redundant:
                    check(width, "unexpected unconditional rejection")
                    clauses.add(group)
                    hits[width] += 1
                if kind != "primal" and width <= 2 and not prefix and list(questions) == available[:width]:
                    prefix.add(group)
            if width:
                parts = list(survivors(audit.n, need, ban, clauses))
                sizes.append(sum(m for _, _, m in parts))
                stages.append(clauses.copy())
        first = sum(m for _, _, m in survivors(audit.n, need, ban, prefix))
        check(mass >= sizes[0] >= sizes[1] >= sizes[2] and mass >= first >= sizes[1],
              "inconsistent closure")
        cells = max((panel.profile(a, b).max_cells for a, b, _ in parts), default=0)
        largest = max(largest, cells)
        totals = [a + b for a, b in zip(totals, [mass, first, *sizes], strict=True)]
        summary.append([i, encode(available), len(proofs) - start, hits[1], hits[2], hits[3],
                        *(f"{v / mass:.12g}" for v in [first, *sizes]), len(parts),
                        roots[i]["max_cells"], cells, mass, sizes[2]])
        if i == 42 and args.a4:
            history = list(labels(args.a4, audit.plan, audit.columns, need, ban, available, [prefix, *stages]))
    check(saved is None or next(saved, None) is None, "extra receipt")
    outside = [r for i, r in roots.items() if i not in BOXES]
    untouched = sum(int(r["mass"]) for r in outside)
    pieces = sum(r[10] for r in summary)
    clauses_by_width = [sum(r[j] for r in summary) for j in (3, 4, 5)]
    input_peak = max(int(roots[i]["max_cells"]) for i in BOXES)
    for label, other in (("eight", 0), ("panel", untouched)):
        if other:
            largest = max(largest, max(int(r["max_cells"]) for r in outside))
            input_peak = int(report["max_cells"])
        total = totals[0] + other
        summary.append([label, "-", len(proofs), *clauses_by_width,
                        *(f"{(v + other) / total:.12g}" for v in totals[1:]),
                        pieces + (len(outside) if other else 0), input_peak, largest, total, totals[-1] + other])
    return proofs, summary, history


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "a7", "run"):
        parser.add_argument(name, type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--receipts", type=Path, default=PUBLICATION / "strassen")
    mode.add_argument("--search", type=Path, help="use SciPy to propose new certificates")
    parser.add_argument("--a4", type=Path, help="also check historical score-629 labels from A4_RUN")
    args = parser.parse_args()
    proofs, summary, history = pilot(args)
    tables = [("counts", SUMMARY, summary)]
    if args.a4:
        tables.append(("labels", LABELS, history))
    if args.search:
        args.search.mkdir()
        for name, fields, rows in [("transfer", FIELDS, proofs), *tables]:
            with (args.search / f"d10-{name}.tsv").open("x", newline="") as stream:
                writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
                writer.writerow(fields)
                writer.writerows(rows)
    else:
        for name, fields, rows in tables:
            saved = records(args.receipts / f"d10-{name}.tsv", fields)
            for r, row in zip(saved, rows, strict=True):
                compare(r, dict(zip(fields, map(str, row))), name)
    print(f"{len(proofs)} certificates, {len(BOXES)} boxes, "
          f"{sum(r[3] != 'primal' for r in proofs)} strict prices")


if __name__ == "__main__":
    main()
