"""Independent format2 framing and original-source/literal-domain inspection."""
import struct

import rs_part_bank_partitioned_oracle as literal

old = literal.old


def word_at(data, offset, value):
    changed = bytearray(data)
    struct.pack_into("<Q", changed, offset, value)
    return bytes(changed)


def decode(data):
    at = 0

    def raw(size):
        nonlocal at
        if size < 0 or size > len(data) - at:
            raise ValueError("truncated format2 bank")
        value = data[at:at + size]
        at += size
        return value

    def word():
        return struct.unpack("<Q", raw(8))[0]

    if raw(8) != b"L3PBANK\0":
        raise ValueError("bad bank magic")
    header = tuple(word() for _ in range(17))
    if header[0] != 2 or header[1] != 1 or header[3] > 64:
        raise ValueError("format2/objective/source count")
    mode, count, total = word(), word(), word()
    if mode != 1 or not 1 <= count <= 65 or not 1 <= total <= 100000:
        raise ValueError("explicit partitioned extension")
    rows = tuple(tuple(word() for _ in range(6)) for _ in range(count))
    member_blocks, name_lengths, members = [], [], []
    for _ in range(3):
        member_blocks.append(at)
        count = word()
        if not 1 <= count <= header[10]:
            raise ValueError("bounded full member count")
        names = []
        for _ in range(count):
            name_lengths.append(at)
            names.append(raw(word()))
        members.append(tuple(names))
    frames, frame_offsets, payload_offsets = [], [], []
    for _ in range(header[3] + 1):
        frame_offsets.append(at)
        ordinal, normalization, objective, size = word(), word(), word(), word()
        payload_offsets.append(at)
        frames.append((ordinal, normalization, objective, raw(size)))
    end = at
    if raw(8) != b"L3PBEND\0" or at != len(data):
        raise ValueError("exact format2 trailer/EOF")
    return dict(header=header, mode=mode, rows=rows, total=total, members=tuple(members),
                frames=tuple(frames), member_blocks=tuple(member_blocks),
                name_lengths=tuple(name_lengths), frame_offsets=tuple(frame_offsets),
                payload_offsets=tuple(payload_offsets), end=end)


def contributors(trees):
    kept = [trees[0]]
    for tree in trees[1:]:
        if literal.family((*kept, tree))["derivations"] > literal.family(kept)["derivations"]:
            kept.append(tree)
    return tuple(kept)


def verify_saved(test, path, domain, sources):
    """Check all bytes by their concrete schema, not an authenticity claim."""
    sources = contributors(sources)
    declared = literal.family(sources)
    decoded = decode(path.read_bytes())
    header = decoded["header"]
    seed = old.score(sources[0], *domain)
    classes = len(set(zip(domain[0], *domain[1])))
    test.assertEqual(header[:4], (2, 1, len(sources), len(sources) - 1))
    test.assertEqual(header[4:7], (64, 64, 100000))
    test.assertGreater(header[7], 0)
    test.assertEqual(header[10:], (8, len(domain[0]), classes,
                                   declared["rows"][0]["left_options"],
                                   declared["rows"][0]["right_options"], *seed))
    test.assertEqual(decoded["mode"], 1)
    test.assertEqual(decoded["total"], declared["derivations"])
    keys = ("left_leaves", "right_leaves", "left_options", "right_options",
            "derivation_offset", "derivations")
    test.assertEqual(decoded["rows"], tuple(tuple(part[key] for key in keys) for part in declared["rows"]))
    children = literal.selected(sources[0])
    expected_members = (literal.ANCHOR_MEMBERS, *(literal.members(child) for child in children))
    test.assertEqual(decoded["members"], tuple(tuple(old.named(x) for x in sorted(group))
                                               for group in expected_members))
    test.assertEqual(tuple(frame[:3] for frame in decoded["frames"]),
                     tuple((index, 1, 1) for index in range(len(sources))))
    for index, (frame, source) in enumerate(zip(decoded["frames"], sources)):
        temporary = path.parent / f"independent-format2-frame-{index}.pb"
        test.assertFalse(temporary.exists())
        temporary.write_bytes(frame[3])
        try:
            reference, identity, masks, topology = old.wire_checkpoint(temporary)
            test.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
            test.assertEqual(masks, {old.named(chr(97 + leaf)): values
                                    for leaf, values in enumerate(domain[1])})
            test.assertEqual(topology, old.named(source))
        finally:
            temporary.unlink()
    test.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
    return decoded
