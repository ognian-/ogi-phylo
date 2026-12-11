#!/usr/bin/env python3
"""Independently replay a sealed topology_certify receipt without Larch3.

Exit 0 verifies the receipt, 2 rejects it, and 3 reports the endpoints
verified within the independently chosen replay allowance.
"""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
import gzip
from hashlib import sha256
from heapq import heapify, heappop, heappush
from itertools import product
from pathlib import Path
import runpy
import sys

from archived import too_close
from repl import bound, check_bracket, check_identity, receipt, require, wire
from replay_multiblock import verify_multiblock


class ReplayLimit(Exception):
    pass


class Work:
    def __init__(self, limit):
        self.left = limit

    def take(self, amount=1):
        if amount > self.left:
            raise ReplayLimit("independent work limit")
        self.left -= amount


def native_payload(path):
    data = path.read_bytes()
    return gzip.decompress(data) if data.startswith(b"\x1f\x8b") else data


@dataclass
class Graph:
    names: dict
    edges: list
    reference: bytes
    reference_id: bytes


def native(path):
    names, edges = {}, []
    reference = None
    reference_id = b""
    for tag, payload in wire["fields"](native_payload(path)):
        if tag == 4:
            require(reference is None, "repeated reference field")
            reference = payload
        elif tag == 3:
            reference_id = payload
        elif tag == 2:
            node = wire["unique"](wire["fields"](payload))
            identifier = node.get(1, 0)
            require(identifier not in names, "repeated node ID")
            names[identifier] = node.get(2, b"")
        elif tag == 1:
            entries = tuple(wire["fields"](payload, edge=True))
            edge = wire["unique"]((field, value) for field, value in entries if field != 5)
            mutations = []
            for field, value in entries:
                if field != 5:
                    continue
                mutation = wire["unique"](wire["fields"](value))
                raw = mutation[3]
                require(isinstance(raw, int) or len(raw) == 1, "nonconcrete mutation")
                allele = raw if isinstance(raw, int) else raw[0]
                require(0 <= allele < 4, "invalid mutation state")
                mutations.append((mutation[1], 1 << allele))
            edges.append((edge.get(2, 0), edge.get(3, 0), edge.get(4, 0), mutations))
    require(reference and all(state in b"ACGTacgt" for state in reference), "invalid native reference")
    return Graph(names, edges, reference, reference_id)


def parse_tree(graph, choices=None, source_digest=None, literal=False):
    """Check child groups and recover sparse observations by one selected traversal."""
    groups, incoming = defaultdict(dict), set()
    for ordinal, (parent, group, child, _) in enumerate(graph.edges):
        require(parent in graph.names and child in graph.names and parent != child, "invalid native edge")
        require(not literal or (group not in groups[parent] and child not in incoming), "witness is not a tree")
        groups[parent].setdefault(group, ordinal)
        incoming.add(child)
    roots = set(graph.names) - incoming
    require(len(roots) == 1, "invalid native root")
    root = min(roots)
    require(set(groups[root]) == {0}, "fixed UA must have one child group")
    ids = sorted(graph.names, key=lambda identifier: identifier ^ (1 << 63))
    ranks = {identifier: index for index, identifier in enumerate(ids)}
    leaves = [identifier for identifier in graph.names if not groups[identifier]]
    named = {graph.names[identifier]: identifier for identifier in leaves}
    require(named and len(named) == len(leaves), "duplicate named leaf")
    require(all(named), "missing leaf name")
    if source_digest is not None:
        digest = sha256(b"larch3-topology-certify-source:v1\0")

        def append(*values):
            for value in values:
                digest.update(value.to_bytes(8, "little"))

        append(ranks[root], len(ids), len(graph.edges), len(named))
        for parent, group, child, _ in graph.edges:
            append(ranks[parent], group, ranks[child])
        append(*(ranks[named[name]] for name in sorted(named)))
        require(digest.hexdigest() == source_digest, "Source production digest differs")

    selection = defaultdict(list)
    if choices is not None:
        for index, row in enumerate(choices):
            edge = row["edge"]
            require(row["ordinal"] == index and 0 <= edge < len(graph.edges), "invalid choice ordinal or edge")
            parent, group, _, _ = graph.edges[edge]
            require(ranks[parent] == row["parent"] and group == row["group"], "foreign Source choice")
            selection[parent].append(edge)

    visited, observations, children = set(), {}, {}
    live = {}
    total = ua = 0
    stack = [(root, None, False)]
    ref = graph.reference.upper()
    while stack:
        node, payload, leaving = stack.pop()
        if leaving:
            for site, old in payload:
                if old:
                    live[site] = old
                else:
                    live.pop(site, None)
            continue
        require(node not in visited, "selected tree repeats a Source node")
        visited.add(node)
        undo = []
        if payload is not None:
            parent, _, _, mutations = graph.edges[payload]
            distance = 0
            for site, mask in dict(mutations).items():
                require(1 <= site <= len(ref), "mutation site outside reference")
                reference = 1 << b"ACGT".index(ref[site - 1])
                old = live.get(site, 0)
                distance += mask != (old or reference)
                undo.append((site, old))
                if mask == reference:
                    live.pop(site, None)
                else:
                    live[site] = mask
            total += distance
            if parent == root:
                ua = distance
        selected = selection.get(node, []) if choices is not None else list(groups[node].values())
        require(sorted(graph.edges[edge][1] for edge in selected) == sorted(groups[node]), "missing or repeated group choice")
        selected.sort(key=lambda i: graph.edges[i][1])
        children[node] = [graph.edges[edge][2] for edge in selected]
        if not selected:
            name = graph.names[node]
            require(name not in observations and named.get(name) == node, "foreign or repeated leaf")
            observations[name] = tuple(sorted(live.items()))
        stack.append((node, undo, True))
        stack.extend((graph.edges[edge][2], edge, False) for edge in reversed(selected))
    require(set(observations) == set(named) and (choices is None or set(selection) <= visited), "incomplete selected coverage")
    require(not literal or visited == set(graph.names), "disconnected witness")
    return observations, children, root, total, ua


def literal_pin(graph, tree):
    basis, _, root, _, _ = tree
    ids = sorted(graph.names, key=lambda identifier: identifier ^ (1 << 63))
    ranks = {identifier: index for index, identifier in enumerate(ids)}
    named_rank = {name: ranks[identifier] for identifier, name in graph.names.items() if name}
    digest = sha256(b"larch3-topology-certify-literal:v1\0")

    def append(*values):
        for value in values:
            digest.update(value.to_bytes(8, "little"))

    append(len(ids), len(graph.edges), ranks[root], len(basis))
    for name in sorted(basis):
        append(named_rank[name])
    for parent, group, child, mutations in graph.edges:
        append(ranks[parent], group, ranks[child], len(mutations))
        for site, state in mutations:
            append(site, state.bit_length() - 1)
    return digest.hexdigest()


def sparse_score(graph, tree, work):
    """Four-state fixed-tree parsimony with all-reference subtrees closed analytically."""
    rows, children, root, _, _ = tree
    (biological,) = children[root]
    preorder = [biological]
    parent = {}
    for node in preorder:
        for child in children[node]:
            parent[child] = node
            preorder.append(child)
    ordinal = {node: rank for rank, node in enumerate(preorder)}
    by_name = {graph.names[node]: node for node in preorder if not children[node]}
    columns = defaultdict(dict)
    for name, row in rows.items():
        node = by_name[name]
        work.take(len(row))
        for site, mask in row:
            columns[site][node] = mask.bit_length() - 1
    total = ua = 0
    reference_sequence = graph.reference.upper()
    for site, tips in columns.items():
        reference = b"ACGT".index(reference_sequence[site - 1])
        dirty = set()
        sums = {}
        for node in tips:
            while node not in dirty:
                work.take()
                dirty.add(node)
                if node == biological:
                    break
                node = parent[node]
        work.take(len(dirty))
        for node in sorted(dirty, key=ordinal.__getitem__, reverse=True):
            if node in tips:
                tip = tips[node]
                closure = [int(state != tip) for state in range(4)]
                minimum = 0
                ref_cost = closure[reference]
            else:
                paid_children, a, b, c, d = sums[node]
                untouched = len(children[node]) - paid_children
                inside = [value + untouched * (state != reference) for state, value in enumerate((a, b, c, d))]
                minimum = min(inside)
                ref_cost = inside[reference]
                closure = [min(value, minimum + 1) for value in inside]
            if node == biological:
                edge = int(ref_cost != minimum)
                total += minimum + edge
                ua += edge
            else:
                accumulator = sums.setdefault(parent[node], [0, 0, 0, 0, 0])
                accumulator[0] += 1
                for state, value in enumerate(closure, 1):
                    accumulator[state] += value
    return total, ua


def check_connector(observations, reference, included, report, rows, work):
    if not report["available"]:
        require(not rows, "unavailable connector has packing rows")
        return 0
    genomes = [tuple(entry for entry in observations[name] if included is None or entry[0] in included)
               for name in sorted(observations)] + [()]
    all_genotypes = set(genomes)
    require(report["genomes"] == len(all_genotypes), "distinct genotype count differs")
    require(len(rows) == report["packed"] == report["packing_rows"], "packing size differs")
    require(all(0 <= row["rank"] < len(genomes) for row in rows), "invalid observed-genome rank")
    packed = {genomes[row["rank"]] for row in rows}
    require(len(rows) == len(packed) and (not packed or len(all_genotypes) > 1), "invalid isolated packing")
    for pool, distance in ((all_genotypes, 2), (packed, 3)):
        for residue in range(distance):
            def projected(row):
                work.take(len(row) + 1)
                return tuple(entry for entry in row if entry[0] % distance == residue)

            buckets = defaultdict(list)
            for row in pool:
                buckets[projected(row)].append(row)
            for row in packed:
                for other in buckets[projected(row)]:
                    if row != other:
                        work.take(min(len(row), len(other)) + 1)
                        require(not too_close(row, other, distance), "packing isolation or separation fails")
    floor = len(all_genotypes) + len(packed) - 1
    if report["components_complete"]:
        require(report["components"] + report["forest_edges"] == len(all_genotypes), "unit forest accounting differs")
        if not packed and (floor < report["lower"] or (report["steiner_complete"] and not report["steiner_vertices"])):
            count = component_count(all_genotypes, work)
            require(report["components"] == count, "distance-one component count differs")
            if count > 1:
                floor = len(all_genotypes)
            if report["steiner_complete"] and not report["steiner_vertices"]:
                require(count == 1 and report["steiner_floor"] == floor == report["lower"],
                        "connected exact connector score differs")
                return floor
    if report["steiner_complete"]:
        columns = defaultdict(set)
        for row in all_genotypes:
            for site, mask in row:
                columns[site].add(mask)
        sites = sorted(columns)
        ref = tuple(1 << b"ACGT".index(reference[site - 1]) for site in sites)
        alphabets = [sorted(columns[site] | {state}) for site, state in zip(sites, ref)]
        size = 1
        for alphabet in alphabets:
            size *= len(alphabet)
        require(report["steiner_vertices"] == size, "exact projected graph size differs")
        score = exact_steiner(all_genotypes, sites, ref, alphabets, size, work)
        require(report["steiner_floor"] == score, "exact Steiner replay score differs")
        floor = max(floor, score)
    require(report["lower"] == floor, "connector floor differs from proof")
    return floor


def component_count(genotypes, work):
    # Removing a single entry detects both a reference/nonreference
    # difference and the shared projection of two nonreference alleles.
    rows = sorted(genotypes)
    ids = {row: i for i, row in enumerate(rows)}
    centers = {}
    parents = list(range(len(rows)))
    count = len(rows)

    def root(index):
        while parents[index] != index:
            work.take()
            parents[index] = parents[parents[index]]
            index = parents[index]
        return index

    def join(left, right):
        nonlocal count
        a, b = root(left), root(right)
        if a != b:
            parents[max(a, b)] = min(a, b)
            count -= 1

    for index, row in enumerate(rows):
        for at, (site, _) in enumerate(row):
            work.take(len(row))
            projection = row[:at] + row[at + 1:]
            neighbor = ids.get(projection)
            if neighbor is not None:
                join(index, neighbor)
            join(index, centers.setdefault((site, projection), index))
    return count


def exact_steiner(genotypes, sites, ref, alphabets, size, work):
    # Independent explicit Hamming graph, with shortest-path closure from
    # the current costs instead of the native separable axis transform.
    work.take(size * max(1, len(sites)))
    require(size <= 4096 and len(genotypes) <= 9, "claimed tiny exact solve exceeds its admitted basis")
    vertices = list(product(*alphabets))
    table = {value: index for index, value in enumerate(vertices)}
    terminal = []
    for row in sorted(genotypes):
        values = dict(row)
        terminal.append(table[tuple(values.get(site, mask) for site, mask in zip(sites, ref))])
    neighbors = []
    for vertex in vertices:
        row = []
        for axis, alphabet in enumerate(alphabets):
            work.take(len(alphabet))
            row.extend(table[vertex[:axis] + (state,) + vertex[axis + 1:]]
                       for state in alphabet if state != vertex[axis])
        neighbors.append(row)

    def close(row):
        work.take(size)
        pending = [(cost, v) for v, cost in enumerate(row) if cost < 10**9]
        heapify(pending)
        while pending:
            work.take()
            cost, start = heappop(pending)
            if row[start] != cost:
                continue
            work.take(len(neighbors[start]))
            for end in neighbors[start]:
                if cost + 1 < row[end]:
                    row[end] = cost + 1
                    heappush(pending, (cost + 1, end))
        return row

    states = [[] for _ in range(1 << len(terminal))]
    for subset in range(1, len(states)):
        work.take(size)
        joined = [10**9] * size
        if subset & (subset - 1) == 0:
            joined[terminal[subset.bit_length() - 1]] = 0
        else:
            side = (subset - 1) & subset
            while side:
                other = side ^ subset
                if side < other:
                    work.take(size)
                    joined = [min(current, a + b) for current, a, b in zip(joined, states[side], states[other])]
                side = (side - 1) & subset
        states[subset] = close(joined)
    return states[-1][table[ref]]


def shape_proof_rows(rows):
    domains = {
        "connector": {"full", "retained"}, "packing": {"full", "retained"},
        "site": {"complement"}, "mixed": {"full", "complement"},
        "block": {"full", "complement"}, "split": {"full", "complement"},
        "round": {"full", "complement"}, "case": {"full", "complement"},
        "choice": set(), "group": set(), "pair": set(), "trial": set(), "stage": set(),
        # Count-site ordinals restart per block. The independent block
        # ledger checks their order and the matching block/pair ordinals.
        "count_block": set(), "count_site": set(), "count_pair": set(),
    }
    ordinal_rows = {"packing", "site", "block", "split", "choice", "group", "pair", "trial", "stage"}
    for tag, records in rows.items():
        suffix = tag.removeprefix("topology_certify_")
        require(suffix in domains, f"unknown proof row tag {tag}")
        counters = Counter()
        for row in records:
            domain = row.get("domain")
            require(domain in domains[suffix] if domains[suffix] else domain is None, "invalid proof row domain")
            if suffix in ordinal_rows:
                require(row["ordinal"] == counters[domain], "missing or unordered proof ordinal")
                counters[domain] += 1


class ConflictCover:
    def __init__(self, partitions, budget, limit=None):
        weight = Counter(partitions.values())
        if limit is not None and len(weight) > limit:
            raise ReplayLimit("independent conflict group cap")
        self.states = sorted(weight, key=lambda value: (-weight[value], value))
        self.weight = [weight[state] for state in self.states]
        self.idx = {state: idx for idx, state in enumerate(self.states)}
        self.conflicts = [0] * len(self.states)
        self.work = budget
        if self.states:
            ua = 1 << (max(value.bit_length() for value in self.states[0]) - 1)
            alternatives = [sum(state for state in group if not state & ua) for group in self.states]
            incidence = [0] * ua.bit_length()
            for group, mask in enumerate(alternatives):
                flag = 1 << group
                while mask:
                    budget.take()
                    bit = mask & -mask
                    incidence[bit.bit_length() - 1] |= flag
                    mask ^= bit
            # With no shared non-reference observation the intersection
            # graph consists of two stars joined at their reference states.
            for group, mask in enumerate(alternatives):
                potential = 0
                while mask:
                    budget.take()
                    bit = mask & -mask
                    potential |= incidence[bit.bit_length() - 1]
                    mask ^= bit
                potential = (potential >> (group + 1)) << (group + 1)
                while potential:
                    budget.take()
                    bit = potential & -potential
                    neighbor = bit.bit_length() - 1
                    potential ^= bit
                    left, right = self.states[group], self.states[neighbor]
                    if len(left) == len(right) == 2:
                        a, b = alternatives[group], alternatives[neighbor]
                        incompatible = bool((a & b) and (a & ~b) and (b & ~a))
                    else:
                        incompatible = bound["observed_cycle"](left, right)
                    if incompatible:
                        self.conflicts[group] |= bit
                        self.conflicts[neighbor] |= 1 << group
        self.memo = {}

    def minimum(self, weights, goal=None):
        key = tuple(weights)
        if key in self.memo:
            return self.memo[key]
        weights = list(weights)
        pending = sum(1 << vertex for vertex, weight in enumerate(weights) if weight)
        debit = 0
        leaves = list(range(len(weights)))

        def retire(vertex):
            nonlocal pending
            pending ^= 1 << vertex
            neighbors = self.conflicts[vertex] & pending
            while neighbors:
                self.work.take()
                bit = neighbors & -neighbors
                neighbors ^= bit
                leaves.append(bit.bit_length() - 1)

        # A leaf of weight a adjacent to a vertex of weight b can always
        # debit min(a,b). Discount the neighbor by that amount and remove
        # the leaf; a free neighbor pays every edge incident to it.
        while leaves:
            self.work.take()
            vertex = leaves.pop()
            if not (pending >> vertex & 1):
                continue
            remaining = self.conflicts[vertex] & pending
            if not remaining:
                retire(vertex)
            elif remaining & (remaining - 1) == 0:
                neighbor = remaining.bit_length() - 1
                paid = min(weights[vertex], weights[neighbor])
                debit += paid
                weights[neighbor] -= paid
                retire(vertex)
                if not weights[neighbor]:
                    retire(neighbor)
        best = 0

        def search(available, selected, maximum):
            nonlocal best
            self.work.take()
            best = max(best, selected)
            uncolored, prefix, order = available, 0, []
            while uncolored:
                color, largest = uncolored, 0
                while color:
                    self.work.take()
                    bit = color & -color
                    vertex = bit.bit_length() - 1
                    largest = max(largest, weights[vertex])
                    order.append((bit, vertex, prefix + largest))
                    uncolored ^= bit
                    color &= self.conflicts[vertex]
                prefix += largest
            for bit, vertex, ceiling in reversed(order):
                if selected + ceiling <= max(best, maximum):
                    break
                search(available & ~(bit | self.conflicts[vertex]), selected + weights[vertex], maximum)
                available ^= bit

        try:
            while pending:
                if goal is not None and debit >= goal:
                    return debit
                self.work.take()
                first = pending & -pending
                queue = component = first
                pending ^= first
                weight = 0
                while queue:
                    self.work.take()
                    bit = queue & -queue
                    queue ^= bit
                    index = bit.bit_length() - 1
                    weight += weights[index]
                    unseen = self.conflicts[index] & pending
                    pending ^= unseen
                    component |= unseen
                    queue |= unseen
                if component != first:
                    best = 0
                    # The verifier needs a sufficient cover debit. Once the
                    # remaining independent-set ceiling pays it, further
                    # exact selection within this component is unnecessary.
                    maximum = max(0, weight - (goal - debit)) if goal is not None else 0
                    search(component, 0, maximum)
                    debit += weight - max(best, maximum)
        except RecursionError as exc:
            raise ReplayLimit("independent cover stack limit") from exc
        if goal is None:
            self.memo[key] = debit
        return debit


def scaffold_floors(states, required, size, work):
    if not required:
        return [len(row) - 1 for row in states]
    root = (1 << size) - 1
    direct = sorted(required, key=int.bit_count) + [root]
    children = [[] for _ in direct]
    for index, clade in enumerate(direct[:-1]):
        parent = next(other for other in range(index + 1, len(direct)) if clade & direct[other] == clade)
        children[parent].append(index)
    tips = [clade ^ sum(direct[k] for k in kids) for clade, kids in zip(direct, children)]
    output = []
    for partition in states:
        allele = range(len(partition))
        costs = []
        for tip, kids in zip(tips, children):
            required_mask = sum(1 << color for color in allele if partition[color] & tip)
            row = [10**9] * len(partition)
            for palette in range(1, 1 << len(partition)):
                work.take(len(kids) + 1)
                if palette & required_mask != required_mask:
                    continue
                valid = [a for a in allele if palette >> a & 1]
                value = len(valid) - 1 + sum(min(costs[child][a] for a in valid) for child in kids)
                for a in valid:
                    row[a] = min(row[a], value)
            costs.append(row)
        output.append(min(costs[-1]))
    return output


def mixed_floor(active, size, blocks, splits, rounds, cases, report, target, work, max_groups, *, bounded_replay=False):
    require(len(blocks) == report["block_rows"] and len(splits) == report["split_rows"] and
            len(rounds) == report["round_rows"] and len(cases) == report.get("case_rows", 0), "torn mixed proof")
    if not report["available"]:
        require(not rounds and not splits and not cases, "unavailable mixed proof has sealed numeric deductions")
        return 0
    declared_sites = set()
    declared = []
    for block in blocks:
        sites = [block[f"site{i + 1}"] for i in range(block["count"])]
        require(2 <= len(sites) <= 4 and len(set(sites)) == len(sites) and declared_sites.isdisjoint(sites),
                "overlapping original block columns")
        require(all(site in active for site in sites), "block site outside its active coordinate domain")
        partitions = [active[site] for site in sites]
        joint = 0
        for pattern in product(*partitions):
            intersection = pattern[0]
            for state in pattern[1:]:
                intersection &= state
            joint += bool(intersection)
        cost = max(joint - 1, sum(len(row) - 1 for row in partitions))
        require(block["distinct"] == joint and block["floor"] == cost, "joint block floor differs")
        declared.append((partitions, cost))
        declared_sites.update(sites)

    trivial = sum(cost for _, cost in declared) + sum(len(row) - 1 for site, row in active.items() if site not in declared_sites)
    if not rounds and not splits and not cases:
        require(report["lower"] <= trivial, "reported mixed bound has no proof round")
        return report["lower"]
    require(rounds and rounds[0]["round"] == 0 and rounds[0]["required"] == 0, "missing initial mixed round")
    graph = ConflictCover(active, work, max_groups)
    residual = list(graph.weight)
    for site in declared_sites:
        residual[graph.idx[active[site]]] -= 1
    required = []
    certified = trivial
    round_of = {row["round"]: row for row in rounds}
    require(len(round_of) == len(rounds) and set(round_of) == set(range(len(rounds))), "mixed rounds omit a case")
    required_rows = defaultdict(list)
    for row in splits:
        require(row["round"] > 0 and row["target"] == target, "split has the wrong cutoff")
        required_rows[row["round"]].append(row)
    require(set(required_rows) == set(range(1, max(len(rounds), max(required_rows, default=0) + 1))),
            "forced split rounds are not contiguous")
    require(max(required_rows, default=0) <= len(rounds), "mixed proof skipped an intervening scaffold")
    def terms(clades):
        floors = scaffold_floors(graph.states, clades, size, work)
        lower = sum(a * b for a, b in zip(floors, residual))
        block_cost = sum(max(cost, sum(floors[graph.idx[row]] for row in partitions))
                         for partitions, cost in declared)
        weights = [amount if floor == len(row) - 1 else 0
                   for row, floor, amount in zip(graph.states, floors, residual)]
        return lower, block_cost, weights

    def clade_omission(site, clades, stage):
        partition = active.get(site, ())
        require(len(partition) == 2, "forcing or case split uses a nonbinary site")
        clade = next(state for state in partition if not state & (1 << (size - 1)))
        require(1 < clade.bit_count() < size - 1 and clade not in clades, "trivial or prior clade repeats")
        lower, block_cost, weights = stage
        group = graph.idx[partition]
        weight = weights[group]
        other = weights.copy()
        other[group] = 0
        return clade, weight, lower + block_cost + weight, other

    insufficient = []
    excluded = False
    for index in range(max(len(rounds), max(required_rows, default=0) + 1)):
        prior = required.copy()
        lower, block_cost, weights = components = terms(required)
        insufficient.append((prior, components))
        stage = round_of.get(index)
        if stage is not None:
            require(stage["required"] == len(required) and stage["block_floor"] == block_cost and
                    stage["residual_floor"] == lower, "scaffold round accounting differs")
            goal = stage["cover_floor"]
            cover = graph.minimum(weights, goal if bounded_replay else None) if goal else 0
            require(stage["cover_floor"] <= cover and stage["conditional_floor"] == lower + block_cost + stage["cover_floor"],
                    "weighted conflict cover or conditional floor differs")
            verified = stage["conditional_floor"]
            excluded |= target is not None and verified > target
            certified = max(certified, min(verified, target + 1) if required else verified)
        next_round = required_rows.get(index + 1, [])
        require(not excluded or not next_round, "forced split after excluded cutoff")
        for ordinal, split in enumerate(next_round):
            clade, weight, maximum_provable_omission, other = clade_omission(split["site"], required, components)
            require(weight and weight == split["weight"] and split["omission_floor"] > target,
                    "forcing debit or omission threshold differs")
            if maximum_provable_omission < split["omission_floor"]:
                goal = split["omission_floor"] - maximum_provable_omission
                maximum_provable_omission += graph.minimum(other, goal if bounded_replay else None)
            require(split["omission_floor"] <= maximum_provable_omission, "forcing omission overstates its cover")
            if any(previous & clade not in (0, previous, clade) for previous in required):
                certified = max(certified, target + 1)
                excluded = True
                require(ordinal + 1 == len(next_round) and index + 1 == max(required_rows),
                        "forced split after incompatible assumptions")
                break
            required.append(clade)
        if excluded:
            break
    for case in cases:
        require(target is not None and case["target"] == target, "split case has the wrong cutoff")
        matching = [(clades, stage) for clades, stage in insufficient if len(clades) == case["required"]]
        require(len(matching) == 1, "split case has missing or ambiguous parent assumptions")
        parent, stage = matching[0]
        clade, weight, omission, other = clade_omission(case["site"], parent, stage)
        require(weight and case["omission_floor"] <= target, "split case does not describe an open omission")
        if case["omission_floor"] > omission:
            goal = case["omission_floor"] - omission
            omission += graph.minimum(other, goal if bounded_replay else None)
        require(case["omission_floor"] <= omission, "split omission case overstates its floor")
        if any(previous & clade not in (0, previous, clade) for previous in parent):
            presence = target + 1
        else:
            residual_cost, blocks_cost, weights = terms(parent + [clade])
            presence = residual_cost + blocks_cost
            if case["presence_floor"] > presence:
                goal = case["presence_floor"] - presence
                presence += graph.minimum(weights, goal if bounded_replay else None)
        require(case["presence_floor"] <= presence and case["lower"] == min(case["presence_floor"], case["omission_floor"]),
                "split case overstates one side or omits a side")
        certified = max(certified, case["lower"])
    require(not report["target_excluded"] or excluded, "mixed result claims an unresolved exclusion")
    require(report["lower"] <= certified, "mixed result exceeds its replayed proof")
    require(report["initial_lower"] == rounds[0]["conditional_floor"], "initial reported floor differs")
    return report["lower"]


def by_domain(rows, tag, domain):
    return [row for row in rows["topology_certify_" + tag] if row["domain"] == domain]


def verify(args):
    output = args.receipt.read_text()
    frame = [fields[0] for line in output.splitlines() if (fields := line.split()) and
             len(fields) >= 2 and fields[1] == args.source_name and fields[0].startswith("topology_certify")]
    require(frame and frame[0] == "topology_certify" and frame[-1] == "topology_certify_end", "unsealed receipt frame")
    header, rows = receipt(output, args.source_name)
    require(header["accepted"] and header["proof_version"] in (1, 2), "receipt is invalid or has an unsupported version")
    combined = None
    if header["proof_version"] == 2:
        from replay_combined import split_rows

        combined = split_rows(rows)
    check_bracket(header, header["work_limit"], header["bytes_limit"])
    shape_proof_rows(rows)
    require(header["site_coordinate_base"] == 1 and header["leaf_rank_base"] == 0, "unexpected basis coordinate version")
    require(len(rows["topology_certify_trial"]) == header["trial_rows"], "torn partition trial menu")
    require(len(rows["topology_certify_stage"]) == header.get("stage_rows", 0), "torn stage meter receipt")
    last_stage = 0
    for stage in rows["topology_certify_stage"]:
        require(last_stage <= stage["before"] <= stage["after"] <= stage["limit"] <= header["work_limit"] and
                stage["after"] <= header["work"], "stage meter leaves its admitted slice")
        last_stage = stage["after"]
    gap_ready = bool(header["lower_available"] and header["upper_available"])
    require(gap_ready == bool(header["gap_available"]), "bracket availability differs from its endpoints")
    expected_status = ("optimal" if header["globally_optimal"] else
                       "bounded" if header["lower_available"] or header["upper_available"] else "unavailable")
    require(header["status"] == expected_status, "bracket status differs from checked endpoint flags")
    if args.plan and (header["plan_available"] or combined is not None):
        require(header["plan_available"] and sha256(args.plan.read_bytes()).hexdigest() == header["plan_sha256"],
                "proof plan fingerprint differs")
    graph = native(args.source)
    choices = rows["topology_certify_choice"]
    selected = parse_tree(graph, choices if choices else None, header.get("source_sha256"))
    basis = selected[0]
    if args.observations:
        observation_tree = native(args.observations)
        require(observation_tree.reference == graph.reference and observation_tree.reference_id == graph.reference_id,
                "observation founder reference differs")
        require(parse_tree(observation_tree, literal=True)[0] == basis, "observation founder leaves differ")
    if args.identity_parser and args.observations:
        oracle = runpy.run_path(str(args.identity_parser))
        tree = oracle["native_bytes"](native_payload(args.observations), graph.reference)
        observed = oracle["leaf_rows"](tree.children, tree.names, tree.changes, tree.root, graph.reference)
        require(observed == basis, "archive identity parser disagrees with observation basis")
    if header["identity_available"]:
        require(header["leaves"] == len(basis) and header["sites"] == len(graph.reference), "basis dimensions differ")
        check_identity(header, basis, graph.reference, graph.reference_id)
    require(not (header["upper_available"] or header["lower_available"]) or header["identity_available"],
            "certified endpoints have no observation identity")

    work = Work(args.work)
    unresolved = []
    upper = None
    exact_incumbent = header["incumbent"] == "connector" and header["upper_available"]
    refinement_incumbent = header["incumbent"] == "refinement"
    if refinement_incumbent:
        require(combined is not None and header["upper_available"] and not header["ua_available"] and
                not header["actual_ua"], "score-only refinement has an invalid attainment header")
    if header["upper_available"]:
        if header["incumbent"] == "source":
            require(choices and header["source_pin_available"], "attained Source needs selected edges and a fingerprint")
            try:
                upper, ua = sparse_score(graph, selected, work)
                require(not header.get("source_total_available") or header["source_total"] == upper,
                        "derived Source score differs")
                require(not header.get("source_ua_available") or header["source_actual_ua"] == ua,
                        "derived Source actual UA differs")
            except ReplayLimit as exc:
                unresolved.append(f"Source score: {exc}")
        elif header["incumbent"] == "witness":
            if args.witness:
                witness = native(args.witness)
                require(witness.reference == graph.reference and witness.reference_id == graph.reference_id, "witness reference differs")
                literal = parse_tree(witness, literal=True)
                observed, _, _, upper, ua = literal
                require(observed == basis, "witness observations differ")
                if header.get("witness_sha256"):
                    require(literal_pin(witness, literal) == header["witness_sha256"], "literal witness fingerprint differs")
            else:
                unresolved.append("literal witness file required")
        elif exact_incumbent:
            require(not header["ua_available"], "score-only connector optimum has an asserted UA assignment")
        elif not refinement_incumbent:
            require(False, "unknown attainment kind")
        if upper is not None:
            require(upper == header["upper_bound"] and (not header["ua_available"] or ua == header["actual_ua"]),
                    "checked attainable TOTAL/actual UA differs")

    budget_target = header["target"] if header["target_available"] else None
    if budget_target is not None:
        require(header["upper_available"] and budget_target + 1 == header["upper_bound"], "improving target differs")
    if refinement_incumbent:
        available, prior = header["pre_refinement_target_available"], header["pre_refinement_target"]
        require(type(available) is int and available in (0, 1) and type(prior) is int and
                (prior >= header["upper_bound"] if available else prior == 0), "invalid historical mixed cutoff")
        require(bool(budget_target is not None) == bool(header["upper_bound"]), "missing refinement improving target")
        budget_target = prior if available else None
    reference = graph.reference.upper()
    active = bound["original_partitions"](basis, reference)
    base = sum(len(partition) - 1 for partition in active.values())
    certified = base
    require(not header["lower_available"] or header["distinct_floor"] == base, "distinct-state floor differs")
    try:
        certified = max(certified, verify_multiblock(header, rows, basis, reference, active, work, args.plan))
    except ReplayLimit as exc:
        unresolved.append(f"disjoint projected blocks: {exc}")
    except RecursionError:
        unresolved.append("disjoint projected blocks: independent cover stack limit")
    used = set()
    for row in rows["topology_certify_pair"]:
        left, right = row["first_site"], row["second_site"]
        require(left != right and used.isdisjoint((left, right)) and left in active and right in active,
                "invalid pair or repeated coordinate")
        require(bound["observed_cycle"](active[left], active[right]), "pair incompatibility fails replay")
        used.update((left, right))
    certified = max(certified, base + len(used) // 2)
    groups = {}
    expected_groups = Counter(active.values())
    for group in rows["topology_certify_group"]:
        key = active.get(group["representative_site"])
        require(key is not None and key not in groups and group["weight"] == expected_groups[key], "group multiplicity differs")
        groups[key] = group["weight"]
    require(not header["grouping_complete"] or groups == expected_groups, "missing complete conflict groups")
    try:
        if header["cover_floor"] and base + header["cover_floor"] > certified:
            graph_cover = ConflictCover(active, work, args.cover_groups)
            goal = header["cover_floor"] if combined is not None else None
            require(header["cover_floor"] <= graph_cover.minimum(graph_cover.weight, goal), "conflict cover exceeds exact replay")
            certified = max(certified, base + header["cover_floor"])
    except ReplayLimit as exc:
        unresolved.append(f"full weighted cover: {exc}")

    complement = {row["site"] for row in by_domain(rows, "site", "complement")}
    require(len(complement) == header["complement_site_rows"] and all(1 <= site <= len(reference) for site in complement),
            "complement has duplicate or invalid coordinates")
    retained = set(range(1, len(reference) + 1)) - complement
    retained_floor = 0
    for domain, sites in (("full", None), ("retained", retained)):
        (report,) = by_domain(rows, "connector", domain)
        try:
            floor = check_connector(basis, reference, sites, report, by_domain(rows, "packing", domain), work)
            if domain == "full":
                certified = max(certified, floor)
                if exact_incumbent:
                    # Packed exact Hamming scores may be sealed at the
                    # connected-terminal floor without a DP allocation.
                    require(report["steiner_complete"] and report["steiner_floor"] == header["upper_bound"],
                            "connector attainment has no complete exact proof")
                    upper = floor
            else:
                retained_floor = floor
        except ReplayLimit as exc:
            unresolved.append(f"{domain} connector: {exc}")

    checked_full_splits = []
    for domain, part, cutoff in (("full", active, budget_target),
                                 ("complement", {site: active[site] for site in complement if site in active},
                                  budget_target - retained_floor if budget_target is not None and retained_floor <= budget_target else None)):
        (mixed,) = by_domain(rows, "mixed", domain)
        if domain == "complement" and complement:
            complement_base = sum(len(partition) - 1 for partition in part.values())
            certified = max(certified, retained_floor + complement_base)
        splits = by_domain(rows, "split", domain)
        cases = by_domain(rows, "case", domain)
        if (splits or cases) and (cutoff is None or (domain == "complement" and not retained_floor and any(
                item.startswith("retained connector") for item in unresolved))):
            unresolved.append(f"{domain} forced splits lack a replayed cutoff")
            continue
        try:
            floor = mixed_floor(part, len(basis) + 1, by_domain(rows, "block", domain), splits,
                                by_domain(rows, "round", domain), cases, mixed, cutoff, work, args.cover_groups,
                                bounded_replay=combined is not None)
            certified = max(certified, floor + (retained_floor if domain == "complement" else 0))
            if domain == "full":
                checked_full_splits = splits
        except ReplayLimit as exc:
            unresolved.append(f"{domain} mixed bound: {exc}")
            if domain == "full":
                checked_full_splits = None

    if combined is not None:
        from replay_combined import verify_combined

        advanced_floor, chart_upper, open_stages = verify_combined(
            header, combined, basis, reference, work, ReplayLimit, checked_full_splits, scaffold_floors, certified)
        certified = max(certified, advanced_floor)
        unresolved.extend(open_stages)
        if refinement_incumbent:
            if chart_upper is None:
                require(open_stages, "score-only refinement incumbent has no checked chart proof")
                unresolved.append("refinement attainment awaits an independently checked chart")
            else:
                require(chart_upper == header["upper_bound"], "checked refinement TOTAL differs from claimed incumbent")
                upper = chart_upper
    if header["lower_available"] and header["lower_bound"] > certified:
        require(unresolved, "reported global lower endpoint has no independently replayed proof")
        unresolved.append(f"global floor {header['lower_bound']} exceeds independently replayed {certified}")
    require(upper is None or certified <= upper, "replayed global proof contradicts checked attainable score")
    return certified if header["lower_available"] else None, upper, unresolved


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("source", type=Path, help="original native Source protobuf")
    parser.add_argument("--source-name", default="S", help="Source identifier in the receipt")
    parser.add_argument("--witness", type=Path, help="independent literal native tree if used for attainment")
    parser.add_argument("--observations", type=Path, help="optional independent native observation founder")
    parser.add_argument("--identity-parser", type=Path, help="optional archive parser for cross-checking the founder")
    parser.add_argument("--plan", type=Path, help="optional original proof plan to check its fingerprint")
    parser.add_argument("--work", type=int, default=100_000_000, help="work allowance for independent numerical replay")
    parser.add_argument("--cover-groups", type=int, default=8192, help="maximum groups for an independent exact cover")
    args = parser.parse_args()
    if args.work <= 0 or args.cover_groups <= 0:
        parser.error("replay allowances must be positive")
    try:
        lower, upper, unresolved = verify(args)
    except (AssertionError, LookupError, OverflowError, TypeError, ValueError, OSError) as exc:
        print(f"INVALID {exc}", file=sys.stderr)
        return 2
    if unresolved:
        print(f"UNRESOLVED checked_lower={lower} checked_upper={upper}")
        for reason in unresolved:
            print(reason)
        return 3
    print(f"VERIFIED checked_lower={lower} checked_upper={upper}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
