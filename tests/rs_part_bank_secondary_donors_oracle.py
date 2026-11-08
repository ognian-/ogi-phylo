"""Resident primary/secondary donor domains; ROOT tests alone call the scorer."""
import rs_part_bank_pair_bnb_oracle as bounds
import test_larch3_rs_part_bank_checkpoint_cli as v1
import rs_part_bank_v2_oracle as v2

literal = bounds.literal
old = literal.old


def domain(pool, mode="partitioned", second=literal.ANCHOR_B):
    # Every accepted resident participates; do not use the held legacy domain()
    # helper, which intentionally discards primary-only duplicates.
    a = literal.family(pool, literal.ANCHOR_A, mode)
    b = literal.family(pool, second, mode)
    trees = tuple(literal.splice_two(pool[0], literal.ANCHOR_A, x, second, y)
                  for x in a["displays"] for y in b["displays"])
    return dict(a=a, b=b, sources=tuple(pool), trees=trees, derivations=len(trees))


def primary_pins(pool, mode="partitioned", anchor=literal.ANCHOR_A):
    kept = [pool[0]]
    for tree in pool[1:]:
        if literal.family((*kept, tree), anchor, mode)["derivations"] > literal.family(kept, anchor, mode)["derivations"]:
            kept.append(tree)
    return len(kept)


def preparation_origin(pool, mode="partitioned", previous=None):
    """Exact primary construction origin; no native report is an input.

    An omitted previous origin means a fresh construction, including restore.
    Shared unchanged primary alternatives keep their original preparation;
    a changed construction checks the complete current logical donor roster.
    """
    family = literal.family(pool, literal.ANCHOR_A, mode)
    keys = ("left_leaves", "right_leaves", "left_options", "right_options",
            "derivation_offset", "derivations")
    primary = (pool[0], literal.ANCHOR_A, mode,
               tuple(tuple(row[key] for key in keys) for row in family["rows"]),
               tuple(family["displays"]), tuple(family["coordinates"]))
    if previous is not None and previous["primary"] == primary:
        return previous
    return dict(primary=primary, sources_checked=len(pool) - 1)


def stage(pool, tree, action="pair", mode="partitioned", second=literal.ANCHOR_B):
    before = domain(pool, mode, second)
    after = domain((*pool, tree), mode, second)
    changed = after["a"]["derivations"] > before["a"]["derivations"]
    if action == "pair":
        changed = changed or after["b"]["derivations"] > before["b"]["derivations"]
    return dict(before=before, staged=after, changed=changed,
                pool=tuple((*pool, tree)) if changed else tuple(pool))


def verify_bank(test, path, pool, observations, mode):
    declared = domain(pool, mode)
    if mode == "strict":
        header, members, frames, _, _ = v1.wire_bank(path)
        decoded = dict(header=header, members=members, frames=frames)
    else:
        decoded = v2.decode(path.read_bytes())
        header, members, frames = decoded["header"], decoded["members"], decoded["frames"]
        keys = ("left_leaves", "right_leaves", "left_options", "right_options", "derivation_offset", "derivations")
        test.assertEqual(decoded["rows"], tuple(tuple(row[k] for k in keys) for row in declared["a"]["rows"]))
        test.assertEqual(decoded["total"], declared["a"]["derivations"])
    seed = literal.score(pool[0], *observations)
    classes = len(set(zip(observations[0], *observations[1])))
    first = declared["a"]["rows"][0]
    test.assertEqual(header[:4], (1 if mode == "strict" else 2, 1, len(pool), len(pool) - 1))
    test.assertEqual(header[4:7], (64, 64, 100000))
    test.assertGreater(header[7], 0)
    test.assertEqual(header[10:], (10, len(observations[0]), classes,
                                  first["left_options"], first["right_options"], *seed))
    root = literal.subtree(pool[0], literal.ANCHOR_A)
    groups = (literal.ANCHOR_A, *(literal.members(child) for child in root))
    test.assertEqual(members, tuple(tuple(old.named(name) for name in sorted(group)) for group in groups))
    test.assertEqual(tuple(frame[:3] for frame in frames), tuple((i, 1, 1) for i in range(len(pool))))
    for index, (frame, tree) in enumerate(zip(frames, pool)):
        payload = path.parent / f"independent-resident-frame-{index}.pb"
        test.assertFalse(payload.exists())
        payload.write_bytes(frame[3])
        try:
            reference, identity, masks, topology = old.wire_checkpoint(payload)
            test.assertEqual((reference, identity), (observations[0].encode(), b"synthetic-rs-stage1"))
            test.assertEqual(masks, {old.named(chr(97 + leaf)): values for leaf, values in enumerate(observations[1])})
            test.assertEqual(topology, old.named(tree))
        finally:
            payload.unlink()
    test.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
    return decoded
