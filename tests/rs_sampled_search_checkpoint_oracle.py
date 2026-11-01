"""Literal search-cursor envelope framing, independent of production codecs.

Only structural fields are decoded here. Diagnostic scores and declared
history never authorize a score or choose a fixture. The held independent PB
decoder returns every actual name, mask, reference and ordered child.
"""
import struct

import rs_part_bank_round_oracle as fixed

MAGIC = b"L3SRCH\0\0"
END = b"L3SREND\0"
NAMES = ("version", "policy", "next_rng_state", "lineage_rounds", "lineage_calls",
         "lineage_work", "draws", "min_leaves", "max_leaves", "max_work",
         "max_classes", "tile_classes", "option_bits", "last_outcome", "last_stop",
         "normalization", "logical_leaves", "sites", "classes", "nodes", "edges",
         "diagnostic_total", "diagnostic_ua", "payload_bytes")
HEADER_BYTES = 8 + 24 * 8


class _Bytes:
    def __init__(self, value):
        self.value = value

    def read_bytes(self):
        return self.value


def decode(path):
    raw = path.read_bytes()
    assert len(raw) >= HEADER_BYTES + len(END)
    assert raw[:8] == MAGIC
    header = dict(zip(NAMES, struct.unpack_from("<24Q", raw, 8)))
    assert header["version"] == header["policy"] == 1
    assert header["lineage_calls"] > 0
    assert 1 <= header["draws"] <= 64
    assert 0 < header["min_leaves"] <= header["max_leaves"]
    assert min(header[key] for key in ("max_work", "max_classes", "tile_classes")) > 0
    bits = header["option_bits"]
    assert bits & ~7 == 0
    assert not bits & 2 or bits & 1
    assert not bits & 4 or bits & 3 == 3
    assert ((header["last_outcome"] == 1 and header["last_stop"] in (1, 2, 3))
            or (header["last_outcome"], header["last_stop"]) == (2, 4))
    assert 0 <= header["normalization"] <= 2
    count = header["payload_bytes"]
    assert count > 0 and HEADER_BYTES + count + len(END) == len(raw)
    assert raw[-len(END):] == END
    payload = raw[HEADER_BYTES:HEADER_BYTES + count]
    tree, domain = fixed.checkpoint(_Bytes(payload))
    fields = tuple(fixed.fields(payload))
    forms, _ = fixed.records(tree)
    # The native PB has its extra nameless node0 and one edge to the true
    # root. Header dimensions describe fixed forms/child alternatives.
    assert sum(number == 2 for number, _, _ in fields) == len(forms) + 1
    assert sum(number == 1 for number, _, _ in fields) == len(forms)
    expected = dict(logical_leaves=len(domain[2]), sites=len(domain[0]),
                    classes=len(fixed.columns(domain)[1]), nodes=len(forms), edges=len(forms) - 1)
    assert {key: header[key] for key in expected} == expected
    assert fixed.members(tree) == frozenset(domain[2])
    return dict(header=header, payload=payload, tree=tree, domain=domain, raw=raw)


def changed_words(raw, **changes):
    """Build deliberately independent malformed/declared-history test records."""
    assert raw[:8] == MAGIC and len(raw) >= HEADER_BYTES + len(END)
    result = bytearray(raw)
    for name, value in changes.items():
        assert name in NAMES and 0 <= value < 1 << 64
        struct.pack_into("<Q", result, 8 + 8 * NAMES.index(name), value)
    return bytes(result)
