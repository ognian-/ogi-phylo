"""Independent uniform-locus policy over immutable full-name binary trees.

The held explicit-round oracle supplies only pure named-tree transformations,
complete fixed-display scoring and wire decoding.  No production module,
native-reported locus/pair/score or native reduction is an oracle input.
This module has no execution on import beyond constant construction.
"""
import struct

import rs_part_bank_round_oracle as fixed

MASK64 = (1 << 64) - 1
INCREMENT = 0x9E3779B97F4A7C15
REJECTION_SEED = (-INCREMENT) & MASK64
IDENTITY = b"sampled-independent-two-site-reference"


def name(index):
    return f"sampled-leaf-{index:02d}"


def triple(start):
    return ((name(start), name(start + 1)), name(start + 2))


def six(start):
    return triple(start), triple(start + 3)


def three_loci():
    return (six(0), six(6)), six(12)


def unequal_loci():
    # The right locus has3+5 leaves and more legal pairs than the3+3 left.
    five = ((((name(9), name(10)), name(11)), name(12)), name(13))
    return six(0), (triple(6), five)


def singleton_locus():
    return (six(0), name(6)), name(7)


def data(count, offset=0, neutral=False):
    rows = {}
    for leaf in range(count):
        rows[name(leaf)] = bytes((15, 15)) if neutral else bytes(
            (2 if leaf in (offset, offset + 2) else 1,
             2 if leaf in (offset + 4, offset + 5) else 1))
    return b"AA", IDENTITY, rows


def eligible_loci(carrier, minimum, maximum):
    """Enumerate exact proper clades in independent fixed-input form order.

    This intentionally materializes the tiny test domain.  It does not copy
    the production selector's two-pass implementation or its counters.
    """
    if not 0 < minimum <= maximum:
        raise ValueError("positive inclusive locus band required")
    rows, root = fixed.records(carrier)
    found = []
    for form, (leaf, left, right, _) in enumerate(rows):
        if leaf is not None or form == root:
            continue
        children = tuple(fixed.record_members(rows, child) for child in (left, right))
        sizes = tuple(map(len, children))
        if minimum <= sum(sizes) <= maximum and min(sizes) >= 3:
            found.append(dict(cut=form, members=children[0] | children[1],
                              children=children, child_leaves=sizes,
                              part_leaves=sum(sizes),
                              pair_counts=tuple(len(fixed.legal_pairs(rows, child))
                                                for child in (left, right))))
    return tuple(found)


def select(carrier, seed, minimum, maximum):
    assert 0 <= seed <= MASK64
    loci = eligible_loci(carrier, minimum, maximum)
    if not loci:
        return dict(eligible=loci, selected=None, ordinal=MASK64,
                    initial_rng_state=seed, final_rng_state=seed, rng_draws=0)
    state, ordinal, draws = fixed.sample(seed, len(loci))
    return dict(eligible=loci, selected=loci[ordinal], ordinal=ordinal,
                initial_rng_state=seed, final_rng_state=state, rng_draws=draws)


def model(carrier, domain, seed, draws, minimum, maximum):
    selection = select(carrier, seed, minimum, maximum)
    if selection["selected"] is None:
        return dict(selection=selection, round=None, final_rng_state=seed, rng_draws=0)
    result = fixed.round_model(carrier, (), selection["final_rng_state"], draws,
                               domain, anchor=selection["selected"]["members"])
    return dict(selection=selection, round=result,
                final_rng_state=result["final_rng_state"],
                rng_draws=selection["rng_draws"] + result["rng_draws"])


def canonical_display_set(carrier, donors, anchor):
    return frozenset(fixed.family(carrier, donors, anchor)[1])


class _Bytes:
    def __init__(self, data):
        self.data = data

    def read_bytes(self):
        return self.data


def saved_bank(path):
    """Decode the format2 outer frame and every actual full-observation PB.

    The expected domain comes from model(), never from these returned frames.
    Exact framing/EOF checks prevent a successful reload alone from standing
    in for inspection of the retained carrier and contributor observations.
    """
    data, at = path.read_bytes(), 0

    def raw(size):
        nonlocal at
        assert 0 <= size <= len(data) - at
        result = data[at:at + size]
        at += size
        return result

    def word():
        return struct.unpack("<Q", raw(8))[0]

    assert raw(8) == b"L3PBANK\0"
    header = tuple(word() for _ in range(17))
    assert header[0:2] == (2, 1) and header[3] <= 64
    mode, partitions, total = word(), word(), word()
    assert mode == 1 and 1 <= partitions <= 65 and 1 <= total <= 100000
    rows = tuple(tuple(word() for _ in range(6)) for _ in range(partitions))
    member_groups = []
    for _ in range(3):
        count = word()
        assert 1 <= count <= header[10]
        names = tuple(raw(word()).decode("utf-8") for _ in range(count))
        assert names == tuple(sorted(set(names)))
        member_groups.append(names)
    frames, normalizations = [], []
    for ordinal in range(header[3] + 1):
        values = word(), word(), word()
        assert values[0] == ordinal and 0 <= values[1] <= 2 and values[2] == 1
        normalizations.append(values[1])
        frames.append(fixed.checkpoint(_Bytes(raw(word()))))
    assert raw(8) == b"L3PBEND\0" and at == len(data)
    return dict(header=header, mode=mode, rows=rows, total=total,
                members=tuple(member_groups), frames=tuple(frames),
                normalizations=tuple(normalizations))
