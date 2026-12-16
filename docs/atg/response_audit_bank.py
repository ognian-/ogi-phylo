"""Recompute exact common-donor predictions with one cache per founder.

All bit masks live in one fixed two-root grammar. Products are cached by
partition and *combined* rights. Physical top genomes still govern which
rights may be combined. They also remain in the tie resolver.
"""

from collections import Counter
from functools import cache

import numpy as np
from diverge_exact import scenarios
from frontier_actions import require
from geo_hull import Messages
from geo_panel import decode
from realize_geometry import MASKS
from survive_predict import ALL


def outcomes(record, law=scenarios):
    _, x, prefix, offers = decode(record)
    bank = Messages(x)
    scores = bank.cost.ravel()
    mask = MASKS.tolist()
    count = Counter()

    @cache
    def product(root, available):
        allowed = np.flatnonzero((MASKS & ~available) == 0) + 256 * root
        cost = scores[allowed].min()
        return int(cost), allowed[scores[allowed] == cost].tolist()

    # Given the parent state and a bit, deterministic Sankoff traceback
    # visits exactly the same three leaves and returns the same child state.
    # This holds for the generated family only. Verify it on every offered
    # tree. Never union rights across parents or physical interventions.
    children = {}
    for v in [*prefix, *(v for values in offers.values() for v in values)]:
        for i, sequence in enumerate(v.children):
            k = (v.key, i, (v.bits >> i) & 1)
            require(
                sequence == children.setdefault(k, sequence), "ambiguous child genome"
            )
    ref = bytes(1 << "ACGT".index(base) for base in x["reference"])
    order = sorted(range(8), key=lambda i: min(x["groups"][i]))

    @cache
    def child(key, i, bit):
        a, b, c = x["groups"][i]
        leaf, partner = (b, c) if bit else (c, b)
        partition = tuple(sorted(((leaf,), tuple(sorted((a, partner))))))
        label = tuple(
            (j, m) for j, m in enumerate(children[key, i, bit]) if m != ref[j]
        )
        return label, partition

    @cache
    def ranks(key, parent):
        # A newly admitted bit is the single missing choice at its slot.
        # Its rank is last, so its physical genome is never needed.
        first = []
        for i in order:
            present = (parent >> (2 * i)) & 3
            if present == 3:
                bit = int(child(key, i, 1) < child(key, i, 0))
            else:
                bit = int(present == 2)
            first.append(bit)
        return first

    @cache
    def resolve(key, parent, complete):
        _, words = product(key[0], complete)
        first = ranks(key, parent)

        def position(word):
            digits = [(word >> i & 1) ^ b for i, b in zip(order, first, strict=True)]
            added = mask[word & 255] & ~parent
            pivot = next(t for t, i in enumerate(order) if added & (3 << (2 * i)))
            return pivot, digits

        return min(words, key=position)

    def compare(prior, parent, key, bits, price):
        root = key[0]

        candidate = 256 * root + bits
        if not parent:
            # At a new label the offered word is the only new product.
            count["fresh"] += 1
            if prior is not None and scores[prior] <= scores[candidate]:
                return prior
            return candidate
        if prior is None:
            raise ValueError("unscored partial context")
        if parent & mask[bits] == mask[bits]:
            count["already"] += 1
            return prior
        cost, words = product(root, parent | mask[bits])
        if scores[prior] <= cost:
            return prior
        if price == cost:
            return candidate
        if len(words) == 1:
            return words[0]
        count["ambiguous"] += 1
        return resolve(key, parent, parent | mask[bits])

    def advance(groups, prior, donors):
        for v in donors:
            parent = groups.get(v.key, 0)
            groups[v.key] = parent | mask[v.bits]
            prior = compare(prior, parent, v.key, v.bits, v.cost)
        return prior

    roots = {}
    held = advance(roots, None, prefix)
    slate = []
    for a in ALL:
        parents = roots.copy()
        prior = advance(parents, held, offers[a])
        slate.append((parents, prior))
    probes = law(prefix, bank)

    @cache
    def quotes(genome):
        labels = np.log2(np.frombuffer(genome, np.uint8)).astype(int)
        return bank.probes(labels[None])

    index = np.arange(8)
    answers = np.empty((len(probes), len(ALL)), int)
    for i, (r, bits, genome, graft, _) in enumerate(probes):
        if graft:
            slot, external = quotes(genome)
            price = int(external[0, r] + slot[0, index, (bits >> index) & 1].sum())
        else:
            price = int(bank.cost[r, bits])
        key = r, genome
        for j, (parents, prior) in enumerate(slate):
            answers[i, j] = compare(prior, parents.get(key, 0), key, bits, price)
    info = product.cache_info()
    return (
        [s[1] for s in slate],
        answers,
        {k: count[k] for k in ("already", "fresh", "ambiguous")}
        | {"hits": info.hits, "misses": info.misses},
    )
