"""Bounded fixed-exterior original-column pair proposals for one checked TREE."""

from collections import Counter, defaultdict
from dataclasses import asdict
from functools import cache
from itertools import chain, combinations
from math import isfinite
from pathlib import Path
from resource import RUSAGE_SELF, getrusage
from time import monotonic

from ..generate_workloads import integer, message, varint
from . import repair, worker
from .geometry import _ALLELE, _decode

BASES = (1, 2, 4, 8)
HITTING_SETS = sorted(range(1, 16), key=int.bit_count)
# A wider rung visits excluded geometry and continues the previous pair prefix.
# Its numerical rules are identical to the first, Startmat-sized menu.
RUNGS = ((24, 3, 8, 1), (32, 5, 24, 1), (48, 8, None, 1), (36, 8, 24, 2))
JOINT_ATOMS = 6
JOINT_SCOPES_WORK = 140_000


class Limit(Exception):
    pass


class Meter:
    def __init__(self, work, deadline, memory):
        self.work = work
        self.deadline = deadline
        self.memory = memory
        self.spent = 0
        self.next_check = 0
        self.operations = Counter()

    def add(self, name, count=1):
        if self.spent + count > self.work:
            raise Limit("work_cap")
        if self.spent >= self.next_check:
            if monotonic() >= self.deadline:
                raise Limit("search_time_cap")
            if getrusage(RUSAGE_SELF).ru_maxrss * 1024 >= self.memory:
                raise Limit("search_memory_cap")
            self.next_check = self.spent + 256
        self.operations[name] += count
        self.spent += count


class Tree:
    def __init__(self, reference, meter):
        path = worker.validate_pin(reference)
        if path.stat().st_size > meter.memory // 8:
            raise Limit("encoded_tree_memory_cap")
        self.labels, edges, self.ua, sequence, self.ref_id = _decode(path.read_bytes())
        self.sequence = sequence
        try:
            self.reference = tuple(_ALLELE[base] for base in sequence)
        except KeyError as error:
            raise ValueError("pair search needs a concrete reference") from error
        self.children = {node: tuple(child for _, (child, _) in sorted(edges.get(node, {}).items()))
                         for node in self.labels}
        self.parent = {child: node for node, groups in edges.items() for child, _ in groups.values()}
        self.writes = {child: changes for groups in edges.values() for child, changes in groups.values()}
        self.root, = self.children[self.ua]
        self.order = []
        self.originals = {}
        self.site_profiles = {}
        self.original_costs = Counter()
        self.total = self.actual_ua = 0
        self.meter = meter
        self.inspect()

    def inspect(self):
        states = {}
        seen = set()
        stack = [(self.ua, None)]
        while stack:
            node, restore = stack.pop()
            if restore is not None:
                for position, state in restore.items():
                    if state is None:
                        states.pop(position)
                    else:
                        states[position] = state
                continue
            if node in seen:
                raise ValueError("cyclic native TREE")
            seen.add(node)
            self.order.append(node)
            changes = self.writes.get(node, {})
            self.meter.add("tree_events", 1 + len(changes))
            previous = {}
            for position, after in changes.items():
                if position >= len(self.reference) or after not in BASES:
                    raise ValueError("pair search expects concrete in-range named genotypes")
                default = self.reference[position]
                old = states.get(position)
                if (old if old is not None else default) == after:
                    continue
                previous[position] = old
                self.original_costs[position] += 1
                if after == default:
                    states.pop(position, None)
                else:
                    states[position] = after
            self.total += len(previous)
            if node == self.root:
                self.actual_ua = len(previous)
            if not self.children[node]:
                labels = self.labels[node]
                if not labels or any(not item or item in self.originals for item in labels):
                    raise ValueError("TREE needs unique named tips")
                self.meter.add("tip_cells", len(states))
                profile = states.copy()
                self.site_profiles[node] = (0, profile)
                for item in labels:
                    self.originals[item] = profile
            elif self.labels[node]:
                raise ValueError("TREE carries a named internal node")
            stack.append((node, previous))
            stack.extend((child, None) for child in reversed(self.children[node]))
        if len(seen) != len(self.labels):
            raise ValueError("disconnected native TREE")

    def compatible(self, other):
        return (self.ref_id == other.ref_id and self.sequence == other.sequence and
                self.originals == other.originals)


def modes(counts):
    best = max(counts)
    return best, sum(base for base, support in zip(BASES, counts) if support == best)


class Profiles:
    # Each child contributes its exact subtree minimum plus one when the
    # proposed parent state lies outside the child's minimizing mask.
    def __init__(self, tree):
        self.tree = tree
        self.inside = tree.site_profiles
        self.outside = {tree.root: (0, {})}
        for node in reversed(tree.order):
            children = tree.children[node]
            if children and node != tree.ua:
                self.inside[node] = self.fold([self.inside[child] for child in children])
        value, masks = self.inside[tree.root]
        total = value + sum(not mask & tree.reference[site] for site, mask in masks.items())
        if total != tree.total:
            raise ValueError("whole exact recurrence disagrees with checked TREE")

    def fold(self, replies):
        if len(replies) == 1:
            return replies[0]
        edits = {}
        count = len(replies)
        subtotal = 0
        for cost, masks in replies:
            subtotal += cost
            self.tree.meter.add("sparse_fold_terms", 1 + len(masks))
            for site, mask in masks.items():
                row = edits.setdefault(site, [0, 0, 0, 0])
                row[self.tree.reference[site].bit_length() - 1] -= 1
                for i, base in enumerate(BASES):
                    row[i] += bool(base & mask)
        result = {}
        for site, counts in edits.items():
            default = self.tree.reference[site]
            counts[default.bit_length() - 1] += count
            best, mask = modes(counts)
            subtotal += count - best
            if mask != default:
                result[site] = mask
        return subtotal, result

    def exterior(self, target):
        path = []
        node = target
        while node not in self.outside:
            path.append(node)
            node = self.tree.parent[node]
        for node in reversed(path):
            host = self.tree.parent[node]
            terms = [self.outside[host]] + [self.inside[k] for k in self.tree.children[host] if k != node]
            self.outside[node] = self.fold(terms)
        return self.outside[target][1]


def cost(shape, masks, outside):
    def visit(branch):
        if type(branch) is int:
            return 0, masks[branch]
        total = 0
        support = [0, 0, 0, 0]
        for child in branch:
            part, mask = visit(child)
            total += part
            for i, state in enumerate(BASES):
                support[i] += bool(state & mask)
        best, mask = modes(support)
        return total + len(branch) - best, mask

    total, mask = visit(shape)
    return total + int(not mask & outside)


def active(rows, reference, meter):
    positions = set()
    for row in rows:
        meter.add("local_sparse_cells", 1 + len(row))
        positions.update(row)
    for site in sorted(positions):
        meter.add("local_originals", len(rows))
        column = tuple(row.get(site, reference[site]) for row in rows)
        common = 15
        for mask in column:
            common &= mask
        if common == 0:
            yield site, column


def parts(children, host, release):
    atoms = []

    def visit(node):
        if node in release:
            return tuple(visit(child) for child in children[node])
        index = len(atoms)
        atoms.append(node)
        return index

    return atoms, tuple(visit(node) for node in children[host])


def scopes(tree, width, opened):
    for host in tree.order:
        children = tree.children[host]
        if host == tree.ua or not 2 <= len(children) < width:
            continue
        internal = [node for node in children if len(tree.children[node]) >= 2]
        if opened == 1:
            for node in internal:
                if len(children) + len(tree.children[node]) - 1 <= width:
                    yield host, (node,)
        else:
            for indices in combinations(internal, 2):
                if len(children) + sum(len(tree.children[node]) - 1 for node in indices) <= width:
                    yield host, indices
            for node in internal:
                for child in tree.children[node]:
                    if (len(tree.children[child]) >= 2 and
                            len(children) + len(tree.children[node]) + len(tree.children[child]) - 2 <= width):
                        yield host, (node, child)


def prepare(tree, profiles, host, release, debit_cap):
    atoms, old = parts(tree.children, host, release)
    words = active([profiles.inside[node][1] for node in atoms], tree.reference, tree.meter)
    first = next(words, None)
    if first is None:
        return None
    outer = profiles.exterior(host)
    flat = tuple(range(len(atoms)))
    rows = []
    debit = headroom = 0
    for site, masks in chain((first,), words):
        tree.meter.add("site_prices", len(atoms) * 2)
        outside = outer.get(site, tree.reference[site])
        old_price = cost(old, masks, outside)
        flat_price = cost(flat, masks, outside)
        floor = next(states.bit_count() - 1 for states in HITTING_SETS
                     if states & outside and all(states & mask for mask in masks))
        if not floor <= old_price <= flat_price:
            raise ValueError("local price conflicts with a valid connector bound")
        headroom += old_price - floor
        debit += flat_price - old_price
        if debit > debit_cap:
            return None
        rows.append((site, masks, outside, old_price, flat_price, floor))
    return (atoms, tuple(rows), debit) if headroom else None


def mask_bits(mask):
    while mask:
        bit = mask & -mask
        yield bit.bit_length() - 1
        mask ^= bit


class Product:
    """Connected sets of up to sixteen unit Hamming states, shared across requests."""

    def __init__(self, meter):
        self.meter = meter
        self.state = [(left, right) for left in BASES for right in BASES]
        self.neighbor = [sum(1 << i for i, (x, y) in enumerate(self.state) if (a != x) + (b != y) == 1)
                         for a, b in self.state]
        self.layers = [tuple(1 << i for i in range(len(self.state)))]
        self.support = {}

    def codes(self, masks):
        if masks not in self.support:
            a, b = masks
            okay = [int(bool(a & x)) + int(bool(b & y)) for x, y in self.state]
            self.support[masks] = (sum(1 << i for i, hits in enumerate(okay) if hits == 2),
                                   sum(1 << i for i, hits in enumerate(okay) if hits > 0))
        return self.support[masks]

    def layer(self, width):
        if len(self.layers) < width:
            layer = set()
            for subset in self.layers[-1]:
                self.meter.add("product_support_generation", subset.bit_count())
                extension = 0
                for i in mask_bits(subset):
                    extension |= self.neighbor[i]
                layer.update(subset | (1 << i) for i in mask_bits(extension & ~subset))
            self.layers.append(tuple(sorted(layer)))
        return self.layers[width - 1]

    def shapes(self, first, second, backtraces):
        # A connected state support costs its size minus one. Each atom then
        # pays its minimum distance to that support, with the fixed exterior
        # choosing a compatible root state. Remaining originals price the
        # resulting physical topology independently.
        labels = [self.codes(pair) for pair in zip(first[1], second[1])]
        compressed = list(Counter(labels).items())
        outside, _ = self.codes((first[2], second[2]))
        best = 2 * len(labels) + 1
        minima = []
        for width in range(1, 17):
            if width - 1 > best:
                break
            for subset in self.layer(width):
                self.meter.add("product_support_checks")
                if not subset & outside:
                    continue
                self.meter.add("product_rows", len(compressed))
                price = width - 1 + sum(weight * (int(not subset & zero) + int(not subset & one))
                                        for (zero, one), weight in compressed)
                if price < best:
                    best = price
                    minima = []
                if price == best and len(minima) < backtraces:
                    minima.append((subset, min(mask_bits(subset & outside))))
            if width - 1 == best:
                break
        return [self.backtrace(subset, root, labels) for subset, root in minima]

    def backtrace(self, subset, root, labels):
        members = defaultdict(list)
        for i, (zero, one) in enumerate(labels):
            support = (subset & zero) or (subset & one) or subset
            state = root if support & (1 << root) else min(mask_bits(support))
            members[state].append(i)
        order = [root]
        unvisited = subset & ~(1 << root)
        children = {}
        for node in order:
            adjacent = self.neighbor[node] & unvisited
            unvisited ^= adjacent
            children[node] = tuple(mask_bits(adjacent))
            order.extend(children[node])
        shapes = {}
        for node in reversed(order):
            branches = members[node] + [shapes[child] for child in children[node] if shapes[child] is not None]
            shapes[node] = tuple(branches) if len(branches) > 1 else (branches[0] if branches else None)
        return shapes[root]


def wire_shape(shape, atoms):
    if type(shape) is int:
        return atoms[shape]
    return tuple(wire_shape(branch, atoms) for branch in shape)


def binary_layouts(meter):
    @cache
    def layouts(atoms):
        if len(atoms) == 1:
            return atoms
        result = []
        for split in range(1, (1 << len(atoms)) - 1, 2):
            left = tuple(atom for i, atom in enumerate(atoms) if split & (1 << i))
            right = tuple(atom for i, atom in enumerate(atoms) if not split & (1 << i))
            meter.add("joint_splits")
            for a in layouts(left):
                for b in layouts(right):
                    meter.add("joint_layout_build")
                    result.append((a, b))
        return tuple(result)

    return layouts


def joint_work(width, originals):
    topologies = 1
    for size in range(3, width + 1):
        topologies *= 2 * size - 3
    return topologies * (1 + width * originals)


def quote_layout(shape, rows, width, meter, operation):
    changes = {}
    for site, masks, exterior, old_price, _, _ in rows:
        meter.add(operation, width)
        price = cost(shape, masks, exterior)
        if price != old_price:
            changes[site + 1] = price - old_price
    return changes


def archive(level, kind, offer, policy):
    """Keep distinct counters for proposals and their bounded study archives."""
    level[kind + "_strict"] += 1
    records = level[kind + "_wins"]
    if len(records) < policy.archive_limit:
        records.append(offer)
    else:
        level["archive_truncated"] = True


def search(tree, deep, scope, *, repair_policy=None):
    wide = repair_policy is not None and repair_policy.wide
    if wide and not (deep and scope == 3):
        raise ValueError("a wide pass must be run separately at depth 3")
    budget = repair.Budget(tree.meter, repair_policy) if repair_policy and repair_policy.replacement else None
    profiles = Profiles(tree)
    product = Product(tree.meter)
    layouts = binary_layouts(tree.meter)
    depths, tried, best = [], {}, None
    stop = "completed_declared_menu"
    # This cache may be dropped without changing the registered candidate order.
    cache, cache_rows = {}, 0
    cache_cap = min(tree.meter.memory // 4096, 200_000)
    levels = RUNGS if deep else RUNGS[:1]
    for index, (width, debit_cap, quota, opened) in enumerate(levels):
        if scope is not None and index != scope:
            continue
        level = {"index": index + 1, "width": width, "debit": debit_cap, "pairs_per_region": quota,
                 "opened_edges": opened, "allow_zero_debit": index >= 2, "inspected": 0, "eligible": 0, "pair_quotes": 0,
                 "candidate_quotes": 0, "strict": 0, "status": "completed"}
        joint = opened == 2
        if wide:
            debit_cap = 20
            level.update(debit=debit_cap, minimum_debit=9, wide_eligible=0, wide_selected=0)
        if budget is not None:
            level.update(repair_scopes=0, repair_prices=0, repair_duplicates=0, repair_strict=0,
                         repair_open=0, repair_wins=[], repair_work=0, paid_wins=[], paid_strict=0,
                         archive_truncated=False)
            repair_start = budget.spent
        if joint:
            level.update(all_original_max_atoms=JOINT_ATOMS, all_original_scope_work=JOINT_SCOPES_WORK,
                         all_original_scopes_started=0, all_original_scopes_completed=0,
                         all_original_scopes_deferred=0, all_original_scopes_over_policy=0,
                         all_original_shapes=0, all_original_bound_closed=0)
        depths.append(level)
        try:
            apertures = scopes(tree, width, opened)
            if joint and not wide:
                apertures = chain(scopes(tree, JOINT_ATOMS, 1), apertures)
            for host, edges in apertures:
                tree.meter.add("inspected_regions")
                level["inspected"] += 1
                key = host, edges
                if key in cache:
                    space = cache[key]
                else:
                    cap = RUNGS[-1][1] if deep and not wide else debit_cap
                    space = prepare(tree, profiles, host, edges, cap)
                    if cache_rows < cache_cap:
                        cache[key] = space
                        cache_rows += 1 + (0 if space is None else len(space[1]))
                if space is None or space[2] > debit_cap or (space[2] == 0 and index < 2):
                    continue
                atoms, rows, debit = space
                if wide:
                    if debit < 9:
                        continue
                    level["wide_eligible"] += 1
                    if repair_policy.chains:
                        tree.meter.add("wide_filter", 1 + len(rows))
                        if tree.parent[edges[1]] != edges[0] or sum(r[4] > r[5] for r in rows) > 4:
                            continue
                    level["wide_selected"] += 1
                if joint and len(atoms) <= JOINT_ATOMS:
                    needed = joint_work(len(atoms), len(rows))
                    # Permit one finite solve only when its whole declared menu
                    # fits the allowance, with room for a small layout cache.
                    if needed <= min(JOINT_SCOPES_WORK, tree.meter.work - tree.meter.spent - 2048):
                        level["all_original_scopes_started"] += 1
                        floor = sum(row[5] - row[3] for row in rows)
                        for shape in layouts(tuple(range(len(atoms)))):
                            tree.meter.add("joint_candidate_layouts")
                            changes = quote_layout(shape, rows, len(atoms), tree.meter, "joint_original_prices")
                            level["all_original_shapes"] += 1
                            delta = sum(changes.values())
                            if delta < 0:
                                offer = {"carrier": host, "released": edges, "shape": wire_shape(shape, atoms),
                                         "pair": None, "method": "all_active_originals", "delta": delta,
                                         "original_deltas": changes, "debit": debit, "depth": index + 1,
                                         "active_originals": len(rows)}
                                if budget is not None:
                                    archive(level, "paid", offer, repair_policy)
                                if best is None or delta < best["delta"]:
                                    level["strict"] += 1
                                    best = offer
                            if delta == floor:
                                level["all_original_bound_closed"] += 1
                                break
                        # Every multifurcating connector has a binary refinement
                        # whose sitewise costs are at most the old connector's.
                        level["all_original_scopes_completed"] += 1
                        continue
                    deferred = "all_original_scopes_deferred" if needed <= JOINT_SCOPES_WORK else "all_original_scopes_over_policy"
                    level[deferred] += 1
                if joint and len(edges) == 1:
                    continue
                if budget is not None:
                    # Preserve the all-original tiny solve. Else try even a single
                    # eligible original before the empty pair-prefix return.
                    level["repair_scopes"] += 1
                    try:
                        budget.add("repair_atoms", len(atoms))
                        _, old = parts(tree.children, host, edges)
                        seen = set()
                        for stage, sites, shape in repair.proposals(old, rows, budget):
                            budget.add("repair_layout_keys", len(atoms))
                            if shape in seen:
                                level["repair_duplicates"] += 1
                                continue
                            seen.add(shape)
                            changes = quote_layout(shape, rows, len(atoms), budget, "repair_original_prices")
                            level["repair_prices"] += 1
                            delta = sum(changes.values())
                            if delta < 0:
                                offer = {"carrier": host, "released": edges, "shape": wire_shape(shape, atoms),
                                         "pair": None, "method": "repair_" + stage, "selected_originals": sites,
                                         "delta": delta, "original_deltas": changes, "debit": debit,
                                         "depth": index + 1, "active_originals": len(rows)}
                                archive(level, "repair", offer, repair_policy)
                                if best is None or delta < best["delta"]:
                                    best = offer
                    except repair.Cap as error:
                        level["repair_open"] += 1
                        level["repair_stop"] = str(error)
                    if repair_policy.repair_only:
                        continue
                potential = [row for row in rows if row[4] > row[5]]
                pairs = []
                for a, b in combinations(potential, 2):
                    tree.meter.add("pair_enrollment")
                    if a[3] > a[5] or b[3] > b[5]:
                        pairs.append((a, b))
                pairs.sort(key=lambda pair: (-sum(r[3] - r[5] for r in pair),
                                             -sum(r[4] - r[3] for r in pair), pair[0][0], pair[1][0]))
                begin = tried.get(key, 0)
                selected = pairs[begin:quota]
                if not selected:
                    continue
                level["eligible"] += 1
                tested_shapes = set()
                for a, b in selected:
                    shapes = product.shapes(a, b, 1 if index == 0 else 3)
                    level["pair_quotes"] += 1
                    for shape in shapes:
                        if type(shape) is not tuple or shape in tested_shapes:
                            continue
                        tested_shapes.add(shape)
                        changes = quote_layout(shape, rows, len(atoms), tree.meter, "candidate_original_prices")
                        delta = sum(changes.values())
                        level["candidate_quotes"] += 1
                        if delta < 0:
                            level["strict"] += 1
                            offer = {"carrier": host, "released": edges, "shape": wire_shape(shape, atoms),
                                     "pair": (a[0] + 1, b[0] + 1), "method": "original_column_pair", "delta": delta,
                                     "original_deltas": changes, "debit": debit, "depth": index + 1}
                            if budget is not None:
                                archive(level, "paid", offer, repair_policy)
                            if best is None or delta < best["delta"]:
                                best = offer
                    begin += 1
                    tried[key] = begin
        except Limit as error:
            stop = level["status"] = str(error)
            break
        finally:
            if budget is not None:
                level["repair_work"] = budget.spent - repair_start
                level["repair_status"] = "incomplete" if level["repair_open"] else level["status"]
        if best is not None:
            stop = "found_strict_local_quote"
            break
        if joint and level["all_original_scopes_deferred"]:
            stop = level["status"] = "joint_work_cap"
            break
    if stop == "completed_declared_menu" and any(d.get("repair_open") for d in depths):
        stop = "incomplete_replacement_search"
    return best, depths, stop


def emit(tree, proposal, path):
    """Reparent intact atoms with exactly preserved original named genotypes."""
    proposals = (proposal,) if isinstance(proposal, dict) else tuple(proposal)
    removed = {node for proposal in proposals for node in proposal["released"]}
    carriers = {proposal["carrier"] for proposal in proposals}
    if (removed & carriers or len(carriers) != len(proposals) or tree.ua in carriers or
            len(removed) != sum(len(proposal["released"]) for proposal in proposals)):
        raise ValueError("incompatible carrier and release portfolio")
    children = {node: kids for node, kids in tree.children.items() if node not in removed}
    labels = {node: value for node, value in tree.labels.items() if node not in removed}
    writes = {node: row for node, row in tree.writes.items() if node not in removed}
    next_node = max(labels) + 1

    def install(carrier, shape):
        nonlocal next_node
        if type(shape) is int:
            path = [shape]
            while tree.parent[path[-1]] != carrier:
                path.append(tree.parent[path[-1]])
            changes = {}
            for node in reversed(path):
                changes.update(tree.writes[node])
            writes[shape] = changes
            return shape
        node = next_node
        next_node += 1
        labels[node] = ()
        if len(shape) < 2:
            raise ValueError("new connector has fewer than two branches")
        children[node] = tuple(install(carrier, branch) for branch in shape)
        return node

    for edit in proposals:
        carrier = edit["carrier"]
        expected, _ = parts(tree.children, carrier, edit["released"])
        found = []
        pending = list(edit["shape"])
        while pending:
            branch = pending.pop()
            if type(branch) is int:
                found.append(branch)
            else:
                pending.extend(branch)
        if sorted(expected) != sorted(found) or len(edit["shape"]) < 2:
            raise ValueError("connector differs from the original named atom boundary")
        children[carrier] = tuple(install(carrier, branch) for branch in edit["shape"])
    ids = {node: i for i, node in enumerate(labels)}
    states = {}
    stack = [(None, tree.ua, 0, None)]
    edge = 0
    with path.open("xb") as output:
        for node, names in labels.items():
            output.write(message(2, integer(1, ids[node]) + b"".join(message(2, name) for name in names)))
        if tree.ref_id:
            output.write(message(3, tree.ref_id))
        output.write(message(4, tree.sequence))
        while stack:
            parent, node, group, restore = stack.pop()
            if restore is not None:
                for site, value in restore.items():
                    if value is None:
                        states.pop(site)
                    else:
                        states[site] = value
                continue
            previous = {}
            if parent is not None:
                record = bytearray(integer(1, edge) + integer(2, ids[parent]) + integer(3, group) + integer(4, ids[node]))
                edge += 1
                for site, mask in sorted(writes.get(node, {}).items()):
                    default = tree.reference[site]
                    before = states.get(site, default)
                    if mask == before:
                        continue
                    previous[site] = states.get(site)
                    if mask == default:
                        states.pop(site, None)
                    else:
                        states[site] = mask
                    change = integer(1, site + 1) + integer(2, before.bit_length() - 1)
                    change += message(3, varint(mask.bit_length() - 1))
                    record.extend(message(5, change))
                output.write(message(1, bytes(record)))
            stack.append((None, node, 0, previous))
            stack.extend((node, child, i, None) for i, child in reversed(tuple(enumerate(children[node]))))


def verify_tree(binary, tree, directory, *, cpus, seconds, memory_bytes=None):
    """Assign a structurally checked TREE loaded through Larch3's DAG importer."""
    commands = [f"load(input,{worker.quote(Path(tree).resolve(strict=True))});",
                "sample_batch(owned,input,1,0,1);", "drop(input);", "fitch(checked,owned_0);",
                'save(checked_0,"witness.pb");']
    options = {"fitch-genome-access": "stream-bulk", "max-node-site-work": 600_000_000_000}
    if memory_bytes is not None:
        aggregate = memory_bytes * 3 // 4
        domain = min(512 * worker.MIB, max(1, aggregate // 6))
        options.update({"aggregate-bytes": aggregate, "memory-bytes": domain, "controller-bytes": domain,
                        "output-bytes": domain, "working-bytes": domain, "score-bytes": domain})
    result, output = worker._run(binary, tree, directory, cpus=cpus, seconds=seconds, commands=commands,
                                 options=options, kind="enrichment_verify", output="witness.pb",
                                 memory_bytes=memory_bytes)
    row = worker.tagged(output, "fitch_job checked_0")
    result["assignment"] = row
    if result["status"] == "complete":
        if (row.get("status") == 2 and row.get("score") == row.get("validation_score") and
                row.get("ua_score") == row.get("validation_ua_score")):
            result["score"] = worker._score(row.get("score"), row.get("ua_score"))
        else:
            result.update(status="unverified", witness=None)
    return worker._save_result(directory, result)


def produce_pairs(binary, witness, observations, directory, *, cpus, seconds,
                  memory_bytes=worker.GIB, work_limit=24_000_000, deep=True, scope=None, verify_memory_bytes=None,
                  repair_policy=None):
    """Price nearby release geometry, then independently verify at most one TREE.

    This proposal function has no Source mutation or retained acceptance authority.
    Its completed-menu result applies to its stated window and chosen backtraces.
    Run it in an isolated worker to give native verification its own process lease.
    """
    if (not isfinite(seconds) or seconds <= 0 or type(memory_bytes) is not int or memory_bytes <= 0 or
            type(work_limit) is not int or work_limit <= 0):
        raise ValueError("pair enrichment needs positive resource allowances")
    if scope is not None and not 0 <= scope < (len(RUNGS) if deep else 1):
        raise ValueError("unknown pair-search rung")
    if repair_policy is not None and (not isinstance(repair_policy, repair.RepairPolicy) or
                                      (repair_policy.wide and not (deep and scope == 3))):
        raise ValueError("pass a RepairPolicy, with scope=3 and deep=True for a wide pass")
    began = monotonic()
    deadline = began + seconds
    directory = Path(directory).resolve()
    directory.mkdir(parents=True)
    witness = witness if isinstance(witness, dict) else worker.pin(witness)
    observations = (observations if isinstance(observations, dict) else worker.pin(observations)) if observations else witness
    meter = Meter(work_limit, began + seconds * 0.64, memory_bytes)
    report = {"status": "unresolved", "stop": None, "offers": [], "basis": witness, "observations": observations,
              "policy": {"seconds": seconds, "work_limit": work_limit, "memory_bytes": memory_bytes, "deep": deep,
                         "scope": scope, "verify_memory_bytes": verify_memory_bytes}, "depths": []}
    if repair_policy is not None:
        report["policy"]["repair"] = asdict(repair_policy)
    try:
        before = Tree(witness, meter)
        truth = before if witness["sha256"] == observations["sha256"] else Tree(observations, meter)
        if not before.compatible(truth):
            raise ValueError("checked TREE differs from original named states or reference")
        report["input_score"] = {"TOTAL": before.total, "actual_UA": before.actual_ua}
        report["named_observations"] = len(before.originals)
        report["original_columns"] = len(before.reference)
        best, depths, stop = search(before, deep, scope, repair_policy=repair_policy)
        report.update(stop=stop, depths=depths, candidate=best, status="flat" if stop == "completed_declared_menu" else "unresolved")
        if best is not None:
            candidate = directory / "candidate.pb"
            emit(before, best, candidate)
            if deadline > monotonic():
                verified = verify_tree(binary, candidate, directory / "verify", cpus=cpus,
                                       seconds=max(0.001, deadline - monotonic()), memory_bytes=verify_memory_bytes)
                report["verification"] = verified["receipt"]
                if verified["score"] is not None:
                    validation = Meter(max(500 * len(before.labels), work_limit), deadline + 0.01, memory_bytes)
                    checked = Tree(verified["witness"], validation)
                    expected = before.total + best["delta"]
                    if (not checked.compatible(truth) or checked.total != verified["score"]["TOTAL"] or
                            checked.actual_ua != verified["score"]["actual_UA"] or checked.total != expected):
                        raise ValueError("native candidate differs from the original observations or exact local quote")
                    report["offers"].append({"witness": verified["witness"], "score": verified["score"], "verified": True,
                                              "verification": verified["receipt"], "producer": best["method"]})
                    report["status"] = "verified_strict_offer"
                else:
                    report["stop"] = "verification_" + verified["status"]
            else:
                report["stop"] = "verification_time_cap"
    except Limit as error:
        report["stop"] = str(error)
    except (OSError, ValueError, MemoryError) as error:
        report.update(stop="producer_failure", error=str(error))
    report.update(operations=dict(meter.operations), work=meter.spent, elapsed_s=monotonic() - began,
                  peak_rss_bytes=getrusage(RUSAGE_SELF).ru_maxrss * 1024)
    worker.write(directory / "PRODUCER.json", report)
    return {**report, "receipt": worker.pin(directory / "PRODUCER.json")}
