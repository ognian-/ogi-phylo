"""Independent cutoff chart over a checked named scaffold."""


def packed_columns(basis, region):
    """Keep original coordinates and relax outside leaves to their palette."""
    width = len(basis.active)
    stride = (width + 7) // 8
    basis.work.take((region.bit_count() + 1) * (1 + 4 * stride))
    rows = {}
    remaining = region
    while remaining:
        leaf = remaining & -remaining
        rows[leaf] = [bytearray(stride) for _ in range(4)]
        remaining ^= leaf
    outside = basis.universe ^ region
    exterior = [bytearray(stride) for _ in range(4)]
    baseline = -width
    for column, groups in enumerate(basis.active.values()):
        byte, bit = divmod(column, 8)
        for state, group in enumerate(groups):
            basis.work.take()
            if group & outside:
                exterior[state][byte] |= 1 << bit
                baseline += 1
            group &= region
            while group:
                basis.work.take()
                name = group & -group
                rows[name][state][byte] |= 1 << bit
                group ^= name
    packed = {leaf: tuple(int.from_bytes(state, "little") for state in row) for leaf, row in rows.items()}
    palette = tuple(int.from_bytes(state, "little") for state in exterior)
    return packed, palette, baseline, (1 << width) - 1


def cutoff_minimum(basis, scaffold, forbidden, cutoff, region=None):
    """Return the minimum at or below cutoff, or None after complete exclusion.

    In each scaffold cell, an implicit subset chart combines disjoint child
    sets. The frontier stores simultaneous site responses for a single
    shared refinement. Same-response dominance compares only aggregate
    inside scores, and any pruned score already exceeds the TOTAL cutoff.
    On a proper mandatory region, return the minimum of the exact inside
    price plus a relaxed exterior price instead. It can only exclude.
    An exhausted verifier budget propagates as an open replay.
    """
    work = basis.work
    region = (basis.reference_bit - 1) if region is None else region
    terminals, exterior, baseline, all_sites = packed_columns(basis, region)
    cutoff -= baseline
    if cutoff < 0:
        return None
    words = (len(basis.active) + 63) // 64
    row_bytes = 256 + 16 * ((len(basis.active) + 29) // 30)
    byte_limit = 256 * 1024 * 1024
    retained = 0
    roots = {}
    for cell in sorted((cover for cover in scaffold if cover & region == cover), key=int.bit_count):
        children = scaffold[cell]
        complete = (1 << len(children)) - 1
        tables = {}
        allocated = 0
        for i, child in enumerate(children):
            if child in roots:
                row = roots.pop(child)
            else:
                row = {terminals[child]: 0}
                retained += row_bytes + 128
            allocated += len(row) * row_bytes + 128
            tables[1 << i] = child, row
        for subset in range(1, complete + 1):
            if subset in tables:
                continue
            work.take()
            first = subset & -subset
            cover = tables[first][0] | tables[subset ^ first][0]
            result = {}
            tables[subset] = cover, result
            allocated += 128
            retained += 128
            if retained > byte_limit:
                work.take(work.left + 1)
            if cover in forbidden:
                continue
            rest = subset ^ first
            right = rest
            while right:
                work.take()
                left_rows, right_rows = tables[subset ^ right][1], tables[right][1]
                for a, paid_a in left_rows.items():
                    for b, paid_b in right_rows.items():
                        work.take(1 + words)
                        paid = paid_a + paid_b
                        if paid > cutoff:
                            continue
                        common = tuple(x & y for x, y in zip(a, b, strict=True))
                        missing = all_sites ^ (common[0] | common[1] | common[2] | common[3])
                        paid += missing.bit_count()
                        if paid > cutoff:
                            continue
                        key = tuple(same | ((x | y) & missing)
                                    for same, x, y in zip(common, a, b, strict=True))
                        previous = result.get(key)
                        if previous is None:
                            retained += row_bytes
                            allocated += row_bytes
                            if retained > byte_limit:
                                work.take(work.left + 1)
                            result[key] = paid
                        elif paid < previous:
                            result[key] = paid
                right = (right - 1) & rest
        rows = tables[complete][1]
        if not rows:
            return None
        roots[cell] = rows
        retained -= allocated - len(rows) * row_bytes - 128

    root = roots[region]
    minimum = None
    for masks, paid in root.items():
        work.take(1 + words)
        matching = tuple(masks[i] & exterior[i] for i in range(4))
        missing = all_sites ^ (matching[0] | matching[1] | matching[2] | matching[3])
        total = paid + missing.bit_count()
        if total <= cutoff and (minimum is None or total < minimum):
            minimum = total
    return minimum + baseline if minimum is not None else None
