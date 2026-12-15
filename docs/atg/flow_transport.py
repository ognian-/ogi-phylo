"""E3. Partial temporal transport on three observed menu prices.

Within a sequence the parent is fixed. Never carry a response between
roots or physical labels. See flow_transport.md for the operator identities.
"""

import hashlib
from dataclasses import dataclass
from itertools import combinations

import numpy as np
import realize_geometry as charts
import survive_predict as forecast
from directed_geometry import check

SQUARE = ("difference", "square", "common", "square_shuffle")
RECURRENCE = ("causal", "zero", "shuffle", "ema")
ROLES = ("incoming", "outgoing")
SNAP = (
    "margin",
    "behind",
    "available",
    "size",
    "targets",
    "gain",
    "visible",
    "in_pos",
    "in_neg",
    "out_pos",
    "out_neg",
)
CHANGE = (
    "matched",
    "births",
    "losses",
    "switch",
    "margin_delta",
    "gain_up",
    "gain_down",
    "exposed",
    "hidden",
)
SQ = ("self", "norm", "rival", "transport")
FLOW = ("response", "self", "norm", "rival", "load_norm")
LABELS = {
    "raw": [f"{t}_{v}" for t in range(3) for v in SNAP]
    + [f"{t}_{v}" for t in (1, 2) for v in CHANGE],
    **{k: [f"{t}_{d}_{v}" for t in (1, 2) for d in ROLES for v in SQ] for k in SQUARE},
    **{k: [f"{d}_{v}" for d in ROLES for v in FLOW] for k in RECURRENCE},
}
NAMES = {
    k: tuple(f"{basis}_{field}" for basis in ("root", "physical") for field in labels)
    for k, labels in LABELS.items()
}


def filter_pair(a):
    """Incoming and reversed resolvents of a signed directed matrix."""
    degree = (1 + abs(a).sum(1))[:, None] * (1 + abs(a).sum(0))
    f = np.linalg.inv(np.eye(len(a)) - 0.5 * a / np.sqrt(degree))
    return np.stack((f, f.T))


@dataclass
class Slice:
    names: tuple
    margin: float
    available: int
    gain: np.ndarray
    visible: np.ndarray
    a: np.ndarray
    f: np.ndarray

    @classmethod
    def prices(cls, names, base, rival, single, joint, available=1):
        """Keep the losing root uncensored. Global bypass is a separate load."""
        s = np.asarray(single, dtype=float)
        check(len(names) == len(set(names)) == len(s), "ambiguous contact")
        check(
            np.all(s <= base)
            and np.all(joint <= np.minimum.outer(s, s))
            and np.array_equal(joint, joint.T)
            and np.array_equal(np.diag(joint), s),
            "optional price disagreement",
        )
        gain = base - s
        margin = base - rival
        visible = np.maximum(0, gain - max(0, margin))
        interaction = np.add.outer(s, s) - joint - base
        np.fill_diagonal(interaction, 0)
        # Row i is the target of an arrow j -> i. Preserve symmetric
        # interaction, with a second signed copy for full enabling/veto.
        conditional = s[None, :] - joint
        boundary = ((gain[:, None] == 0) & (conditional > 0)) | (
            (gain[:, None] > 0) & (conditional == 0)
        )
        a = interaction * (1 + boundary)
        return cls(
            tuple(names),
            margin,
            available,
            gain,
            visible,
            np.stack((a, a.T)),
            filter_pair(a),
        )


def match(old, new, t):
    """Partial isometries on exactly observed names and a shuffled control."""
    names = sorted(set(old.names) & set(new.names))
    i = np.array([old.names.index(z) for z in names], dtype=int)
    j = np.array([new.names.index(z) for z in names], dtype=int)
    order = sorted(
        range(len(names)),
        key=lambda n: hashlib.sha256(f"flow-715/{t}/{names[n]}".encode()).digest(),
    )
    return i, j, i[order]


def square(a, b, injection, load):
    """Matched domain and range, expressed in new coordinate order."""
    transported = a @ injection
    diff = transported - b @ injection
    return np.column_stack(
        (diff @ injection, (diff**2).sum(1), diff @ load, transported @ load)
    ).ravel()


def step(f, u, previous, i, j, gamma):
    """One lower triangular substitution. Unmatched ports have no history."""
    rhs = u.copy()
    if previous is not None and gamma:
        rhs[:, j, :] += gamma * previous[:, i, :]
    return rhs if f is None else f @ rhs


def _read(state, injection, load):
    response, impulse = state[:, :, 0], state[:, :, 1]
    return np.column_stack(
        (
            response @ injection,
            impulse @ injection,
            (impulse**2).sum(1),
            impulse @ load,
            (response**2).sum(1),
        )
    ).ravel()


def transport(slices, active, width):
    """Both roles and both adjacent transitions of a single parent context."""
    check(len(slices) == 3 and active <= set(slices[-1].names), "prefix")
    q = {key: [] for key in LABELS}
    history = {key: None for key in RECURRENCE}
    changes = []
    i = j = perm = np.array([], dtype=int)
    for t, cur in enumerate(slices):
        selected = np.array([z in active for z in cur.names], dtype=float)
        inject = selected / np.sqrt(width)
        signs = cur.a[:, selected.astype(bool), :]
        q["raw"].extend(
            [
                cur.margin,
                max(0, cur.margin),
                cur.available,
                len(cur.names),
                selected.sum(),
                cur.gain @ selected,
                cur.visible @ selected,
                *(
                    u
                    for row in signs
                    for u in (row.clip(min=0).sum(), (-row).clip(min=0).sum())
                ),
            ]
        )
        if t:
            old = slices[t - 1]
            i, j, perm = match(old, cur, t)
            dg = cur.gain[j] - old.gain[i]
            dv = cur.visible[j] - old.visible[i]
            changes.extend(
                [
                    len(j),
                    len(cur.names) - len(j),
                    len(old.names) - len(i),
                    int(np.sign(cur.margin) != np.sign(old.margin)),
                    cur.margin - old.margin,
                    dg.clip(min=0).sum(),
                    (-dg).clip(min=0).sum(),
                    dv.clip(min=0).sum(),
                    (-dv).clip(min=0).sum(),
                ]
            )
            left = old.a[:, i][:, :, i]
            right = cur.a[:, j][:, :, j]
            later = cur.f[:, j][:, :, j]
            for k, a, b in (
                ("difference", left, right),
                ("square", old.f[:, i][:, :, i], later),
                ("common", filter_pair(left[0]), filter_pair(right[0])),
                ("square_shuffle", old.f[:, perm][:, :, perm], later),
            ):
                q[k].extend(square(a, b, inject[j], cur.visible[j]))
        u = np.empty((2, len(inject), 2))
        u[:, :, 0] = cur.a.sum(2)
        u[:, :, 1] = inject
        for key in RECURRENCE:
            history[key] = step(
                None if key == "ema" else cur.f,
                u,
                history[key],
                perm if key == "shuffle" else i,
                j,
                0 if key == "zero" else 0.5,
            )
    q["raw"].extend(changes)
    for key in RECURRENCE:
        q[key] = _read(history[key], inject, cur.visible)
    return {k: np.asarray(v, dtype=float) for k, v in q.items()}


def _root(stage, r):
    price = {p["root"]: p for p in stage["roots"]}
    root = price[charts.ft.ROOTS[r]]
    ids = {
        i: j
        for j, i in enumerate(i for i, c in enumerate(root["single"]) if c is not None)
    }
    names = [stage["contacts"][i] for i in ids]
    single = [root["single"][i] for i in ids]
    joint = np.diag(single)
    check(len(root["pairs"]) == len(ids) * (len(ids) - 1) // 2, "root prices")
    for a, b, v in root["pairs"]:
        joint[ids[a], ids[b]] = joint[ids[b], ids[a]] = v
    return Slice.prices(
        names, root["B"], price[charts.ft.ROOTS[1 - r]]["B"], single, joint
    )


def _physical(oracle, stages, pools, prior, key, donor, marks, active):
    """One actual donor label, one intact fallback on the SAME root."""
    r = key[0]
    masks = {z: charts.code(*v) for z, v in oracle.labels.items() if v[0] == r}
    values = []
    for stage, pool, base in zip(stages, pools, prior, strict=True):
        names = [
            z
            for z in stage["contacts"]
            if z in masks and (z not in marks or z in active)
        ]
        seeds = pool.get(key, 0) | donor
        for z in active:
            check(not pool.get(key, 0) & masks[z], "already active")
            seeds &= ~masks[z]
        b = oracle.minimum(r, seeds, base[r])
        single = [oracle.minimum(r, seeds | masks[z], b) for z in names]
        joint = np.diag(single)
        for i, j in combinations(range(len(names)), 2):
            c = oracle.minimum(r, seeds | masks[names[i]] | masks[names[j]], b)
            joint[i, j] = joint[j, i] = c
        values.append(
            Slice.prices(names, b, base[1 - r], single, joint, int(key in pool))
        )
    after = oracle.minimum(r, pools[-1].get(key, 0) | donor, prior[-1][r])
    return values, after


def features(row, x, prefix, offers):
    """Eleven offers in forecast.IDS order. No continuation fields required."""
    stages = row["stages"]
    check(len(stages) == 3, "three observed stages")
    roots = [[_root(s, r) for s in stages] for r in range(2)]
    oracle = charts.Oracle(x)
    pools = [charts.pool([prefix[i] for i in s["input"]]) for s in stages]
    prior = [
        [
            min(oracle.minimum(r, mask) for (a, _), mask in p.items() if a == r)
            for r in range(2)
        ]
        for p in pools
    ]
    items = {v["id"]: v for v in row["candidates"]}
    check(set(items) == set(forecast.ALL), "offer panel")
    blocks = {k: [] for k in LABELS}
    cache = {}
    for action in forecast.IDS:
        item = items[action]
        marks = set(item["installed"])
        width = len(marks)
        check(1 <= width <= 2, "bundle width")
        if tuple(sorted(marks)) not in cache:
            folded = {k: np.zeros(len(v)) for k, v in LABELS.items()}
            for r in range(2):
                active = {z for z in marks if oracle.labels[z][0] == r}
                if active:
                    for k, v in transport(roots[r], active, width).items():
                        folded[k] += v
            cache[tuple(sorted(marks))] = folded
        folded = cache[tuple(sorted(marks))]
        physical = {k: np.zeros(len(v)) for k, v in LABELS.items()}
        installed = set()
        after = min(prior[-1])
        for key, donor in charts.pool(offers[action]).items():
            active = {
                z
                for z in marks
                if oracle.labels[z][0] == key[0]
                and donor & charts.code(*oracle.labels[z])
            }
            check(active and not installed.intersection(active), "donor overlap")
            installed.update(active)
            seq, quote = _physical(
                oracle, stages, pools, prior, key, donor, marks, active
            )
            after = min(after, quote)
            for k, v in transport(seq, active, width).items():
                physical[k] += v
        check(
            installed == marks
            and after == item["physical"]["after"]
            and min(prior[-1]) == item["physical"]["before"],
            "physical installation",
        )
        for k, values in blocks.items():
            values.append(np.concatenate((folded[k], physical[k])))
    output = {k: np.stack(v) for k, v in blocks.items()}
    for k, a in output.items():
        check(np.isfinite(a).all() and a.shape == (len(forecast.IDS), len(NAMES[k])), k)
        a[abs(a) < 1e-12] = 0
    return output
