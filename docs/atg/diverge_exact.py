"""E4. Integrate deterministic topology choices over every common arrival.

The law is defined on a prefix. It assigns equal probability to both roots,
a uniform unordered pair of exposed slots there, and an independent fair
choice between free and template-matching top labels. No realized donor,
founder identifier, continuation seed, future price or branch label enters.
"""

import numpy as np
from diverge_donor import LEFT, RIGHT, scenarios
from diverge_labels_prefix import _chart_tie, forecast
from geo_hull import Messages
from geo_panel import decode
from realize_geometry import MASKS, Literal, pool, rights
from realize_trials import assignment
from survive_predict import ALL


def _literal(x, r, bits, state, price):
    """Materialize triplet child genomes only for ambiguous chart products."""
    tree, states, top, cost = assignment(x, r, bits, state)

    def packed(v):
        return (1 << v).astype(np.uint8).tobytes()

    if cost != price:
        raise ValueError("fixed-top donor score disagrees with messages")
    return Literal(
        r, bits, packed(top), tuple(packed(states[v]) for v in tree[:8]), cost
    )


def outcomes(record):
    """Return scenario probabilities and chosen words [scenario, action]."""
    _, x, prefix, offers = decode(record)
    held = forecast(record)
    menus = [prefix + offers[a] for a in ALL]
    groups = [pool(v) for v in menus]
    bank = Messages(x)
    probes = scenarios(prefix, bank)
    weights = np.array([p[-1] for p in probes])
    if not np.isclose(weights.sum(), 1):
        raise ValueError("incomplete arrival law")
    index = np.arange(8)
    states = np.array([np.frombuffer(p[2], np.uint8) for p in probes])
    masks = np.array([1, 2, 4, 8], dtype=np.uint8)
    labels = (states[..., None] == masks).argmax(-1)
    if not np.array_equal(states, masks[labels]):
        raise ValueError("non-singleton donor genome")
    slot, external = bank.probes(labels)
    result = np.empty((len(probes), len(ALL)), int)
    for i, (r, bits, key, _graft, _prob) in enumerate(probes):
        # The stored donor pays its own prescribed genome. Chart alternatives
        # can relabel every internal state after selecting a coherent topology.
        word = 256 * r + bits
        price = int(external[i, r] + slot[i, index, (bits >> index) & 1].sum())
        if price < bank.cost[r, bits]:
            raise ValueError("incoherent donor price")
        donor = None
        added = rights(bits)
        for j, a in enumerate(ALL):
            prior = held[a]
            mask = groups[j].get((r, key), 0) | added
            legal = (MASKS & ~mask) == 0
            # One parent changes. Strict improvements must lie in this product.
            score = bank.cost[r, legal].min()
            if score >= prior["cost"]:
                code = prior["code"]
            elif price == score:
                code = word
            else:
                winners = np.flatnonzero(legal & (bank.cost[r] == score)) + 256 * r
                if len(winners) == 1:
                    code = winners[0]
                else:
                    if donor is None:
                        donor = _literal(x, r, bits, labels[i], price)
                    code = _chart_tie(x, menus[j] + [donor], winners)
            if bank.cost.flat[code] != min(score, prior["cost"]):
                raise ValueError("incorrect arrival prediction")
            result[i, j] = code
    return weights, result


def chances(record):
    """Pairwise divergence probabilities in np.triu_indices(12,1) of ALL."""
    weights, codes = outcomes(record)
    return np.clip(weights @ (codes[:, LEFT] != codes[:, RIGHT]), 0, 1)
