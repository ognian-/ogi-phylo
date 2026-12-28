"""Replay version-2 proof contributions on the original named observations."""

from collections import Counter, defaultdict
from dataclasses import dataclass, replace
from fractions import Fraction
from functools import lru_cache
from itertools import combinations, product
from pathlib import Path
import sys
from types import SimpleNamespace

from repl import bound, require
from replay_coherent import spanning_scope_possible
from replay_multiblock import Projection, three_site_floor, verify_block
from replay_refinement_chart import cutoff_minimum


def research_imports():
    tools = str(Path(__file__).resolve().parents[2] / "tools/topology_score_only")
    if tools not in sys.path:
        sys.path.insert(0, tools)


def ordinal_rows(rows, message):
    for ordinal, row in enumerate(rows):
        require(row["ordinal"] == ordinal, message)
    return rows


def coordinate_rows(rows, groups):
    result = [[] for _ in range(groups)]
    for row in rows:
        group = row["block"]
        require(0 <= group < groups and row["ordinal"] == len(result[group]), "unordered original block coordinates")
        result[group].append(row["site"])
    return result


def conflict(first, second):
    return bool(first & second and first & ~second and second & ~first)


class ObservationBasis:
    """Create projections from the pinned basis, in canonical named rank order."""

    def __init__(self, observations, reference, work):
        self.observations = dict(sorted(observations.items()))
        self.reference = reference
        self.work = work
        self.reference_bit = 1 << len(observations)
        self.universe = (self.reference_bit << 1) - 1
        self.active = bound["original_partitions"](self.observations, reference)
        self.deviations = defaultdict(list)
        for tip, row in enumerate(self.observations.values()):
            work.take(len(row) + 1)
            for site, state in row:
                self.deviations[site].append((tip << 2) | (state.bit_length() - 1))
        self.singleton = {site: len(partition) - 1 for site, partition in self.active.items()}
        self.split = {site: next(group for group in partition if not group & self.reference_bit)
                      for site, partition in self.active.items() if len(partition) == 2}
        self.projections = {}

    def project(self, sites):
        sites = tuple(sites)
        require(1 <= len(sites) <= 32 and len(set(sites)) == len(sites), "invalid projected width or overlapping sites")
        require(all(1 <= site <= len(self.reference) for site in sites), "foreign original coordinate")
        if sites not in self.projections:
            self.projections[sites] = Projection(
                len(self.observations), self.deviations, self.reference, sites, self.work)
        return self.projections[sites]

    def original_cut(self, site):
        require(site in self.split, "selected split is not an original binary column")
        mask = self.split[site]
        require(1 < mask.bit_count() < len(self.observations), "selected named cut is trivial")
        return mask

    def block(self, index, coordinates, lower):
        research_imports()
        from near_cutoff import Block
        from split_proof import mandatory_bridges

        if len(coordinates) == 1:
            site, = coordinates
            require(1 <= site <= len(self.reference), "foreign original coordinate")
            reference = b"ACGT".index(self.reference[site - 1])
            entries = self.deviations.get(site, ())
            self.work.take(len(entries) + 1)
            groups = defaultdict(int)
            for entry in entries:
                groups[entry & 3] |= 1 << (entry >> 2)
            groups[reference] = self.universe ^ sum(groups.values())
            split = self.split.get(site)
            bridges = frozenset((split,)) if split is not None and 1 < split.bit_count() < len(self.observations) else frozenset()
            binary = ((site, split, 3),) if split is not None else ()
            return Block(index, (site,), lower, groups, reference, bridges, binary)

        projection = self.project(coordinates)
        self.work.take(len(projection.genomes))
        groups = defaultdict(int)
        for rank, packed in enumerate(projection.genomes):
            groups[packed] |= 1 << rank
        if projection.components == 1 and lower == len(groups) - 1:
            self.work.take(len(groups) * len(coordinates))
            bridges = mandatory_bridges(groups, self.universe, self.reference_bit)
        else:
            bridges = ()
        binary = tuple((site, self.split[site], 3 << (2 * index))
                       for index, site in enumerate(coordinates) if site in self.split)
        return Block(index, tuple(coordinates), lower, groups, projection.genomes[-1],
                     frozenset(bridges), binary)


def research_budget(work, operation):
    """Share the caller's independent allowance with a research proof kernel."""
    research_imports()
    from forced_block_bounds import ReplayLimit, Work

    inner = Work(work.left)
    try:
        return operation(inner)
    except ReplayLimit:
        work.take(work.left + 1)
    finally:
        work.take(work.left - inner.left)


@dataclass(frozen=True)
class StructuralProof:
    blocks: tuple
    ranks: tuple
    clauses: tuple
    clause_evidence: tuple
    residual: int
    binding_score: int = 0
    binding_maxima: tuple = ()


def decode_cuts(rows, count, basis, *, group_field="cut"):
    stride = len(basis.observations) // 64 + 1
    require(len(rows) == count * stride, "torn named mask table")
    cuts = [0] * count
    for ordinal, row in enumerate(rows):
        index, word = divmod(ordinal, stride)
        require(row[group_field] == index and row["word"] == word and 0 <= row["mask"] < 1 << 64,
                "unordered or invalid named mask word")
        cuts[index] |= row["mask"] << (64 * word)
    for mask in cuts:
        require(not mask & ~(basis.reference_bit - 1) and 1 < mask.bit_count() < len(basis.observations),
                "foreign, noncanonical or trivial named cut")
    return tuple(cuts)


def conditional_metric_floor(basis, block, required, forbidden, cells):
    from forced_block_bounds import cell_bound, projected_metric_bound

    removed = [offset for _, mask, offset in block.binary
               if mask in forbidden or any(conflict(mask, cut) for cut in required)]
    drop = 0
    for offset in removed:
        drop |= offset

    def replay_metric(work):
        def projected_metric(region, dropped):
            work.take(len(block.projected))
            observed = {genome & ~dropped for genome, tips in block.projected.items() if tips & region}
            width = len(block.coordinates)
            metric = projected_metric_bound(observed, width, work, shell_portfolio=True)["lower"]
            return max(metric, cell_bound(observed, width, work).lower)

        whole = projected_metric(basis.universe, drop)
        sides = sum(projected_metric(cell, drop) for cell in cells) if len(cells) > 1 else whole
        original_sides = sum(projected_metric(cell, 0) for cell in cells) if drop and required else 0
        # The original per-cell proof and the separated binary charges
        # with residual cells pay for overlapping coordinates.
        return max(original_sides, 2 * len(removed) + max(whole, sides))

    return research_budget(basis.work, replay_metric)


def verify_structural(header, rows, basis):
    research_imports()
    from connector_signatures import floor_networks
    from exact_connectors import exact_connector_bound
    from forced_block_bounds import projected_metric_bound, strengthen_block
    from near_cutoff import NearCutoff, split_cells
    from signature_case_proof import Network, crossing_genomes

    block_rows = ordinal_rows(rows["topology_certify_structural_block"], "unordered structural blocks")
    rank_rows = ordinal_rows(rows["topology_certify_structural_rank"], "unordered incidence rows")
    clause_rows = ordinal_rows(rows["topology_certify_structural_clause"], "unordered coherent clauses")
    allocation = rows["topology_certify_structural_allocation"]
    binding_rows = rows["topology_certify_structural_binding"]
    require(len(block_rows) == header.get("structural_rows", 0) and
            len(rank_rows) == header.get("structural_rank_rows", 0) and
            len(clause_rows) == header.get("structural_clause_rows", 0) and
            len(allocation) == header.get("structural_allocation_rows", 0) and
            len(binding_rows) == header.get("structural_binding_rows", 0),
            "torn structural proof tables")
    sites = coordinate_rows(rows["topology_certify_structural_site"], len(block_rows))
    cuts = decode_cuts(rows["topology_certify_structural_cut"], header.get("structural_cut_rows", 0), basis)
    claimed = header.get("structural_lower", 0)
    if not block_rows:
        require(not rank_rows and not clause_rows and not allocation and not binding_rows and not cuts and claimed == 0,
                "structural claim missing original block rows")
        return None, 0

    def catalogue(block, floor):
        complete = research_budget(basis.work, lambda work: floor_networks(
            block.projected, len(block.coordinates), floor, work, vertex_limit=30000,
            prefix_limit=250000, network_limit=20000, unseen_limit=10))
        if not complete.complete:
            basis.work.take(basis.work.left + 1)
        return complete.configurations

    def projected_families(block, floor):
        configurations = catalogue(block, floor)
        graphs = []
        for connectors in configurations:
            basis.work.take((len(connectors) + len(block.projected)) * len(block.coordinates))
            network = Network(block.projected, connectors, len(block.coordinates), basis.universe)
            bridge = network.bridges(basis.work)
            require(bridge is not None, "disconnected reconstructed floor network")
            graphs.append((network, bridge))
        return tuple(graphs)

    covered = set()
    blocks = []
    for row, coordinates in zip(block_rows, sites, strict=True):
        require(row["width"] == len(coordinates) and covered.isdisjoint(coordinates), "overlapping structural blocks")
        covered.update(coordinates)
        index = row["ordinal"]
        if len(coordinates) == 1:
            intrinsic = basis.singleton.get(coordinates[0], 0)
            require(row["distinct"] == intrinsic + 1 and row["components"] == 1 and
                    row["count_floor"] == row["lower"] == intrinsic and row["metric_floor"] <= intrinsic and
                    not row["network_exclusions"], "single-column structural floor differs")
            blocks.append(basis.block(index, coordinates, intrinsic))
            continue
        projection = basis.project(coordinates)
        distinct = len(projection.graph)
        count_floor, metric_floor = row["count_floor"], row["metric_floor"]
        require(row["distinct"] == distinct and row["components"] == projection.components,
                "structural genotype or component census differs")
        require(count_floor >= distinct - 1, "invalid structural count floor")
        if count_floor > three_site_floor(projection, basis.work):
            verify_block(projection, dict(distinct=distinct, components=projection.components,
                                         connectors=count_floor-distinct+1, chart_gain=0, lower=count_floor),
                         basis.work)
        singleton = sum(basis.singleton.get(site, 0) for site in coordinates)
        intrinsic = max(count_floor, singleton)
        block = basis.block(index, coordinates, intrinsic)
        if metric_floor > intrinsic:
            def bound_metric(work):
                result = projected_metric_bound(set(block.projected), len(coordinates), work, shell_portfolio=True)
                return result["lower"]

            native_metric = research_budget(basis.work, bound_metric)
            if metric_floor > native_metric:
                # The research workbench also has checked exact small-cell
                # kernels independent of the metric portfolio.
                native_metric = research_budget(basis.work, lambda work: strengthen_block(
                    block, (), (), (basis.universe,), work, metric=True, shell_portfolio=True)["floor"])
            require(metric_floor <= native_metric, "structural metric claim exceeds replayed bound")
            intrinsic = metric_floor
            block = basis.block(index, coordinates, intrinsic)
        exclusions = row["network_exclusions"]
        require(row["lower"] == intrinsic + exclusions, "changed floor-exclusion accounting")
        if exclusions:
            exact = research_budget(basis.work, lambda work: exact_connector_bound(
                set(block.projected), len(coordinates), intrinsic, work, cutoff_steps=exclusions,
                vertex_limit=30000, max_unseen=10))
            for floor in range(exact.lower, intrinsic + exclusions):
                require(not catalogue(block, floor), "completed graph exists at the excluded intrinsic floor")
        blocks.append(basis.block(index, coordinates, row["lower"]))

    ranks = []
    for row in rank_rows:
        i, j, rank = row["left"], row["right"], row["rank"]
        require(0 <= i < j < len(blocks) and rank > 0, "invalid structural rank endpoints")
        require(incidence_rank(basis.project(sites[i]), basis.project(sites[j]), basis.work) == rank,
                "original observations give a different incidence rank")
        ranks.append((i, j, rank))

    @lru_cache(maxsize=None)
    def families(index):
        block = blocks[index]
        return projected_families(block, block.lower)

    @lru_cache(maxsize=None)
    def split_scope(index, split, present):
        block = blocks[index]
        required, forbidden = ((split,), frozenset()) if present else ((), frozenset({split}))
        return block, required, forbidden, split_cells(basis.universe, required)

    @lru_cache(maxsize=None)
    def split_floor(index, split, present):
        block, required, forbidden, cells = split_scope(index, split, present)
        numerical = NearCutoff([], basis.active, basis.reference_bit, (), 0, {}, 0)
        basis.work.take(len(block.projected) * len(block.coordinates) + 1)
        floor = numerical._bound_block(block, required, forbidden, cells, True)[0]
        if present:
            repeated = len(crossing_genomes(block.projected, split))
            floor = max(floor, block.lower + max(0, repeated - 1))
        return floor

    @lru_cache(maxsize=None)
    def split_metric_floor(index, split, present):
        block, required, forbidden, cells = split_scope(index, split, present)
        return conditional_metric_floor(basis, block, required, forbidden, cells)

    def check_split(row, index, split, present, need):
        checked = split_floor(index, split, present)
        if checked < need:
            checked = max(checked, split_metric_floor(index, split, present))
        require(checked >= need, f"structural clause {row['ordinal']} block {index} "
                f"{'present' if present else 'omitted'} cut {split:#x} claims {need} above {checked}")

    clauses, provenance = [], []
    for row in clause_rows:
        rule, i, j = row["rule"], row["left"], row["right"]
        a, b = row["left_debit"], row["right_debit"]
        li, ri = row["left_cut"], row["right_cut"]
        require(0 <= i < len(blocks) and 0 <= j < len(blocks) and i != j and a > 0 and b > 0,
                "invalid coherent disjunction")
        if rule == 0:
            require(0 <= li < len(cuts) and 0 <= ri < len(cuts) and a == b == 1,
                    "invalid mandatory bridge sources")
            require(cuts[li] in blocks[i].bridges and cuts[ri] in blocks[j].bridges and conflict(cuts[li], cuts[ri]),
                    "named cuts are not incompatible mandatory bridges")
        elif rule in (1, 2):
            require(0 <= li < len(cuts) and 0 <= ri < len(cuts), "torn numeric split disjunction")
            left, right = cuts[li], cuts[ri]
            require(left == right if rule == 1 else conflict(left, right),
                    "split disjunction does not cover every topology")
            check_split(row, i, left, False, blocks[i].lower + a)
            check_split(row, j, right, rule == 1, blocks[j].lower + b)
        elif rule == 3:
            require(li == ri == len(cuts) and a == 1, "invalid repeat-network disjunction")
            left = families(i)

            def repeats(bridges):
                for cut in bridges:
                    basis.work.take(len(blocks[j].projected))
                    if len(crossing_genomes(blocks[j].projected, cut)) > b:
                        return True
                    if b == 1:
                        basis.work.take(len(blocks[j].bridges))
                        if any(conflict(cut, other) for other in blocks[j].bridges):
                            return True
                return False

            require(left and all(repeats(bridges) for _, bridges in left),
                    "a floor graph does not force the paid repeat debit")
        elif rule == 4:
            require(li == ri == len(cuts) and a == b == 1, "invalid pair-network disjunction")
            left, right = families(i), families(j)
            require(left and right, "missing pair of complete attaining graph families")
            for (ga, ca), (gb, cb) in product(left, right):
                basis.work.take(1 + len(ca) * len(cb))
                if any(conflict(x, y) for x in ca for y in cb):
                    continue
                require(not (all(gb.cut_possible(x, basis.work) for x in ca)
                             and all(ga.cut_possible(y, basis.work) for y in cb)),
                        "a pair of compatible attaining graphs survives")
        else:
            require(False, "unknown structural disjunction rule")
        clauses.append(((i, a), (j, b)))
        provenance.append((rule, cuts[li] if li < len(cuts) else None, cuts[ri] if ri < len(cuts) else None))
    residual = sum(singleton for site, singleton in basis.singleton.items() if site not in covered)
    floors = [block.lower for block in blocks]
    intrinsic = sum(floors) + residual
    require(intrinsic == header.get("structural_intrinsic", intrinsic), "reported intrinsic subtotal differs")
    model = dict(floors=floors, ranks=ranks, clauses=clauses)
    if claimed > intrinsic:
        require(model_excludes(model, claimed-intrinsic-1, basis.work), "an integer allocation beats the structural floor")
    binding_score, binding_maxima = 0, ()
    if header.get("structural_allocation_available"):
        from integer_surplus import validate

        require([row["block"] for row in allocation] == list(range(len(blocks))), "torn structural allocation")
        values = [row["value"] for row in allocation]
        require(validate(model, values), "structural allocation violates its proved constraints")
        score = intrinsic + sum(values)
        require(score >= max(intrinsic, claimed) and score == header.get("structural_allocation_score", score),
                "model allocation score differs")
        if header.get("structural_exact"):
            require(score == max(intrinsic, claimed), "model optimum has an open integer gap")
        if header.get("structural_binding_complete"):
            from integer_surplus_bindings import bindings

            model_minimum = score - residual
            require(score == max(intrinsic, claimed), "optimal bindings require closed integer model")
            model.update(intrinsic_floor=sum(floors), incoming=model_minimum,
                         checked_upper=model_minimum, dataset="native")
            proof = dict(candidate=values, modeled_lower=model_minimum,
                         model_minimum_proof=dict(status="excluded"))
            basis.work.take((1 + len(binding_rows)) * (1 + len(blocks) + len(ranks) + len(clauses)))
            allowed = [[] for _ in blocks]
            for row in binding_rows:
                block = row["block"]
                require(0 <= block < len(blocks) and row["ordinal"] == len(allowed[block]),
                        "unordered optimal bindings")
                allowed[block].append(row["value"])
            result = bindings(model, proof)
            require(allowed == [block["allowed"] for block in result["all_blocks"]],
                    "optimal block bindings differ")
            require(header.get("structural_relaxation_twice", result["exact_relaxation_twice"]) ==
                    result["exact_relaxation_twice"], "reported optimal relaxation differs")
            binding_score, binding_maxima = score, tuple(max(values) for values in allowed)
    else:
        require(not allocation and not header.get("structural_exact") and
                not header.get("structural_binding_complete"), "closed structural model lacks an allocation")
    require(header.get("structural_binding_complete") or not binding_rows, "incomplete optimal binding rows")
    proof = StructuralProof(tuple(blocks), tuple(ranks), tuple(clauses), tuple(provenance), residual,
                            binding_score, binding_maxima)
    return proof, max(intrinsic, claimed)


def contact_floor(projection, work, ceiling=None):
    """Verified count/contact floor, optionally stopping at a claimed debit."""
    distinct = len(projection.graph)
    if projection.components <= 1:
        return distinct - 1
    from replay_multiblock import contact_index, cover_possible

    catalog = projection.contacts(work)
    indexed = contact_index(catalog, projection.components, work)
    start = (projection.components + max(map(int.bit_count, catalog)) - 1) // max(map(int.bit_count, catalog))
    for unseen in range(start, projection.components + 1):
        bound = distinct - 1 + unseen
        if (ceiling is not None and bound >= ceiling) or cover_possible(indexed, unseen, work):
            return bound
    raise ValueError("projected contact census has no cover")


def projected_floor(basis, sites, goal):
    """Prove a proposed independent projected floor without using its value as a premise."""
    from exact_connectors import exact_connector_bound
    from forced_block_bounds import projected_metric_bound, strengthen_block

    floor = max(sum(basis.singleton.get(site, 0) for site in sites),
                contact_floor(basis.project(sites), basis.work, ceiling=goal))
    if floor >= goal:
        return floor
    block = basis.block(0, sites, floor)
    if len(block.projected) > 1:
        metric = research_budget(basis.work, lambda work: projected_metric_bound(
            set(block.projected), len(sites), work, shell_portfolio=True)["lower"])
        floor = max(floor, metric)
    if floor < goal:
        local = research_budget(basis.work, lambda work: strengthen_block(
            block, (), (), (basis.universe,), work, metric=True, shell_portfolio=True)["floor"])
        floor = max(floor, local)
    if floor < goal:
        trial = research_budget(basis.work, lambda work: exact_connector_bound(
            set(block.projected), len(sites), floor, work, cutoff_steps=goal-floor,
            vertex_limit=30000, max_unseen=10))
        floor = trial.lower
    return floor


@dataclass(frozen=True)
class WeightedProof:
    inequalities: dict
    selected: dict
    kinds: dict
    packing: object


def fraction_row(row):
    require(type(row["numerator"]) is int and row["numerator"] >= 0 and
            type(row["denominator"]) is int and row["denominator"] > 0, "invalid exact proof fraction")
    return Fraction(row["numerator"], row["denominator"])


def verify_weighted(header, rows, basis, structure):
    research_imports()
    from joint_column_proof import ColumnInequality, Congruence, column_bound, replay_packing, replay_parity, surplus_sum_bound

    groups = ordinal_rows(rows["topology_certify_weight_row"], "unordered weighted proof rows")
    selected = ordinal_rows(rows["topology_certify_weight_selection"], "unordered selected weights")
    dual_rows = ordinal_rows(rows["topology_certify_weight_dual"], "unordered dual weights")
    require(len(groups) == header.get("weight_rows", 0) and len(selected) == header.get("weight_selection_rows", 0) and
            len(dual_rows) == header.get("weight_dual_rows", 0), "torn weighted proof tables")
    support = [list() for _ in groups]
    for row in rows["topology_certify_weight_site"]:
        group = row["row"]
        require(0 <= group < len(groups) and row["ordinal"] == len(support[group]), "unordered weighted coordinates")
        support[group].append((row["site"], fraction_row(row)))
    marker_rows = rows["topology_certify_weight_marker"]
    require(len(marker_rows) == header.get("weight_marker_rows", 0), "torn original marker table")
    markers = [[] for _ in groups]
    for row in marker_rows:
        group = row["row"]
        require(0 <= group < len(groups) and row["ordinal"] == len(markers[group]), "unordered weighted marker coordinates")
        markers[group].append(row["site"])
    component_rows = rows["topology_certify_weight_component"]
    require(len(component_rows) == header.get("weight_component_rows", 0), "torn weighted component table")
    components = [[] for _ in groups]
    for row in component_rows:
        group = row["row"]
        require(0 <= group < len(groups) and row["ordinal"] == len(components[group]), "unordered weighted component membership")
        components[group].append(row["block"])
    claimed = header.get("weighted_lower", 0)
    banks = rows["topology_certify_weight_bank"]
    congruence_rows = rows["topology_certify_weight_congruence"]
    require(len(banks) == header.get("weight_bank_rows", 0) and
            len(congruence_rows) == header.get("weight_congruence_rows", 0), "torn parity proof")
    if not groups and not selected:
        require(not claimed and not support and not dual_rows and not banks and not congruence_rows,
                "weighted claim missing the original-coordinate ledger")
        return None, 0

    singletons = {site: basis.singleton.get(site, 0) for site in range(1, len(basis.reference) + 1)}
    checked = {}
    kinds = {}
    originals = structure.blocks if structure else ()
    blocks = [column_bound(sorted(block.coordinates), block.lower, singletons) for block in originals]

    def covers(proposal, verified):
        return proposal.coefficients == verified.coefficients and proposal.excess <= verified.excess

    for row, coordinates in zip(groups, support, strict=True):
        index, kind = row["ordinal"], row["kind"]
        left, right, witness = row["left"], row["right"], row["witness"]
        sites = tuple(site for site, _ in coordinates)
        require(row["count"] == len(sites) and tuple(sorted(set(sites))) == sites and
                all(site in singletons for site in sites) and all(factor > 0 for _, factor in coordinates),
                "foreign, unordered or duplicate original term coordinates")
        excess = fraction_row(row)
        row_bound = ColumnInequality(tuple(coordinates), excess)
        if kind == 0:
            require(all(factor == 1 for _, factor in coordinates), "nonunit projected group coefficients")
            absolute = sum(singletons[site] for site in sites) + excess
            require(absolute.denominator == 1, "projected count proof is integral")
            limit = int(absolute)
            require(projected_floor(basis, sites, limit) >= limit,
                    "weighted projected claim exceeds independent floor")
        elif kind == 1:
            require(0 <= left < len(blocks) and covers(row_bound, blocks[left]), "foreign intrinsic weighted row")
        elif kind == 2:
            pair = min(left, right), max(left, right), witness
            require(structure and pair in structure.ranks and
                    covers(row_bound, surplus_sum_bound(blocks, pair[:2], witness)),
                    "foreign or overstated incidence weighted row")
        elif kind == 3:
            require(structure and 0 <= witness < len(structure.clauses), "missing weighted threshold proof")
            clause = structure.clauses[witness]
            require(set(at for at, _ in clause) == {left, right}, "weighted clause changes verified endpoints")
            by_site = dict(coordinates)
            expected_sites, terms, absolute = set(), [], Fraction(0)
            for block_id, threshold in clause:
                scope = {site for site, _ in blocks[block_id].coefficients}
                factors = {by_site.get(site) for site in scope}
                require(len(factors) == 1 and None not in factors, "inconsistent block threshold coefficients")
                factor, = factors
                expected_sites |= scope
                terms.append(factor * threshold)
                absolute += factor * blocks[block_id].excess
            require(set(sites) == expected_sites and excess <= absolute + min(terms), "unproved weighted threshold row")
        elif kind == 4:
            require(0 <= left < len(blocks) and all(factor == 1 for _, factor in coordinates),
                    "foreign marked projection anchor")
            anchor = originals[left]
            remaining = tuple(markers[index])
            require(remaining and tuple(sorted(set(remaining))) == remaining and
                    set(remaining).isdisjoint(anchor.coordinates) and set(remaining) | set(anchor.coordinates) == set(sites),
                    "marked term omits its anchor or has foreign coordinates")
            from near_cutoff import NearCutoff, split_cells
            from genome_repeat_bound import RepeatedGenomeFloors

            marker_masks = tuple(basis.original_cut(site) for site in remaining)
            unique = tuple(sorted(set(marker_masks)))
            require(len(unique) <= 3, "too many binary markers in a weighted group")
            numerical = NearCutoff([], basis.active, basis.reference_bit, (), 0, {}, 0)
            local = replace(anchor, index=0)
            repeat = RepeatedGenomeFloors((local,))
            needed = excess + sum(singletons[site] for site in sites)
            for choices in product((False, True), repeat=len(unique)):
                required = tuple(mask for mask, present in zip(unique, choices, strict=True) if present)
                forbidden = frozenset(unique) - set(required)
                if any(conflict(a, b) for a, b in combinations(required, 2)):
                    continue
                cells = split_cells(basis.universe, required)
                marker_floor = sum(1 + (mask in forbidden) for mask in marker_masks)
                basis.work.take(len(anchor.projected) * (1 + len(anchor.coordinates) + len(required)))
                basic = numerical._bound_block(anchor, required, forbidden, cells, True)[0]
                checked_arm = max(basic, repeat(local, required, forbidden, cells))
                if checked_arm + marker_floor < needed:
                    checked_arm = max(checked_arm, conditional_metric_floor(basis, anchor, required, forbidden, cells))
                for mask in unique:
                    if checked_arm + marker_floor >= needed:
                        break
                    must, ban = ((mask,), ()) if mask in required else ((), (mask,))
                    relaxed = conditional_metric_floor(basis, anchor, must, ban, split_cells(basis.universe, must))
                    checked_arm = max(checked_arm, relaxed)
                require(checked_arm + marker_floor >= needed, f"marked group {index} anchor {left} original sites {remaining} "
                        f"claims {needed} above {checked_arm + marker_floor} in arm {choices}")
        elif kind == 5:
            require(len(sites) == 3 and all(factor == 1 for _, factor in coordinates), "invalid integral triangle support")
            price = 0
            for a, b in combinations(sites, 2):
                pair_base = singletons[a] + singletons[b]
                price += max(0, contact_floor(basis.project((a, b)), basis.work) - pair_base)
            require(excess <= (price + 1) // 2, "integral triangle excess exceeds pair proof")
        elif kind == 6:
            ids = components[index]
            require(structure and ids and len(ids) == len(set(ids)) and all(0 <= slot < len(blocks) for slot in ids),
                    "invalid weighted threshold component")
            paid = surplus_sum_bound(blocks, ids, 0)
            require(row_bound.coefficients == paid.coefficients, "weighted component changes its original coordinates")
            debit = row_bound.excess - paid.excess
            if debit > 0:
                require(debit.denominator == 1, "weighted component debit is integral")
                local = {slot: at for at, slot in enumerate(ids)}
                basis.work.take(len(structure.ranks) + len(structure.clauses))
                induced_ranks = {}
                for first, last, rank in structure.ranks:
                    if first in local and last in local:
                        edge = tuple(sorted((local[first], local[last])))
                        induced_ranks[edge] = max(induced_ranks.get(edge, 0), rank)
                clauses = [tuple((local[slot], threshold) for slot, threshold in clause)
                           for clause in structure.clauses if all(slot in local for slot, _ in clause)]
                model = dict(floors=[originals[slot].lower for slot in ids], clauses=clauses,
                             ranks=[(*edge, rank) for edge, rank in sorted(induced_ranks.items())])
                require(model_excludes(model, int(debit)-1, basis.work), "weighted component debit exceeds its induced model")
        else:
            require(False, "unknown weighted proof rule")
        require(kind == 4 or not markers[index], "marker coordinates belong to a different proof rule")
        require(kind == 6 or not components[index], "component membership belongs to a different proof rule")
        checked[index] = row_bound
        kinds[index] = kind, left, right, witness
    allocation = {}
    for row in selected:
        require(row["row"] not in allocation, "duplicate selected original-site row")
        allocation[row["row"]] = fraction_row(row)
    dual = {}
    for row in dual_rows:
        require(row["site"] not in dual, "duplicate original-coordinate dual")
        dual[row["site"]] = fraction_row(row)
    packing = replay_packing(singletons, checked, allocation, dual if dual_rows else None)
    rational = fraction_row(dict(numerator=header["weighted_numerator"], denominator=header["weighted_denominator"]))
    require(packing.rational_lower == rational, "weighted aggregate differs from rechecked exact packing")
    if dual_rows:
        claimed_dual = fraction_row(dict(numerator=header["weighted_dual_numerator"],
                                         denominator=header["weighted_dual_denominator"]))
        require(packing.rational_dual == claimed_dual and
                packing.proves_optimum == bool(header["weighted_optimal"]), "weighted dual objective differs")
    else:
        require(not header.get("weighted_optimal"), "finite portfolio optimum lacks its dual")
    final = packing.lower
    if banks or congruence_rows:
        grouped = defaultdict(dict)
        for row in banks:
            bank = grouped[row["bank"]]
            require(row["ordinal"] == len(bank) and row["row"] not in bank, "duplicate parity bank weight")
            bank[row["row"]] = fraction_row(row)
        require(tuple(grouped) == tuple(range(len(grouped))), "missing parity bank")
        multipliers = {}
        for row in ordinal_rows(congruence_rows, "unordered parity congruence"):
            require(row["row"] not in multipliers, "duplicate congruence equality")
            # The receipt field reader keeps negative integers as strings.
            multipliers[row["row"]] = int(row["multiplier"])
        proof = replay_parity(singletons, checked, list(grouped.values()),
                              Congruence(header["weight_modulus"], multipliers))
        require(proof.excluded_score == header["weight_excluded_score"], "parity excludes a different integer score")
        final = max(final, proof.lower)
    require(claimed == final, "weighted endpoint differs from exact rational and parity recheck")
    return WeightedProof(checked, allocation, kinds, packing), final


class ScopedPricing:
    """Reconstruct case prices from selected groups and the checked split scope."""

    def __init__(self, basis, structure, weighted, palette_floor):
        research_imports()
        from near_cutoff import NearCutoff

        self.basis = basis
        self.structure = structure
        self.weighted = weighted
        self.palette_floor = palette_floor
        self.numerical = NearCutoff([], basis.active, basis.reference_bit, (), 0, {}, 0)
        self.blocks = lru_cache(maxsize=2048)(lambda sites, lower: basis.block(0, sites, lower))
        self.cells = lru_cache(maxsize=256)(self._cells)
        self.palettes = lru_cache(maxsize=256)(self._palettes)
        self.sites = lru_cache(maxsize=256)(self._sites)
        self.groups = lru_cache(maxsize=2048)(self._group)
        self.catalogues = lru_cache(maxsize=16)(self._catalogue)
        self.exact = lru_cache(maxsize=32)(self._exact)
        self.wide_groups = lru_cache(maxsize=64)(self._wide_group)
        self.catalogue_floors = []

    def _palettes(self, required):
        basis = self.basis
        patterns = tuple(dict.fromkeys(basis.active.values()))
        return dict(zip(patterns, self.palette_floor(patterns, required, basis.universe.bit_count(),
                                                     basis.work), strict=True))

    def _cells(self, required):
        from near_cutoff import split_cells

        self.basis.work.take((len(required) + 1) ** 2)
        return split_cells(self.basis.universe, required)

    def _sites(self, required, forbidden, deep=True):
        basis = self.basis
        palettes = self.palettes(required) if deep and required else None
        basis.work.take(len(basis.active))
        prices = ({site: palettes[pattern] for site, pattern in basis.active.items()}
                  if palettes else dict(basis.singleton))
        for site, mask in basis.split.items():
            basis.work.take(1 + len(required))
            if mask in forbidden or any(conflict(mask, cut) for cut in required):
                prices[site] = max(prices[site], 2)
        return prices

    def _repeat_bound(self, block, required, forbidden, cells, deep):
        from genome_repeat_bound import RepeatedGenomeFloors

        if deep:
            return RepeatedGenomeFloors((block,))(block, required, forbidden, cells)
        observed = block.projected.values()
        if not required:
            return block.lower
        shared = [sum(bool(tips & cut and tips & ~cut) for tips in observed) for cut in required]
        copies = sum(sum(bool(tips & cell) for cell in cells) - 1 for tips in observed)
        # A zero cut can identify at most one straddling genotype; all
        # other named copies must occupy separate vertices on the tree.
        return block.lower + max(0, copies - sum(bool(count) for count in shared), max(shared) - 1)

    def _group(self, sites, lower, required, forbidden, deep=True):
        basis = self.basis
        block = self.blocks(sites, lower)
        if not required and (not (block.bridges & forbidden) and
                             not any(mask in forbidden for _, mask, _ in block.binary)):
            return lower
        cells = self.cells(required)
        basis.work.take(len(block.projected) * (1 + len(required) + len(cells)) + len(sites))
        debit = self._repeat_bound(block, required, forbidden, cells, deep)
        split_floor = self.numerical._bound_block(block, required, forbidden, cells, deep)[0]
        singles = sum(self.sites(required, forbidden, deep).get(site, 0) for site in sites)
        return max(lower, debit, split_floor, singles)

    def _wide_group(self, sites):
        # A visible state tuple, rather than a 64-bit Hamming genome,
        # preserves all named genotype equalities in a wide selected term.
        basis = self.basis
        groups = [basis.universe]
        for site in sites:
            states = basis.active.get(site)
            if states:
                basis.work.take(len(groups) * len(states))
                groups = [side for mask in groups for state in states if (side := mask & state)]
        return dict(enumerate(groups))

    def wide_price(self, sites, floor, required, forbidden, deep=True):
        basis = self.basis
        groups = self.wide_groups(sites)
        cells = self.cells(required)
        basis.work.take(len(groups) * (1 + len(required) + len(cells)) + len(sites))
        block = SimpleNamespace(index=0, lower=floor, projected=groups)
        return self._repeat_bound(block, required, forbidden, cells, deep)

    def _catalogue(self, sites, original):
        from near_floor_signatures import ExactFloorChecker

        basis = self.basis
        block = self.blocks(sites, original)
        catalogue_work = min(6_000_000, basis.work.left)
        checker = ExactFloorChecker(block, basis.universe, catalog_work=catalogue_work)
        basis.work.take(checker.work)
        return checker

    def _exact(self, sites, original, required, forbidden, plus_one=True):
        from near_floor_signatures import check_plus_one

        basis = self.basis
        checker = self.catalogues(sites, original)
        if not plus_one:
            checked = research_budget(basis.work, lambda work: checker.certificate(required, forbidden, work))
            return dict(lower=checked["floor"], status="exact_floor", floor_case=checked), len(checker.networks)
        block = self.blocks(sites, original)
        result = research_budget(basis.work, lambda work: check_plus_one(
            block, basis.universe, checker, required, forbidden, work))
        return result, len(checker.networks)

    def verify_catalogue(self, check, required, forbidden):
        weighted_row = "weighted_row" in check
        require(weighted_row != ("block" in check), "cutoff connector needs one original projection owner")
        coherent = check.get("coherent", 0)
        require(type(coherent) is int and coherent in (0, 1), "foreign connector scope proof method")
        if weighted_row:
            slot = check["weighted_row"]
            weighted = self.weighted
            require(weighted and type(slot) is int and weighted.selected.get(slot, 0) > 0,
                    "cutoff connector uses an unselected weighted term")
            term = weighted.inequalities[slot]
            sites = tuple(site for site, slope in term.coefficients if slope == 1)
            require(1 <= len(sites) <= 32 and len(sites) == len(term.coefficients) and
                    sites == tuple(sorted(set(sites))), "invalid weighted connector projection")
            original = sum(self.basis.singleton.get(site, 0) for site in sites) + term.excess
            original = -(-original.numerator // original.denominator)
        else:
            slot = check["block"]
            require(self.structure and type(slot) is int and 0 <= slot < len(self.structure.blocks),
                    "cutoff connector uses a foreign original block")
            block = self.structure.blocks[slot]
            sites, original = block.coordinates, block.lower

        lower = check["lower"]
        require(type(lower) is int and lower > original and
                (not (weighted_row or coherent) or lower == original + 1 and not check["next_graphs"]),
                "cutoff connector claims an unsupported score increment")
        required = tuple(sorted(required))
        graph, exact_count = self.exact(sites, original, required, forbidden, lower > original + 1)
        exact = graph["floor_case"]
        work = self.basis.work
        if not exact["complete"] or (graph["status"] in ("work_cap", "vertex_cap") and lower > graph["lower"]):
            work.take(work.left + 1)
        require(check["exact_graphs"] == exact_count, "incorrect exact connector family count")
        if coherent and lower > graph["lower"]:
            checker = self.catalogues(sites, original)
            require(not any(spanning_scope_possible(checker.networks[index][0], required, forbidden, work)
                            for index in exact["retained"]), "unproved coherent connector exclusion")
        else:
            require(lower <= graph["lower"], "unproved scoped connector exclusion")
        if lower > original + 1:
            counts = graph["counts"]
            require(check["next_graphs"] == counts["repeat_tests"] + counts["distinct_tests"],
                    "incorrect next-floor graph coverage")
        return frozenset(sites)

    def price(self, required, forbidden, *, exact=False, deep=True):
        if required & forbidden or any(conflict(a, b) for a, b in combinations(required, 2)):
            return None
        basis = self.basis
        required, forbidden = tuple(sorted(required)), frozenset(forbidden)
        if not required and not forbidden:
            singles = basis.singleton
        else:
            singles = self.sites(required, forbidden, deep)

        def block_price(sites, floor):
            ordinary = self.groups(sites, floor, required, forbidden, deep)
            for coordinates, must, ban, proven in self.catalogue_floors:
                if coordinates == frozenset(sites) and must.issubset(required) and ban <= forbidden:
                    ordinary = max(ordinary, proven)
            if exact and ordinary < floor + 2:
                # Graph proofs are independent of palette borrowing. Choose
                # the largest of the sealed prices over this exact domain.
                graph, _ = self.exact(sites, floor, required, forbidden)
                return max(ordinary, graph["lower"])
            return ordinary

        value = sum(singles.values())
        structural = self.structure
        prices = []
        if structural:
            paid = set()
            for block in structural.blocks:
                price = block_price(block.coordinates, block.lower)
                prices.append(price)
                paid.update(block.coordinates)
            value = max(value, sum(prices) + sum(price for site, price in singles.items() if site not in paid))
        weighted = self.weighted
        if weighted:
            total = sum((1 - weighted.packing.loads.get(site, 0)) * price for site, price in singles.items())
            for i, allocation in weighted.selected.items():
                row = weighted.inequalities[i]
                kind, left, right, witness = weighted.kinds[i]
                support = tuple(site for site, _ in row.coefficients)
                original = row.excess + sum(basis.singleton.get(site, 0) * slope
                                            for site, slope in row.coefficients)
                scoped = max(original, sum(singles.get(site, 0) * slope for site, slope in row.coefficients))
                factors = {slope for _, slope in row.coefficients}
                if len(factors) == 1:
                    factor, = factors
                    local = original / factor
                    local = -(-local.numerator // local.denominator)
                    regional = (block_price(support, local) if len(support) <= 32 else
                                self.wide_price(support, local, required, forbidden, deep))
                    scoped = max(scoped, factor * regional)
                if kind == 2:
                    scoped = max(scoped, prices[left] + prices[right])
                if kind == 3:
                    by_site = dict(row.coefficients)
                    alternatives = [(at, by_site[structural.blocks[at].coordinates[0]],
                                     structural.blocks[at].lower + threshold)
                                    for at, threshold in structural.clauses[witness]]
                    alternative_base = sum(prices[at] * factor for at, factor, _ in alternatives)
                    rule, first, second = structural.clause_evidence[witness]
                    if rule == 1 and first == second:
                        focus = None
                        if first in required:
                            focus = structural.clauses[witness][1][0]
                        elif first in forbidden or any(conflict(first, mask) for mask in required):
                            focus = structural.clauses[witness][0][0]
                        if focus is not None:
                            alternatives = [item for item in alternatives if item[0] == focus]
                    unpaid = min(factor * max(0, bound - prices[at]) for at, factor, bound in alternatives)
                    scoped = max(scoped, alternative_base + unpaid)
                if kind == 4:
                    anchor = structural.blocks[left]
                    marker_sites = set(support) - set(anchor.coordinates)
                    scoped = max(scoped, prices[left] + sum(singles.get(site, 0) for site in marker_sites))
                total += allocation * scoped
            value = max(value, -(-total.numerator // total.denominator) if isinstance(total, Fraction) else total)
        return value

    def scoped_surplus_excludes(self, required, forbidden, target, *, deep=True):
        structural = self.structure
        if not structural:
            return False
        bindings = structural.binding_score == target and structural.binding_maxima
        required, forbidden = tuple(sorted(required)), frozenset(forbidden)
        prices = self.sites(required, forbidden, deep) if required or forbidden else self.basis.singleton
        paid = set()
        floors = []
        for block in structural.blocks:
            lower = self.groups(block.coordinates, block.lower, required, forbidden, deep)
            for coordinates, must, ban, proven in self.catalogue_floors:
                if coordinates == frozenset(block.coordinates) and must.issubset(required) and ban <= forbidden:
                    lower = max(lower, proven)
            floors.append(lower)
            paid.update(block.coordinates)
        self.basis.work.take(len(prices) + len(structural.ranks) + len(structural.clauses))
        covered = sum(floors) + sum(price for site, price in prices.items() if site not in paid)
        if covered > target:
            return True
        charges = [floor - block.lower for floor, block in zip(floors, structural.blocks, strict=True)]
        if bindings and any(charge > upper for charge, upper in zip(charges, bindings, strict=True)):
            return True
        ranks = [(a, b, effective) for a, b, rank in structural.ranks
                 if (effective := rank - charges[a] - charges[b]) > 0]
        clauses = []
        for row, (kind, first, second) in zip(structural.clauses, structural.clause_evidence, strict=True):
            choices = row
            if kind == 1 and first == second and len(row) == 2:
                if first in required:
                    choices = row[1:]
                elif first in forbidden or any(conflict(first, cut) for cut in required):
                    choices = row[:1]
            effective = tuple((index, threshold - charges[index]) for index, threshold in choices)
            if all(threshold > 0 for _, threshold in effective):
                clauses.append(effective)
        if not ranks and not clauses:
            return False
        # All original owners were charged above. Extra score in an owner
        # absent from the residual model cannot satisfy any remaining row.
        active = sorted({slot for a, b, _ in ranks for slot in (a, b)} |
                        {slot for clause in clauses for slot, _ in clause})
        compact = {slot: index for index, slot in enumerate(active)}
        model = dict(floors=[floors[slot] for slot in active],
                     ranks=[(compact[a], compact[b], rank) for a, b, rank in ranks],
                     clauses=[tuple((compact[slot], need) for slot, need in clause) for clause in clauses])
        return model_excludes(model, target - covered, self.basis.work)


def verify_reprice(header, rows, basis, structural, weighted, palette_floor, prior_floor):
    results = ordinal_rows(rows["topology_certify_reprice"], "unordered cutoff attempts")
    require(len(results) == header.get("reprice_rows", 0), "torn fresh-cutoff results")
    attempts, cut_table, catalogues = defaultdict(list), defaultdict(list), defaultdict(list)
    for row in rows["topology_certify_reprice_case"]:
        attempts[row["attempt"]].append(row)
    for row in rows["topology_certify_reprice_cut"]:
        cut_table[row["attempt"]].append(row)
    for row in rows["topology_certify_reprice_catalogue"]:
        catalogues[row["attempt"]].append(row)
    require(set(attempts) | set(cut_table) | set(catalogues) <= set(range(len(results))), "orphan cutoff evidence")
    if not results:
        return 0, {}
    pricing = ScopedPricing(basis, structural, weighted, palette_floor)
    floor = 0
    scopes = {}
    for attempt_id, result in enumerate(results):
        target = result["target"]
        require(not header["upper_available"] or target < header["upper_bound"] or
                (header.get("incumbent") == "refinement" and target == header["upper_bound"]),
                "cutoff exceeds the verified improving target")
        cuts = decode_cuts(cut_table[attempt_id], result["cuts"], basis)
        cases = ordinal_rows(attempts[attempt_id], "unordered cutoff cases")
        require(len(cases) == result["cases"], "torn split-case rows")
        catalog = ordinal_rows(catalogues[attempt_id], "unordered cutoff catalogues")
        require(len(catalog) == result.get("catalogues", 0), "torn cutoff graph receipts")
        pricing.catalogue_floors = []
        required, forbidden = set(), set()
        required_order = []
        excluded = False
        histories = {(0, 0): (frozenset(), frozenset())}

        def reprice(must, ban, claim):
            # A previously proved unconditional bound also holds under
            # every stricter branch. Recompute only stronger branch claims.
            if claim <= max(prior_floor, floor):
                return
            price = pricing.price(must, ban, deep=False)
            if price is not None and price < claim:
                if pricing.scoped_surplus_excludes(must, ban, claim - 1, deep=False):
                    return
                price = pricing.price(must, ban)
            if price is not None and price < claim:
                if pricing.scoped_surplus_excludes(must, ban, claim - 1):
                    return
                price = pricing.price(must, ban, exact=True)
            require(price is None or price >= claim,
                    f"cutoff arm claims {claim} above independently replayed {price}")

        def verify_catalogues(count):
            require(len(pricing.catalogue_floors) <= count <= len(catalog), "stale proved catalogue prefix")
            for check in catalog[len(pricing.catalogue_floors):count]:
                scope = check["prior_required"], check["prior_forbidden"]
                require(scope in histories, "cutoff connector used a foreign split scope")
                true, false = histories[scope]
                sites = pricing.verify_catalogue(check, true, false)
                pricing.catalogue_floors.append((sites, true, false, check["lower"]))

        for case in cases:
            require(not excluded and case["prior_required"] == len(required) and
                    case["prior_forbidden"] == len(forbidden), "split case does not use this verified parent scope")
            cut_index = case["cut"]
            require(0 <= cut_index < len(cuts), "missing cutoff mask")
            cut = cuts[cut_index]
            require(cut not in required and cut not in forbidden, "spent cutoff split repeated")
            if case["site"]:
                require(basis.original_cut(case["site"]) == cut, "named case mask differs from original binary split")

            verify_catalogues(case.get("prior_catalogues", len(pricing.catalogue_floors)))
            on, off = case["present_lower"], case["omitted_lower"]
            reprice(required | {cut}, forbidden, on)
            reprice(required, forbidden | {cut}, off)
            if on > target and off > target:
                admitted = 3
                excluded = True
            elif off > target:
                admitted = 1
                required.add(cut)
                required_order.append(cut)
            elif on > target:
                admitted = 2
                forbidden.add(cut)
            else:
                admitted = 0
            require(case["admitted"] == admitted, "cutoff split admission is not justified by both arms")
            histories[len(required), len(forbidden)] = frozenset(required), frozenset(forbidden)
        verify_catalogues(len(catalog))
        if result.get("scope_lower", 0):
            scope_floor = result["scope_lower"]
            reprice(required, forbidden, scope_floor)
            excluded |= scope_floor > target
        require(result["required"] == len(required) and result["forbidden"] == len(forbidden) and
                bool(result["excluded"]) == excluded, "cutoff summary disagrees with proved scope")
        expected = target + 1 if excluded else target
        require(result["lower"] <= expected, "cutoff-specific bound escaped its target")
        if excluded:
            floor = max(floor, expected)
        scopes[attempt_id] = target, required, forbidden, tuple(required_order)
    return floor, scopes


def incidence_rank(first, second, work):
    """Compute |edges| - |vertices| + |components| in the distinct-pair graph."""
    require(len(first.genomes) == len(second.genomes), "foreign projected named rank")
    work.take(len(first.genomes))
    edges = set(zip(first.genomes, second.genomes, strict=True))
    representatives = {}

    def root(vertex):
        representatives.setdefault(vertex, vertex)
        while representatives[vertex] != vertex:
            work.take()
            parent = representatives[vertex]
            representatives[vertex] = representatives[parent]
            vertex = parent
        return vertex

    rank = 0
    for left, right in edges:
        work.take()
        a = root((0, left))
        b = root((1, right))
        if a == b:
            rank += 1
        else:
            representatives[a] = b
    return rank


def model_excludes(model, target, work):
    """Independently decide an inclusive integer surplus budget."""
    if target < 0:
        return True
    research_imports()
    from integer_surplus import Search, caps, check_model

    check_model(model)
    # Charge reconstruction of the entire threshold relaxation at each search
    # node. The solver's own finite node and unit-cover caps also apply.
    graph_work = (len(model["floors"]) + sum(rank for _, _, rank in model["ranks"])
                  + sum(threshold for clause in model["clauses"] for _, threshold in clause) + 1)
    node_cap = min(2048, work.left // graph_work)
    if not node_cap:
        work.take(work.left + 1)

    class IndependentSearch(Search):
        def step(self, low, high, depth=0):
            work.take(graph_work)
            return super().step(low, high, depth)

    solver = IndependentSearch(model, target, node_cap, 1200)
    allocation = solver.step([0] * len(model["floors"]), caps(model))
    if allocation is not None:
        return False
    if solver.open:
        work.take(work.left + 1)
    return True


def refinement_scaffold(basis, required, forbidden):
    """Build the disjoint child slots for each required named clade."""
    full = basis.reference_bit - 1
    require(not any(mask & ~full or not 1 < mask.bit_count() < full.bit_count()
                    for mask in required | forbidden), "foreign or trivial refinement cut")
    if required & forbidden or any(conflict(a, b) for a, b in combinations(required, 2)):
        return None

    def children(region):
        eligible = sorted((mask for mask in required if mask != region and mask & region == mask),
                          key=lambda mask: (-mask.bit_count(), mask))
        nested, used = [], 0
        for mask in eligible:
            basis.work.take()
            if not used & mask:
                nested.append(mask)
                used |= mask
        remainder = region & ~used
        while remainder:
            leaf = remainder & -remainder
            remainder ^= leaf
            nested.append(leaf)
        return tuple(nested)

    return {region: children(region) for region in (*required, full)}


def refinement_minimum(basis, scaffold, forbidden):
    """Score each binary refinement allowed by the checked clade scaffold."""
    if scaffold is None:
        return dict(possible=0, tested=0, feasible=0, minimum=None, maximum_arity=0)

    def shapes(units):
        if len(units) == 1:
            leaf, = units
            if leaf.bit_count() == 1:
                yield leaf
            else:
                yield from shapes(scaffold[leaf])
            return
        for subset in range(1, (1 << len(units)) - 1, 2):
            basis.work.take()
            left = tuple(mask for i, mask in enumerate(units) if subset & (1 << i))
            right = tuple(mask for i, mask in enumerate(units) if not subset & (1 << i))
            for a in shapes(left):
                for b in shapes(right):
                    yield a, b

    def covered(tree):
        if isinstance(tree, int):
            return tree
        left, right = tree
        a, b = covered(left), covered(right)
        if a is None or b is None or a | b in forbidden:
            return None
        return a | b

    def score(tree, states):
        if isinstance(tree, int):
            for index, tips in enumerate(states):
                if tree & tips:
                    return 1 << index, 0
            raise ValueError("refinement leaf disappeared from original partition")
        a, paid_a = score(tree[0], states)
        b, paid_b = score(tree[1], states)
        common = a & b
        return common or a | b, paid_a + paid_b + (0 if common else 1)

    minimum = None
    tested = feasible = 0
    arity = max(map(len, scaffold.values()))
    patterns = [(states, next(i for i, group in enumerate(states) if group & basis.reference_bit), weight)
                for states, weight in Counter(basis.active.values()).items()]
    for tree in shapes(scaffold[basis.reference_bit - 1]):
        basis.work.take(1 + len(basis.observations))
        tested += 1
        if covered(tree) is None:
            continue
        feasible += 1
        total = 0
        for states, reference_state, weight in patterns:
            basis.work.take(len(basis.observations))
            masks, paid = score(tree, states)
            total += weight * (paid + (0 if masks & (1 << reference_state) else 1))
        minimum = total if minimum is None else min(minimum, total)
    return dict(possible=tested, tested=tested, feasible=feasible, minimum=minimum, maximum_arity=arity)


def verify_refinements(header, rows, basis, scopes, checked_full_splits):
    refinements = ordinal_rows(rows["topology_certify_refinement"], "unordered verified refinement cases")
    require(len(refinements) == header.get("refinement_rows", 0), "torn refinement result")
    lower = 0
    attained = None
    for row in refinements:
        target = row["target"]
        if row["scope"] == "legacy":
            if checked_full_splits is None:
                basis.work.take(basis.work.left + 1)
            prefix = "pre_refinement_" if header.get("incumbent") == "refinement" else ""
            require(header[prefix + "target_available"] and header[prefix + "target"] == target and checked_full_splits,
                    "refinement has no verified legacy forcing scope")
            required_order = tuple(basis.original_cut(split["site"]) for split in checked_full_splits)
            required = set(required_order)
            forbidden = set()
        else:
            require(row["scope"] == "reprice" and row["attempt"] in scopes, "refinement has no checked cutoff scope")
            previous, required, forbidden, required_order = scopes[row["attempt"]]
            require(target == previous, "refinement uses a different cutoff scope")
        require(row["minimum_available"] <= row["complete"] and row["target_excluded"] <= row["complete"],
                "incomplete enumeration asserts exact scope")
        chart = row.get("chart", 0)
        require(type(chart) is int and chart in (0, 1), "unknown refinement proof method")
        local = row.get("local_exclusion", 0)
        require(type(local) is int and 0 <= local <= len(required_order) and
                (not local or chart and row["complete"] and row["target_excluded"] and not row["minimum_available"]),
                "local chart exclusion has no corresponding proved mandatory region")
        if not row["complete"]:
            continue
        require(row.get("active_columns", len(basis.active)) == len(basis.active), "refinement original columns differ")
        scaffold = refinement_scaffold(basis, required, forbidden)
        if chart:
            arity = max(map(len, scaffold.values())) if scaffold is not None else 0
            require(row["maximum_arity"] == arity and row["tested"] == row["feasible"] == 0,
                    "chart refinement coverage differs")
            region = required_order[local - 1] if local else None
            minimum = cutoff_minimum(basis, scaffold, forbidden, target, region) if scaffold is not None else None
            require(not local or minimum is None, "local chart still admits the whole bound")
        else:
            checked = refinement_minimum(basis, scaffold, forbidden)
            require(row["possible_available"] and
                    all(row[key] == checked[key] for key in ("possible", "tested", "feasible", "maximum_arity")),
                    "refinement coverage differs")
            minimum = checked["minimum"]
        require(row["minimum_available"] == (minimum is not None) and
                row["minimum"] == (minimum if minimum is not None else 0), "checked refinement minimum differs")
        excluded = minimum is None or minimum > target
        require(row["target_excluded"] == excluded, "refinement claims an unresolved cutoff")
        if excluded:
            lower = max(lower, target + 1)
        if chart and row["scope"] == "reprice" and minimum is not None:
            attained = minimum if attained is None else min(attained, minimum)
    return lower, attained


COMBINED_ROWS = frozenset("topology_certify_" + suffix for suffix in (
    "structural_block", "structural_site", "structural_rank", "structural_clause", "structural_cut",
    "structural_allocation", "structural_binding",
    "weight_row", "weight_site", "weight_marker", "weight_component", "weight_selection", "weight_dual", "weight_bank",
    "weight_congruence",
    "reprice", "reprice_case", "reprice_cut", "reprice_catalogue", "refinement",
))


def split_rows(rows):
    return {tag: rows.pop(tag, []) for tag in COMBINED_ROWS}


def verify_combined(header, rows, observations, reference, work, replay_limit, checked_full_splits, palette_floor,
                    prior_floor=0):
    if not any(rows.values()):
        require(not any(header.get(key, 0) for key in (
            "structural_rows", "structural_rank_rows", "structural_clause_rows", "structural_cut_rows",
            "structural_allocation_rows", "structural_binding_rows", "structural_lower",
            "weight_rows", "weight_marker_rows", "weight_component_rows", "weight_selection_rows", "weight_dual_rows",
            "weight_bank_rows", "weight_congruence_rows",
            "weighted_lower", "reprice_rows", "refinement_rows")), "combined endpoints lack proof rows")
        return 0, None, []
    lower = 0
    attained = None
    unresolved = []
    try:
        basis = ObservationBasis(observations, reference, work)
        structural, floor = verify_structural(header, rows, basis)
        lower = max(lower, floor)
        weighted, floor = verify_weighted(header, rows, basis, structural)
        lower = max(lower, floor)
        floor, scopes = verify_reprice(header, rows, basis, structural, weighted, palette_floor, max(prior_floor, lower))
        lower = max(lower, floor)
        floor, attained = verify_refinements(header, rows, basis, scopes, checked_full_splits)
        lower = max(lower, floor)
    except (replay_limit, RecursionError) as error:
        unresolved.append(f"combined proof: {error}")
    return lower, attained, unresolved
