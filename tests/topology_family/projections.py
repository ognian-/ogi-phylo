#!/usr/bin/env python3
"""Check A7 adaptive profiles, site projections and retained optimal families.

python3 -B tests/topology_family/projections.py R21_ARCHIVE A6_RUN A7_RUN [--case d7]

By default check all six datasets and the d10 control. Use --case d10
for all 4,186 pairs or --case control-d10 for the 1,024-pair comparison.

Use the pinned A6 plans as premises. Reconstruct the lower and upper
costs from literal observations, then independently check the disjoint
site bounds and the previously solved families. See adaptive.py for LP
receipts and branch accounting.
"""

import argparse
import csv
from collections import Counter
from dataclasses import dataclass
from functools import lru_cache, reduce
from hashlib import sha256
from itertools import product
from math import prod
from operator import or_
from pathlib import Path
from struct import iter_unpack

from grammar import PUBLICATION
from independent import dataset, hierarchy
from joint import read
from optimal import check
from profiles import CASES, cheapest, compare, masks, named_chart, prior_family, project, responses, winner_count


ADAPTIVE = ("node leaf parent site branch required forbidden mass arity types max_cells active "
            "constant lp_rejected projection_rejected split status score trees").split()
PROJECTIONS = "node sites floor lower work joins".split()
ALLELES = (1, 2, 4, 8)
PALETTES = tuple(tuple(p for p in range(1, 16) if p.bit_count() == k) for k in range(1, 5))


@dataclass
class Profile:
    arity: int
    types: int
    max_cells: int
    active: tuple
    constant: int
    floors: dict
    parts: dict
    excluded: dict


class Panel:
    """One unsigned 16-bit lane per informative original coordinate.

    Four bit sets describe the minimizing states on each incoming edge.
    The high bit of each lane guards comparisons and permits simultaneous
    processing of all sites using ordinary Python integer arithmetic.
    """

    def __init__(self, columns):
        self.columns = columns
        self.n = n = len(columns[0]) - 1
        check(2 <= n < 32767, "panel exceeds packed scoring range")
        self.full = (1 << n) - 1
        self.sites = []
        self.uniform = 0
        self.binary = {}
        for site, col in enumerate(columns, 1):
            counts = Counter(col)
            check(len(col) == n + 1 and counts.keys() <= set(ALLELES), "nonliteral column")
            if sum(v > 1 for v in counts.values()) < 2:
                self.uniform += len(counts) - 1
            else:
                self.sites.append(site)
                if len(counts) == 2:
                    self.binary[site] = sum(1 << i for i, b in enumerate(col[1:]) if b != col[0])

        self.ones = int.from_bytes(b"\1\0" * len(self.sites), "little")
        self.guard = self.ones << 15

        def terminal(i):
            return tuple(sum(1 << (16 * j) for j, s in enumerate(self.sites)
                             if columns[s - 1][i] == allele) for allele in ALLELES)

        self.reference = terminal(0)
        self.tips = {1 << i: terminal(i + 1) for i in range(n)}
        self.ext = {}
        self.relaxed = lru_cache(maxsize=256)(self._relaxed)

    def equal(self, a, b):
        return ((self.guard - (a ^ b)) & self.guard) >> 15

    def maximum(self, a, b):
        take = ((((a | self.guard) - b) & self.guard) >> 15) * 65535
        return (a & take) | (b & ~take)

    def exterior(self, mask):
        if mask not in self.ext:
            units = [self.reference, *(v for c, v in self.tips.items() if not (c & mask))]
            self.ext[mask] = tuple(reduce(or_, row) for row in zip(*units))
        return self.ext[mask]

    def _relaxed(self, child_sets):
        # A palette joining all child minima costs its size minus one.
        # All states in a minimum palette are possible attachment states.
        # A disjoint incoming state incurs one more change.
        needed = self.ones
        cost = 0
        choices = [0] * 4
        for palettes in PALETTES:
            found = 0
            for palette in palettes:
                selected = [j for j in range(4) if (1 << j) & palette]
                cases = needed
                for child in child_sets:
                    cases &= reduce(or_, (child[j] for j in selected))
                    if not cases:
                        break
                if cases:
                    found |= cases
                    for j in selected:
                        choices[j] |= cases
            needed ^= found
            if not needed:
                return cost, tuple(choices)
            cost += needed
        raise AssertionError("no feasible palette")

    def profile(self, need, ban):
        parts = hierarchy(self.n, sorted(set(need) | {self.full}))
        # Match the named pivot order for the separate join-count audit.
        parts = {m: sorted(parts[m], key=lambda c: c & -c) for m in sorted(parts)}
        excluded = project(parts, ban)
        low, high = {}, {}
        lower, star = self.tips.copy(), self.tips.copy()
        variable = {}
        for m, children in parts.items():
            step, lower[m] = self.relaxed(tuple(lower[c] for c in children))
            low[m] = step + sum(low.get(c, 0) for c in children)
            # Charge the unresolved star by choosing the center state with
            # the most agreeing children. This assignment extends to every
            # refinement by copying the center state to inserted vertices.
            votes = [sum(row) for row in zip(*(star[c] for c in children))]
            best = reduce(self.maximum, votes)
            star[m] = tuple(self.equal(row, best) for row in votes)
            high[m] = len(children) * self.ones - best + sum(high.get(c, 0) for c in children)
            varying = 0
            for ext, x, y in zip(self.exterior(m), lower[m], star[m]):
                a, b = low[m] + self.ones - x, high[m] + self.ones - y
                varying |= ext & ~self.equal(a, b)
            variable[m] = varying

        root = self.full
        active = variable[root]
        incoming = reduce(or_, (s & r for s, r in zip(lower[root], self.reference)))
        score = low[root] + self.ones - incoming
        totals = score.to_bytes(2 * len(self.sites), "little")
        constant = self.uniform
        floors = {}
        for i, (s, (value,)) in enumerate(zip(self.sites, iter_unpack("<H", totals))):
            if active >> (16 * i) & 1:
                floors[s] = max(value, 2 if self.binary.get(s) in ban else 0)
            else:
                constant += value

        types = cells = 0
        for m, children in parts.items():
            local = variable[m] & active if len(children) > 2 else 0
            groups = Counter()
            bans = sorted(excluded[m])
            for i, c in enumerate(children):
                response = c if variable.get(c, 0) & local else tuple(x & local for x in lower[c])
                groups[response, tuple(b >> i & 1 for b in bans)] += 1
            types = max(types, len(groups))
            cells = max(cells, prod(k + 1 for k in groups.values()))
        return Profile(max(map(len, parts.values())), types, cells, tuple(floors), constant, floors,
                       parts, excluded)


def projected_minimum(profile, columns):
    """Minimum of this block alone, retaining every joint response.

    Keep one state set per site, with no pruning by ceilings, grouping
    of named children, or settlement of characters below the root. Higher
    costs at exactly the same state sets can never help a continuation.
    """
    check(2 <= profile.arity <= 5 and 1 <= len(columns) <= 64, "unexpected projected chart size")
    n = len(columns[0]) - 1
    reference, *tips = zip(*columns)
    roots = {1 << j: {tip: 0} for j, tip in enumerate(tips)}
    for mask, children in profile.parts.items():
        end = (1 << len(children)) - 1
        table = {1 << i: roots[c] for i, c in enumerate(children)}
        for subset in range(1, end + 1):
            if subset in table:
                continue
            current = table[subset] = {}
            if subset in profile.excluded[mask]:
                continue
            # A single distinguished child orients the two sides.
            left = (subset - 1) & subset
            while left > (right := subset ^ left):
                for (a, x), (b, y) in product(table[left].items(), table[right].items()):
                    score = x + y
                    state = []
                    for s, t in zip(a, b):
                        common = s & t
                        score += not common
                        state.append(common or (s | t))
                    key = tuple(state)
                    if key not in current or score < current[key]:
                        current[key] = score
                left = (left - 1) & subset
        roots[mask] = table[end]
    full = (1 << n) - 1
    check(roots[full], "empty projected binary domain")
    return min(cost + sum(not (x & y) for x, y in zip(states, reference))
               for states, cost in roots[full].items())


def selected_sites(panel, profile, ban):
    """Infer the discovery list from the implied local binary divisions."""
    if panel.n > 256 or not 1 < len(profile.active) <= 64 or profile.arity > 5:
        return ()
    selected, proposals = set(), []
    for site in profile.active:
        col = panel.columns[site - 1]
        lower, _ = responses(col, profile.parts)
        base, states = lower[panel.full]
        raw = base + (not (states & col[0]))
        if raw == 1 and panel.binary.get(site) in ban:
            check(profile.floors[site] == 2, "forbidden perfect column")
            continue
        check(profile.floors[site] == raw, "different singleton costs")
        outside = {panel.full: col[0]}
        divisions = []
        for m, children in reversed(profile.parts.items()):
            parent_state = outside[m]
            for c in children:
                if c in profile.parts:
                    siblings = {lower[j][1] for j in children if j != c}
                    _, outside[c] = cheapest(frozenset(siblings | {parent_state}))
            if len(children) < 3 or parent_state.bit_count() != 1:
                continue
            fixed = {lower[c][1] for c in children if lower[c][1].bit_count() == 1}
            alternatives = fixed - {parent_state}
            if len(alternatives) != 1:
                continue
            alt, = alternatives
            if any(bool(lower[c][1] & alt) == bool(lower[c][1] & parent_state) for c in children):
                continue
            positive = [c for c in children if lower[c][1] & alt]
            if 1 < len(positive) < len(children):
                divisions.append((m, sum(positive)))
        if any(mask in ban for _, mask in divisions):
            selected.add(site)
        else:
            proposals.extend((site, m, mask) for m, mask in divisions)
    for s, m, a in proposals:
        if any(m == t and a & b not in (0, a, b) for _, t, b in proposals):
            selected.add(s)
    return tuple(sorted(selected))


def records(path, fields=None):
    with path.open() as stream:
        table = csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)
        check(table.fieldnames and (fields is None or fields == table.fieldnames), f"wrong header {path}")
        for i, row in enumerate(table, 2):
            check(None not in row and None not in row.values(), f"wrong width in {path} line {i}")
            yield row


def verify_projection(rows, node, panel, profile, ban, ceiling):
    """Partition the score into invariant, singleton and joint costs.

    A cutoff leaves the nonprojected sites at their individual lower
    bounds. Infeasibility certifies cutoff+1, even if the exact block
    optimum happens to be higher.
    """
    base = profile.constant + sum(profile.floors.values())
    chosen = selected_sites(panel, profile, ban) if base <= ceiling else ()
    spent = joins = 0
    bound = base
    if chosen:
        step = next(rows, None)
        check(step is not None, "missing projection step")
        compare(step, dict(node=str(node), sites=",".join(map(str, chosen))), "selected sites")
        floor = sum(profile.floors[s] for s in chosen)
        cutoff = ceiling - (base - floor)
        block = [panel.columns[s - 1] for s in chosen]
        exact = projected_minimum(profile, block)
        check(exact >= floor, "site floor exceeds joint optimum")
        other = named_chart(profile.parts, profile.excluded, block, 0, cutoff)
        check(other["score"] == (exact if exact <= cutoff else None), "chart pruning lost optimum")
        lower = min(exact, cutoff + 1)
        joins = other["joins"]
        compare(step, dict(floor=str(floor), lower=str(lower), joins=str(joins)), "projected cost")
        spent = int(step["work"])
        check(spent > 0, "unmetered chart")
        bound += lower - floor
    total = next(rows, None)
    check(total is not None, "missing projection summary")
    compare(total, dict(node=str(node), sites="-", floor=str(base), lower=str(bound), joins=str(joins)),
            "projection summary")
    work = int(total["work"])
    check(work > spent, "missing singleton work")
    return bound, work, len(chosen)


def load(archive, prior, current, tag):
    pins = {}
    for line in (PUBLICATION / "benchmark-a6-b6.sha256").read_text().splitlines():
        digest, name = line.split()
        pins[name] = digest
    prior_name = "target-d10" if tag == "d10" else prior.name
    for name in ("RESULT.json", "hierarchy.tsv", "binary.tsv", "joint.tsv"):
        data = (prior / name).read_bytes()
        check(sha256(data).hexdigest() == pins[f"{prior_name}/{name}"], f"foreign A6 {name}")
        check(data == (current / name).read_bytes(), f"changed A6 {name}")
    report = read(prior / "RESULT.json")
    panel = "public" if tag == "d10" else "validation"
    witness = archive / "candidate/panels" / panel / "cold" / tag / "solution/witness.pb"
    check(sha256(witness.read_bytes()).hexdigest() == report["source_sha256"], "foreign source")
    _, columns, _, _, _ = dataset(witness, prior)
    return report, Panel(columns)


def surviving_leaves(folder, frontier):
    # The d10 campaign can ask more pairs than its A6 predecessor.
    # Work in the current partition indices, after first-round prices.
    rows = records(folder / "partitions.tsv")
    prices = records(folder / "prices.tsv")
    leaves = {}
    for i, (row, price) in enumerate(zip(rows, prices, strict=True), 1):
        check(row["leaf"] == str(i) and price["rejected"] in ("0", "1"), "wrong partition")
        if price["rejected"] == "0":
            leaves[i] = row
    check(len(leaves) == frontier["partition_count"] - frontier["partitions_rejected"],
          "wrong number of initial leaves")
    return leaves


def audit(archive, prior, current, case):
    tag = "d10" if case == "control-d10" else case
    name = "target-d10" if tag == "d10" else "plan-" + tag
    folder = current / (case if case == "control-d10" else name)
    plan, panel = load(archive, prior / name, folder, tag)
    frontier = read(folder / "frontier.json")
    report = read(folder / "adaptive.json")
    ceiling = plan.get("conditional_upper", plan["upper"])
    compare(frontier, dict(source_sha256=plan["source_sha256"], ceiling=ceiling,
                           conditional=tag == "d10"), "frontier")
    if tag == "d10":
        compare(frontier, dict(pair_budget=1024 if case == "control-d10" else 4186), "d10")
    family = prior_family(tag, plan)
    leaves = surviving_leaves(folder, frontier)
    summaries = records(folder / "projections.tsv", PROJECTIONS)
    work = roots = nodes = rejected = eliminated = open_nodes = 0
    arity = types = cells = winners = 0
    lift = []
    for nodes, row in enumerate(records(folder / "adaptive.tsv", ADAPTIVE), 1):
        check(row["node"] == str(nodes), "wrong node order")
        need, ban = (masks(row[k], panel.n) for k in ("required", "forbidden"))
        profile = panel.profile(need, ban)
        compare(row, dict(arity=str(profile.arity), types=str(profile.types), max_cells=str(profile.max_cells),
                          active=str(len(profile.active)), constant=str(profile.constant)), f"{tag} node {nodes}")
        bound = None
        leaf = int(row["leaf"])
        check(leaf in leaves, "unexpected starting partition")
        if row["parent"] == "0":
            roots += 1
            check(roots == nodes and leaf == list(leaves)[nodes - 1], "missing or unordered root")
            compare(row, {k: leaves[leaf][k] for k in ("required", "forbidden", "mass")}, "root")
            bound, delta, size = verify_projection(summaries, nodes, panel, profile, ban, ceiling)
            work += delta
            if size:
                lift.append((leaf, size, bound))
        project_reject = bound is not None and bound > ceiling
        check(row["projection_rejected"] == str(int(project_reject)), "wrong projection decision")
        eliminated += project_reject
        check(row["lp_rejected"] in ("0", "1"), "invalid LP flag")
        reject = project_reject or row["lp_rejected"] == "1"
        rejected += reject
        status = "split" if row["split"] != "0" else "rejected" if reject else "open"
        check(row["status"] == status and not (reject and status == "split"), "wrong disposition")
        if status == "open":
            open_nodes += 1
            arity = max(arity, profile.arity)
            types = max(types, profile.types)
            cells = max(cells, profile.max_cells)
        if family is None or status == "split":
            check(row["score"] == row["trees"] == "-", "unexpected score")
        if family is None:
            continue

        count = winner_count(family, need, ban)
        check(not reject or not count, "exclusion removed an optimum")
        if family.keys is not None:
            entire = [panel.columns[s - 1] for s in profile.active]
            optimum = profile.constant + (projected_minimum(profile, entire) if entire else 0)
            check(optimum >= ceiling and (optimum == ceiling) == bool(count),
                  "node optimum disagrees with pinned DAG")
            if bound is not None:
                # This is an empirical equality on the five d7/d8 roots.
                # In general different blocks can prefer incompatible trees.
                check(bound == optimum, "projection did not attain the observed root optimum")
        if status != "split":
            compare(row, dict(score=str(family.score) if count else "-", trees=str(count)), "terminal")
            winners += count

    check(next(summaries, None) is None and roots == len(leaves), "incomplete projection coverage")
    compare(report, dict(schema="larch3.adaptive.v1", source_sha256=plan["source_sha256"],
                         ceiling=ceiling, conditional=tag == "d10", projection_work=work,
                         nodes=nodes, roots=roots, rejected=rejected, projection_rejected=eliminated,
                         open=open_nodes, max_cells=str(cells), max_types=types, max_arity=arity),
            "adaptive report")
    if family:
        check(winners == family.total and ceiling == family.score, "lost original winners")
        compare(report, dict(score=ceiling, trees=str(winners)), "aggregate winners")
    else:
        check("trees" not in report and "score" not in report, "unexpected exact aggregate")
    print(f"{case} nodes={nodes} roots={roots} projection_rejections={eliminated} "
          f"joint(leaf,sites,bound)={lift} winners={winners if family else '-'}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    cases = (*CASES, "control-d10")
    parser.add_argument("--case", choices=cases)
    args = parser.parse_args()
    check(__debug__, "run without -O to enable all assertions")
    for tag in ([args.case] if args.case else cases):
        audit(args.archive, args.prior, args.current, tag)


if __name__ == "__main__":
    main()
