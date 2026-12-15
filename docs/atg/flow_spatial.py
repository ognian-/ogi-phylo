"""E3 spatial grid. Fit no parameters and never open action outcomes.

prepare records only responses to admissible offer probes. readouts maps a
balanced view panel through that cache. See flow_spatial.md.
"""

from dataclasses import dataclass
from functools import lru_cache
from types import SimpleNamespace

import flow_transport as flow
import geo_panel
import geo_stars
import numpy as np
from directed_geometry import check
from geo_sheaf import filter_matrix, normalize

IDS = flow.forecast.IDS
FAMILIES = {"sheaf": ("heat", "resolvent"), "star": ("local", "glued")}


@dataclass
class Ports:
    inputs: np.ndarray
    outputs: np.ndarray
    local: np.ndarray
    loads: np.ndarray
    filters: dict


def _sheaf(price, targets, together, skeleton):
    """Stalk i carries its singleton saving and each measured conditional j|i.

    Edge restrictions sum these two entries to compare identical joint
    savings on the same root. Signed storage is a coordinate convention.
    """
    s = price.gain
    n = len(s)
    # A full veto or enable in both directions doubles the interaction.
    # Recover exact values from the original pair table passed by _stage.
    effect = price.interaction
    if skeleton:
        effect = np.zeros_like(effect)
    sign = np.where(effect < 0, -1.0, 1.0)
    i, j = np.triu_indices(n, 1)
    b = np.zeros((len(i), n * n))
    row = np.arange(len(i))
    b[row, i * n + i] = 1
    b[row, j * n + j] = -1
    b[row, i * n + j] = sign[i, j]
    b[row, j * n + i] = -sign[i, j]
    b *= np.sqrt((1 + abs(effect[i, j])) / 2)[:, None]
    heat, resolvent, *_ = filter_matrix(*np.linalg.eigh(b.T @ b))
    loads = np.zeros((n, n, 3))
    if not skeleton:
        loads[:, :, 0] = sign * (s[None, :] + effect)
        labels = np.arange(n)
        loads[labels, labels, 1] = price.visible
        loads[labels, labels, 2] = s - price.visible
    probe = targets[:, :, None] * targets[:, None, :] * together[:, None, None] * sign
    labels = np.arange(n)
    probe[:, labels, labels] = targets
    a = probe.reshape(len(targets), n * n)
    return Ports(
        a,
        a,
        np.repeat(targets, n, axis=1),
        loads.reshape(-1, 3),
        {"heat": heat, "resolvent": resolvent},
    )


@lru_cache(maxsize=256)
def _stars(n, signed):
    """One snapshot only. Use the same positive median scale on both arms."""
    graph = np.frombuffer(signed, dtype=np.int8).reshape(n, n)
    empty = SimpleNamespace(names=())
    system = geo_stars.assemble(
        [SimpleNamespace(names=range(n)), empty], [graph, np.empty((0, 0))]
    )
    src = np.array([a[1] for a, b in system.edges], int)
    dst = np.array([b[1] for a, b in system.edges], int)
    m = len(src)
    if not m:
        return src, dst, system.signs, np.zeros((0, 0)), np.zeros((0, 0))
    eigen = np.concatenate([np.linalg.eigvalsh(v.lap) for v in system.stars])
    check(eigen.min() >= -1e-10, "indefinite star")
    positive = eigen[eigen > 1e-10]
    scale = np.median(positive) if len(positive) else 1.0
    local = np.zeros((m, m))
    glued = np.zeros((m, m))
    for star in system.stars:
        ids = star.ids
        ix = np.ix_(ids, ids)
        vec = star.orientation / np.sqrt(system.copies[ids])
        factors = np.outer(vec, vec)
        lap = star.lap / scale
        local[ix] += factors * np.linalg.inv(np.eye(len(ids)) + lap)
        glued[ix] += factors * lap
    return src, dst, system.signs, local, np.linalg.inv(np.eye(m) + glued)


def _star(price, targets, together, skeleton):
    """An edge is signed relative to its source. Its sink uses transported sign."""
    n = len(price.gain)
    if skeleton:
        arcs = np.ones((n, n), dtype=np.int8) - np.eye(n, dtype=np.int8)
    else:
        single = price.gain[None, :]
        conditional = single + price.interaction
        arcs = ((single == 0) & (conditional > 0)).astype(np.int8) - (
            (single > 0) & (conditional == 0)
        ).astype(np.int8)
    i, j, sign, local, glued = _stars(n, arcs.tobytes())
    joint = targets[:, i] & targets[:, j] & together[:, None]
    first = targets[:, i] * (1.0 + joint)
    last = targets[:, j] * (1.0 + joint) * sign
    loads = np.zeros((len(i), 3))
    if not skeleton:
        loads[:, 0] = price.interaction[i, j]
        loads[:, 1] = sign * price.visible[j]
        loads[:, 2] = sign * (price.gain - price.visible)[j]
    return Ports(
        first,
        last,
        targets[:, i] | targets[:, j],
        loads,
        {"local": local, "glued": glued},
    )


def compress(parts, width):
    """Normalize once across both roots. Never propagate between roots."""
    q = normalize(np.hstack([p.inputs for p in parts]))
    z = normalize(np.hstack([p.outputs for p in parts]))
    result = {}
    for key in parts[0].filters:
        local = np.zeros((len(q), 4))
        far = np.zeros_like(local)
        local[:, 0] = width
        same = np.zeros((len(q), len(q)))
        transfer = np.zeros_like(same)
        start = 0
        for p in parts:
            stop = start + p.inputs.shape[1]
            y = q[:, start:stop] @ p.filters[key]
            output = z[:, start:stop]
            own = y * p.local
            other = y - own
            same += own @ output.T
            transfer += other @ output.T
            local[:, 1] += np.sum(y * output, axis=1)
            local[:, 2] += np.sum(own**2, axis=1)
            local[:, 3] += own @ p.loads[:, 0]
            far[:, 0] += np.sum(other**2, axis=1)
            far[:, 1] += other @ p.loads[:, 0]
            far[:, 2:] += y @ p.loads[:, 1:]
            start = stop
        result[key, "local"] = local, same
        result[key, "transfer"] = far, transfer
    return result


def _stage(stage, marks, together, skeleton):
    tables = {p["root"]: p for p in stage["roots"]}
    covered = np.array([[z in m for z in stage["contacts"]] for m in marks])
    width = covered.sum(1)
    parts = {k: [] for k in FAMILIES}
    for r, root in enumerate(flow.charts.ft.ROOTS):
        p = tables[root]
        frame = flow._root(stage, r)
        ids = [i for i, v in enumerate(p["single"]) if v is not None]
        labels = {a: b for b, a in enumerate(ids)}
        effects = np.zeros((len(ids), len(ids)))
        for a, b, v in p["pairs"]:
            i, j = labels[a], labels[b]
            effects[i, j] = effects[j, i] = p["single"][a] + p["single"][b] - p["B"] - v
        frame.interaction = effects
        targets = covered[:, ids]
        parts["sheaf"].append(_sheaf(frame, targets, together, skeleton))
        parts["star"].append(_star(frame, targets, together, skeleton))
    return {
        (family, *k): v
        for family in FAMILIES
        for k, v in compress(parts[family], width).items()
    }


def _context(record):
    row, x, _, offers = geo_panel.decode(record)
    by = {c["id"]: set(c["installed"]) for c in row["candidates"]}
    marks = [by[k] for k in IDS]
    labels = flow.charts.ft.names(x)
    together = []
    for action, m in zip(IDS, marks, strict=True):
        roots = [
            {d.key for d in offers[action] if d.r == r and ((d.bits >> slot) & 1) == v}
            for r, slot, v in (labels[z] for z in m)
        ]
        check(roots and all(roots), "unserved targets")
        together.append(bool(set.intersection(*roots)))
    return row["stages"], marks, np.array(together)


def prepare(records):
    """Separate measured and unweighted controls. No action/channel fitting."""
    cache = {}
    for n, record in enumerate(records):
        stages, marks, together = _context(record)
        check(len(stages) == 3, "three snapshots")
        for t, stage in enumerate(stages):
            for skeleton in (False, True):
                for key, (a, b) in _stage(stage, marks, together, skeleton).items():
                    slot = (skeleton, *key)
                    if slot not in cache:
                        cache[slot] = tuple(
                            np.empty((len(records), 3, *m.shape)) for m in (a, b)
                        )
                    u, v = cache[slot]
                    u[n, t] = a
                    v[n, t] = b
    return cache


def readouts(cache, X, skeleton=False):
    """Eight scalars per offer. Invariant to orthogonal changes of X basis."""
    X = np.asarray(X, dtype=float)
    check(
        X.ndim == 4 and X.shape[1:3] == (3, len(IDS)) and np.isfinite(X).all(),
        "input panel",
    )
    g = X @ X.swapaxes(-2, -1)
    d = np.diagonal(g, axis1=-2, axis2=-1)
    distances = np.maximum(0, d[..., None] + d[..., None, :] - 2 * g)
    out = {}
    for (control, *key), (fixed, h) in cache.items():
        if control != skeleton:
            continue
        check(h.shape == g.shape, "cache alignment")
        # Action i sends a probe. Row h[i] pools the recipient view vectors.
        v = np.stack(
            (
                d * np.sum(h**2, axis=-1),
                np.sum(h * g, axis=-1),
                np.maximum(0, np.sum((h @ g) * h, axis=-1)),
                np.sum(abs(h) * distances, axis=-1),
            ),
            axis=-1,
        )
        out[tuple(key)] = np.concatenate((fixed, v), axis=-1)
    return out
