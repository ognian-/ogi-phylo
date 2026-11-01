"""Independent named-tree oracle for the bounded explicit-anchor RS round.

No production module, native message/cache, reported score or reported bound is
used to choose proposals, establish a coherent optimum or derive observations.
This module is inert on import and contains no subprocess or runtime admission.
"""
from itertools import product

MASK64 = (1 << 64) - 1
INCREMENT = 0x9E3779B97F4A7C15
IDENTITY = b"round-independent-two-site-reference"


def name(letter):
    return "family-complete-original-leaf-" + letter


def tree(left=0, right=0):
    a, b, c, d, e, f, g, h = map(name, "abcdefgh")
    left_tree = ((a, b), c) if not left else ((a, c), b)
    right_tree = ((d, e), f) if not right else ((d, f), e)
    return (((left_tree, right_tree), g), h)


def empty_tree():
    a, b, c, d, e, f, g, h = map(name, "abcdefgh")
    return ((((((a, b), (c, d)), e), f), g), h)


def data(neutral=False):
    columns = ((2, 1, 2, 1, 1, 1, 1, 1), (1, 1, 1, 2, 1, 2, 1, 1))
    masks = {name(letter): bytes(15 if neutral else column[i] for column in columns)
             for i, letter in enumerate("abcdefgh")}
    return b"AA", IDENTITY, masks


def members(node):
    return frozenset((node,)) if isinstance(node, str) else members(node[0]) | members(node[1])


def find(node, wanted):
    if members(node) == wanted:
        return node
    if isinstance(node, str):
        return None
    return find(node[0], wanted) or find(node[1], wanted)


def replace(node, wanted, substitution):
    if members(node) == wanted:
        return substitution
    if isinstance(node, str):
        return node
    return replace(node[0], wanted, substitution), replace(node[1], wanted, substitution)


def columns(domain):
    reference, _, masks = domain
    ordered = sorted(masks)
    # Stream a single name column. Retain only distinct complete byte columns,
    # rather than a Python pointer matrix for every leaf/site combination.
    patterns, weights, index = [], [], {}
    for site, base in enumerate(reference):
        pattern = b"ACGT".index(base), bytes(masks[leaf][site] for leaf in ordered)
        if pattern not in index:
            index[pattern] = len(patterns)
            patterns.append(pattern)
            weights.append(0)
        weights[index[pattern]] += 1
    # First genomic occurrence is retained; no lexicographic pattern reorder.
    return ordered, tuple(patterns), tuple(weights)


def score(node, domain):
    ordered, patterns, weights = columns(domain)
    rank = {leaf: i for i, leaf in enumerate(ordered)}
    totals, uas = [], []
    for reference, masks in patterns:
        def endpoints(part):
            if isinstance(part, str):
                mask = masks[rank[part]]
                return tuple(0 if mask & (1 << state) else 1000000 for state in range(4))
            children = [endpoints(child) for child in part]
            return tuple(sum(min(cost + (state != parent) for state, cost in enumerate(child))
                             for child in children) for parent in range(4))
        inside = endpoints(node)
        minimum = min(inside)
        ua = int(inside[reference] != minimum)
        totals.append(minimum + ua)
        uas.append(ua)
    return (sum(value * weight for value, weight in zip(totals, weights)),
            sum(value * weight for value, weight in zip(uas, weights)),
            tuple(totals), tuple(uas))


def score_fitch(node, domain):
    """Independent complete fixed-display Fitch pass for larger real controls.

    Unit-cost binary free labels admit this elementary mask intersection/union
    algorithm. No native responses, tuple score, pruning bound or cache is read.
    Tiny tests cross-check it against the separate four-endpoint scorer above.
    """
    ordered, patterns, weights = columns(domain)
    rank = {leaf: i for i, leaf in enumerate(ordered)}
    totals, uas = [], []
    for reference, masks in patterns:
        def visit(part):
            if isinstance(part, str):
                mask = masks[rank[part]]
                assert 1 <= mask <= 15
                return 0, mask
            assert len(part) == 2
            left_cost, left_mask = visit(part[0])
            right_cost, right_mask = visit(part[1])
            intersection = left_mask & right_mask
            return (left_cost + right_cost + int(not intersection),
                    intersection or (left_mask | right_mask))
        inside, states = visit(node)
        ua = int(not states & (1 << reference))
        totals.append(inside + ua)
        uas.append(ua)
    return (sum(value * weight for value, weight in zip(totals, weights)),
            sum(value * weight for value, weight in zip(uas, weights)),
            tuple(totals), tuple(uas))


def records(node):
    """Explicit fixed-form convention: sorted named leaves, ordered postorder interiors."""
    leaves = sorted(members(node))
    rows = [[leaf, None, None, None] for leaf in leaves]
    ranks = {leaf: i for i, leaf in enumerate(leaves)}

    def visit(part):
        if isinstance(part, str):
            return ranks[part]
        left, right = map(visit, part)
        current = len(rows)
        rows.append([None, left, right, None])
        assert rows[left][3] is None and rows[right][3] is None
        rows[left][3] = rows[right][3] = current
        return current
    return rows, visit(node)


def within(rows, node, root):
    while node is not None:
        if node == root:
            return True
        node = rows[node][3]
    return False


def legal_pairs(rows, root):
    pairs = []
    for cut, (_, _, _, parent) in enumerate(rows):
        if cut == root or not within(rows, cut, root):
            continue
        assert parent is not None
        sibling = rows[parent][2] if rows[parent][1] == cut else rows[parent][1]
        for target in range(len(rows)):
            if (within(rows, target, root) and not within(rows, target, cut)
                    and target not in (parent, sibling)):
                pairs.append((cut, target))
    return tuple(pairs)


def changed(rows, root, pair):
    rows = [row.copy() for row in rows]
    cut, target = pair
    parent = rows[cut][3]
    assert parent is not None and parent != root and target != parent
    sibling = rows[parent][2] if rows[parent][1] == cut else rows[parent][1]
    assert target != sibling and not within(rows, target, cut)
    grand = rows[parent][3]
    assert grand is not None
    side = 1 if rows[grand][1] == parent else 2
    assert rows[grand][side] == parent
    rows[grand][side], rows[sibling][3] = sibling, grand
    above = rows[target][3]
    assert above is not None
    side = 1 if rows[above][1] == target else 2
    assert rows[above][side] == target
    rows[above][side], rows[parent][3] = parent, above
    rows[parent][1:3] = target, cut
    rows[target][3] = rows[cut][3] = parent

    def emit(node):
        leaf, left, right, _ = rows[node]
        return leaf if leaf is not None else (emit(left), emit(right))
    return emit(root)


def raw_draw(state):
    state = (state + INCREMENT) & MASK64
    value = state
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & MASK64
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & MASK64
    return state, value ^ (value >> 31)


def sample(state, bound):
    assert bound > 0
    if bound == 1:
        return state, 0, 0
    threshold = ((-bound) & MASK64) % bound
    draws = 0
    while True:
        state, value = raw_draw(state)
        draws += 1
        if value >= threshold:
            return state, value % bound, draws


def proposal_plan(carrier, anchor, seed, count):
    rows, root = records(carrier)
    anchor_id = next(i for i, row in enumerate(rows)
                     if row[0] is None and record_members(rows, i) == anchor)
    roots = rows[anchor_id][1:3]
    choices = tuple(legal_pairs(rows, child) for child in roots)
    state, result = seed, []
    for index in range(count):
        preferred = index % 2
        side = preferred if choices[preferred] else 1 - preferred
        if not choices[side]:
            break
        initial = state
        state, ordinal, draws = sample(state, len(choices[side]))
        pair = choices[side][ordinal]
        result.append(dict(slot=side, ordinal=ordinal, cut=pair[0], target=pair[1],
                           initial_rng_state=initial, final_rng_state=state, rng_draws=draws,
                           tree=changed(rows, root, pair)))
    return choices, tuple(result), state


def record_members(rows, node):
    leaf, left, right, _ = rows[node]
    return frozenset((leaf,)) if leaf is not None else record_members(rows, left) | record_members(rows, right)


def strict_seed(carrier=None):
    carrier = tree() if carrier is None else carrier
    anchor = frozenset(map(name, "abcdef"))
    for seed in range(4096):
        _, proposals, _ = proposal_plan(carrier, anchor, seed, 2)
        if len(proposals) == 2 and all(score(p["tree"], data())[0] == 3 for p in proposals):
            return seed
    raise AssertionError("independent bounded seed model found no strict donor pair")


def worse_seed():
    carrier = tree(1, 1)
    anchor = frozenset(map(name, "abcdef"))
    for seed in range(4096):
        _, proposals, _ = proposal_plan(carrier, anchor, seed, 2)
        if len(proposals) == 2 and all(score(p["tree"], data())[0] == 3 for p in proposals):
            return seed
    raise AssertionError("independent bounded seed model found no worse donor pair")


def family(carrier, donors, anchor):
    anchor_tree = find(carrier, anchor)
    assert isinstance(anchor_tree, tuple) and len(anchor_tree) == 2
    options = [[anchor_tree[0]], [anchor_tree[1]]]
    for donor in donors:
        selected = find(donor, anchor)
        assert selected is not None
        assert tuple(map(members, selected)) == tuple(map(members, anchor_tree))
        for side in range(2):
            if selected[side] not in options[side]:
                options[side].append(selected[side])
    displays = tuple(replace(carrier, anchor, children) for children in product(*options))
    return options, displays


def round_model(carrier, donors, seed, draws, domain, anchor=None, scorer=score):
    anchor = frozenset(map(name, "abcdef")) if anchor is None else anchor
    options, old_displays = family(carrier, donors, anchor)
    choices, proposals, state = proposal_plan(carrier, anchor, seed, draws)
    staged = list(donors)
    trace = []
    seed_score = scorer(carrier, domain)
    for item in proposals:
        before = len(family(carrier, staged, anchor)[1])
        after = len(family(carrier, (*staged, item["tree"]), anchor)[1])
        retained = after > before
        if retained:
            staged.append(item["tree"])
        value = scorer(item["tree"], domain)
        trace.append({**item, "total": value[0], "ua": value[1], "retained": int(retained)})
    options, displays = family(carrier, staged, anchor)
    values = tuple(scorer(display, domain) for display in displays)
    selected = min(range(len(values)), key=lambda i: values[i][0])
    adopted = values[selected][0] < seed_score[0]
    next_carrier = displays[selected] if adopted else carrier
    if adopted:
        staged.append(carrier)
    next_options, next_displays = family(next_carrier, staged, anchor)
    assert set(displays) == set(next_displays)
    assert set(old_displays) <= set(displays)
    return dict(carrier=next_carrier, donors=tuple(staged), options=next_options, displays=displays,
                values=values, selected=selected, adopted=int(adopted), trace=tuple(trace),
                initial_rng_state=seed, final_rng_state=state,
                rng_draws=sum(row["rng_draws"] for row in trace),
                eligible=tuple(map(len, choices)), seed_total=seed_score[0], seed_ua=seed_score[1],
                total=values[selected][0], ua=values[selected][1],
                retained=sum(row["retained"] for row in trace),
                duplicates=sum(not row["retained"] for row in trace),
                version=len(staged) + 1)


def integer(number, value):
    result = bytearray((number << 3,))
    while value >= 128:
        result.append((value & 127) | 128)
        value >>= 7
    result.append(value)
    return bytes(result)


def message(number, value):
    length = integer(number, len(value))
    return bytes((length[0] | 2,)) + length[1:] + value


def encode(carrier, domain):
    reference, identity, masks = domain
    parents, leaves = [], {}
    def visit(part, parent):
        node = len(parents) + 1
        parents.append(parent)
        if isinstance(part, str):
            leaves[node] = part
        else:
            for child in part:
                visit(child, node)
    visit(carrier, 0)
    result = message(3, identity) + message(4, reference)
    slots = {}
    for child, parent in enumerate(parents, 1):
        slot = slots.get(parent, 0)
        slots[parent] = slot + 1
        edge = integer(1, child - 1) + integer(2, parent) + integer(3, slot) + integer(4, child)
        if child in leaves:
            for site, mask in enumerate(masks[leaves[child]], 1):
                change = integer(1, site) + integer(2, b"ACGT".index(reference[site - 1]))
                for state in range(4):
                    if mask & (1 << state):
                        change += integer(3, state)
                edge += message(5, change)
        result += message(1, edge)
    for node, leaf in leaves.items():
        result += message(2, integer(1, node) + message(2, leaf.encode()))
    return result


def fields(payload):
    at = 0
    def varint():
        nonlocal at
        value = 0
        for shift in range(0, 70, 7):
            assert at < len(payload)
            byte = payload[at]
            at += 1
            assert shift != 63 or byte <= 1
            value |= (byte & 127) << shift
            if byte < 128:
                return value
        raise AssertionError("overflowed varint")
    while at < len(payload):
        key = varint()
        number, kind = key >> 3, key & 7
        assert number
        if kind == 0:
            value = varint()
        elif kind == 2:
            count = varint()
            assert count <= len(payload) - at
            value, at = payload[at:at + count], at + count
        elif kind == 5:
            assert 4 <= len(payload) - at
            value, at = payload[at:at + 4], at + 4
        else:
            raise AssertionError("unsupported independent wire kind")
        yield number, kind, value


def checkpoint(path):
    nodes, edges = {}, {}
    reference, identity = None, None
    for number, kind, payload in fields(path.read_bytes()):
        assert kind == 2
        if number == 3:
            assert identity is None
            identity = payload
        elif number == 4:
            assert reference is None
            reference = payload
        elif number == 2:
            values = list(fields(payload))
            ids = [value for field, wire, value in values if (field, wire) == (1, 0)]
            names = [value.decode() for field, wire, value in values if (field, wire) == (2, 2)]
            assert len(ids) == 1 and len(names) <= 1 and ids[0] not in nodes
            nodes[ids[0]] = names
        elif number == 1:
            values = list(fields(payload))
            scalars = {field: value for field, wire, value in values if wire == 0}
            assert set(scalars) == {1, 2, 3, 4} and scalars[4] not in edges
            changes = {}
            for field, wire, value in values:
                if (field, wire) != (5, 2):
                    continue
                decoded = list(fields(value))
                site = [v for f, w, v in decoded if (f, w) == (1, 0)]
                before = [v for f, w, v in decoded if (f, w) == (2, 0)]
                alleles = []
                for f, w, v in decoded:
                    if f == 3:
                        alleles.extend(v if w == 2 else (v,))
                assert len(site) == len(before) == 1 and alleles and site[0] not in changes
                assert alleles == sorted(set(alleles)) and all(0 <= value < 4 for value in alleles)
                changes[site[0]] = before[0], sum(1 << value for value in alleles)
            edges[scalars[4]] = scalars[2], scalars[3], changes
        else:
            raise AssertionError("unexpected native checkpoint field")
    assert reference and nodes[0] == []
    identity = b"" if identity is None else identity
    assert set(edges) == set(nodes) - {0}
    roots = [child for child, (parent, _, _) in edges.items() if parent == 0]
    assert len(roots) == 1
    masks = {}
    for child, (parent, _, changes) in edges.items():
        if not nodes[child]:
            assert not changes
            continue
        assert len(nodes[child]) == 1 and nodes[child][0] not in masks
        row = []
        for site, base in enumerate(reference, 1):
            state = b"ACGT".index(base)
            before, mask = changes.get(site, (state, 1 << state))
            assert before == state
            row.append(mask)
        masks[nodes[child][0]] = bytes(row)
    def topology(node, ancestors=()):
        assert node not in ancestors
        children = sorted((slot, child) for child, (parent, slot, _) in edges.items() if parent == node)
        if nodes[node]:
            assert not children
            return nodes[node][0]
        assert len(children) == 2 and [slot for slot, _ in children] == [0, 1]
        return tuple(topology(child, (*ancestors, node)) for _, child in children)
    return topology(roots[0]), (reference, identity, masks)
