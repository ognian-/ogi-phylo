#!/usr/bin/env python3
"""Analyze every binary refinement of the strict consensus of two exact families.

Run python3 -B tests/topology_family/factors.py from the research checkout.
Use --publication and --witness-root to point to other copies of the archives.
The published optimum DAGs establish which clades are compulsory. This check
independently scores every resolution inside those clades, including losers.
"""

import argparse
import json
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product
from math import prod
from pathlib import Path

from independent import hierarchy, replay
from optimal import check, clades, expand, trees

REPO = Path(__file__).resolve().parents[2]
WITNESSES = REPO.parent / "ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/panels/validation/cold"


def labels(value):
    """The four bits of a Fitch set encode DNA bases in ACGT order."""
    return "".join(x for i, x in enumerate("ACGT") if value >> i & 1)


def apply(tree, values, join):
    if isinstance(tree, int):
        return values[tree]
    return join(apply(tree[0], values, join), apply(tree[1], values, join))


def hierarchy_cover(options, keep):
    """Find a smallest partition into families of arbitrary binary refinements."""
    candidates = {}
    for i in keep:
        masks = options[i]
        for k in range(len(masks) + 1):
            for premise in combinations(masks, k):
                family = frozenset(j for j, choice in enumerate(options) if set(premise) <= set(choice))
                if family <= keep:
                    candidates[family] = premise

    @cache
    def partition(todo):
        if not todo:
            return ()
        first = min(todo)
        return min(((candidates[family], *partition(todo - family))
                    for family in candidates if first in family and family <= todo), key=len)

    return partition(keep), max(map(len, candidates))


def factors(rows, axes):
    """Split a relation only when all combinations of both projections occur."""
    if len(axes) > 1:
        # A dependent block may have independent pairs. Check whole
        # projections rather than relying on pairwise marginals.
        for size in range(1, len(axes)):
            for others in combinations(axes[1:], size - 1):
                left = (axes[0], *others)
                right = tuple(i for i in axes if i not in left)
                size_a = len({tuple(row[i] for i in left) for row in rows})
                size_b = len({tuple(row[i] for i in right) for row in rows})
                if size_a * size_b == len({tuple(row[i] for i in axes) for row in rows}):
                    return factors(rows, left) + factors(rows, right)
    return [axes] if axes else []


def scalar_join(a, b):
    return a & b or a | b


class Family:
    def __init__(self, case, publication, witness):
        self.case = case
        dag = json.loads((publication / f"{case}-dag.json").read_text())
        self.names = dag["mask_order"]
        self.n = len(self.names)
        self.root = (1 << self.n) - 1
        self.minimum = dag["minimum_changes"]
        self.total = int(dag["represented_trees"])
        check(dag["complete"] is True, "incomplete optimal family")
        self.winners = expand(dag, self.names, self.total)
        check(len(self.winners) == self.total, "incorrect DAG count")
        support = Counter(m for key in self.winners for m in key if m != self.root)
        tsv = (publication / f"{case}-support.tsv").read_text().splitlines()
        check(tsv == [f"{m:x}\t{num}\t{num}" for m, num in sorted(support.items())],
              "different clade supports or ambiguous DAG routes")
        self.fixed = {m for m, num in support.items() if num == self.total} | {self.root}
        self.children = hierarchy(self.n, sorted(self.fixed))
        self.junctions = sorted(m for m, parts in self.children.items() if len(parts) > 2)
        self.choices = []
        self.stride = []
        self.extent = 1
        for m in self.junctions:
            units = self.children[m]
            choices = []
            for t in trees(len(units)):
                local = clades(t)[1][:-1]
                choices.append(tuple(sum(x for i, x in enumerate(units) if k >> i & 1) for k in local))
            self.choices.append(choices)
            self.stride.append(self.extent)
            self.extent *= len(choices)

        source = replay.native(witness)
        obs, _, _, _, _ = replay.parse_tree(source, literal=True)
        pins = replay.bound["reference_and_observations_pin"](obs, source.reference, source.reference_id)
        check(pins == (dag["reference_sha256"], dag["observations_sha256"]), "different observations")
        check(self.names == [x.decode() for x in sorted(obs)], "different rank order")
        ref = bytes(1 << b"ACGT".index(x) for x in source.reference.upper())
        self.rows = {}
        for rank, name in enumerate(sorted(obs)):
            row = bytearray(ref)
            for site, state in obs[name]:
                row[site - 1] = state
            self.rows[1 << rank] = bytes(row)
        self.rows[self.root + 1] = ref
        self.sites = len(ref)
        self.planes = {tip: tuple(sum(1 << i for i, cell in enumerate(row) if cell == x)
                                   for x in (1, 2, 4, 8)) for tip, row in self.rows.items()}

    def digits(self, code):
        return tuple(code // step % len(options) for step, options in zip(self.stride, self.choices))

    def extra(self, code):
        return tuple(m for opts, digit in zip(self.choices, self.digits(code)) for m in opts[digit])

    def star_score(self, extra):
        """Exact parsimony with all multifurcations left unresolved."""
        full = (1 << self.sites) - 1
        states = self.planes.copy()
        cost = 0
        for m, children in hierarchy(self.n, sorted(self.fixed | set(extra))).items():
            # At any given site, choosing a base costs one change per
            # child whose message lacks that base. Track all tied
            # most popular bases. Level j marks at least j votes for a base.
            levels = [[full] + [0] * len(children) for _ in range(4)]
            for i, child in enumerate(children, 1):
                for layer, votes in zip(levels, states[child]):
                    for j in range(i, 0, -1):
                        layer[j] |= layer[j - 1] & votes
            winners = [0] * 4
            pending = full
            for j in range(len(children), 0, -1):
                for k, layer in enumerate(levels):
                    winners[k] |= pending & layer[j]
                pending &= ~(winners[0] | winners[1] | winners[2] | winners[3])
                cost += pending.bit_count()
            states[m] = winners
        ua = states[self.root + 1]
        return cost + self.sites - sum((x & y).bit_count() for x, y in zip(states[self.root], ua))

    def score(self):
        # Encode all literal positions in parallel, with one Python
        # integer bit plane per DNA state and per digit of the site score.
        # No column grouping, cutoff, or profile retirement is used here.
        all_sites = (1 << self.sites) - 1
        zero = (0,) * self.n.bit_length()
        interned = {}
        states = []

        def intern(profile, cost):
            key = profile, cost
            if key not in interned:
                interned[key] = len(states)
                states.append(key)
            return interned[key]

        @cache
        def join(a, b):
            (left, x), (right, y) = states[a], states[b]
            shared = tuple(l & r for l, r in zip(left, right))
            carry = all_sites ^ (shared[0] | shared[1] | shared[2] | shared[3])
            new = tuple(s | ((l | r) & carry) for l, r, s in zip(left, right, shared))
            cost = []
            for u, v in zip(x, y):
                cost.append(u ^ v ^ carry)
                carry = (u & v) | ((u ^ v) & carry)
            check(not carry, "site score overflow")
            return intern(new, tuple(cost))

        # Each local tree contributes a mixed-radix digit. Share evaluation
        # only for states with identical full Fitch sets and site scores.
        table = {tip: {intern(plane, zero): [0]} for tip, plane in self.planes.items()}
        for m, units in self.children.items():
            step = 0 if len(units) == 2 else self.stride[self.junctions.index(m)]
            result = defaultdict(list)
            for ids in product(*(table[x] for x in units)):
                codes = [sum(t) for t in product(*(table[x][i] for x, i in zip(units, ids)))]
                for digit, t in enumerate(trees(len(units))):
                    idx = apply(t, ids, join)
                    result[idx].extend(code + digit * step for code in codes)
            table[m] = result

        # One last join accounts for the edge to the fixed unary ancestor.
        ua, = table[self.root + 1]
        grouped = defaultdict(list)
        for t, codes in table[self.root].items():
            grouped[states[join(t, ua)][1]].extend(codes)
        join.cache_clear()
        check(sorted(x for keys in grouped.values() for x in keys) == list(range(self.extent)),
              "missing or duplicated consensus refinement")

        costs = [0] * self.extent
        changing = 0
        baseline = next(iter(grouped))
        for planes, codes in grouped.items():
            score = sum(d.bit_count() << i for i, d in enumerate(planes))
            for u, v in zip(planes, baseline):
                changing |= u ^ v
            for code in codes:
                costs[code] = score
        check(min(costs) == self.minimum, "different consensus optimum")
        self.gaps = [v - self.minimum for v in costs]
        accepted = [i for i, d in enumerate(self.gaps) if not d]
        check(len(accepted) == self.total, "wrong optimal family size")
        observed = {tuple(sorted((*self.fixed, *self.extra(i)))) for i in accepted}
        check(observed == self.winners, "different set of optimal trees")
        self.valid = [frozenset(i // s % len(ch) for i in accepted)
                      for s, ch in zip(self.stride, self.choices)]
        axes = tuple(range(len(self.junctions)))
        if prod(map(len, self.valid)) == self.total:
            self.blocks = [(i,) for i in axes]
        else:
            self.blocks = factors([self.digits(i) for i in accepted], axes)
        self.prices = {}
        while changing:
            bit = changing & -changing
            changing -= bit
            row = [0] * self.extent
            for planes, codes in grouped.items():
                value = sum(1 << i for i, plane in enumerate(planes) if plane & bit)
                for code in codes:
                    row[code] = value
            self.prices[bit.bit_length()] = row

    def incident(self, region, site):
        """Every attainable Fitch message from one incident branch, including the exterior."""
        graph = defaultdict(list)
        for m, units in self.children.items():
            for child in units:
                graph[m].append(child)
                graph[child].append(m)
        ua = self.root + 1
        graph[self.root].append(ua)
        graph[ua].append(self.root)

        def incoming(m, parent):
            if m in self.rows:
                return {self.rows[m][site - 1]}
            parts = [incoming(child, m) for child in graph[m] if child != parent]
            return {apply(t, states, scalar_join) for states in product(*parts) for t in trees(len(parts))}

        check(graph[region][:-1] == self.children[region], "unexpected incident branch order")
        return [sorted(map(labels, incoming(x, region))) for x in graph[region]]

    def effects(self):
        for site, prices in self.prices.items():
            depends = []
            for j, (step, options) in enumerate(zip(self.stride, self.choices)):
                if any(c != prices[i - (i // step % len(options)) * step] for i, c in enumerate(prices)):
                    depends.append(j)
            if len(depends) > 1:
                yield dict(site=site, regions=[f"{self.junctions[i]:x}" for i in depends],
                           score_histogram=dict(Counter(prices)))
                continue
            j, = depends
            best, worst = min(prices), max(prices)
            values = [prices[self.stride[j] * t] for t in range(len(self.choices[j]))]
            clades = set().union(*self.choices[j])
            markers = [m for m in clades if all((m in shape) == (v == best)
                                                for shape, v in zip(self.choices[j], values))]
            region = self.junctions[j]
            if worst != best + 1 or len(markers) != 1:
                yield dict(site=site, region=f"{region:x}", local_scores=values)
                continue
            yield dict(site=site, region=f"{region:x}", clade=f"{markers[0]:x}", low=best, high=worst,
                       child_then_exterior=self.incident(region, site))

    def report(self):
        regions, covers, volumes = [], [], []
        for m, choices, keep in zip(self.junctions, self.choices, self.valid):
            cover, volume = hierarchy_cover(choices, keep)
            covers.append(cover)
            volumes.append(volume)
            units = self.children[m]
            seen = set().union(*(choices[i] for i in keep))
            rejected = [[f"{x:x}" for x in c] for i, c in enumerate(choices)
                        if set(c) <= seen and i not in keep]
            regions.append(dict(mask=f"{m:x}", children=[f"{x:x}" for x in units],
                                accepted=len(keep), supported=len(keep) + len(rejected),
                                rejected_despite_support=rejected, resolutions=len(choices),
                                local_cover=[[f"{x:x}" for x in row] for row in cover]))

        effects = list(self.effects())
        result = dict(case=self.case, leaves=self.n, sites=self.sites, minimum_changes=self.minimum,
                      optimal_trees=self.total, consensus_refinements=self.extent,
                      supported_refinements=prod(row["supported"] for row in regions),
                      consensus_score=self.star_score([]), score_gaps=dict(sorted(Counter(self.gaps).items())),
                      regions=regions, independent_blocks=[[f"{self.junctions[j]:x}" for j in b]
                                                         for b in self.blocks],
                      variable_sites=effects, compulsory=[f"{m:x}" for m in sorted(self.fixed - {self.root})])
        invariant = self.minimum + self.gaps[0] - sum(v[0] for v in self.prices.values())
        result["invariant_site_cost"] = invariant
        if all("clade" in row for row in effects):
            high = invariant + sum(row["high"] for row in effects)
            markers = [int(row["clade"], 16) for row in effects]
            for code, gap in enumerate(self.gaps):
                optional = self.extra(code)
                check(high - sum(m in optional for m in markers) == self.minimum + gap,
                      "clade indicators fail to explain the score")
            result["score_before_savings"] = high
        if any(len(block) > 1 for block in self.blocks):
            return result

        # Any hierarchy wholly within the family must entail every common
        # clade. Omitting one would allow a crossing resolution. Its local
        # choices are independent, so the product of the local capacities
        # bounds the size of one hierarchy, even if overlaps are allowed.
        families = []
        for selection in product(*covers):
            count = prod(sum(set(p) <= set(s) for s in choices) for p, choices in zip(selection, self.choices))
            extra = sorted(x for row in selection for x in row)
            families.append(dict(add=[f"{x:x}" for x in extra], count=count, star_score=self.star_score(extra)))
        check(sum(item["count"] for item in families) == self.total, "incomplete hierarchy partition")
        if (len(families) - 1) * prod(volumes) < self.total:
            result["minimum_hierarchies"] = len(families)
        result["max_per_hierarchy"] = prod(volumes)
        result["hierarchies"] = families
        return result


def compare(larger, smaller):
    """Restrict by name, suppress unary vertices, and compare every score gap."""
    rank = {name: 1 << i for i, name in enumerate(smaller.names)}
    mapping = [rank.get(name, 0) for name in larger.names]
    check(set(smaller.names) <= set(larger.names), "smaller ranks missing from larger panel")

    @cache
    def restrict(mask):
        return sum(x for i, x in enumerate(mapping) if mask >> i & 1)

    fixed = {restrict(m) for m in larger.fixed if restrict(m).bit_count() >= 2}
    check(fixed == smaller.fixed, "different restricted consensus")
    # Test the stronger claim that every variable junction either survives
    # with all its child units or disappears entirely on restriction.
    regions = {}
    extra_factors = []
    for i, m in enumerate(larger.junctions):
        image = restrict(m)
        regions[f"{m:x}"] = f"{image:x}" if image else None
        if image:
            check(sorted(restrict(x) for x in larger.children[m]) == smaller.children[image],
                  "partial loss of a variable junction")
        else:
            check(len(larger.valid[i]) == len(larger.choices[i]), "restricted choices outside smaller panel")
            extra_factors.append(len(larger.choices[i]))
    check({m for m in regions.values() if m} == {f"{m:x}" for m in smaller.junctions},
          "unmapped variable region")
    codes = {frozenset(smaller.extra(i)): i for i in range(smaller.extent)}
    seen = Counter()
    check(larger.prices.keys() == smaller.prices.keys(), "different variable coordinates")
    delta = {j: min(row) - min(smaller.prices[j]) for j, row in larger.prices.items()}
    for i, gap in enumerate(larger.gaps):
        extras = {restrict(m) for m in larger.extra(i) if restrict(m).bit_count() > 1} - fixed
        j = codes[frozenset(extras)]
        check(gap == smaller.gaps[j], "different projected score gap")
        check(all(larger.prices[s][i] - smaller.prices[s][j] == v for s, v in delta.items()),
              "inconsistent site score difference")
        seen[j] += 1
    check(len(seen) == smaller.extent, "not every smaller refinement has a preimage")
    check(set(seen.values()) == {prod(extra_factors)}, "inconsistent fiber sizes")
    check(larger.rows[larger.root + 1] == smaller.rows[smaller.root + 1], "different references")
    changes = Counter()
    different = 0
    for i, mask in enumerate(mapping):
        if mask:
            x, y = larger.rows[1 << i], smaller.rows[mask]
            different += x != y
            changes.update(j for j, (a, b) in enumerate(zip(x, y), 1) if a != b)
    check(not changes.keys() & (larger.prices.keys() | smaller.prices.keys()), "different exchange site")
    return dict(region_map=regions, extra_factors=extra_factors, variable_site_score_deltas=delta,
                shared_names=smaller.n, names_differing=different, columns_differing=len(changes),
                cells_differing=sum(changes.values()), preimage_histogram=dict(Counter(seen.values())),
                optimal_preimage_histogram=dict(Counter(n for j, n in seen.items() if not smaller.gaps[j])))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--publication", type=Path, default=REPO / "publication/A3-B3")
    parser.add_argument("--witness-root", type=Path, default=WITNESSES)
    parser.add_argument("--cases", nargs=2, default=["d7", "d8"], metavar=("LARGER", "SMALLER"))
    args = parser.parse_args()
    panels = []
    summaries = []
    for case in args.cases:
        family = Family(case, args.publication, args.witness_root / case / "solution/witness.pb")
        family.score()
        summaries.append(family.report())
        panels.append(family)
    print(json.dumps(dict(panels=summaries, projection=compare(*panels)), indent=2))


if __name__ == "__main__":
    main()
