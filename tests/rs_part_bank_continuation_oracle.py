"""Independent resident/format3 RS cursor model over literal full-name trees.

Only held pure HOST mathematical/wire helpers are reused.  Native-reported
pairs, forms, reductions, scores and bounds never choose the next expected
proposal or establish its coherent first-TOTAL optimum.  Import is inert.
"""
import struct

import rs_sampled_round_oracle as sampled

fixed = sampled.fixed
MAX64 = (1 << 64) - 1


def initial(carrier, domain, anchor, mode=1):
    assert mode in (0, 1)
    return dict(carrier=carrier, donors=(), domain=domain, anchor=anchor,
                mode=mode, normalizations=(1,), cursor_available=False,
                next_rng_state=0, lineage_rounds=0)


def run(state, seed=None, draws=2):
    """One exact old-first round, using the CURRENT canonical source forms.

    fixed.records(current tree) independently assigns sorted-name leaf IDs
    then ordered DFS-postorder interiors.  No original form table survives
    adoption and no native trace is accepted as an input to that convention.
    """
    continued = seed is None
    if continued:
        if not state["cursor_available"]:
            raise ValueError("continuation unavailable")
        if state["lineage_rounds"] == MAX64:
            raise ValueError("continuation lineage overflow before round work")
        seed = state["next_rng_state"]
        count = state["lineage_rounds"] + 1
    else:
        assert 0 <= seed <= MAX64
        count = 1
    result = fixed.round_model(state["carrier"], state["donors"], seed, draws,
                               state["domain"], anchor=state["anchor"])
    previous_norms = state["normalizations"]
    donor_norms = previous_norms[1:] + (2,) * result["retained"]
    if result["adopted"]:
        donor_norms += (previous_norms[0],)
    carrier_norm = 2 if result["adopted"] else previous_norms[0]
    after = dict(state, carrier=result["carrier"], donors=result["donors"],
                 normalizations=(carrier_norm, *donor_norms),
                 cursor_available=True, next_rng_state=result["final_rng_state"],
                 lineage_rounds=count)
    assert len(after["normalizations"]) == len(after["donors"]) + 1
    return after, result, continued


def add(state, donor, normalization=1):
    """A contributor add changes only useful family language, never cursor."""
    assert 0 <= normalization <= 2
    old = fixed.family(state["carrier"], state["donors"], state["anchor"])[1]
    candidate = fixed.family(state["carrier"], (*state["donors"], donor), state["anchor"])[1]
    if len(candidate) == len(old):
        return dict(state), False
    assert set(old) <= set(candidate)
    return dict(state, donors=(*state["donors"], donor),
                normalizations=(*state["normalizations"], normalization)), True


def full_pair_donors(state):
    """Tiny deterministic complete legal-pair donor list for BOTH slots."""
    rows, root = fixed.records(state["carrier"])
    cut = next(index for index, row in enumerate(rows)
               if row[0] is None and fixed.record_members(rows, index) == state["anchor"])
    return tuple(fixed.changed(rows, root, pair) for slot in rows[cut][1:3]
                 for pair in fixed.legal_pairs(rows, slot))


def declaration(state):
    options, displays = fixed.family(state["carrier"], state["donors"], state["anchor"])
    values = tuple(fixed.score(tree, state["domain"]) for tree in displays)
    selected = min(range(len(values)), key=lambda ordinal: values[ordinal][0])
    children = fixed.find(state["carrier"], state["anchor"])
    return dict(options=options, displays=displays, values=values, selected=selected,
                rows=((len(fixed.members(children[0])), len(fixed.members(children[1])),
                       len(options[0]), len(options[1]), 0, len(displays)),))


class Bytes:
    def __init__(self, payload):
        self.payload = payload

    def read_bytes(self):
        return self.payload


def word_at(payload, offset, value):
    result = bytearray(payload)
    struct.pack_into("<Q", result, offset, value)
    return bytes(result)


def decode(payload):
    """New independent format1/2/3 framing; all actual PBs are inspected.

    Legacy formats intentionally produce no cursor.  Format3 requires policy1
    and positive lineage; state0 and UINT64_MAX lineage are valid inert data.
    This is a test decoder, separate from all held legacy format oracles.
    """
    at = 0

    def raw(count):
        nonlocal at
        assert 0 <= count <= len(payload) - at
        value, at = payload[at:at + count], at + count
        return value

    def word():
        return struct.unpack("<Q", raw(8))[0]

    assert raw(8) == b"L3PBANK\0"
    header = tuple(word() for _ in range(17))
    version = header[0]
    assert version in (1, 2, 3) and header[1] == 1
    assert header[2] == header[3] + 1 and header[3] <= header[4] <= 64
    assert 0 < header[5] <= 64 and 0 < header[6] <= 100000
    assert header[7] > 0 and header[8] > 0 and header[9] > 0
    cursor, rows = None, []
    if version == 3:
        policy, next_state, rounds, mode, count, total = (word() for _ in range(6))
        assert policy == 1 and rounds > 0 and mode in (0, 1)
        cursor = next_state, rounds
    elif version == 2:
        mode, count, total = word(), word(), word()
        assert mode == 1
    else:
        mode, count, total = 0, 1, header[13] * header[14]
    assert 0 < count <= header[3] + 1
    assert mode == 1 or count == 1
    assert 0 < total <= header[6]
    if version != 1:
        offset = 0
        for index in range(count):
            row = tuple(word() for _ in range(6))
            assert row[0] > 0 and row[1] > 0 and 0 < row[2] <= header[5] and 0 < row[3] <= header[5]
            assert row[4] == offset and row[5] == row[2] * row[3]
            if index == 0:
                assert row[2:4] == header[13:15]
            offset += row[5]
            rows.append(row)
        assert offset == total
    members_offset = at
    groups, group_offsets = [], []
    for _ in range(3):
        group_offsets.append(at)
        count = word()
        assert 0 < count <= header[10]
        names = tuple(raw(word()).decode("utf-8") for _ in range(count))
        assert all(names) and names == tuple(sorted(set(names)))
        groups.append(names)
    assert set(groups[1]).isdisjoint(groups[2])
    assert set(groups[1]) | set(groups[2]) == set(groups[0])
    if version == 1:
        rows.append((len(groups[1]), len(groups[2]), header[13], header[14], 0, total))
    assert rows[0][0:2] == (len(groups[1]), len(groups[2]))
    frames, normalizations, frame_offsets = [], [], []
    for ordinal in range(header[3] + 1):
        frame_offsets.append(at)
        actual, normalization, objective, size = (word() for _ in range(4))
        assert actual == ordinal and 0 <= normalization <= 2 and objective == 1 and size > 0
        frames.append(fixed.checkpoint(Bytes(raw(size))))
        normalizations.append(normalization)
    assert raw(8) == b"L3PBEND\0" and at == len(payload)
    domain = frames[0][1]
    assert all(frame[1] == domain for frame in frames)
    assert header[10:13] == (len(domain[2]), len(domain[0]), len(fixed.columns(domain)[1]))
    assert set(groups[0]) <= set(domain[2])
    return dict(header=header, version=version, mode=mode, cursor=cursor, rows=tuple(rows),
                total=total, groups=tuple(groups), frames=tuple(frames),
                normalizations=tuple(normalizations), members_offset=members_offset,
                group_offsets=tuple(group_offsets), frame_offsets=tuple(frame_offsets))


def legacy_bytes(continuation_payload):
    """The exact old family-only bytes implied by the same format3 family."""
    saved = decode(continuation_payload)
    assert saved["version"] == 3
    prefix = word_at(continuation_payload[:144], 8, 2 if saved["mode"] else 1)
    if saved["mode"]:
        prefix += struct.pack("<QQQ", 1, len(saved["rows"]), saved["total"])
        prefix += b"".join(struct.pack("<6Q", *row) for row in saved["rows"])
    return prefix + continuation_payload[saved["members_offset"]:]
