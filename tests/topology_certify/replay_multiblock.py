"""Independent checks of disjoint projected-genotype and split bounds."""

from array import array
from collections import defaultdict
from itertools import product

from repl import require


def set_bits(value):
    while value:
        bit = value & -value
        yield bit.bit_length() - 1
        value ^= bit


def is_unit(left, right):
    xor = left ^ right
    sites = (xor | (xor >> 1)) & 0x5555555555555555
    return bool(sites) and sites & (sites - 1) == 0


class Projection:
    def __init__(self, tips, deviations, reference, coordinates, work):
        ref_genome = sum(b"ACGT".index(reference[site - 1]) << (2 * index)
                         for index, site in enumerate(coordinates))
        work.take(tips + 1)
        self.genomes = [ref_genome] * (tips + 1)
        for index, site in enumerate(coordinates):
            shift = 2 * index
            mutations = deviations.get(site, ())
            work.take(len(mutations))
            for mut in mutations:
                tip, state = mut >> 2, mut & 3
                self.genomes[tip] = (self.genomes[tip] & ~(3 << shift)) | (state << shift)
        present = sorted(set(self.genomes))
        self.width = len(coordinates)
        self.graph = {genome: [] for genome in present}
        for genome in present:
            for neighbor in self.neighbors(genome, work):
                if neighbor in self.graph:
                    self.graph[genome].append(neighbor)
        self.component = {}
        total = 0
        for genome in present:
            if genome in self.component:
                continue
            for member in self.component_members(genome, work):
                self.component[member] = total
            total += 1
        self.components = total

    def neighbors(self, genome, work):
        for shift in range(0, 2 * self.width, 2):
            original = genome >> shift & 3
            work.take(4)
            for allele in range(4):
                if allele != original:
                    yield genome ^ ((allele ^ original) << shift)

    def component_members(self, genome, work, omit=None):
        pending = [genome]
        seen = {genome}
        for member in pending:
            work.take(len(self.graph[member]) + 1)
            for neighbor in self.graph[member]:
                if neighbor in seen or omit in ((member, neighbor), (neighbor, member)):
                    continue
                seen.add(neighbor)
                pending.append(neighbor)
        return seen

    def contacts(self, work):
        touch = defaultdict(int)
        for genome, component in self.component.items():
            flag = 1 << component
            for neighbor in self.neighbors(genome, work):
                if neighbor not in self.graph:
                    touch[neighbor] |= flag
        catalog = defaultdict(list)
        for genome, mask in touch.items():
            work.take()
            catalog[mask].append(genome)
        return catalog

    def bridge(self, first, second, work):
        require(self.components == 1 and first in self.graph and second in self.graph[first],
                "claimed bridge is not a unit edge of a connected observed graph")
        side = self.component_members(first, work, omit=(first, second))
        require(second not in side, "claimed connector bridge lies on an observed cycle")
        work.take(len(self.genomes))
        return sum(1 << tip for tip, genome in enumerate(self.genomes) if genome in side)


def contact_index(catalog, components, work):
    indexed = [[] for _ in range(components)]
    for mask in sorted(catalog, key=lambda row: (-row.bit_count(), row)):
        work.take(mask.bit_count())
        for component in set_bits(mask):
            indexed[component].append(mask)
    require(all(indexed), "a disconnected observed component has no external neighbor")
    return indexed


def cover_possible(indexed, maximum, work):
    if maximum <= 0:
        return False
    failed = set()

    def cover(pending, remaining):
        work.take()
        if not pending:
            return True
        if not remaining or (pending, remaining) in failed:
            return False
        work.take(pending.bit_count())
        index = min(set_bits(pending), key=lambda at: len(indexed[at]))
        work.take(len(indexed[index]))
        if any(cover(pending & ~mask, remaining - 1) for mask in indexed[index]):
            return True
        failed.add((pending, remaining))
        return False

    return cover((1 << len(indexed)) - 1, maximum)


def connected_with_minimum(catalog, indexed, minimum, work, width=32):
    visits = set()
    touching = {}
    genomes = {mask: set(candidates) for mask, candidates in catalog.items()}

    def possibly_adjacent(left, right):
        if left & right:
            return True
        pair = min(left, right), max(left, right)
        if pair not in touching:
            if len(genomes[left]) > len(genomes[right]):
                left, right = right, left
            target = genomes[right]
            touches = False
            for genome in genomes[left]:
                for shift in range(0, 2 * width, 2):
                    work.take(3)
                    if any((genome ^ (delta << shift)) in target for delta in (1, 2, 3)):
                        touches = True
                        break
                if touches:
                    break
            touching[pair] = touches
        return touching[pair]

    def connected(count, adjacent):
        pending = set(range(1, count))
        visited = [0]
        for parent in visited:
            reached = []
            for child in pending:
                work.take()
                if adjacent(parent, child):
                    reached.append(child)
            pending.difference_update(reached)
            visited.extend(reached)
        return not pending

    def any_connected(masks):
        # A mask graph may assume different genomes for different edges.
        # Failure safely excludes this set; success still needs a single
        # assignment that realizes all the required connections together.
        if not connected(len(masks), lambda a, b: possibly_adjacent(masks[a], masks[b])):
            return False
        for chosen in product(*(catalog[mask] for mask in masks)):
            if connected(len(chosen), lambda a, b: masks[a] & masks[b] or is_unit(chosen[a], chosen[b])):
                return True
        return False

    def search(pending, chosen):
        work.take()
        key = frozenset(chosen)
        if key in visits:
            return False
        visits.add(key)
        if not pending:
            # At the proved cover minimum every selected connector touches
            # a component, and each covers some component essential to it.
            require(len(chosen) == minimum, "claimed chart cutoff is not the covering minimum")
            return any_connected(chosen)
        if len(chosen) == minimum:
            return False
        work.take(pending.bit_count())
        index = min(set_bits(pending), key=lambda at: len(indexed[at]))
        work.take(len(indexed[index]))
        return any(search(pending & ~mask, (*chosen, mask)) for mask in indexed[index])

    return search((1 << len(indexed)) - 1, ())


def three_site_floor(projection, work):
    if projection.width != 3:
        return 0
    pending = set(projection.graph)
    work.take(len(pending) ** 2)
    total = -3
    while pending:
        group = [pending.pop()]
        for word in group:
            near = {other for other in pending
                    if any(((word ^ other) >> shift & 3) == 0 for shift in (0, 2, 4))}
            pending -= near
            group.extend(near)
        components = {projection.component[word] for word in group}
        total += 3 + len(group) - 1 + len(components) // 2
    return total


def verify_block(projection, claimed, work):
    distinct = len(projection.graph)
    require(claimed["distinct"] == distinct and claimed["components"] == projection.components,
            "projected genome or component census differs")
    connectors, gain = claimed["connectors"], claimed["chart_gain"]
    require(isinstance(connectors, int) and 0 <= connectors <= projection.components and gain in (0, 1),
            "invalid connector floor or chart debit")
    if connectors or gain:
        require(projection.components > 1, "connected observed graph cannot force an unseen neighbor")
        # Neighbors obtained through one coordinate belong to the same
        # observed component when present. A connector touches at most
        # width components even when no unseen catalog has been generated.
        if gain or (connectors - 1) * projection.width >= projection.components:
            catalog = projection.contacts(work)
            largest = max(map(int.bit_count, catalog))
            if gain or (connectors - 1) * largest >= projection.components:
                indexed = contact_index(catalog, projection.components, work)
                require(not cover_possible(indexed, connectors - 1, work), "an unseen cover beats the connector floor")
                if gain:
                    require(connectors > 0 and cover_possible(indexed, connectors, work), "chart cutoff lacks exact cover proof")
                    require(not connected_with_minimum(catalog, indexed, connectors, work, projection.width),
                            "concrete unit neighbors can reach the purported chart exclusion")
    require(claimed["lower"] == distinct - 1 + connectors + gain or
            (not gain and claimed["lower"] > distinct - 1 + connectors and
             claimed["lower"] == three_site_floor(projection, work)),
            "projected block lower ledger differs")
    return claimed["lower"]


def verify_multiblock(header, rows, observations, reference, active, work, plan=None):
    blocks = rows.get("topology_certify_count_block", ())
    sites = rows.get("topology_certify_count_site", ())
    pairs = rows.get("topology_certify_count_pair", ())
    require(len(blocks) == header.get("multiblock_rows", 0) and len(pairs) == header.get("multiblock_pair_rows", 0),
            "disjoint-block certificate row count differs")
    chart_gain = sum(block["chart_gain"] for block in blocks)
    require(chart_gain == header.get("multiblock_chart_exclusions", 0), "disjoint-block chart exclusion count differs")
    if not blocks:
        require(not sites and not pairs and header.get("multiblock_lower", 0) == 0,
                "disjoint-block floor has no projected evidence")
        return 0

    covered = set()
    domain = defaultdict(list)
    for row in sites:
        owner, coordinate = row["block"], row["site"]
        require(0 <= owner < len(blocks) and row["ordinal"] == len(domain[owner]), "unordered block coordinates")
        require(1 <= coordinate <= len(reference) and coordinate not in covered, "overlapping original block columns")
        domain[owner].append(coordinate)
        covered.add(coordinate)
    if plan:
        supplied = []
        for raw in plan.read_text(encoding="ascii").splitlines():
            words = raw.split("#", 1)[0].split()
            if words and words[0] == "count_block":
                named = list(map(int, words[2:]))
                require(len(named) == int(words[1]), "count-block proposal width differs")
                supplied.append(named)
        if supplied:
            require(supplied == [domain[index] for index in range(len(blocks))], "proof replaces a supplied block")

    bridges = {}
    for ordinal, row in enumerate(pairs):
        left, right = row["left"], row["right"]
        require(row["ordinal"] == ordinal and 0 <= left < len(blocks) and 0 <= right < len(blocks),
                "invalid connector bridge pair ordinal or block")
        require(left != right and left not in bridges and right not in bridges,
                "a bridge pair reuses a projected block")
        bridges[left] = (row["left_first"], row["left_second"])
        bridges[right] = (row["right_first"], row["right_second"])
    deviations = {site: array("Q") for site in covered}
    for tip, name in enumerate(sorted(observations)):
        row = observations[name]
        work.take(len(row) + 1)
        for site, state in row:
            column = deviations.get(site)
            if column is not None:
                column.append((tip << 2) | (state.bit_length() - 1))
    sides = {}
    lower = sum(len(partition) - 1 for site, partition in active.items() if site not in covered)
    for ordinal, block in enumerate(blocks):
        coordinates = domain[ordinal]
        require(block["ordinal"] == ordinal and block["width"] == len(coordinates) and 2 <= len(coordinates) <= 32,
                "projected block width or ordinal differs")
        projection = Projection(len(observations), deviations, reference, coordinates, work)
        lower += verify_block(projection, block, work)
        if ordinal in bridges:
            first, second = bridges[ordinal]
            sides[ordinal] = projection.bridge(first, second, work)
    complete = (1 << (len(observations) + 1)) - 1
    for row in pairs:
        left, right = sides[row["left"]], sides[row["right"]]
        require(left & right and left & ~right and right & ~left and complete & ~(left | right),
                "paired observed bridges do not force incompatible named splits")
    count_floor = lower + len(pairs)
    connector_floor = lower - chart_gain
    require(header.get("multiblock_connector_lower", connector_floor) == connector_floor,
            "disjoint-block connector subtotal differs")
    split_floor = connector_floor + len(pairs)
    require(header.get("multiblock_split_lower", split_floor) == split_floor,
            "disjoint-block split subtotal differs")
    require(header["multiblock_lower"] == count_floor, "disjoint-block sum differs from published floor")
    return count_floor
