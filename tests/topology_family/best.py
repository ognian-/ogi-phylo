#!/usr/bin/env python3
"""Verify strongest A9 prices and the arithmetic of four-way mode selection.

Run python3 -B tests/topology_family/best.py R21_ARCHIVE A7_RUN A9_RUN
[--case d2] [--output DIR]. Each winning proof is checked against the
literal observations, the pinned A7 plan and the proposed clade decisions.
The other modes supply scalar comparisons only. Their witnesses are not
stored. The A7 witness gives an additional check of mode 0 at each seed.
Use propagate.py alongside this audit for question coverage and deduction.
"""

import argparse
import json
from collections import Counter
from fractions import Fraction
from pathlib import Path

from adaptive import premises, price
from independent import hierarchy
from intersections import residual
from joint import read
from optimal import check
from pairs import crosses
from profiles import CASES, compare, masks
from propagate import CROSS, DEDUCTIONS, ROUNDS, records
from questions import families
from target import number
from wide import WidePricing, price_rows, prior_roots


VARIANTS = "proof winner n0 d0 n1 d1 n2 d2 n3 d3 work".split()
COMMON = "site states binary mask required forbidden".split()
MODES = ("base", "pooled", "triangles", "combined")


def ratio(pair):
    """Sort a contradiction strictly above all finite bounds."""
    n, d = pair
    if not d:
        check(n == 0, "invalid infinite price")
        return True, Fraction(0)
    return False, Fraction(n, d)


def literal(raw):
    """Return the unreduced winning pair. Ties use the direct bound."""
    if raw[-1].startswith("!"):
        return 0, 0
    direct = tuple(map(number, raw[5:7]))
    packed = tuple(map(number, raw[7:9]))
    check(direct[1] and packed[1], "missing finite price denominator")
    return max(direct, packed, key=ratio)


def select(row, raw, ordinal):
    check(row["proof"] == str(ordinal), "variant proofs out of order")
    pairs = [(number(row[f"n{i}"]), number(row[f"d{i}"])) for i in range(4)]
    values = list(map(ratio, pairs))
    # Python's max returns the first matching index, even for unreduced ties.
    winner = max(range(4), key=values.__getitem__)
    check(row["winner"] == str(winner), f"wrong winning mode at proof {ordinal}")
    check(literal(raw) == pairs[winner], f"wrong winning fraction at proof {ordinal}")
    if raw[-1].startswith("!"):
        check(all(pair == (0, 0) for pair in pairs), "mode-dependent structural contradiction")
    else:
        direct = tuple(map(number, raw[5:7]))
        check(all(not value[0] and (value > ratio(direct) or pair == direct)
                  for value, pair in zip(values, pairs)), "variant inconsistent with direct price")
    work = number(raw[-2]) + raw[-1].count("=")
    check(number(row["work"]) == work, "incorrect price work including sparse terms")
    return winner, values, work


class Summary:
    def __init__(self):
        self.winners = Counter()
        self.rejections = Counter()
        self.proofs = self.rejected = self.ties = self.work = 0

    def add(self, winner, values, work, rejected, ceiling):
        self.winners[winner] += 1
        self.ties += values.count(values[winner]) > 1
        self.work += work
        self.proofs += 1
        self.rejected += rejected
        for i, (infinite, amount) in enumerate(values):
            self.rejections[i] += infinite or amount > ceiling

    def report(self):
        return dict(proofs=self.proofs, rejected=self.rejected, ties=self.ties, work=self.work,
                    winners={mode: self.winners[i] for i, mode in enumerate(MODES)},
                    mode_rejections={mode: self.rejections[i] for i, mode in enumerate(MODES)},
                    extra_rejections={mode: self.rejected - self.rejections[i]
                                      for i, mode in enumerate(MODES)})


class Audit:
    def __init__(self, archive, prior, current, case):
        self.plan, self.columns, self.pricing, self.perfect, self.positive, self.candidates = premises(
            archive, prior, prior, case, case == "d10", WidePricing)
        self.n = self.plan["leaves"]
        self.full = (1 << self.n) - 1
        self.rows = price_rows(current / "best.tsv")
        self.variants = records(current / "variants.tsv", VARIANTS)
        self.total = Summary()
        self.stages = {k: Summary() for k in ("round", "single", "pair", "global")}

    def verify(self, kind, need, ban, proof, excluded, baseline=None):
        ordinal = self.total.proofs + 1
        check(proof == str(ordinal), f"expected {kind} proof {ordinal}")
        raw, row = next(self.rows, None), next(self.variants, None)
        check(raw is not None and row is not None, f"missing proof {ordinal}")
        winner, values, work = select(row, raw, ordinal)
        if baseline is not None:
            check((number(row["n0"]), number(row["d0"])) == literal(baseline),
                  "base price differs from pinned A7 seed")
        p = self.pricing
        p.condition(self.columns, hierarchy(self.n, sorted(need)), ban)
        p.pooled = p.pool if winner & 1 else None
        p.triangles = bool(winner & 2)
        rejected = price(iter([raw]), p, self.perfect, self.positive, self.candidates, need, ban)
        check(excluded is None or rejected == excluded, f"incorrect {kind} decision at proof {ordinal}")
        self.total.add(winner, values, work, rejected, p.target)
        self.stages[kind].add(winner, values, work, rejected, p.target)
        return literal(raw), rejected

    def finish(self):
        check(next(self.rows, None) is None and next(self.variants, None) is None,
              "unreferenced price or mode comparison")


class Table:
    """Consume only rows belonging to the current round, in file order."""

    def __init__(self, path, fields):
        self.rows = records(path, fields)
        self.pending = next(self.rows, None)

    def take(self, index):
        while self.pending is not None:
            current = number(self.pending["round"])
            check(current >= index, "out-of-order question or crossing")
            if current > index:
                return
            yield self.pending
            self.pending = next(self.rows, None)


def support(record, menu):
    key = number(record["site"]), number(record["states"])
    check(key in menu, "unknown question coordinate or state subset")
    q = menu[key]
    compare(record, dict(binary=str(int(q.binary)), mask=f"{q.mask:x}"), "question")
    return q.mask


def verify_singles(audit, need, ban, rows, menu):
    supports = []
    for i, row in enumerate(rows, 1):
        mask = support(row, menu)
        check(row["index"] == str(i) and mask not in supports and mask not in need | ban,
              "wrong question index or duplicate support")
        supports.append(mask)
        audit.verify("single", need | {mask}, ban, row["yes_proof"], number(row["yes_rejected"]))
        audit.verify("single", need, ban | {mask}, row["no_proof"], number(row["no_rejected"]))
    return supports


def verify_pairs(audit, need, ban, rows, supports):
    count = 0
    for row in rows:
        first, second = number(row["first"]), number(row["second"])
        check(1 <= first < second <= len(supports), "invalid pair indices")
        x, y = supports[first - 1], supports[second - 1]
        rejected = number(row["rejected"])
        check(rejected < 16, "invalid rejection mask")
        count += 1
        for bit, code in enumerate(("yy", "yn", "ny", "nn")):
            proof = row[f"{code}_proof"]
            cut = bool(rejected & (1 << bit))
            if row[f"{code}_mass"] == "0":
                check(proof == "0" and not cut, "zero-mass pair assigned a price or rejection")
                continue
            yes = {m for m, label in zip((x, y), code) if label == "y"}
            audit.verify("pair", need | yes, ban | ({x, y} - yes), proof, cut)
    return count


def common_price(audit, prior, current, menu):
    """Price a hierarchy shared by all survivors, independently of any seed."""
    need = {int(line.split()[1], 16) for line in (prior / "hierarchy.tsv").read_text().splitlines()}
    ban = set()
    for line in (prior / "binary.tsv").read_text().splitlines():
        kind, _, token = line.split()
        check(kind in ("required", "forbidden"), "invalid initial commitment")
        (need if kind == "required" else ban).add(int(token, 16))

    # A decision is asked only when both sides are possible at the base.
    total = residual(audit.n, need, ban)
    check(total == int(audit.plan["residual_refinements"]), "wrong common premise")
    before = len(need), len(ban)
    available = set()
    for q in menu.values():
        m = q.mask
        if m not in need | ban and not any(crosses(m, x) for x in need):
            if 0 < residual(audit.n, need | {m}, ban) < total:
                available.add(m)
    for row in records(current / "common.tsv", COMMON):
        mask = support(row, menu)
        check(mask in available, "unexpected or repeated common decision")
        available.remove(mask)
        yes, no = number(row["required"]), number(row["forbidden"])
        check(yes + no <= 1, "invalid common flags")
        if yes:
            need.add(mask)
        if no:
            ban.add(mask)
    check(not available, "incomplete common decision table")
    ordinal = audit.total.proofs + 1
    (n, d), rejected = audit.verify("global", need, ban, str(ordinal), None)
    mass = residual(audit.n, need, ban)
    check(mass > 0, "empty common family")
    return dict(proof=ordinal, numerator=n, denominator=d, rejected=rejected,
                required=len(need) - before[0], forbidden=len(ban) - before[1], mass=str(mass))


def check_run(archive, prior, current, case):
    folder = "target-d10" if case == "d10" else f"plan-{case}"
    before, after = prior / folder, current / folder
    summary = read(after / "propagation.json")
    partitioned = summary["partitioned"]
    check(type(partitioned) is bool, "invalid terminal mode")
    _, _, _, options, digest = families(archive, prior, case, partitioned)
    menu = {(q.site, q.states): q for q in options}
    seeds = prior_roots(before, partitioned)
    audit = Audit(archive, before, after, case)
    singles = Table(after / "deductions.tsv", DEDUCTIONS)
    pairs = Table(after / "cross.tsv", CROSS)
    rounds = questions = crossings = live = 0
    visited = set()
    last, previous = None, 0
    continuing = False
    for rounds, row in enumerate(records(after / "rounds.tsv", ROUNDS), 1):
        check(row["round"] == str(rounds), "incorrect round number")
        seed, step = number(row["seed"]), number(row["step"])
        check(seed in seeds, "unknown A7 seed")
        need = masks(row["required"], audit.n) | {audit.full}
        ban = masks(row["forbidden"], audit.n)
        baseline = None
        if not continuing:
            check(step == 1 and seed not in visited, "missing or repeated initial price")
            visited.add(seed)
            node, baseline = seeds[seed]
            check(masks(node["required"], audit.n) | {audit.full} == need and
                  masks(node["forbidden"], audit.n) == ban, "wrong initial hierarchy")
        else:
            check(seed == last and step == previous + 1, "invalid continuation")
        last, previous = seed, step
        audit.verify("round", need, ban, row["proof"], number(row["rejected"]), baseline)
        supports = verify_singles(audit, need, ban, singles.take(rounds), menu)
        questions += len(supports)
        crossings += verify_pairs(audit, need, ban, pairs.take(rounds), supports)
        check(row["status"] in ("reduce", "fixed", "carried", "closed", "rejected"),
              "unknown pricing status")
        continuing = row["status"] == "reduce"
        live += row["status"] in ("fixed", "carried")

    check(not continuing and visited == seeds.keys(), "missing seed or continuation proof")
    check(singles.pending is None and pairs.pending is None, "rows beyond final round")
    common = common_price(audit, before, after, menu) if live else None
    audit.finish()
    expected = dict(schema="larch3.propagation.v1", source_sha256=audit.plan["source_sha256"],
                    premise_sha256=digest, ceiling=audit.pricing.target, conditional=case == "d10",
                    roots=len(seeds), open=live, excluded=len(seeds) - live,
                    rounds=rounds, questions=questions, pairs=crossings,
                    proofs=audit.total.proofs, pricing_work=audit.total.work)
    if common:
        for field in ("required", "forbidden", "mass", "rejected"):
            expected[f"common_{field}"] = common[field]
        check(int(summary["residual"]) <= int(common["mass"]), "common family lost survivors")
        check(type(summary["common_work"]) is int and summary["common_work"] > 0,
              "missing common-clade work")
    else:
        check(not any(k.startswith("common_") for k in summary), "common price on empty census")
        check(next(records(after / "common.tsv", COMMON), None) is None, "surplus common decision")
    compare(summary, expected, "propagation")
    return dict(case=case, target=audit.pricing.target, total=audit.total.report(),
                stages={stage: counts.report() for stage, counts in audit.stages.items()},
                common=common)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--output", type=Path, help="write best-CASE.json for each audited case")
    args = parser.parse_args()
    for case in [args.case] if args.case else CASES:
        report = check_run(args.archive, args.prior, args.current, case)
        total = report["total"]
        print(f"{case} {total['proofs']} prices, {total['rejected']} rejected, "
              f"{total['ties']} tied maxima, {total['work']} work")
        if args.output:
            args.output.mkdir(parents=True, exist_ok=True)
            data = json.dumps(report, indent=2, sort_keys=True) + "\n"
            (args.output / f"best-{case}.json").write_text(data)


if __name__ == "__main__":
    main()
