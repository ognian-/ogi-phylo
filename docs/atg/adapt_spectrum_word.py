"""Model a transfer increment per initial topology, then integrate actions.

The historical target is a difference of two paid continuation increments.
At deployment only the five-stage projected response is available.
"""

import numpy as np

from directed_geometry import check


def operators(path, w, idx):
    # Co-occurrence of topology words under the same donor, or along
    # the same action. One set of rows per founder only.
    v = np.eye(len(path))[idx]
    by_action = np.einsum("s,saw->aw", w, v)
    by_scenario = v.mean(1) * np.sqrt(w[:, None])
    grams = np.stack((by_action.T @ by_action, by_scenario.T @ by_scenario))
    grams /= np.maximum(
        np.trace(grams, axis1=1, axis2=2)[:, None, None] / len(path), 1e-10
    )
    power, vec = np.linalg.eigh(grams)
    value = np.maximum(0, power)
    filt = (vec * (value / (value + 1))[:, None, :]) @ vec.swapaxes(1, 2)
    last = path[:, -1] - path[:, -1].mean()
    slope = path[:, -1] - path[:, -3]

    def features(group):
        out = []
        for g in group:
            out.extend((np.diag(g), g @ last, g @ slope, g @ by_action[-1], g.sum(1)))
        return np.column_stack(out)

    return features(grams), features(filt)


def rows(w, p, c, shuffle):
    keys, first, ix = np.unique(c, return_index=True, return_inverse=True)
    idx = ix.reshape(c.shape)
    path = p.reshape(-1, 5)[first]
    check(np.array_equal(path[idx], p), "alias disagreement")
    raw, spectrum = operators(path, w, idx)
    permuted = np.searchsorted(keys, shuffle)
    null = operators(path, w, permuted)[1]
    direct = np.column_stack(
        [
            path - path.mean(0),
            np.diff(path, axis=1),
            path[:, -1] - path[:, -1].min(),
            (path[:, -1] == path[:, -2]),
        ]
    )
    return idx, {"direct": direct, "raw": raw, "spectral": spectrum, "shuffle": null}


def fit(designs, mixed_delta, realized, indices):
    x = []
    y = []
    # One row per distinct unordered word pair in a founder. Include no
    # intercept, so reversing the orientation changes only the sign.
    for design, response, actual, idx in zip(
        designs, mixed_delta, realized, indices, strict=False
    ):
        selected, first = np.unique(idx[actual], return_index=True)
        a, b = np.triu_indices(len(selected), 1)
        if not len(a):
            continue
        x.append((design[selected[a]] - design[selected[b]]) / np.sqrt(len(a)))
        y.append((response[first[a]] - response[first[b]]) / np.sqrt(len(a)))
    a = np.vstack(x)
    b = np.concatenate(y)
    rms = np.sqrt((a * a).sum(0) / len(y))
    scale = np.divide(1, rms, out=np.zeros_like(rms), where=rms > 1e-9)
    z = a * scale
    coef = np.linalg.solve(z.T @ z + len(y) * 0.3 * np.eye(z.shape[1]), z.T @ b)
    return scale * coef


def forecasts(arrays, delta, actual, train, keys, shuffle):
    w, p, c = (arrays[k] for k in ("weights", "scores", "codes"))
    bank = [rows(x, y, z, shuffle(x, y, z)[1]) for x, y, z in zip(w, p, c, strict=True)]
    indices = [k for k, _ in bank]
    for mode, groups in keys.items():
        design = [
            np.round(np.column_stack([feat[k] for k in groups]), 9) for _, feat in bank
        ]
        coef = fit(design, delta, actual, indices)
        scores = np.stack(
            [
                (a @ coef)[i]
                for a, i in zip(design[train:], indices[train:], strict=True)
            ]
        )
        g = p[train:, :, [-1], -1] - p[train:, :, :, -1]
        yield "word_" + mode, g + scores - scores[:, :, [-1]]
