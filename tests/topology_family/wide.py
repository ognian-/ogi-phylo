#!/usr/bin/env python3
"""Replay conditional hierarchy bounds, including unchosen split questions.

Run python3 -B tests/topology_family/wide.py R21_ARCHIVE A7_RUN A8_RUN
[--case d10] [--output DIR]. This checks each conditional proof against
the original observations and A7 premises. questions.py independently
checks the menu, ranking, family masses and selection.

The report compares each root's exact rational bound with A7. Chosen
branches are those materialized as children. Questions tried at a root
already excluded by its own bound count as unchosen on both sides.
"""

import argparse
import json
from collections import Counter, defaultdict
from fractions import Fraction
from functools import lru_cache
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from adaptive import HierarchyPricing, local, premises, price
from grammar import PUBLICATION
from independent import hierarchy
from joint import bridge, read
from optimal import check
from pairs import PRICE_FIELDS
from profiles import CASES, compare, masks, project
from projections import ADAPTIVE
from questions import FAMILIES, QUESTIONS, records
from target import incompatible, number


@lru_cache(maxsize=8192)
def responses(children, bans):
    """Reuse the local Fitch step across questions sharing the same children.

    Each child transmits an array of minimizing base masks in representative
    site order. All bans here are in local child coordinates.
    """
    pairs = [local(states, bans) for states in zip(*children)]
    costs, roots = zip(*pairs)
    return bytes(costs), bytes(roots)


class WidePricing(HierarchyPricing):
    triangles = True

    def condition(self, columns, parts, banned):
        if self.parts is None:
            self.original = self.initial
            self.columns = columns
            self.sites = tuple(self.groups)
            vectors = [bytes(columns[s - 1]) for s in self.sites]
            observed = zip(*vectors)
            self.reference = next(observed)
            self.baseline = [1 - len(set(col)) for col in vectors]
            self.tips = {1 << i: bytes(row) for i, row in enumerate(observed)}
            # A common permutation of letters (including at the fixed
            # ancestor) preserves excess on every tree. Pricing.groups
            # was reconstructed from partitions over tips and ancestor.
            self.pool = {s: (s, 1) for s in range(1, len(columns) + 1)}
            for representative, group in self.groups.items():
                for s in group:
                    self.pool[s] = representative, len(group)
            self.pooled = self.pool
        self.parts, self.bans = parts, project(parts, banned)
        states = self.tips.copy()
        costs = [self.baseline]
        for mask, children in parts.items():
            bans = frozenset(self.bans[mask]) if len(children) <= 6 else frozenset()
            inside, states[mask] = responses(tuple(states[c] for c in children), bans)
            costs.append(inside)
        costs.append([int(not x & y) for x, y in zip(states[max(parts)], self.reference)])
        self.singletons = dict(zip(self.sites, map(sum, zip(*costs))))
        self.initial = {s: max(v, self.singletons[s]) for s, v in self.original.items()}
        self.pairs = {}

    def grid_triangle(self, sites, floors, perfect):
        check(self.triangles and self.parts is not None and len(sites) == 3
              and self.groups.keys() >= set(sites),
              "invalid grid triangle")
        for a, b in combinations(sites, 2):
            x, y = self.patterns[a], self.patterns[b]
            check(incompatible(x, y), "grid edge lacks incidence cycle")
            bound = max(bridge(x, y, self.patterns.get(q)) for q in perfect | {0})
            check(bound > floors[a] + floors[b], "grid edge admits both minima")
        # At most one of three integral effective floors can be attained.
        return sum(floors[s] for s in sites) + 2


def price_rows(path):
    for row in records(path, PRICE_FIELDS):
        yield [row[k] for k in PRICE_FIELDS]


def bound(raw):
    """Order explicit contradictions above all finite lower bounds."""
    if raw[-1].startswith("!"):
        return True, Fraction(0)
    a, b, x, y = map(number, raw[5:9])
    return False, max(Fraction(a, b), Fraction(x, y))


def aggregate(rows):
    """Compare exact bounds on the same roots, weighting each root once."""
    result = {}
    for mode in ("A7", "triangles", "pooled", "wide"):
        stats = Counter()
        numerator = Fraction(0)
        removed = 0
        for mass, variants in rows:
            before, was = variants["A7"]
            current, rejected = variants[mode]
            stats["stronger" if current > before else "weaker" if current < before else "equal"] += 1
            if current[0]:
                stats["infinite"] += 1
            else:
                numerator += current[1]
            stats["rejected"] += rejected
            stats["new"] += rejected and not was
            stats["lost"] += was and not rejected
            if rejected:
                removed += mass
        finite = len(rows) - stats["infinite"]
        result[mode] = {k: stats[k] for k in ("stronger", "weaker", "equal", "rejected",
                                              "new", "lost", "infinite")}
        result[mode].update(rejected_mass=str(removed),
                            mean_finite_bound=str(numerator / finite) if finite else None)
    return result


def prior_roots(folder, partitioned):
    pins = {}
    for line in (PUBLICATION / "benchmark-a7-b7.sha256").read_text().splitlines():
        digest, name = line.split()
        pins[name] = digest
    for name in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv",
                 "adaptive.tsv", "bounds.tsv"):
        check(sha256((folder / name).read_bytes()).hexdigest() == pins[f"{folder.name}/{name}"],
              f"foreign A7 {name}")
    roots = {}
    for node, raw in zip(records(folder / "adaptive.tsv", ADAPTIVE),
                         price_rows(folder / "bounds.tsv"), strict=True):
        if node["status"] == "open" or (partitioned and node["status"] == "rejected"):
            roots[number(node["node"])] = node, raw
    return roots


class Audit:
    def __init__(self, archive, prior, current, case):
        self.report, self.columns, self.pricing, self.perfect, self.positive, self.candidates = premises(
            archive, prior, prior, case, case == "d10", WidePricing)
        self.n = self.report["leaves"]
        self.full = (1 << self.n) - 1
        self.streams = {mode: price_rows(current / f"{mode}.tsv")
                        for mode in ("wide", "triangles", "pooled")}
        self.stats = Counter()

    def verify(self, mode, need, ban, category):
        """Reconstruct every price without using the rejection flag as input."""
        raw = next(self.streams[mode], None)
        check(raw is not None, f"missing {mode} price")
        p = self.pricing
        p.pooled = None if mode == "triangles" else p.pool
        p.triangles = mode != "pooled"
        rejected = price(iter([raw]), p, self.perfect, self.positive, self.candidates, need, ban)
        self.stats["pricing_work"] += number(raw[-2]) + raw[-1].count("=")
        self.stats[f"{mode}_grid_terms"] += raw[-1].count("g")
        if mode == "wide":
            self.stats["proofs"] += 1
            self.stats[category] += 1
            self.stats[f"{category}_rejected"] += rejected
        return bound(raw), rejected

    def mask(self, question):
        """Reconstruct the proposed clade from the non-reference letters.

        This does not assign the whole multistate site zero excess. Only a
        binary clade matching an unresolved representative can fix its price.
        """
        s, states = number(question["site"]), number(question["states"])
        check(s in self.pricing.groups, "unknown question representative")
        col = self.columns[s - 1]
        check(states and not states & col[0] and not states & ~sum(set(col)), "unknown derived states")
        mask = sum(1 << i for i, allele in enumerate(col[1:]) if allele & states)
        check(1 < mask.bit_count() < self.n and question["mask"] == f"{mask:x}",
              "wrong question support")
        return mask

    def family(self, row, seed, parent, branch, need, ban, proof, rejected):
        self.stats["nodes"] += 1
        compare(row, dict(node=str(self.stats["nodes"]), seed=str(seed), parent=str(parent),
                          branch=branch, proof=str(proof), rejected=str(int(rejected))),
                "family proof reference")
        check(masks(row["required"], self.n) | {self.full} == need and
              masks(row["forbidden"], self.n) == ban, "wrong family hierarchy")
        status = row["status"]
        check(status in ("open", "split", "rejected") and (status == "rejected") == rejected,
              "family disposition disagrees with bound")
        check(branch == "root" or status != "split", "unexpected second split")
        self.stats[status] += 1
        if status == "open":
            self.stats["residual"] += int(row["mass"])

    def seed(self, seed, old, families, queries):
        node, previous = old
        need = masks(node["required"], self.n) | {self.full}
        ban = masks(node["forbidden"], self.n)
        self.pricing.condition(self.columns, hierarchy(self.n, sorted(need)), ban)
        variants = {"A7": (bound(previous), bool(number(previous[9])))}
        for mode in self.streams:
            variants[mode] = self.verify(mode, need, ban, "roots")
        rejected = variants["wide"][1]
        root = next(families)
        self.family(root, seed, 0, "root", need, ban, self.stats["proofs"], rejected)
        check(root["mass"] == node["mass"], "changed root mass")
        parent = self.stats["nodes"]
        chosen = []
        seen = set()
        for question in queries:
            mask = self.mask(question)
            check(mask not in need | ban | seen, "repeated or already fixed question")
            seen.add(mask)
            selected = question["priced"] == "1" and not rejected
            for side, r, f in (("yes", need | {mask}, ban), ("no", need, ban | {mask})):
                self.pricing.condition(self.columns, hierarchy(self.n, sorted(r)), f)
                _, excluded = self.verify("wide", r, f, "chosen" if selected else "unchosen")
                proof = self.stats["proofs"]
                check(number(question[f"{side}_proof"]) == proof and
                      number(question[f"{side}_rejected"]) == excluded, "wrong child price or decision")
                if selected:
                    chosen.append((side, r, f, proof, excluded, question[f"{side}_mass"]))
        split = bool(queries) and not rejected
        check((root["status"] == "split") == split and len(chosen) == 2 * split,
              "missing or extra priced winner")
        for side, r, f, proof, excluded, mass in chosen:
            child = next(families)
            self.family(child, seed, parent, side, r, f, proof, excluded)
            check(child["mass"] == mass, "selected child mass changed")
        return int(node["mass"]), variants


def audit(archive, prior, current, case):
    folder = "target-d10" if case == "d10" else f"plan-{case}"
    prior, current = prior / folder, current / folder
    summary = read(current / "extension.json")
    partitioned = summary["partitioned"]
    check(type(partitioned) is bool, "invalid terminal mode")
    seeds = prior_roots(prior, partitioned)
    checker = Audit(archive, prior, current, case)
    questions = defaultdict(list)
    for row in records(current / "questions.tsv", QUESTIONS):
        seed = number(row["seed"])
        check(seed in seeds, "question on unknown family")
        questions[seed].append(row)
    families = records(current / "families.tsv", FAMILIES)
    results = [checker.seed(seed, node, families, questions[seed]) for seed, node in seeds.items()]
    check(next(families, None) is None, "extra family")
    for mode, stream in checker.streams.items():
        check(next(stream, None) is None, f"extra {mode} price")

    stats = checker.stats
    candidates = sum(map(len, questions.values()))
    digest = sha256((prior / "RESULT.json").read_bytes() + (prior / "adaptive.tsv").read_bytes())
    expected = dict(schema="larch3.extension.v1", source_sha256=checker.report["source_sha256"],
                    ceiling=checker.pricing.target, conditional=case == "d10",
                    premise_sha256=digest.hexdigest(), candidates=candidates,
                    splits=stats["split"], residual=str(stats["residual"]))
    for key in ("pricing_work", "roots", "proofs", "nodes", "open", "rejected"):
        expected[key] = stats[key]
    compare(summary, expected, "extension")
    report = dict(case=case, target=checker.pricing.target, roots=stats["roots"],
                  questions=candidates, proofs=stats["proofs"], pricing_work=stats["pricing_work"],
                  residual=str(stats["residual"]), root_bounds=aggregate(results))
    for label in ("roots_rejected", "chosen", "chosen_rejected", "unchosen", "unchosen_rejected",
                  "wide_grid_terms", "triangles_grid_terms"):
        report[label] = stats[label]
    print(f"{case} {stats['proofs']} prices and {2 * len(seeds)} controls, "
          f"{stats['roots_rejected']} of {len(seeds)} roots rejected, "
          f"{stats['unchosen_rejected']} of {stats['unchosen']} unchosen branches rejected")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path, help="write wide-CASE.json for each audited case")
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        report = audit(args.archive, args.prior, args.current, case)
        if args.output:
            args.output.mkdir(parents=True, exist_ok=True)
            path = args.output / f"wide-{case}.json"
            path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")


if __name__ == "__main__":
    main()
