"""A two-step transition operator on improving binary NNI continuations."""

from functools import cache
from hashlib import sha256

import numpy as np
from directed_geometry import check
from next_paid_quartet import join, replace, support
from phase_tie_repair import rooted
from response_intervene_bits import packed

MODELS = ("direct", "raw", "spectral", "shuffle")


def operator(matrix, shuffle=False):
    """Filter the first choices through shared legal next splits."""
    a = matrix.astype(float)
    if shuffle:
        # Shuffle which first choice carries each whole successor profile.
        # This preserves the spectrum, including its degeneracies.
        seed = int.from_bytes(sha256(a.astype("<i8").tobytes()).digest()[:8], "big")
        a = a[np.random.default_rng(seed).permutation(len(a))]
    k = a @ a.T
    degree = np.maximum(1, k.sum(axis=1))
    k /= np.sqrt(degree[:, None] * degree[None, :])
    eig, vectors = np.linalg.eigh(k)
    eig = np.clip(eig, 0, 1)
    return k, (vectors * (2 * eig / (1 + eig))) @ vectors.T


def transitions(a, g):
    best = np.zeros(len(a))
    tail = np.zeros(len(a))
    for i, row in enumerate(a):
        top = sorted(row, reverse=True)
        best[i] = top[0] if top else 0
        tail[i] = sum(top[1:3])
    raw, spec = operator(a)
    _, shuffled = operator(a, True)
    response = {}
    for key, op in zip(MODELS, (np.eye(len(a)), raw, spec, shuffled), strict=True):
        value = g + best + (tail + op @ tail) / 2
        response[key] = np.round(value, 9)
    return response, best, tail


class Landscape:
    def __init__(self, x):
        self.calc = packed(x)
        self.full = (1 << len(x["reference"])) - 1
        self.names = {name: 1 << i for i, name in enumerate(sorted(x["leaves"]))}
        self.memo = {}

    def score(self, shape):
        _, alt, events = self.calc(shape)
        return events + alt.bit_count()

    def moves(self, shape):
        """Map added named splits to gains and physical next trees."""
        if shape in self.memo:
            return self.memo[shape]
        edges = {}

        @cache
        def leaves(t):
            if isinstance(t, str):
                return self.names[t]
            return leaves(t[0]) | leaves(t[1])

        def visit(t, out):
            if isinstance(t, str):
                return
            check(len(t) == 2, "expected binary tree")
            for pair, c in (t, t[::-1]):
                if isinstance(pair, str):
                    continue
                a, b = pair
                ma, mb, mc = map(self.calc, (a, b, c))
                debit = support(ma, mb, mc, out).bit_count()
                for x, y in (pair, pair[::-1]):
                    credit = support(self.calc(x), mc, self.calc(y), out).bit_count()
                    if credit <= debit:
                        continue
                    alt = replace(shape, t, (y, (x, c)))
                    key = leaves(x) | leaves(c)
                    gain = credit - debit
                    check(
                        key not in edges
                        and self.score(alt) + gain == self.score(shape),
                        "ambiguous split or wrong price",
                    )
                    edges[key] = (gain, alt)
                visit(pair, join(out, mc))

        visit(shape, (self.full, 0))
        self.memo[shape] = edges
        return edges

    def features(self, shape):
        shape = rooted(shape)
        # Lexical order of named splits resolves ties, independent of wire IDs.
        edges = self.moves(shape)
        axes = sorted(edges)
        first = [edges[k][1] for k in axes]
        after = [self.moves(t) for t in first]
        keys = sorted(set().union(*after))
        a = np.zeros((len(first), len(keys)))
        for i, menu in enumerate(after):
            for j, k in enumerate(keys):
                if k in menu:
                    a[i, j] = menu[k][0]
        gains = np.array([edges[k][0] for k in axes])
        values, best, tail = transitions(a, gains)
        values["two"] = gains + best
        values["greedy"] = gains
        choices = {}
        for m, z in values.items():
            if len(z):
                i = int(z.argmax())
                y = after[i]
                winner = y[min(y, key=lambda k: (-y[k][0], k))][1] if y else first[i]
                choices[m] = (float(z[i]), rooted(winner), int(gains[i] + best[i]))
            else:
                choices[m] = (0.0, shape, 0)
        features = [
            len(gains),
            gains.sum(),
            gains.max(initial=0),
            len(keys),
            np.count_nonzero(a),
            best.sum(),
            tail.sum(),
            (gains + best).max(initial=0),
        ]
        return choices, features
