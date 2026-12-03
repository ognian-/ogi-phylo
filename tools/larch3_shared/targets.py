"""Bounded structural target selection from a pinned ordinary native Source."""

from collections import deque
from dataclasses import dataclass, field, replace
from hashlib import sha256
import heapq
from pathlib import Path
from time import monotonic

from .geometry import _digest, _fields


ROOT = "whole_root"
PROPER = "proper_partition"


class _Limit(ValueError):
    pass


@dataclass(frozen=True)
class Target:
    id: str
    cover: str
    attachment: str
    partition: str
    role: str
    context: str
    inside: str
    priority: int
    touched: str
    leaf_count: int
    parent_leaf_count: int
    source_sha256: str
    native_ports: tuple[dict, ...]
    physical_port_count: int
    context_count: int
    carrier_partitions: tuple[str, ...]
    seed_realized: bool
    _observation: tuple = field(repr=False)
    _names: tuple = field(repr=False)
    _parent_parts: tuple = field(repr=False)
    _carrier_ranks: tuple = field(repr=False)

    @property
    def native_port(self):
        return self.native_ports[0] if self.native_ports else None

    @property
    def leaf_names(self):
        if self.role == ROOT:
            return self._names
        return tuple(self._names[rank] for rank in self._carrier_ranks)

    def disjoint(self, other):
        return not set(self.leaf_names).intersection(other.leaf_names)

    def evidence(self):
        return {
            "id": self.id, "cover": self.cover, "attachment": self.attachment,
            "partition": self.partition, "role": self.role, "context": self.context,
            "inside": self.inside, "priority": self.priority, "touched": self.touched,
            "leaf_count": self.leaf_count, "parent_leaf_count": self.parent_leaf_count,
            "source_sha256": self.source_sha256, "native_port": self.native_port,
            "native_ports": self.native_ports, "physical_port_count": self.physical_port_count,
            "context_count": self.context_count, "seed_realized": self.seed_realized,
            "carrier_partitions": self.carrier_partitions,
            "named_parent_partition_sizes": tuple(map(len, self._parent_parts)),
            "context_scope": "structural coherent routes",
            "outside_score_available": False,
        }


class _Names:
    """Intern exact sparse sets of name ranks, sharing radix branches."""

    def __init__(self, names, limit, check):
        self.names = names
        self.depth = (len(names) - 1).bit_length()
        self.limit, self.check = limit, check
        self.cells = [(0, 0), (0, 0)]
        self.count = [0, 1]
        self.digests = [_digest(b"empty-named-cover", ()), _digest(b"one-named-rank", ())]
        self.intern = {}
        self.unions = {}

    def _join(self, left, right):
        key = (left, right)
        handle = self.intern.get(key)
        if handle is not None:
            return handle
        if len(self.cells) >= self.limit:
            raise _Limit("named-cover radix cell limit")
        if len(self.cells) % 1024 == 0:
            self.check()
        handle = len(self.cells)
        self.intern[key] = handle
        self.cells.append(key)
        self.count.append(self.count[left] + self.count[right])
        self.digests.append(_digest(b"named-radix", (self.digests[left], self.digests[right])))
        return handle

    def singleton(self, rank):
        cell = 1
        for step in range(self.depth):
            cell = self._join(0, cell) if rank & (1 << step) else self._join(cell, 0)
        return cell

    def unite(self, left, right):
        if not left or not right:
            return left or right
        if left == right:
            raise ValueError("ordinary production overlaps named child covers")
        key = (left, right) if left < right else (right, left)
        joined = self.unions.get(key)
        if joined is not None:
            return joined
        a, b = self.cells[left]
        c, d = self.cells[right]
        joined = self._join(self.unite(a, c), self.unite(b, d))
        if len(self.unions) < self.limit:
            self.unions[key] = joined
        return joined

    def ranks(self, cell):
        def read(handle, depth, rank):
            if handle == 1:
                yield rank
            elif handle:
                left, right = self.cells[handle]
                yield from read(left, depth - 1, rank)
                yield from read(right, depth - 1, rank + (1 << (depth - 1)))

        return tuple(read(cell, self.depth, 0))


@dataclass(slots=True)
class _Group:
    clade: int
    children: tuple[int, ...]
    cover: int
    shape: bytes
    route: bytes = b""


@dataclass(slots=True)
class _Node:
    labels: tuple = ()
    groups: tuple = ()
    cover: int = 0
    partition: bytes = b""
    inside: bytes = b""
    incoming: set | None = None
    exterior: bytes = b""


def _signed(raw):
    return raw if raw < 1 << 63 else raw - (1 << 64)


def _wire(source, limits, check):
    if source["bytes"] > limits.byte_limit:
        raise _Limit("native wire byte limit")
    with Path(source["path"]).open("rb") as stream:
        data = stream.read(limits.byte_limit + 1)
    if len(data) > limits.byte_limit:
        raise _Limit("native wire byte limit")
    fingerprint = sha256(data).hexdigest()
    if len(data) != source["bytes"] or fingerprint != source["sha256"]:
        raise ValueError("pinned native input changed")

    labels, edges = {}, []
    reference, reference_id = b"", b""
    label_count = 0
    for serial, (tag, wire, value) in enumerate(_fields(memoryview(data))):
        if serial % 1024 == 0:
            check()
        if tag not in (1, 2, 3, 4):
            continue
        if wire != 2:
            raise ValueError("invalid ordinary native top-level field")
        if tag == 1:
            if len(edges) >= limits.max_edges:
                raise _Limit("native topology edge limit")
            edge = [0, 0, 0]
            for key, encoding, item in _fields(value):
                if key in (2, 3, 4):
                    if encoding != 0:
                        raise ValueError("invalid ordinary native edge coordinate")
                    edge[key - 2] = item
            parent, clade, child = edge
            parent, child = _signed(parent), _signed(child)
            edges.append((parent, clade, child))
            labels.setdefault(parent, [])
            labels.setdefault(child, [])
        elif tag == 2:
            node = 0
            names = []
            for key, encoding, item in _fields(value):
                if key == 1 and encoding == 0:
                    node = _signed(item)
                elif key == 2 and encoding == 2:
                    label_count += 1
                    if label_count > limits.max_names:
                        raise _Limit("native topology name limit")
                    names.append(bytes(item))
                elif key in (1, 2):
                    raise ValueError("invalid ordinary native node field")
            labels.setdefault(node, []).extend(names)
        elif tag == 3:
            reference_id = bytes(value)
        elif tag == 4:
            reference = bytes(value)
        if len(labels) > limits.max_nodes:
            raise _Limit("native topology node limit")
    if not reference or not labels or not edges:
        raise ValueError("ordinary native topology needs a reference and connected edges")
    return labels, edges, reference_id, reference


class _Graph:
    def __init__(self, source, limits, check, *, tree=False):
        labels, edges, reference_id, reference = _wire(source, limits, check)
        node_ids = sorted(labels)
        indices = {wire_id: i for i, wire_id in enumerate(node_ids)}
        self.nodes = nodes = [_Node(tuple(sorted(labels[wire_id]))) for wire_id in node_ids]
        self.edge_count = len(edges)
        outgoing = [{} for _ in nodes]
        incoming_counts = [0] * len(nodes)
        for count, (wire_parent, clade, wire_child) in enumerate(edges):
            if count % 1024 == 0:
                check()
            parent, child = indices[wire_parent], indices[wire_child]
            outgoing[parent].setdefault(clade, []).append(child)
            incoming_counts[child] += 1
        roots = [i for i, count in enumerate(incoming_counts) if count == 0]
        if len(roots) != 1 or len(outgoing[roots[0]]) != 1:
            raise ValueError("expected one ordinary universal ancestor group")
        self.root = root = roots[0]
        if tree and (any(count != 1 for i, count in enumerate(incoming_counts) if i != root)
                     or any(len(group) != 1 for groups in outgoing for group in groups.values())):
            raise ValueError("native target matching requires a literal TREE")
        order, pending = [], deque(roots)
        while pending:
            if len(order) % 1024 == 0:
                check()
            node = pending.popleft()
            order.append(node)
            for children in outgoing[node].values():
                for child in children:
                    incoming_counts[child] -= 1
                    if incoming_counts[child] == 0:
                        pending.append(child)
        if len(order) != len(nodes):
            raise ValueError("ordinary native topology contains a cycle")

        aliases = set()
        for node, groups in zip(nodes, outgoing):
            if groups and node.labels:
                raise ValueError("ordinary named observations must be at leaves")
            if not groups:
                if not node.labels or not all(node.labels) or len(set(node.labels)) != len(node.labels):
                    raise ValueError("ordinary leaves need distinct nonempty names")
                aliases.add(node.labels)
        # Distinct physical leaves may repeat the same condensed aliases.
        # Different alias groupings describe different structural observations.
        all_aliases = tuple(sorted(aliases))
        names = tuple(sorted({name for group in all_aliases for name in group}))
        self.observation = (reference_id, reference, all_aliases)
        self.observation_key = _digest(b"named-universe", (
            reference_id, reference, *(_digest(b"aliases", g) for g in all_aliases)))
        self.names = pool = _Names(names, limits.max_cover_cells, check)
        ranks = {name: rank for rank, name in enumerate(names)}
        leaf_rows = {}
        empty = _digest(b"empty-partition", ())
        for count, i in enumerate(reversed(order)):
            if count % 256 == 0:
                check()
            node = nodes[i]
            if not outgoing[i]:
                if node.labels not in leaf_rows:
                    cover = 0
                    for name in node.labels:
                        cover = pool.unite(cover, pool.singleton(ranks[name]))
                    leaf_rows[node.labels] = cover, _digest(b"named-leaf", node.labels)
                node.cover, node.inside = leaf_rows[node.labels]
                node.partition = empty
                continue
            groups = []
            cover = 0
            for clade, children in outgoing[i].items():
                group_cover = nodes[children[0]].cover
                if any(nodes[child].cover != group_cover for child in children):
                    raise ValueError("wire clade needs native import repair for unequal alternatives")
                cover = pool.unite(cover, group_cover)
                shapes = sorted({nodes[child].inside for child in children})
                groups.append(_Group(clade, tuple(children), group_cover, _digest(b"choice", shapes)))
            groups.sort(key=lambda group: pool.digests[group.cover])
            node.groups = tuple(groups)
            node.cover = cover
            node.partition = _digest(b"named-partition", (pool.digests[g.cover] for g in groups))
            node.inside = _digest(b"inside-production", (node.partition, *(g.shape for g in groups)))
        if pool.count[nodes[root].cover] != len(names):
            raise ValueError("ordinary root does not cover every named observation")

        if not tree:
            self._outside(order, check)

    def _outside(self, ordered, check):
        zero = _digest(b"route-end", ())
        for count, i in enumerate(ordered):
            if count % 256 == 0:
                check()
            node = self.nodes[i]
            node.exterior = _digest(b"outer-alternatives", sorted(node.incoming or ()))
            node.incoming = None
            head = [zero]
            tail = [zero] * (len(node.groups) + 1)
            for group in node.groups:
                head.append(_digest(b"before-group", (head[-1], group.shape)))
            for j in range(len(node.groups) - 1, -1, -1):
                tail[j] = _digest(b"after-group", (node.groups[j].shape, tail[j + 1]))
            for j, group in enumerate(node.groups):
                group.route = _digest(b"attachment-route", (node.exterior, node.partition,
                    self.names.digests[group.cover], head[j], tail[j + 1]))
                for child in group.children:
                    target = self.nodes[child]
                    if target.incoming is None:
                        target.incoming = set()
                    target.incoming.add(group.route)

    def ranks(self, cover, cache):
        if cover not in cache:
            cache[cover] = self.names.ranks(cover)
        return cache[cover]

    def parts(self, node, cache):
        return tuple(sorted(self.ranks(group.cover, cache) for group in self.nodes[node].groups))

    def cover_key(self, cover):
        return _digest(b"logical-named-cover", (self.observation_key, self.names.digests[cover]))

    def typed_key(self, parent, child):
        outer, inner = self.nodes[parent], self.nodes[child]
        return (outer.cover, outer.partition, inner.cover)

    def identity(self, key):
        cover, outside_partition, inner = key
        return _digest(b"proper-partition-target", (self.observation_key, self.names.digests[cover],
            outside_partition, self.names.digests[inner])).hex()


class TargetInventory:
    """Read one pinned native snapshot and compare the selected target cohort.

    Group equality and disjointness use exact named sets during intake. Stable
    hashes index the typed entering partition across snapshots. Literal
    resolution compares that named partition, the editable carrier's exact
    cover, aliases and reference. Comparing generations describes structural
    dependencies. Native ownership, observation states, membership and any
    outside price require their own evidence.
    """

    def __init__(self, max_targets=32, *, byte_limit=128 << 20, max_nodes=120_000,
                 max_edges=240_000, max_names=100_000, max_cover_cells=900_000,
                 min_leaves=4, max_leaves=192, max_parent_leaves=768, max_ports=8,
                 seconds=8.0):
        counts = (max_targets, byte_limit, max_nodes, max_edges, max_names, max_cover_cells,
                  min_leaves, max_leaves, max_parent_leaves, max_ports)
        if (any(type(value) is not int or value < 1 for value in counts)
                or max_cover_cells < 3 or not 2 <= min_leaves <= max_leaves <= max_parent_leaves
                or not 0 < seconds < 60):
            raise ValueError("target inventory needs finite positive topology and time limits")
        self.max_targets, self.byte_limit = max_targets, byte_limit
        self.max_nodes, self.max_edges, self.max_names = max_nodes, max_edges, max_names
        self.max_cover_cells = max_cover_cells
        self.min_leaves, self.max_leaves = min_leaves, max_leaves
        self.max_parent_leaves, self.max_ports = max_parent_leaves, max_ports
        self.seconds = seconds
        self.last_receipt = {"status": "uninitialized", "complete": False, "retirement_authority": False}
        self.last_match_receipt = None
        self._prior = {}
        self._tree_pin = None
        self._tree = None
        self._tree_index = {}
        self._tree_parts = {}

    def _check(self, started, deadline):
        until = started + self.seconds
        if deadline is not None:
            until = min(until, deadline)

        def check():
            if monotonic() >= until:
                raise _Limit("target inventory wall allowance")
        return check

    def _proper(self, graph, check):
        pool, nodes = graph.names, graph.nodes
        for parent, outer in enumerate(nodes):
            if parent % 256 == 0:
                check()
            if parent == graph.root or len(outer.groups) < 2 or pool.count[outer.cover] > self.max_parent_leaves:
                continue
            for group in outer.groups:
                if self.min_leaves <= pool.count[group.cover] <= self.max_leaves:
                    for child in group.children:
                        if len(nodes[child].groups) >= 2:
                            yield parent, group, child

    def _literal(self, tree_pin, deadline):
        key = (tree_pin["path"], tree_pin["bytes"], tree_pin["sha256"])
        if key == self._tree_pin:
            return self._tree
        started = monotonic()
        check = self._check(started, deadline)
        self._tree_pin, self._tree, self._tree_index, self._tree_parts = None, None, {}, {}
        try:
            graph = _Graph(tree_pin, self, check, tree=True)
            lookup = {}
            for parent, _, child in self._proper(graph, check):
                identity = graph.identity(graph.typed_key(parent, child))
                lookup.setdefault(identity, []).append((parent, child))
            check()
        except (OSError, ValueError) as error:
            status = "budget_limited" if isinstance(error, _Limit) else "unavailable"
            self.last_match_receipt = {"status": status, "reason": str(error),
                                       "tree": tree_pin, "wall_s": monotonic() - started}
            return None
        self._tree_pin, self._tree, self._tree_index = key, graph, lookup
        self.last_match_receipt = {"status": "complete", "tree": tree_pin,
                                   "wall_s": monotonic() - started, "targets": len(lookup)}
        return graph

    def _matching(self, target, graph):
        if graph.observation != target._observation:
            return ()
        return tuple(sorted({
            child for parent, child in self._tree_index.get(target.id, ())
            if graph.parts(parent, self._tree_parts) == target._parent_parts
            and graph.ranks(graph.nodes[child].cover, self._tree_parts) == target._carrier_ranks
        }))

    def carriers(self, target, tree_pin, *, deadline=None):
        if target.role == ROOT:
            return ()
        graph = self._literal(tree_pin, deadline)
        return self._matching(target, graph) if graph is not None else ()

    def carrier(self, target, tree_pin, *, deadline=None):
        carriers = self.carriers(target, tree_pin, deadline=deadline)
        return carriers[0] if len(carriers) == 1 else None

    def matches(self, target, tree_pin, *, deadline=None):
        graph = self._literal(tree_pin, deadline)
        if graph is None:
            return False
        if target.role == ROOT:
            return graph.observation == target._observation
        return len(self._matching(target, graph)) == 1

    def _touch(self, identity, context, inside):
        earlier = self._prior.get(identity)
        if earlier is None:
            return "new"
        old_context, old_inside = earlier
        if old_context != context:
            return "exterior" if old_inside == inside else "inside_and_exterior"
        return "unchanged" if old_inside == inside else "inside"

    def _root(self, graph, source_sha256, seed):
        node, pool = graph.nodes[graph.root], graph.names
        named = graph.cover_key(node.cover)
        identity = _digest(b"whole-root-target", (graph.observation_key, named)).hex()
        context = _digest(b"reference-UA-structural", (graph.observation_key,)).hex()
        inside = node.inside.hex()
        count = pool.count[node.cover]
        return Target(identity, named.hex(), context, node.partition.hex(), ROOT, context, inside,
            -1, self._touch(identity, context, inside), count, count, source_sha256, (),
            0, 1, (), seed is not None and seed.observation == graph.observation,
            graph.observation, pool.names, (), ())

    def _target(self, graph, shots, priority, identity, source_sha256, cache):
        parent, group, child = shots[0]
        outer, inner, pool = graph.nodes[parent], graph.nodes[child], graph.names
        context_rows = {g.route for _, g, _ in shots}
        context = _digest(b"typed-exterior-alternatives", sorted(context_rows)).hex()
        inside = _digest(b"typed-inside-alternatives",
            sorted({graph.nodes[c].inside for _, _, c in shots})).hex()
        attachment = _digest(b"named-ingress", (graph.cover_key(outer.cover),
            outer.partition, graph.cover_key(group.cover))).hex()
        physical = {(p, g.clade): g for p, g, _ in shots}
        typed = {}
        for p, g, c in shots:
            typed.setdefault((p, g.clade), set()).add(c)
        ports = tuple({
            "parent": p, "clade": clade, "children": physical[p, clade].children,
            "alternatives": len(physical[p, clade].children),
            "typed_children": tuple(sorted(typed[p, clade])),
        } for p, clade in sorted(physical)[:self.max_ports])
        return Target(identity, graph.cover_key(inner.cover).hex(), attachment, outer.partition.hex(),
            PROPER, context, inside, priority, self._touch(identity, context, inside),
            pool.count[inner.cover], pool.count[outer.cover], source_sha256, ports,
            len(physical), len(context_rows), tuple(sorted({
                graph.nodes[c].partition.hex() for _, _, c in shots})),
            False, graph.observation, pool.names,
            graph.parts(parent, cache), graph.ranks(inner.cover, cache))

    def update(self, source_pin, seed_pin=None, *, prefer_ids=(), deadline=None):
        """Prefer requested targets that still exist in the current bounded cohort scan."""
        started = monotonic()
        preferred = frozenset(prefer_ids)
        deadline = min(deadline, started + self.seconds) if deadline is not None else started + self.seconds
        check = self._check(started, deadline)
        meta = {"source": source_pin, "retirement_authority": False,
                "structural_context_only": True, "max_targets": self.max_targets}
        try:
            graph = _Graph(source_pin, self, check)
            seed = self._literal(seed_pin, deadline) if seed_pin else None
            if seed is not None and seed.observation != graph.observation:
                seed = None
            source_sha256 = source_pin["sha256"]
            cohort = [self._root(graph, source_sha256, seed)]
            shots = {}
            if self.max_targets > 1:
                for parent, group, child in self._proper(graph, check):
                    key = graph.typed_key(parent, child)
                    shots.setdefault(key, []).append((parent, group, child))
            ranked = []
            for ordinal, (key, routes) in enumerate(shots.items()):
                if ordinal % 256 == 0:
                    check()
                identity = graph.identity(key)
                size = graph.names.count[key[2]]
                # Pay for observable route diversity, then favor moderate apertures.
                width = min(8, max(len(g.children) for _, g, _ in routes))
                route_count = min(8, len({g.route for _, g, _ in routes}))
                realized = seed is not None and identity in self._tree_index
                priority = 100 * (route_count + width) - abs(size - 48) + 128 * realized
                ranked.append((identity not in preferred, -priority, identity, key))
            cache = {}
            for _, order, identity, key in heapq.nsmallest(self.max_targets - 1, ranked):
                check()
                target = self._target(graph, shots[key], -order, identity, source_sha256, cache)
                if seed is not None and len(self._matching(target, seed)) == 1:
                    # Exact bounded named-partition proof follows the candidate lookup.
                    target = replace(target, seed_realized=True)
                cohort.append(target)
        except (OSError, ValueError) as error:
            status = "budget_limited" if isinstance(error, _Limit) else "unavailable"
            self.last_receipt = meta | {"status": status, "complete": False,
                                       "reason": str(error), "wall_s": monotonic() - started}
            return []

        cohort.sort(key=lambda target: (target.role == ROOT, target.id not in preferred,
                                        -target.priority, target.id))
        current = {target.id: (target.context, target.inside) for target in cohort}
        self.last_receipt = meta | {
            "status": "complete", "complete": True, "wall_s": monotonic() - started,
            "nodes": len(graph.nodes), "edges": graph.edge_count,
            "named_observations": len(graph.names.names), "named_cover_cells": len(graph.names.cells),
            "proper_targets_considered": len(shots), "selected_targets": len(cohort),
            "cohort_limited": len(shots) >= self.max_targets,
            "preferred_proper_targets_present": sum(not ordinary for ordinary, *_ in ranked),
            "preferred_proper_targets_selected": sum(target.role == PROPER and target.id in preferred
                                                       for target in cohort),
            "selected_again": len(current.keys() & self._prior.keys()),
            "no_longer_in_selected_cohort": sorted(self._prior.keys() - current.keys()),
            "touched": {target.id: target.touched for target in cohort},
        }
        self._prior = current
        return cohort
