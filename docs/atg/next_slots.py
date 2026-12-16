"""Forecast the native joint --slot-signal on the triplet panel."""


def slot_signal(x, part, slots):
    """Fingerprint a top partition and a set of changed triplet positions."""
    leaves = {n: 1 << i for i, n in enumerate(sorted(x["leaves"]))}
    if not 0 < len(leaves) <= 64:
        raise ValueError("outside native slot profile")
    groups = [sum(leaves[n] for n in group) for group in x["groups"]]
    anchors = [sum(leaves[n] for n in group) for group in x["anchors"][part]]
    order = sorted(groups + anchors, key=lambda a: a & -a)
    changed = sum(groups[i] & -groups[i] for i in set(slots))
    h = 14695981039346656037
    for a in [len(leaves), len(order), *order, changed]:
        h = ((h ^ a) * 1099511628211) & ((1 << 64) - 1)
    return h
