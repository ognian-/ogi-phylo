"""E4.1. Shared donor integration on physical two-root, eight-slot menus.

The probe law conditions on the observed prefix, never on a realized arrival.
Words index rooted named topologies. All optimal words survive to the readout.
"""

from itertools import combinations

import numpy as np
from geo_hull import Messages
from realize_geometry import MASKS, pool, rights
from survive_predict import ALL

LEFT, RIGHT = np.triu_indices(len(ALL), 1)
WORDS = np.arange(512)
ROOT = WORDS >> 8
LABEL = np.tile(MASKS, 2)
SPLITS = ((WORDS[:, None] >> np.arange(9)) & 1).astype(float)
# One triplet cherry changes per bit. A root change replaces two anchor pairs.
RF = np.array([1] * 8 + [2])
CORE = (
    "disjoint",
    "possible",
    "race",
    "sticky_race",
    "independent",
    "soft",
    "price_change",
    "point_gap",
    "tied_disjoint",
    "tied_race",
    "root_disjoint",
    "root_vote",
    "rf_mean",
    "rf_signal",
    "ambiguity",
    "regret",
    "support",
)
TRACK = (
    "disjoint",
    "race",
    "sticky_race",
    "soft",
    "point_gap",
    "rf_signal",
    "ambiguity",
    "support",
)
NAMES = {
    "current": CORE + ("gain_best", "gain_worst", "min_gap", "max_gap"),
    "probe": CORE
    + (
        "split",
        "merge",
        "conditional_split",
        "graft_race",
        "free_race",
        "root_spread",
        "race_sd",
    ),
    "history": tuple(
        f"{name}_{t}"
        for t in (0, 1)
        for name in TRACK + ("split", "merge", "race_delta", "support_delta")
    ),
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def support(groups):
    """Deduplicate complete words across labels, never mix different parents."""
    ok = np.zeros(512, bool)
    for (r, _), m in groups.items():
        ok |= (ROOT == r) & ((LABEL & ~m) == 0)
    return ok


def scenarios(prefix, bank):
    """All allowed common donors, including multiplicity of equal-label modes."""
    seen = [0, 0]
    for v in prefix:
        seen[v.r] |= rights(v.bits)
    probes = []
    require(
        all(len(t.genome) == len(bank.reference) for t in prefix),
        "expected DNA bytes at the biological root",
    )
    for r in (0, 1):
        template = next(t for t in prefix if t.r == r)
        missing = seen[1 - r] & ~seen[r]
        slots = [i for i in range(8) if missing & (3 << (2 * i))]
        require(len(slots) >= 2, "insufficient exposed pairs")
        pairs = list(combinations(slots, 2))
        for a, b in pairs:
            bits = template.bits ^ (1 << a) ^ (1 << b)
            free = (1 << bank.states[r, bits]).astype(np.uint8).tobytes()
            for graft, genome in ((True, template.genome), (False, free)):
                probes.append((r, bits, genome, graft, 0.25 / len(pairs)))
    return probes


def sticky(sets, cost):
    """Among current optimal words, keep all reaching this price first."""
    price = np.inf
    for legal in sets:
        new = cost[legal].min()
        if new < price:
            price = new
            best = legal & (cost == price)
    return best


def panel(row, prefix, offers, bank):
    """Three retrospective rows followed by the same donor across actions."""
    require(set(offers) == set(ALL) and not offers["hold"], "action menu")
    slices = [[prefix[k] for k in s["input"]] for s in row["stages"]]
    require(len(slices) == 3 and slices[2] == list(prefix), "prefix stages")
    probes = scenarios(prefix, bank)
    cost = bank.cost.ravel()
    require(all(p == list(prefix[: len(p)]) for p in slices), "non-nested history")
    initial = [support(pool(prefix[: i + 1])) for i in range(len(prefix))]
    models = [pool([*prefix, *offers[a]]) for a in ALL]
    menus = np.empty((3, len(ALL), 512), bool)
    held = np.empty_like(menus)
    for t, p in enumerate(slices):
        for a, name in enumerate(ALL):
            items = offers[name]
            states = initial[: len(p)]
            for j in range(len(items)):
                states.append(support(pool([*p, *items[: j + 1]])))
            menus[t, a] = states[-1]
            held[t, a] = sticky(states, cost)
    # A new row enlarges only one label. All existing products remain legal.
    masks = np.array(
        [[m.get((r, key), 0) | rights(b) for m in models] for r, b, key, _, _ in probes]
    )
    roots = np.array([v[0] for v in probes])
    extra = (roots[:, None, None] == ROOT) & ((LABEL & ~masks[..., None]) == 0)
    legal = np.concatenate((menus, menus[2] | extra))
    keep = legal.any(axis=(0, 1))
    return np.ascontiguousarray(legal[..., keep]), held[..., keep], keep, probes


def paired(s):
    return s[..., LEFT], s[..., RIGHT]


def counts(a):
    """Sets indexed [scenario, action, topology]."""
    m = a.astype(float)
    n = m.sum(-1)
    i = (m @ m.swapaxes(-1, -2))[:, LEFT, RIGHT]
    u = n[:, LEFT] + n[:, RIGHT] - i
    return n, i, u


def transition(old, new):
    """Split and merge probabilities using one common order across both clocks."""

    def sets(x):
        return x[:, LEFT] & x[:, RIGHT], x[:, LEFT] | x[:, RIGHT]

    i, u = sets(old)
    j, v = sets(new)
    p = i.sum(-1) / u.sum(-1)
    q = j.sum(-1) / v.sum(-1)
    # Condition on the first word of the union of both races.
    both = ((i & j).sum(-1) + (i & ~v).sum(-1) * q + (j & ~u).sum(-1) * p) / (
        u | v
    ).sum(-1)
    return np.maximum(p - both, 0), np.maximum(q - both, 0)


def summaries(legal, cost, splits, incumbent):
    price = np.where(legal, cost, np.inf).min(-1)
    winners = legal & (cost == price[..., None])
    retained = winners.copy()
    retained[:3] = incumbent
    retained[3:] = np.where(
        (price[3:] == price[2])[..., None], incumbent[2], winners[3:]
    )
    require(np.all(~retained | winners), "invalid incumbent")
    n, i, u = counts(winners)
    _, h, k = counts(retained)
    _, l, m = counts(legal)
    left, right = paired(price)
    gap = np.abs(left - right)
    tied = gap == 0
    race = 1 - i / u
    votes = winners.astype(float) @ splits / n[..., None]
    a, b = votes[:, LEFT], votes[:, RIGHT]
    diff = abs(a - b)
    # Shared random priorities with positive rates proportional to
    # 2^(-cost). The numerator is the weight of the common support.
    weight = np.exp2(-(cost - cost.min()).astype(float))
    norm = legal @ weight
    both = ((legal * weight) @ legal.swapaxes(-1, -2))[:, LEFT, RIGHT]
    race_soft = 1 - both / (norm[:, LEFT] + norm[:, RIGHT] - both)
    joint = legal[:, LEFT] & legal[:, RIGHT]
    regret = np.where(joint, cost, np.inf).min(-1) - np.minimum(left, right)
    result = {
        "disjoint": i == 0,
        "possible": u > 1,
        "race": race,
        "sticky_race": 1 - h / k,
        "independent": 1 - i / (n[:, LEFT] * n[:, RIGHT]),
        "soft": np.clip(race_soft, 0, 1),
        "price_change": ~tied,
        "point_gap": gap,
        "tied_disjoint": tied & (i == 0),
        "tied_race": tied * race,
        "root_disjoint": diff[:, :, -1] == 1,
        "root_vote": diff[:, :, -1],
        "rf_mean": (a + b - 2 * a * b) @ RF,
        "rf_signal": (diff**2) @ RF,
        "ambiguity": np.log2(n[:, LEFT] * n[:, RIGHT]),
        "regret": regret,
        "support": 1 - l / m,
    }
    return result, winners, price


def features(row, x, prefix, offers):
    """Upper triangle of survive_predict.ALL, including hold, symmetric in actions."""
    bank = Messages(x)
    legal, held, keep, probes = panel(row, prefix, offers, bank)
    cost = bank.cost.ravel()[keep]
    stats, best, price = summaries(legal, cost, SPLITS[keep], held)
    current = {name: v[2] for name, v in stats.items()}
    ga, gb = paired(price[2, -1] - price[2])
    second = np.where(legal[2], cost, np.inf)
    gap = np.partition(second, 1, axis=1)[:, 1] - price[2]
    low, high = paired(gap)
    current.update(
        gain_best=np.maximum(ga, gb),
        gain_worst=np.minimum(ga, gb),
        min_gap=np.minimum(low, high),
        max_gap=np.maximum(low, high),
    )
    weights = np.array([v[4] for v in probes])
    graft = np.array([v[3] for v in probes])
    roots = np.array([v[0] for v in probes])
    require(np.isclose(weights.sum(), 1), "scenario mass")
    probe = {name: weights @ v[3:] for name, v in stats.items()}
    split, merge = transition(best[2:3], best[3:])
    race = stats["race"][3:]
    before = 1 - current["race"]
    probe.update(
        split=weights @ split,
        merge=weights @ merge,
        conditional_split=np.divide(
            weights @ split, before, out=np.zeros_like(before), where=before > 0
        ),
        graft_race=2 * (weights * graft) @ race,
        free_race=2 * (weights * ~graft) @ race,
        root_spread=abs(2 * (weights * (2 * roots - 1)) @ race),
        race_sd=np.sqrt(weights @ (race - probe["race"]) ** 2),
    )
    history = {}
    splits, merges = transition(best[:2], best[1:3])
    for t in range(2):
        for name in TRACK:
            history[f"{name}_{t}"] = stats[name][t]
        history[f"split_{t}"] = splits[t]
        history[f"merge_{t}"] = merges[t]
        for name in ("race", "support"):
            history[f"{name}_delta_{t}"] = stats[name][t + 1] - stats[name][t]
    blocks = {}
    for key, table in (("current", current), ("probe", probe), ("history", history)):
        arr = np.column_stack([table[k] for k in NAMES[key]]).astype(float)
        require(arr.shape == (66, len(NAMES[key])) and np.isfinite(arr).all(), key)
        blocks[key] = arr
    return blocks
