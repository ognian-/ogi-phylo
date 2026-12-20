#!/usr/bin/env python3
"""Replay conditional branch propagation from an independently checked plan.

Run python3 -B tests/topology_family/joint.py R21_ARCHIVE A4_RUN A5_RUN
[--case d10]. Both runs contain target-d10 and plan-d7, plan-d8 or plan-d5.
Optional --case d2 and --case d6 take their priors from A5_RUN/plans.
Use repack_native.py and target.py first for the A4 premises. This check
reconstructs the R21 prices, projections and exact rational certificates.
For d7 and d8 it also rescores every A4 optimal derivation. The binary
refinement count is calculated even for plans without --residual.
"""

import argparse
import csv
import json
from collections import Counter, defaultdict
from fractions import Fraction
from functools import cache
from hashlib import sha256
from itertools import combinations, product
from math import prod
from pathlib import Path

from independent import dataset, hierarchy, replay
from optimal import check, expand
from repack import unique
from residuals import reprice, soft_excess
from target import incompatible, number


FIELDS = ("record round site states weight target base direct_n direct_d packed_n packed_d "
          "rejected tested perfect positive work packing").split()


def read(path):
    return json.loads(path.read_bytes(), object_pairs_hook=unique)


def records(path):
    with path.open() as stream:
        lines = csv.reader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(next(lines, None) == FIELDS, "wrong joint header")
        for raw in lines:
            check(len(raw) == len(FIELDS), "wrong joint width")
            yield dict(zip(FIELDS, [raw[0], *map(number, raw[1:-1]), raw[-1]]))


def binary(pattern):
    return next(x for x in pattern if not x & 1) >> 1


@cache
def grid(cells):
    """Cost to span row/column coordinates with single-coordinate changes."""
    parts = []
    for cell in cells:
        # A cell is an edge between its row and its column. One hidden
        # cell can join at most two connected components.
        touching = [part for part in parts if part & cell]
        parts = [part for part in parts if not part & cell]
        parts.append(cell.union(*touching))
    return len(cells) + len(parts) - 2


@cache
def connect(cells, groups):
    """Minimize over trees on the perfect states by recursive subtree splits.

    On each bridge a subdivision can realize the change of perfect state
    with the other two labels unchanged. Charge the corresponding grid
    cell to both incident components. The rooted tree search chooses the
    child containing the first remaining state and its bridge at each step.
    """
    @cache
    def subtree(root, rest):
        if not rest:
            return grid(root)
        first, *others = sorted(rest)
        # Spanning the full grid costs at most len(cells)-1 per color.
        value = len(cells) * (1 + len(rest))
        for size in range(len(others) + 1):
            for subset in combinations(others, size):
                child = frozenset((first, *subset))
                for cell in cells:
                    value = min(value, below(cell, child) + subtree(root | {cell}, rest - child))
        return value

    @cache
    def below(cell, colors):
        return min(subtree(groups[k] | {cell}, colors - {k}) for k in colors)

    return subtree(groups[0], frozenset(range(1, len(groups))))


@cache
def bridge(x, y, perfect):
    # Row and column indices occupy disjoint alphabets. Include even
    # unobserved combinations as possible bridge assignments.
    table = {frozenset((i, j + 4)): x[i] & y[j] for i, j in product(range(len(x)), range(len(y)))}
    if perfect:
        classes = tuple(frozenset(k for k, v in table.items() if v & z) for z in perfect)
        length = connect(tuple(table), classes)
    else:
        length = grid(frozenset(k for k, v in table.items() if v))
    return max(1, length - (len(x) + len(y) - 2))


@cache
def resolutions(n):
    return prod(range(3, 2 * n - 1, 2))


def allowed(size, banned):
    """Count resolutions on immediate children avoiding the local masks.

    In inclusion-exclusion, a selected mask removes all but one of its
    children from the outer tree. Track this reduction as the polynomial
    degree. A largest selected mask can only contain or be disjoint from
    the others. Its interior therefore gets its own resolution count.
    """
    @cache
    def polynomial(masks):
        if not masks:
            return ((0, 1),)
        largest = max(masks, key=int.bit_count)
        connected = {largest}
        union = largest
        while True:
            adjacent = {m for m in masks - connected if m & union}
            if not adjacent:
                break
            for m in adjacent:
                union |= m
            connected.update(adjacent)

        if len(connected) < len(masks):
            result = Counter()
            for a, x in polynomial(frozenset(connected)):
                for b, y in polynomial(masks - connected):
                    result[a + b] += x * y
        else:
            rest = masks - {largest}
            result = Counter(dict(polynomial(rest)))
            inner = frozenset(m for m in rest if m & largest == m)
            outer = frozenset(m for m in rest if not m & largest)
            width = largest.bit_count()
            inside = evaluate(width, inner)
            for degree, coefficient in polynomial(outer):
                result[degree + width - 1] -= coefficient * inside
        return tuple((d, x) for d, x in result.items() if x)

    def evaluate(n, masks):
        return sum(x * resolutions(n - d) for d, x in polynomial(masks))

    count = evaluate(size, frozenset(banned))
    check(0 <= count <= resolutions(size), "invalid local residual count")
    return count


def refinements(masks, patterns, perfect, positive, expected):
    """Calculate exact counts subject to the binary commitments alone."""
    need = {binary(patterns[s]) for s in perfect if len(patterns[s]) == 2}
    ban = {binary(patterns[s]) for s in positive if len(patterns[s]) == 2}
    n = masks[-1].bit_count()
    before = hierarchy(n, masks)
    after = hierarchy(n, sorted(set(masks) | need))
    total = prod(resolutions(len(parts)) for parts in before.values())
    check(str(total) == expected, "wrong unconditioned refinement count")
    local = defaultdict(set)
    for mask in ban:
        region = min(m for m in after if m & mask == mask)
        children = after[region]
        # A partial child would cross a required clade, so the forbidden
        # mask cannot occur even without imposing this particular ban.
        if sum(c for c in children if c & mask) == mask:
            units = sum(1 << i for i, c in enumerate(children) if c & mask)
            local[region].add(units)
    left = prod(allowed(len(parts), local[m]) for m, parts in after.items())
    check(0 <= left <= total, "impossible refinement count")
    print(f"Binary clades required {len(masks) - 1} + {len(need)}, forbidden {len(ban)}, "
          f"maximum arity {max(map(len, before.values()))} to {max(map(len, after.values()))}")
    share = float(Fraction(100 * left, total))
    print(f"Binary conditions retain {left} refinements ({share:.12g}%)")
    return left


def binary_table(patterns, perfect, positive):
    rows = []
    for site in sorted(perfect | positive):
        if len(patterns[site]) == 2:
            kind = "required" if site in perfect else "forbidden"
            rows.append(f"{kind}\t{site}\t{binary(patterns[site]):x}\n")
    return "".join(rows).encode("ascii")


def winners(path, report, masks, columns, groups, perfect, positive):
    """Keep all Fitch profiles and multiplicities over correlated child choices."""
    dag = read(path)
    check(dag["complete"] is True and dag["minimum_changes"] == report["upper"], "wrong family")
    for key in ("source_sha256", "observations_sha256", "reference_sha256", "mask_order"):
        check(report[key] == dag[key], f"foreign optimal DAG {key}")
    names = dag["mask_order"]
    count = int(dag["represented_trees"])
    check(len(names) < 256 and 0 < count <= 100000, "oversized control")
    trees = expand(dag, names, count)
    required = set(masks)
    check(len(trees) == count and all(required.issubset(t) for t in trees), "wrong optimal trees")
    del trees

    # One byte per variable site for each state set and each change count.
    # A subtree on k tips has at most k-1 Fitch changes at any site. The
    # final reference edge adds at most one, so no addition carries.
    sites = [s for s, col in enumerate(columns, 1) if len(set(col)) > 1]
    high = int.from_bytes(b"\x80" * len(sites), "little")
    tips = [int.from_bytes(bytes(columns[s - 1][i] for s in sites), "little")
            for i in range(len(names) + 1)]
    nodes = []
    for node in dag["nodes"]:
        if "taxon" in node:
            nodes.append(Counter({(tips[names.index(node["taxon"]) + 1], 0): 1}))
            continue
        profiles = Counter()
        for a, b in node["choices"]:
            for (x, u), left in nodes[a].items():
                for (y, v), right in nodes[b].items():
                    common = x & y
                    changes = ((high - common) & high) >> 7
                    states = common | ((x | y) & (changes * 15))
                    profiles[states, u + v + changes] += left * right
        nodes.append(profiles)

    check(sum(nodes[-1].values()) == count, "lost optimal derivations")
    paid_sites = {s: q in positive for q in perfect | positive for s in groups[q]}
    for states, cost in nodes[-1]:
        cost += ((high - (states & tips[0])) & high) >> 7
        scores = dict(zip(sites, cost.to_bytes(len(sites), "little")))
        check(sum(scores.values()) == report["upper"], "nonoptimal derivation")
        for s, paid in paid_sites.items():
            excess = scores[s] + 1 - len(set(columns[s - 1]))
            check(excess >= 0 and bool(excess) == paid, f"excluded optimum at site {s}")
    print(f"Rescored all {count} named winners and checked every commitment")


class Pricing:
    # Earlier certificates charge the budget of each coordinate separately.
    # A conditional pricing audit may prove identities between coordinates.
    pooled = None

    def __init__(self, report, witness, columns, parts):
        proof = (witness.parent / "certificate/proof.txt").read_bytes()
        header, rows = replay.receipt(proof.decode())
        check(sha256(proof).hexdigest() == report["certificate"]["proof_sha256"], "foreign proof")
        check(witness.read_bytes() == (witness.parent / "certificate/source.pb").read_bytes() and
              sha256(witness.read_bytes()).hexdigest() == report["source_sha256"], "foreign witness")
        replay.parse_tree(replay.native(witness), source_digest=header["source_sha256"], literal=True)
        for key in ("reference_sha256", "observations_sha256", "leaves", "sites"):
            check(header[key] == report[key], f"foreign score proof {key}")
        self.target = report.get("conditional_upper", report["upper"])
        check(header["lower_bound"] == self.target and header["upper_bound"] == report["upper"],
              "foreign R21 bounds")
        basis = {k.removeprefix("topology_certify_"): v for k, v in rows.items()}
        self.num, self.den, self.prices, self.selected = reprice(basis, columns, header)
        check(len(self.selected) == report["slack_rows"], "wrong selected rows")
        self.supports = [{s for s, c in body.items() if c} for body, rhs, _ in self.selected if rhs > 0]
        self.distinct = sum(len(set(col)) - 1 for col in columns)
        grouped = defaultdict(list)
        for s, col in enumerate(columns, 1):
            if sum(k > 1 for k in Counter(col).values()) < 2:
                continue
            pattern = tuple(sorted(sum(1 << i for i, x in enumerate(col) if x == allele)
                                   for allele in set(col)))
            grouped[pattern].append(s)
        self.groups = {sites[0]: sites for sites in grouped.values()}
        self.patterns = {sites[0]: p for p, sites in grouped.items()}
        self.initial = {s: soft_excess(columns[s - 1], parts) for s in self.groups}
        self.fixed = {s for s, p in self.patterns.items() if len(p) == 2 and binary(p) in parts}
        self.active = {s for s in self.groups if s not in self.fixed and not self.initial[s]}
        check(len(self.active) == report["rounds"][-1]["active"], "different unresolved partitions")

    @cache
    def single(self, s, t):
        x, y = self.patterns[s], self.patterns[t]
        return bridge(x, y, None) if incompatible(x, y) else 0

    def hierarchy_row(self, sites):
        check(False, "hierarchy packing outside an adaptive partition")

    def grid_triangle(self, sites, floors, perfect):
        check(False, "grid triangle outside a wide partition")

    def packed(self, row, floors, perfect, merged=None):
        zero = {s for q in self.fixed | perfect for s in self.groups[q]}
        scale, text = row["packed_d"], row["packing"]

        def reduced(index):
            check(index < len(self.selected), "unknown selected row")
            body, rhs, _ = self.selected[index]
            return {s: c for s, c in body.items() if c and s not in zero}, rhs

        if text.startswith("!"):
            body, rhs = reduced(number(text[1:]))
            check(not body and rhs > 0 and scale == row["packed_n"] == 0, "false empty-row conflict")
            return True

        check(scale > 0, "missing repacking denominator")
        check(not any(body <= zero for body in self.supports), "missed empty-row conflict")
        value = row["base"] * scale
        spent, used = Counter(), set()
        for term in (text.split(",") if text else ()):
            key, raw = term.split("=")
            mass = number(raw)
            check(mass > 0 and (self.pooled is not None or mass <= scale), "invalid repacking mass")
            if key.startswith(("h", "g")):
                sites = tuple(sorted(map(number, key[1:].split("+"))))
                check(len(sites) >= 2 and len(set(sites)) == len(sites)
                      and zero.isdisjoint(sites), "invalid hierarchy row")
                body = dict.fromkeys(sites, 1)
                rhs = (self.hierarchy_row(sites) if key[0] == "h"
                       else self.grid_triangle(sites, floors, perfect))
                index = (key[0], *sites)
            elif "+" in key:
                a, b = sorted(map(number, key.split("+")))
                check(a != b and a in self.groups and b in self.groups and a not in zero and b not in zero,
                      "invalid projected pair")
                x, y = self.patterns[a], self.patterns[b]
                check(incompatible(x, y), "projected pair lacks incidence cycle")
                body = {a: 1, b: 1}
                rhs = max(bridge(x, y, self.patterns.get(q)) for q in perfect | {0})
                if merged:
                    rhs = max(rhs, bridge(x, y, merged))
                index = (a, b)
            else:
                index = number(key)
                body, rhs = reduced(index)
            check(index not in used and body, "duplicate term or empty repacked row")
            used.add(index)
            for s, c in body.items():
                account, copies = self.pooled[s] if self.pooled is not None else (s, 1)
                spent[account] += mass * c
                check(spent[account] <= copies * scale, f"overdrawn site {s}")
                rhs -= c * floors[s]
            check(rhs > 0, "nonpositive shifted row")
            value += mass * rhs
        check(value == row["packed_n"], "wrong repacked numerator")
        return value > scale * self.target

    def decision(self, row, perfect, positive, merged=None):
        # A contradiction may involve both failed branches of one site or
        # two different perfect partitions with a cycle in their incidence graph.
        conflicts = {(s, s) for s in perfect & positive}
        conflicts.update((s, t) for s, t in combinations(sorted(perfect), 2) if self.single(s, t))
        if conflicts:
            text = row["packing"]
            check(text.startswith("!") and tuple(sorted(map(number, text[1:].split("+")))) in conflicts
                  and all(row[k] == 0 for k in FIELDS[6:11]), "wrong perfect conflict")
            return True

        floors = Counter()
        for s, copies in self.groups.items():
            lower = max(self.initial[s], int(s in positive))
            for t in perfect:
                lower = max(lower, self.single(s, t))
            if merged and s not in perfect and s not in self.fixed and incompatible(self.patterns[s], merged):
                lower = max(lower, bridge(self.patterns[s], merged, None))
            if lower:
                for site in copies:
                    floors[site] = lower
        check(row["base"] == self.distinct + sum(floors.values()), "wrong conditional floor")
        direct = self.num + sum(self.prices[s] * v for s, v in floors.items())
        for body, rhs, price in self.selected:
            direct += price * max(0, sum(floors[s] * c for s, c in body.items()) - rhs)
        check((row["direct_n"], row["direct_d"]) == (direct, self.den), "wrong direct price")
        exceeds = self.packed(row, floors, perfect, merged)
        return exceeds or direct > self.den * self.target


def propagate(pricing, path, order):
    """Branch tests can use only commitments from strictly earlier rounds."""
    check(set(order) == pricing.active and len(order) == len(pricing.active), "wrong prior probes")
    lines = records(path)
    perfect, positive = set(), set()
    tested = work = 0

    def probe(kind, q):
        nonlocal tested, work
        row = next(lines, None)
        check(row and (row["record"], row["round"], row["site"]) == (kind, round_id, q),
              f"expected {kind} for site {q} at round {round_id}")
        check(row["states"] == len(pricing.patterns.get(q, ())) and
              row["weight"] == len(pricing.groups.get(q, ())) and row["target"] == pricing.target,
              "wrong query metadata")
        if q:
            tested += 1
            work += row["work"]
        else:
            check(row["work"] > work, "invalid cumulative work")
            work = row["work"]
        check(row["work"] and row["tested"] == tested and
              (row["perfect"], row["positive"]) == (len(perfect), len(positive)), "wrong counters")
        decision = pricing.decision(row, perfect | ({q} if kind == "perfect" else set()),
                                    positive | ({q} if kind == "positive" else set()))
        check(row["rejected"] == decision, f"wrong {kind} decision at site {q}")
        return decision

    for round_id in range(1, len(order) + 2):
        force, pay = set(), set()
        for q in order:
            if q in perfect or q in positive:
                continue
            if probe("perfect", q):
                pay.add(q)
            if probe("positive", q):
                force.add(q)
        perfect.update(force)
        positive.update(pay)
        rejected = probe("summary", 0)
        if rejected or not (force or pay):
            check(next(lines, None) is None, "rows after final summary")
            return round_id, tested, perfect, positive, rejected
    raise AssertionError("propagation did not terminate")


def audit(case, solution, prior, plan):
    report = read(prior / "RESULT.json")
    current = read(plan / "RESULT.json")
    check(current.pop("joint") is True and report["target"] is True and "repacking" in report,
          "missing joint or target mode")
    binary_file = plan / "binary.tsv"
    requested = "residual_refinements" in current
    check(requested == binary_file.exists(), "incomplete residual output")
    claimed = current.pop("residual_refinements", None)
    check(json.dumps(current, sort_keys=True) == json.dumps(report, sort_keys=True), "changed prior plan")
    for filename in ("hierarchy.tsv", "target.tsv"):
        check((plan / filename).read_bytes() == (prior / filename).read_bytes(), f"changed {filename}")
    witness = solution / "witness.pb"
    names, columns, masks, upper, _ = dataset(witness, prior)
    pricing = Pricing(report, witness, columns, hierarchy(len(names), masks))
    with (prior / "target.tsv").open() as stream:
        order = [number(row["site"]) for row in csv.DictReader(stream, delimiter="\t")
                 if row["record"] == "perfect"]
    rounds, probes, perfect, positive, rejected = propagate(pricing, plan / "joint.tsv", order)
    check(not rejected or pricing.target < upper, "rejected target contradicts witness")
    print(f"{case} at {pricing.target}, {rounds} rounds and {probes} probes, "
          f"{len(perfect)} perfect {sorted(perfect)}, {len(positive)} positive {sorted(positive)}, "
          f"whole target rejected {rejected}")
    count = 0
    if not rejected:
        count = refinements(masks, pricing.patterns, perfect, positive, report["remaining_refinements"])
        check(count > 0 or pricing.target < upper, "empty residual contradicts witness")
    if requested:
        check(str(count) == claimed, "wrong residual refinement count")
        check(binary_file.read_bytes() == binary_table(pricing.patterns, perfect, positive),
              "binary commitments or masks differ")
    if case in ("d7", "d8"):
        winners(prior.parent / case / "dag.json", report, masks, columns, pricing.groups, perfect, positive)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--case", choices=("d10", "d7", "d8", "d5", "d2", "d6"))
    args = parser.parse_args()
    for case in ([args.case] if args.case else ("d10", "d7", "d8", "d5")):
        panel, prefix = ("public", "target") if case == "d10" else ("validation", "plan")
        solution = args.archive / "candidate/panels" / panel / "cold" / case / "solution"
        name = f"{prefix}-{case}"
        prior = args.current / "plans" if case in ("d2", "d6") else args.prior
        audit(case, solution, prior / name, args.current / name)


if __name__ == "__main__":
    main()
