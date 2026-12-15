"""E3. Real Hodge decomposition of witnessed contact simplices.

Geometry is frozen per prefix before selecting a view. Only named grants
under a single root enter a simplex. Action labels govern view alignment.
"""

from dataclasses import dataclass
from itertools import combinations

import frontier_trials as ft
import numpy as np
import survive_predict as forecast
from directed_geometry import check

PARTS = ("gradient", "curl", "harmonic")
TRANSFER = ("signed", "squared", "far")
NAMES = {
    ("witness", "hodge", "local"): PARTS,
    ("witness", "hodge", "transfer"): tuple(
        f"{p}_{q}" for p in PARTS for q in TRANSFER
    ),
    ("witness", "resolvent", "local"): ("return", "spread"),
    ("witness", "resolvent", "transfer"): TRANSFER,
}


@dataclass
class Panel:
    vertices: tuple
    edges: tuple
    faces: tuple
    single: dict
    pairs: dict
    raw_edges: int


def panels(row, x):
    """Enumerate optimal full-use pair and triple witnesses, including ties."""
    catalog = ft.names(x)
    costs = ft.scores(x)
    labels = {v: k for k, v in catalog.items()}
    tuples = [
        [
            tuple(labels[r, i, (bits >> i) & 1] for i in range(ft.N))
            for bits in range(1 << ft.N)
        ]
        for r in range(len(costs))
    ]
    result = []
    for p in row["stages"]:
        names = p["contacts"]
        vertices = tuple(sorted(names))
        live = set(vertices)
        check(len(live) == len(names), "aliased contact")
        old = set(p["installed"])
        singles = {}
        pairs = {}
        edges = set()
        faces = set()
        for root in p["roots"]:
            r = ft.ROOTS.index(root["root"])
            exact = {}
            for assignment, cost in zip(tuples[r], costs[r], strict=True):
                need = tuple(sorted(a for a in assignment if a not in old))
                if len(need) <= 3 and live.issuperset(need):
                    exact[need] = min(cost, exact.get(need, cost))
            baseline = exact[()]
            check(baseline == root["B"], "unmarked root price")
            for a, c in zip(names, root["single"], strict=True):
                if c is not None:
                    check(
                        c == min(baseline, exact.get((a,), baseline))
                        and catalog[a][0] == r,
                        "singleton price",
                    )
                    singles[a] = c
            for i, j, c in root["pairs"]:
                a, b = pair = tuple(sorted((names[i], names[j])))
                check(
                    a != b
                    and pair not in pairs
                    and catalog[a][0] == catalog[b][0] == r,
                    "pair context",
                )
                check(
                    c == min(singles[a], singles[b], exact.get(pair, baseline)),
                    "pair price",
                )
                pairs[pair] = c
                if exact.get(pair) == c:
                    edges.add(pair)
            for face, cost in exact.items():
                if len(face) != 3:
                    continue
                boundary = tuple(combinations(face, 2))
                if all(e in pairs for e in boundary) and cost <= min(
                    pairs[e] for e in boundary
                ):
                    faces.add(face)
        raw_edges = len(edges)
        for face in faces:
            edges.update(combinations(face, 2))
        result.append(
            Panel(
                vertices,
                tuple(sorted(edges)),
                tuple(sorted(faces)),
                singles,
                pairs,
                raw_edges,
            )
        )
    check(len(result) == 3, "three observed panels")
    return result


def boundary(panel, flag=False):
    """Columns in B1 and rows in B2 share the same oriented edge order."""
    v = {a: i for i, a in enumerate(panel.vertices)}
    ids = {edge: i for i, edge in enumerate(panel.edges)}
    faces = panel.faces
    if flag:
        faces = tuple(
            f
            for f in combinations(panel.vertices, 3)
            if all(e in ids for e in combinations(f, 2))
        )
    b1 = np.zeros((len(v), len(ids)))
    b2 = np.zeros((len(ids), len(faces)))
    for (a, b), i in ids.items():
        b1[v[a], i] = -1
        b1[v[b], i] = 1
    for j, (a, b, c) in enumerate(faces):
        b2[ids[a, b], j] = 1
        b2[ids[a, c], j] = -1
        b2[ids[b, c], j] = 1
    check(not (b1 @ b2).any(), "boundary squared")
    return b1, b2


def project(a):
    if not a.size:
        return np.zeros((a.shape[0], a.shape[0]))
    u, s, _ = np.linalg.svd(a, full_matrices=False)
    keep = s > np.finfo(float).eps * max(a.shape) * s[0] * 16
    return u[:, keep] @ u[:, keep].T


def operators(b1, b2):
    eye = np.eye(b1.shape[1])
    grad = project(b1.T)
    curl = project(b2)
    harmonic = eye - grad - curl
    lap = b1.T @ b1 + b2 @ b2.T
    vals = np.linalg.eigvalsh(lap)
    positive = vals[vals > 1e-10]
    scale = np.median(positive) if len(positive) else 1.0
    res = np.linalg.solve(eye + lap / scale, eye)
    return np.stack((grad, curl, harmonic, res))


def probes(panel, actions, *, unweighted=False):
    """A unit response to each named bundle in the measured edge basis."""
    mark = np.array(
        [[a in actions[i] for i in forecast.IDS] for a in panel.vertices], float
    )
    index = {a: i for i, a in enumerate(panel.vertices)}
    j = np.zeros((len(panel.edges), forecast.H))
    near = np.zeros_like(j, dtype=bool)
    for k, (a, b) in enumerate(panel.edges):
        left, right = mark[index[a]], mark[index[b]]
        near[k] = (left + right) > 0
        # The conditional response of b after a and the reverse response
        # have opposite signs in the chosen edge orientation.
        if unweighted:
            j[k] = left - right
            continue
        price = panel.pairs[a, b]
        j[k] = left * (1 + panel.single[a] - price) - right * (
            1 + panel.single[b] - price
        )
    norm = np.linalg.norm(j, axis=0)
    return j / np.where(norm > 0, norm, 1), near


@dataclass
class Cache:
    kernel: np.ndarray
    spread: np.ndarray
    far: np.ndarray
    counts: np.ndarray


def geometry(panel, actions, flag=False, *, unweighted=False):
    b1, b2 = boundary(panel, flag)
    ops = operators(b1, b2)
    j, near = probes(panel, actions, unweighted=unweighted)
    f = ops @ j
    k = j.T @ f
    total = (f * f).sum(axis=1)
    far = (f * f * ~near).sum(axis=1)
    counts = (
        len(panel.vertices),
        len(panel.pairs),
        panel.raw_edges,
        len(panel.edges),
        b2.shape[1],
        *(round(np.trace(m)) for m in ops[:3]),
        int(np.count_nonzero(np.linalg.norm(j, axis=0))),
    )
    return k, total, far, counts


def prepare(records, *, flag=False, unweighted=False):
    """Cache only prefix geometry. flag=True fills every clique for a null control."""
    n = len(records)
    result = Cache(
        np.empty((n, 3, 4, forecast.H, forecast.H)),
        np.empty((n, 3, 4, forecast.H)),
        np.empty((n, 3, 4, forecast.H)),
        np.empty((n, 3, 9), int),
    )
    for i, record in enumerate(records):
        row = record["row"]
        actions = {a["id"]: frozenset(a["installed"]) for a in row["candidates"]}
        for t, p in enumerate(panels(row, record["data"])):
            (
                result.kernel[i, t],
                result.spread[i, t],
                result.far[i, t],
                result.counts[i, t],
            ) = geometry(p, actions, flag, unweighted=unweighted)
    return result


def readouts(cache, X):
    """Apply the edge operators to a bundle probe tensor its view fingerprint."""
    X = np.asarray(X, float)
    check(
        X.ndim == 4
        and X.shape[:3] == cache.far.shape[:2] + (forecast.H,)
        and np.isfinite(X).all(),
        "input dimensions",
    )
    gram = X @ X.swapaxes(-1, -2)
    norm = np.diagonal(gram, axis1=-2, axis2=-1)
    pair = cache.kernel * gram[:, :, None]
    local = np.diagonal(pair, axis1=-2, axis2=-1)
    rest = pair * (1 - np.eye(forecast.H))
    transfer = np.stack(
        (rest.sum(-1), (rest * rest).sum(-1), cache.far * norm[:, :, None]), -1
    )
    grouped = transfer.transpose(0, 1, 3, 2, 4)
    out = {
        ("witness", "hodge", "local"): local[:, :, :3].swapaxes(-1, -2),
        ("witness", "hodge", "transfer"): grouped[:, :, :, :3].reshape(*norm.shape, 9),
        ("witness", "resolvent", "local"): np.stack(
            (local[:, :, 3], cache.spread[:, :, 3] * norm), -1
        ),
        ("witness", "resolvent", "transfer"): grouped[:, :, :, 3],
    }
    for key, v in out.items():
        check(
            v.shape == (*norm.shape, len(NAMES[key])) and np.isfinite(v).all(),
            "bad witness features",
        )
    return out


def skeleton(cache):
    return readouts(cache, np.ones((*cache.far.shape[:2], forecast.H, 1)))
