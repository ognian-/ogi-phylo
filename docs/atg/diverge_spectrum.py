"""E4.2 Signed partner effects on the three measured prefix menus.

Every partner is a named right at a specific existing parent label. A
matrix entry is evaluated even for the hold action. No arriving input,
search, action label, or subsequent topology is used.
"""

import hashlib
from collections import defaultdict
from dataclasses import dataclass

import numpy as np
import realize_geometry as charts
import survive_predict as sp
from directed_geometry import check

ROLES = ("lift", "forward", "reverse", "hidden", "new_near")
PAIR = np.triu_indices(len(sp.ALL), 1)
ACTION_NAMES = tuple(
    f"{r}_{f}" for r in ROLES for f in ("return", "competitor", "effective")
)
PAIR_NAMES = tuple(f"{r}_{f}" for r in ROLES for f in ("sqdist", "overlap"))
NAMES = {
    "partners": ACTION_NAMES
    + tuple(f"{r}_mean" for r in ROLES)
    + ("enables", "suppresses", "observed_change", "turnover_load"),
    "spectral": ACTION_NAMES,
    "shuffle": ACTION_NAMES,
    "raw_distance": PAIR_NAMES,
    "distance": PAIR_NAMES,
    "shuffle_distance": PAIR_NAMES,
}


@dataclass
class Panel:
    keys: tuple
    # (role, offer, observed key)
    data: np.ndarray
    costs: np.ndarray


class Bank:
    """Complete free-label prices and physical assignment support, including UA."""

    def __init__(self, x):
        self.labels = charts.ft.names(x)
        self.prices = np.ravel(charts.ft.scores(x))
        self.rows = {}

    def support(self, r, mask):
        k = (r, mask)
        if k not in self.rows:
            ids = np.flatnonzero(charts.MASKS & ~mask == 0) + 256 * r
            check(len(ids) > 0, "incomplete parent")
            self.rows[k] = ids, int(self.prices[ids].min())
        return self.rows[k]


def stage(bank, snapshot, previous, offers):
    observed = charts.pool(previous)
    names = snapshot["contacts"]
    check(len(set(names)) == len(names), "ambiguous partner")
    # Use only slots measured at this prefix. Parent keys already available
    # before any offer are shared by all actions, including hold.
    keys = tuple(
        sorted(
            (key, z) for key in observed for z in names if bank.labels[z][0] == key[0]
        )
    )
    check(keys, "no observed partners")
    channels = np.empty((len(sp.ALL), len(keys), 4))
    costs = []
    for a, aid in enumerate(sp.ALL):
        menu = charts.pool([*previous, *offers[aid]])
        accessible = np.zeros(len(bank.prices), bool)
        local = {}
        for key, mask in menu.items():
            support, price = bank.support(key[0], mask)
            accessible[support] = True
            local[key] = price
        before = min(local.values())
        costs.append(before)
        for i, (key, z) in enumerate(keys):
            # A present right has a measured bypass gain of zero.
            installed = menu[key]
            possible = installed | charts.code(*bank.labels[z])
            reach, price = bank.support(key[0], possible)
            after = min(before, price)
            extra = (~accessible[reach]) & (bank.prices[reach] <= after + 1)
            channels[a, i] = (
                after,
                before - after,
                local[key] - price - (before - after),
                np.log1p(extra.sum()),
            )
    costs = np.asarray(costs)
    joint, forward, hidden, near = channels.transpose(2, 0, 1)
    reverse = joint[-1:] - joint
    lift = forward - forward[-1:]
    check(np.all(reverse >= 0) and np.all(hidden >= 0), "negative gain")
    check(
        np.array_equal(lift, reverse - (costs[-1] - costs)[:, None]),
        "inconsistent lift",
    )
    return Panel(keys, np.stack((lift, forward, reverse, hidden, near)), costs)


def permute(sequence):
    """Shuffle complete partner trajectories within parent and observation mask.

    All actions with the same full measured response receive one mapping
    reused across all roles and stages. Hold and its aliases stay fixed.
    """
    lookup = [{k: i for i, k in enumerate(panel.keys)} for panel in sequence]
    groups = defaultdict(list)
    for k in sorted(set().union(*lookup)):
        groups[k[0], tuple(k in v for v in lookup)].append(k)
    output = [Panel(p.keys, p.data.copy(), p.costs) for p in sequence]

    def profile(action):
        digest = hashlib.sha256()
        for panel, ids in zip(sequence, lookup, strict=True):
            part = panel.data[:, action, :][:, [ids[k] for k in sorted(ids)]]
            # Use exact counts for the last channel, not log-adjacent floats.
            part[-1] = np.expm1(part[-1])
            digest.update(np.rint(part).astype("<i8").tobytes())
        return digest.digest()

    hold = profile(-1)
    for a in range(len(sp.IDS)):
        token = profile(a)
        if token == hold:
            continue
        for (parent, mask), members in groups.items():
            if len(members) < 2:
                continue

            def pin(k, token=token, parent=parent):
                return hashlib.sha256(
                    b"partner-941/" + token + b"/" + parent[1] + b"/" + k[1].encode()
                ).digest()

            shuffled = sorted(members, key=pin)
            for t, seen in enumerate(mask):
                if seen:
                    idx = lookup[t]
                    dest = [idx[k] for k in members]
                    src = [idx[k] for k in shuffled]
                    output[t].data[:, a, :][:, dest] = sequence[t].data[:, a, :][:, src]
    return output


def histories(sequence):
    """Each time and difference is a distinct block. Never zero-complete."""
    parts = []
    movement = np.zeros(len(sp.ALL))
    turnover = movement.copy()
    last = {}
    for t, panel in enumerate(sequence):
        now = {k: i for i, k in enumerate(panel.keys)}
        check(len(now) == len(panel.keys), "duplicate context")
        parts.append(panel.data * np.sqrt((2**t) / len(now)))
        if t:
            common = sorted(now.keys() & last.keys())
            prior = sequence[t - 1]
            if common:
                delta = (
                    panel.data[:, :, [now[k] for k in common]]
                    - prior.data[:, :, [last[k] for k in common]]
                )
                parts.append(delta * np.sqrt((2 ** (t - 1)) / len(common)))
                movement += abs(delta[0]).sum(1)
            born = [now[k] for k in sorted(now.keys() - last.keys())]
            lost = [last[k] for k in sorted(last.keys() - now.keys())]
            turnover += abs(panel.data[0][:, born]).sum(1) + abs(
                prior.data[0][:, lost]
            ).sum(1)
        last = now
    return np.concatenate(parts, axis=2), movement, turnover


def kernels(matrix):
    """One trace-normalized covariance per role and its ridge filter."""
    gram = matrix @ matrix.swapaxes(1, 2)
    scale = np.trace(gram, axis1=1, axis2=2) / gram.shape[-1]
    gram = gram / np.where(scale > 0, scale, 1)[:, None, None]
    lam, vec = np.linalg.eigh(gram)
    check(np.all(lam >= -1e-10), "negative covariance")
    lam = np.maximum(0, lam)
    filtered = (vec * (lam / (1 + lam))[:, None, :]) @ vec.swapaxes(1, 2)
    return gram, filtered


def readout(gram, gains):
    """Self response, transfer to current competitors, effective alternatives."""
    values = []
    distances = []
    weight = gains - gains.mean()
    weight = weight / max(1, np.linalg.norm(weight))
    for k in gram:
        d = np.diag(k)
        off = k.copy()
        np.fill_diagonal(off, 0)
        power = off**2
        denom = (power**2).sum(1)
        effective = np.divide(
            power.sum(1) ** 2, denom, out=np.zeros_like(d), where=denom > 1e-24
        )
        values.extend([d, off @ weight, effective])
        i, j = PAIR
        distances.extend([np.maximum(0, d[i] + d[j] - 2 * k[i, j]), k[i, j]])
    return np.column_stack(values), np.column_stack(distances)


def features(row, x, prefix, offers):
    check(
        len(row["stages"]) == 3 and set(offers) == set(sp.ALL) and not offers["hold"],
        "prefix",
    )
    bank = Bank(x)
    seq = [
        stage(bank, s, [prefix[i] for i in s["input"]], offers) for s in row["stages"]
    ]
    final = seq[-1]
    labels = {item["id"]: item for item in row["candidates"]}
    check(
        all(
            labels[k]["physical"]["after"] == final.costs[i]
            for i, k in enumerate(sp.ALL)
        ),
        "installation price",
    )
    gain = final.costs[-1] - final.costs
    matrix, movement, turnover = histories(seq)
    gram, spectrum = kernels(matrix)
    raw, raw_dist = readout(gram, gain)
    spectral, distance = readout(spectrum, gain)
    shuffled, _, _ = histories(permute(seq))
    shuffle, shuffle_dist = readout(kernels(shuffled)[1], gain)
    f = final.data[1]
    raw = np.column_stack(
        (
            raw,
            final.data.mean(2).T,
            ((f > 0) & (f[-1:] == 0)).sum(1),
            ((f == 0) & (f[-1:] > 0)).sum(1),
            movement,
            turnover,
        )
    )
    result = {
        "partners": raw,
        "spectral": spectral,
        "shuffle": shuffle,
        "distance": distance,
        "raw_distance": raw_dist,
        "shuffle_distance": shuffle_dist,
    }
    for key, v in result.items():
        check(
            v.shape == (66 if key.endswith("distance") else 12, len(NAMES[key]))
            and np.isfinite(v).all(),
            key,
        )
        v[np.abs(v) < 1e-11] = 0
    return result
