"""Experimental proxy correction for an in-place native frontier replacement.

The intentionally unchanged prospective lock uses the older proxy. This
standalone routine is limited to the two-root, eight-slot benchmark.
"""

from functools import cache

import numpy as np

from directed_geometry import check
from diverge_donor import scenarios
from diverge_exact import _literal
from diverge_labels_prefix import _chart_tie
from geo_hull import Messages
from geo_panel import decode
from geometry_forecast import support
from realize_geometry import MASKS, pool, rights
from response_intervene_bits import predict
from survive_predict import ALL


def profile_lookup(bank):
    """Compute the root mask row before the reference edge, on demand."""
    ua = np.arange(4)[None, :] != bank.reference[:, None]

    @cache
    def profile(word):
        r, b = divmod(int(word), 256)
        price = (
            bank.outside[r]
            - ua
            + sum(row[(b >> k) & 1] for k, row in enumerate(bank.msg))
        )
        baseline = price.min(1)
        masks = price == baseline[:, None]
        check(
            int(baseline.sum() + (~masks[bank.sites, bank.reference]).sum())
            == bank.cost[r, b],
            "wrong mask",
        )
        return np.packbits(masks).tobytes(), int(baseline.sum())

    return profile


def choose(x, context, optimal, profile, audit=None):
    """Find the earliest occupied frontier slot among optimal mask classes.

    An inferior word can already occupy that slot. Its later replacement
    inherits its ordinal. Even a nonoptimal product in the last admission
    may allocate the slot first. Resolve equal new baselines by tuple order.
    """
    alternatives = tuple(map(int, optimal))
    ids = {profile(k)[0] for k in alternatives}
    recent = context[-1]
    local = []
    mask = 0
    for v in context:
        if v.key != recent.key:
            continue
        local.append(v)
        mask |= rights(v.bits)
        candidates = [
            int(bits) + 256 * v.r
            for bits in np.flatnonzero((MASKS & ~mask) == 0)
            if profile(int(bits) + 256 * v.r)[0] in ids
        ]
        if not candidates:
            continue
        first = _chart_tie(x, local, candidates)
        winners = [k for k in alternatives if profile(k)[0] == profile(first)[0]]
        selected = _chart_tie(x, context, winners)
        if audit is not None:
            old = _chart_tie(x, context, alternatives)
            audit.append(
                {
                    "root": v.r,
                    "incoming": recent.bits,
                    "choices": ",".join(map(str, alternatives)),
                    "first": first,
                    "first_cost": profile(first)[1],
                    "winner": selected,
                    "winner_cost": profile(selected)[1],
                    "old": old,
                }
            )
        return selected
    raise ValueError("unavailable mask slot")


def outcomes(record, law=scenarios, audit=None):
    """Predict selected words for every possible common arrival."""
    _, x, prefix, offers = decode(record)
    bank = Messages(x)
    profile = profile_lookup(bank)

    def advance(context, slate, prior):
        for v in slate:
            context.append(v)
            ids = support(context)
            prices = bank.cost.ravel()[ids]
            minimum = prices.min()
            if prior is not None and bank.cost.flat[prior] == minimum:
                continue
            optimal = ids[prices == minimum]
            if v.cost == minimum:
                prior = v.r * 256 + v.bits
            elif len(optimal) == 1:
                prior = int(optimal[0])
            else:
                prior = choose(x, context, optimal, profile, audit)
            check(prior in optimal, "unreachable winner")
        return prior

    initial = advance([], prefix, None)
    held = [advance(list(prefix), offers[a], initial) for a in ALL]
    menus = [prefix + offers[a] for a in ALL]
    groups = [pool(v) for v in menus]
    probes = law(prefix, bank)
    weights = np.array([p[-1] for p in probes])
    check(np.isclose(weights.sum(), 1) and np.all(weights > 0), "donor law")
    index = np.arange(8)
    states = np.stack([np.frombuffer(p[2], np.uint8) for p in probes])
    labels = np.log2(states).astype(int)
    check(np.array_equal(1 << labels, states), "singleton labels")
    slot, external = bank.probes(labels)
    result = np.empty((len(probes), len(ALL)), int)
    for i, (r, b, key, _, _) in enumerate(probes):
        literal_price = int(external[i, r] + slot[i, index, (b >> index) & 1].sum())
        incoming = rights(b)
        donor = None
        for j, parent in enumerate(groups):
            mask = parent.get((r, key), 0) | incoming
            legal = (MASKS & ~mask) == 0
            minimum = bank.cost[r, legal].min()
            if minimum >= bank.cost.flat[held[j]]:
                winner = held[j]
            elif literal_price == minimum:
                winner = r * 256 + b
            else:
                optimal = np.flatnonzero(legal & (bank.cost[r] == minimum)) + r * 256
                if len(optimal) == 1:
                    winner = optimal[0]
                else:
                    if donor is None:
                        donor = _literal(x, r, b, labels[i], literal_price)
                    winner = choose(x, menus[j] + [donor], optimal, profile, audit)
            check(
                bank.cost.flat[winner] == min(minimum, bank.cost.flat[held[j]]), "score"
            )
            result[i, j] = winner
    return weights, result


def preview(record, law=scenarios, audit=None):
    w, codes = outcomes(record, law, audit)
    return w, codes, predict(record["data"], codes)
