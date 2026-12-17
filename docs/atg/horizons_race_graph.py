"""Directed transport on observed join occurrences and their exact same-site-pair support."""

import itertools

import numpy as np
from horizons_race_events import KINDS, TIMES, candidates, code, physical

VARIANTS = ("directed", "reverse", "single", "pair", "structure", "isolated")


def normalized(g):
    inv = 1 / np.sqrt(1 + np.diag(g))
    return g * inv[:, None] * inv[None, :]


def graph(profiles, menu):
    occurrences = [(i, p) for i, m in enumerate(profiles) for p in sorted(m)]
    ids = {p: j for j, p in enumerate(sorted(set().union(*profiles)))}
    stage = np.array([i for i, p in occurrences])
    join = np.array([ids[p] for i, p in occurrences])
    masks = np.array([[*p, sum(p)] for _, p in occurrences])
    costs = np.array([profiles[i][p] for i, p in occurrences], float)
    dot = costs @ costs.T
    sites = normalized(dot)
    pairs = normalized(dot * (dot - 1) / 2)
    # A join meets the enclosing production at the exact child clade.
    parent = masks[:, 2, None]
    nested = (parent == masks[:, 0]) | (parent == masks[:, 1])
    same = join[:, None] == join
    slot = parent == parent.T
    structure = 3 * same + 0.5 * slot + 0.5 * (nested | nested.T)
    elapsed = TIMES[stage][None, :] - TIMES[stage][:, None]
    within = (stage[:, None] == stage) & nested & ~same
    clock = np.where(elapsed > 0, 0.65 ** np.maximum(0, elapsed - 1), within)
    # Preserve the three roles (entry, persistence, last-before-departure).
    seed = np.zeros((len(occurrences), 3 * len(profiles)))
    for idx, (i, p) in enumerate(occurrences):
        birth = i in (0, 7, 14) or p not in profiles[i - 1]
        exit_ = i not in (6, 13, 16) and p not in profiles[i + 1]
        seed[idx, 3 * i + int(not birth)] = 1
        seed[idx, 3 * i + 2] = float(exit_)
    seed /= np.sqrt(1 + seed.sum(0))
    query = (np.array([ids[p] for p in menu], dtype=int)[:, None] == join).astype(float)
    query /= np.maximum(1, query.sum(1, keepdims=True))
    return stage, structure, sites, pairs, clock, seed, query


def transport(graph, variant):
    stage, structure, sites, pairs, clock, seed, query = graph
    a = structure.copy()
    if variant not in ("pair", "structure"):
        a += sites
    if variant not in ("single", "structure"):
        a += pairs
    a *= clock
    if variant == "isolated":
        a[stage >= 14, :] = 0
        a[:, stage >= 14] = 0
    if variant == "reverse":
        a = a.T
    a /= np.sqrt((1 + a.sum(1, keepdims=True)) * (1 + a.sum(0, keepdims=True)))
    return a, seed, query


def response(a, seed, query):
    """Filter the singular values of one- and two-step transport in the small seed space."""
    b = a.T @ seed
    r = b + 0.6 * (a.T @ b)
    left = r.T @ r
    lam, v = np.linalg.eigh((left + left.T) * 0.5)
    inv = (v / np.sqrt(0.35 + np.maximum(0, lam))) @ v.T
    return (query @ r) @ inv


def details(profiles, row, menu, arm):
    c = 7 * arm
    d = 7 * (1 - arm)
    current = row["prices"]
    paid = current[c : c + 7]
    global_price = current[-1]
    direct = [
        global_price,
        arm,
        paid[2] - global_price,
        current[d + 2] - global_price,
        *(p - q for p, q in itertools.pairwise(paid)),
        current[14] - current[15],
        current[15] - global_price,
        max(0, global_price - paid[-1]),
        max(0, global_price - current[d + 6]),
        *[sum(v == label for v in menu.values()) for label in KINDS],
    ]
    result = []
    occupied = [{sum(p) for p in q} for q in profiles]
    delta = [set(profiles[c + i]) ^ set(profiles[c + i + 1]) for i in range(6)]
    for p, label in menu.items():
        local = [int(p in profiles[c + i]) for i in range(7)]
        other = [int(p in profiles[d + i]) for i in range(7)]
        chart = [int(p in q) for q in profiles[-3:]]
        responded = [int(q[p].sum()) for q in profiles if p in q]
        result.append(
            [
                *direct[:6],
                *direct[12:14],
                *(int(label == k) for k in KINDS),
                *local[:3],
                sum(local[3:]),
                local[-1],
                *other[:3],
                sum(other[3:]),
                other[-1],
                *chart[:2],
                sum(p).bit_count(),
                min(v.bit_count() for v in p),
                int(sum(p) in occupied[-1]),
                sum(p in g for g in delta),
                min(responded),
                max(responded),
            ]
        )
    direct.extend(
        [
            sum(map(len, delta[:2])),
            sum(map(len, delta[2:])),
            len(set(profiles[c + 2]) - set(profiles[-1])),
            len(set(profiles[c + 6]) - set(profiles[-1])),
        ]
    )
    return direct, result


def describe(profiles, row):
    menu = candidates(profiles)
    row["names"] = [code(p) for p in menu]
    row["kinds"] = list(menu.values())
    row["active"] = list(map(code, sorted(profiles[-1])))
    row["arm"] = []
    row["joins"] = []
    for arm in (0, 1):
        a, b = details(profiles, row, menu, arm)
        row["arm"].append(a)
        row["joins"].append(b)
    g = graph(profiles, menu)
    row["graph"] = {k: response(*transport(g, k)).tolist() for k in VARIANTS}
    return row


def extract(folder, seed, group, case, period, files):
    profiles, row = physical(folder, seed, group, case, files)
    return describe(profiles, {**row, "period": period})
