"""E2. Multivariate paid responses on a path of three optional-contact panels.

Only named prefix panels and offered literals enter this calculation.
Each spatial edge identifies two copies of one paid interaction. Restrictions
across time compare conditional gains when the same partner was measured.
"""

from dataclasses import dataclass
from functools import lru_cache

import frontier_trials as ft
import numpy as np
import survive_predict as forecast
from directed_geometry import check

READOUT = (
    "return",
    "spread",
    "current",
    "root",
    "competitor",
    "lag1_return",
    "lag2_return",
    "lag1_load",
    "lag2_load",
    "lag1_root",
    "lag2_root",
    "lag1_mass",
    "lag2_mass",
    "far_mass",
)
BLOCKS = (
    "heat",
    "resolvent",
    "scalar",
    "scalar_resolvent",
    "shuffle",
    "shuffle_resolvent",
)
NAMES = {
    "raw": (
        "size",
        "joint",
        "attached",
        "lag1_coverage",
        "lag2_coverage",
        "degree",
        "energy",
        "section_energy",
        "edge_inner",
        "partners",
        "matched",
        "gain",
        "hidden",
        "lag1_gain",
        "lag2_gain",
        "first_return",
        "first_load",
        "first_lag1",
        "second_return",
        "second_load",
        "second_lag2",
    ),
    **dict.fromkeys(BLOCKS, READOUT),
}


@dataclass
class Panel:
    names: tuple
    singleton: dict
    root: dict
    delta: dict
    inputs: tuple


def panel(stage, identities):
    """Use only actually measured entries. A missing pair is not a zero."""
    names = stage["contacts"]
    check(len(set(names)) == len(names) == len(stage["single"]), "panel identities")
    roots = {v["root"]: v for v in stage["roots"]}
    single = {}
    root = {}
    delta = {a: {} for a in names}
    for i, a in enumerate(names):
        r = roots[ft.ROOTS[identities[a][0]]]
        single[a] = stage["B"] - stage["single"][i]
        root[a] = r["B"] - r["single"][i] - single[a]
        check(single[a] >= 0 and root[a] >= 0, "inconsistent optional price")
    for i, j, price in stage["pairs"]:
        check(0 <= i < j < len(names), "pair index")
        a, b = names[i], names[j]
        check(b not in delta[a], "duplicate measured pair")
        check(
            price <= min(stage["single"][i], stage["single"][j]), "pair violates bypass"
        )
        d = stage["B"] - price - single[a] - single[b]
        delta[a][b] = delta[b][a] = d
    return Panel(
        tuple(sorted(names, key=identities.__getitem__)),
        single,
        root,
        delta,
        tuple(stage["input"]),
    )


@dataclass
class Path:
    vertices: tuple
    ports: dict
    owner: np.ndarray
    stage: np.ndarray
    signal: np.ndarray
    root_load: np.ndarray
    edges: tuple
    shuffled: tuple
    scalar: tuple
    adjacent: np.ndarray


def assemble(panels, identities):
    """Assemble B in rows of two or four signed coordinate indices."""
    vertices = tuple((t, a) for t, p in enumerate(panels) for a in p.names)
    ids = {v: i for i, v in enumerate(vertices)}
    ports = {}
    owner, signal, root = [], [], []
    for i, (t, a) in enumerate(vertices):
        p = panels[t]
        ports[t, a] = {None: len(signal)}
        owner.append(i)
        signal.append(p.singleton[a])
        root.append(p.root[a])
        for b in sorted(p.delta[a], key=identities.__getitem__):
            ports[t, a][b] = len(signal)
            owner.append(i)
            signal.append(p.delta[a][b])
            root.append(0)
    edges, shuffle, scalar = [], [], []
    adjacent = np.eye(len(vertices), dtype=bool)

    def connect(edge, control=None):
        u, v = owner[edge[0]], owner[edge[-1]]
        edges.append(edge)
        shuffle.append(edge if control is None else control)
        scalar.append((u, v))
        adjacent[u, v] = adjacent[v, u] = True

    for i, (t, a) in enumerate(vertices):
        now = ports[t, a]
        for b in now:
            if b is not None and i < ids[t, b]:
                connect((now[b], ports[t, b][a]))
        if (t - 1, a) not in ports:
            continue
        prev = ports[t - 1, a]
        connect((now[None], prev[None]))
        # Permute actual shared partners within root, not across the two
        # physical roles. Identity and conditional counts are preserved at
        # every vertex. All coordinate orders are canonical before rotation.
        for r in sorted({identities[b][0] for b in now if b is not None}):
            shared = [
                b for b in now if b is not None and b in prev and identities[b][0] == r
            ]
            for j, b in enumerate(shared):
                other = shared[(j + 1) % len(shared)]
                connect(
                    (now[None], now[b], prev[None], prev[b]),
                    (now[None], now[b], prev[None], prev[other]),
                )
    return Path(
        vertices,
        ports,
        np.array(owner, dtype=int),
        np.array([t for t, _ in vertices], dtype=int),
        np.array(signal, float),
        np.array(root, float),
        tuple(edges),
        tuple(shuffle),
        tuple(scalar),
        adjacent,
    )


def coboundary(size, edges):
    b = np.zeros((len(edges), size))
    for k, edge in enumerate(edges):
        n = len(edge) // 2
        check(
            n in (1, 2) and len(edge) == 2 * n and len(set(edge)) == len(edge),
            "invalid restriction",
        )
        b[k, list(edge[:n])] = 1 / np.sqrt(n)
        b[k, list(edge[n:])] = -1 / np.sqrt(n)
    return b


@dataclass
class Operator:
    b: np.ndarray
    lap: np.ndarray
    heat: np.ndarray
    resolvent: np.ndarray
    scale: float
    rank: int


def filter_matrix(eigenvalues, vectors):
    """Filter every eigenspace together. Never select signed eigenvectors."""
    largest = eigenvalues.max(initial=0.0)
    tol = max(1.0, largest) * len(eigenvalues) * 16 * np.finfo(float).eps
    check((eigenvalues >= -tol).all(), "indefinite Laplacian")
    positive = eigenvalues > tol
    rank = int(positive.sum())
    scale = float(np.median(eigenvalues[positive])) if rank else 1.0
    z = np.where(positive, eigenvalues / scale, 0.0)
    return (
        (vectors * np.exp(-z)) @ vectors.T,
        (vectors / (1 + z)) @ vectors.T,
        scale,
        rank,
    )


@lru_cache(maxsize=6)
def operator(size, edges):
    # The cache contains combinatorial restrictions only. No price, label,
    # observation, fold, or outcome is part of the mathematical operator.
    b = coboundary(size, edges)
    lap = b.T @ b
    return Operator(b, lap, *filter_matrix(*np.linalg.eigh(lap)))


def normalize(rows):
    norms = np.linalg.norm(rows, axis=1, keepdims=True)
    return rows / np.where(norms > 0, norms, 1.0)


def injections(row, panels, path, identities, prefix, offers):
    """Unit probes at the observed coordinates of the proposed bundle."""
    actions = {a["id"]: tuple(a["installed"]) for a in row["candidates"]}
    check(set(actions) == set(forecast.ALL) == set(offers), "offer roster")
    probes = np.zeros((len(panels), forecast.H, len(path.owner)))
    vertices = np.zeros((forecast.H, len(path.vertices)), bool)
    metadata = np.zeros((forecast.H, 7))
    vertex_id = {v: i for i, v in enumerate(path.vertices)}
    previous = [[prefix[i] for i in p.inputs] for p in panels]
    for i, action in enumerate(forecast.IDS):
        marks = actions[action]
        check(len(set(marks)) == len(marks) > 0, "bundle identities")
        carriers = {}
        for a in marks:
            r, s, v = identities[a]
            carriers[a] = {
                tree.key
                for tree in offers[action]
                if tree.r == r and ((tree.bits >> s) & 1) == v
            }
            check(
                bool(carriers[a]) and (2, a) in path.ports, "unobserved current bundle"
            )
        size = len(marks)
        metadata[i, :2] = (
            size,
            int(size > 1 and bool(set.intersection(*carriers.values()))),
        )
        for t, old in enumerate(previous):
            for a in marks:
                if (t, a) not in path.ports:
                    continue
                q = path.ports[t, a]
                probes[t, i, q[None]] = 1
                history = [tree for tree in old if tree.key in carriers[a]]
                coupled = []
                for b, k in q.items():
                    if b is None:
                        continue
                    _, s, v = identities[b]
                    if carriers[a].intersection(carriers.get(b, ())):
                        probes[t, i, k] = 1
                    # A compatible historical sibling can bypass the missing
                    # value b at this exact parent. Give this context unit
                    # total squared weight before adding the joint probe.
                    if identities[a][0] == identities[b][0] and any(
                        ((tree.bits >> s) & 1) != v for tree in history
                    ):
                        coupled.append(k)
                if coupled:
                    probes[t, i, coupled] += 1 / np.sqrt(len(coupled))
                if t == 2:
                    vertices[i, vertex_id[t, a]] = True
                    metadata[i, 2] += bool(history) / size
                    metadata[i, 5] += (len(q) - 1) / size
                    old_q = path.ports.get((1, a), {})
                    metadata[i, 6] += len((q.keys() & old_q.keys()) - {None}) / size
                else:
                    metadata[i, 4 - t] += 1 / size
    return np.stack([normalize(v) for v in probes]), vertices, metadata


@dataclass
class Readout:
    probes: np.ndarray
    stage: np.ndarray
    signal: np.ndarray
    root: np.ndarray
    local: np.ndarray
    near: np.ndarray


def views(path, probes, active, scalar):
    neighbor = active.astype(int) @ path.adjacent > 0
    if not scalar:
        return Readout(
            probes,
            path.stage[path.owner],
            path.signal,
            path.root_load,
            active[:, path.owner],
            neighbor[:, path.owner],
        )
    # Isometric restriction to a constant section at each vertex. Transfer
    # the norm of the local injection, so the scalar control still sees
    # package-dependent relative weights across vertices.
    lift = np.zeros((len(path.owner), len(path.vertices)))
    lift[np.arange(len(path.owner)), path.owner] = 1
    small = np.sqrt((probes**2) @ lift)
    lift /= np.sqrt(lift.sum(0))
    return Readout(
        small, path.stage, path.signal @ lift, path.root_load @ lift, active, neighbor
    )


def dot(a, b):
    return np.einsum("ij,ij->i", a, b)


def readout(view, matrix):
    """Linear transfer, quadratic spread and energy outside the one-ring."""
    q = view.probes
    y = q[2] @ matrix
    now = view.stage == 2
    lag = [view.stage == k for k in (1, 0)]
    return np.column_stack(
        (
            dot(y, q[2]),
            dot(y, y),
            y @ (view.signal * now),
            y @ (view.root * now),
            (y * ~view.local) @ (view.signal * now),
            dot(y, q[1]),
            dot(y, q[0]),
            *(y @ (view.signal * m) for m in lag),
            *(y @ (view.root * m) for m in lag),
            *((y * y) @ m for m in lag),
            dot(y, y * ~view.near),
        )
    )


def raw(view, op, metadata):
    j = view.probes[2]
    action = j @ op.b.T
    degree = (j * j) @ np.diag(op.lap)
    energy = dot(action, action)
    disagreement = op.b @ view.signal
    # Use endpoint support for measuring paid drift, even where an
    # incidence cancels between two equal action coefficients.
    incident = view.local.astype(float) @ np.abs(op.b).T > 0
    one = j @ op.lap / op.scale
    two = one @ op.lap / op.scale
    return np.column_stack(
        (
            metadata[:, :5],
            degree,
            energy,
            incident @ (disagreement**2),
            action @ disagreement,
            metadata[:, 5:],
            j @ view.signal,
            j @ view.root,
            view.probes[1] @ view.signal,
            view.probes[0] @ view.signal,
            dot(one, j),
            one @ view.signal,
            one @ (view.signal * (view.stage == 1)),
            dot(two, j),
            two @ view.signal,
            two @ (view.signal * (view.stage == 0)),
        )
    )


def evaluate(row, x, prefix, offers):
    identities = ft.names(x)
    panels = [panel(stage, identities) for stage in row["stages"]]
    check(len(panels) == 3, "expected three paid panels")
    path = assemble(panels, identities)
    probes, active, metadata = injections(row, panels, path, identities, prefix, offers)
    full = views(path, probes, active, False)
    scalar = views(path, probes, active, True)
    base = operator(len(path.owner), path.edges)
    control = operator(len(path.owner), path.shuffled)
    simple = operator(len(path.vertices), path.scalar)
    out = {"raw": raw(full, base, metadata)}
    for view, op, key, other in (
        (full, base, "heat", "resolvent"),
        (scalar, simple, "scalar", "scalar_resolvent"),
        (full, control, "shuffle", "shuffle_resolvent"),
    ):
        out[key] = readout(view, op.heat)
        out[other] = readout(view, op.resolvent)
    for k, names in NAMES.items():
        check(out[k].shape == (forecast.H, len(names)) and np.isfinite(out[k]).all(), k)
    return out, path, base


def features(row, x, prefix, offers):
    """Forecast action rows by NAMES fields, with no suffix observations."""
    return evaluate(row, x, prefix, offers)[0]
